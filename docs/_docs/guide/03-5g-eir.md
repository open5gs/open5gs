---
title: 5G-EIR (Equipment Identity Register)
---

## 1. What is the 5G-EIR, and do I need it?
---

The 5G-EIR is the network function that lets your core check *which devices* are allowed to connect — separately from checking *which subscribers* are allowed to connect (that's what your subscriber database and AUSF/UDM already do).

Think of it like a phone's IMEI blocklist: every device has a unique hardware identity (its IMEI, or IMEISV), and the EIR lets you keep a list of devices that are trusted (whitelisted), banned (blacklisted), or merely flagged for monitoring (greylisted) — regardless of which SIM is inserted into them.

**You probably want this if:**
- A device has been reported lost or stolen and you want to block it from your network even if someone puts a new SIM in it.
- You need to comply with a regulatory requirement to support equipment identity checks.
- You want to keep a known-good device inventory and reject anything not on it.

**You can skip this if:**
- You're just running a lab/test core, or your subscriber database is already enough access control for your use case.

Open5GS ships this as its own small network function, `open5gs-eird`, and it is **completely optional and off by default** — if you don't configure it, your core behaves exactly as it always has.

## 2. How it fits into a registration
---

When it's turned on, here's what happens when a UE (phone/device) tries to register with your network:

1. The UE goes through the normal authentication and security setup with the AMF, exactly as before.
2. Once the AMF knows the device's PEI (its IMEI/IMEISV — the AMF asks for this as part of security setup if it doesn't have it yet), it asks the 5G-EIR: *"is this device okay?"*
3. The 5G-EIR looks the device up and replies with one of three statuses:
   - **Whitelisted** → registration continues normally.
   - **Greylisted** → registration continues, but a warning is logged so an operator can notice.
   - **Blacklisted** → the AMF rejects the device with cause "Illegal ME" — the same rejection a real network sends to a blocked phone.
4. If the device isn't in the list at all, or the 5G-EIR can't be reached, the AMF falls back to whatever policy you've configured (allow by default, so a hiccup in the EIR never accidentally locks legitimate users out).

None of this touches the SIM/subscriber side of registration — it's purely a check on the physical device.

## 3. Quick start
---

### Step 1 — Start the 5G-EIR

For Debian/Ubuntu packages, install the optional NF explicitly:

```bash
$ sudo apt install open5gs-eir
```

It reads the devices from MongoDB, the same database as the rest of Open5GS, or from a YAML file. For a source installation, start it with:

```bash
$ open5gs-eird -c /etc/open5gs/eir.yaml
```

With MongoDB, the 5G-EIR automatically prepares missing indexes and a basic
validator in the configured database at startup. Existing indexes and validation
settings are preserved. If preparation fails, a warning identifies the problem
and EIR continues with runtime record validation; check these warnings before
provisioning devices. See [Data integrity](#data-integrity) for customization.

### Step 2 — Add a device to the list

You can keep the list in a YAML file, in MongoDB, or in both.

#### In a YAML file

Set `equipment_file` at the top level of `eir.yaml`. To run the EIR without MongoDB, also remove `db_uri`:

```yaml
equipment_file: /etc/open5gs/equipment.yaml
```

Then add the devices to that file, and restart the EIR. It reads the file only when it starts:

```yaml
equipment:
  # Block a specific device (by its IMEISV), for every subscriber
  - pei: imeisv-4901542032375186
    status: BLACKLISTED
  # Trust a specific device
  - pei: imei-490154203237518
    status: WHITELISTED
```

The EIR does not start if the file is missing or invalid. The installed `equipment.yaml` describes all keys.

#### In MongoDB

Records live in MongoDB, in a collection called `eir`. Connect to the database
configured in `eir.yaml`, for example `mongosh mongodb://localhost/open5gs`.
With the default constraints prepared at startup, you can add records directly
with `mongosh` (or another MongoDB tool):

```javascript
// Block a specific device (by its IMEISV), for every subscriber
db.eir.insertOne({
  pei: "imeisv-4901542032375186",
  status: "BLACKLISTED"
})

// Trust a specific device
db.eir.insertOne({
  pei: "imei-490154203237518",
  status: "WHITELISTED"
})
```

You can optionally narrow a record to a single subscriber by adding a `supi` field — see [Section 5](#5-going-further-per-subscriber-overrides) if you need that.

### Step 3 — Turn the check on in the AMF

By default the AMF doesn't ask the 5G-EIR anything. Turn it on in `amf.yaml`:

```yaml
amf:
  eir:
    enabled: true
    unknown_action: allow   # what to do if the device isn't in the list at all
    failure_action: allow   # what to do if the 5G-EIR can't be reached
```

That's it — restart the AMF, and blacklisted devices will now be rejected at registration.

## 4. Choosing your `allow`/`reject` policies
---

`unknown_action` and `failure_action` control what happens when the 5G-EIR *doesn't* give a clear "trusted"/"blocked" answer:

| Setting | When it applies | `allow` (default) | `reject` |
|---|---|---|---|
| `unknown_action` | The device isn't in the equipment file or the `eir` collection at all | Let it register | Block it |
| `failure_action` | The 5G-EIR can't be reached, times out, or returns an error | Let it register | Block it |
| `missing_pei_action` | The AMF has no usable PEI | Let it register | Block it |

The safe starting point for most deployments is to leave everything on `allow`: a network hiccup or a device you simply haven't classified yet should never lock out real users. Switch a policy to `reject` only once you're confident your device inventory (and your EIR's uptime) is complete enough that "unknown" really should mean "not allowed here."

A `BLACKLISTED` device is **always** rejected, regardless of these settings — that one is never in doubt.

Blacklist rejection uses 5GMM cause #6 (`Illegal ME`). Rejection under
`unknown_action` or `missing_pei_action` uses #7 (`5GS services not allowed`).
Rejection under `failure_action` uses #90 (`Payload was not forwarded`),
including request transmission failures, timeouts, and invalid EIR responses.

## 5. Going further: per-subscriber overrides
---

Normally a device's status applies no matter which SIM is in it. But you can override that for one specific subscriber by adding a `supi` field to a record:

```javascript
// This device is trusted in general...
db.eir.insertOne({
  pei: "imeisv-4901542032375186",
  status: "WHITELISTED"
})

// ...except for this one subscriber, whose combination is blacklisted
db.eir.insertOne({
  pei: "imeisv-4901542032375186",
  supi: "imsi-001010123456789",
  status: "BLACKLISTED"
})
```

In `equipment.yaml`, the `supi` has no `imsi-` prefix, as in `subscriber.yaml`:

```yaml
equipment:
  - pei: imeisv-4901542032375186
    status: WHITELISTED
  - pei: imeisv-4901542032375186
    supi: 001010123456789
    status: BLACKLISTED
```

A record naming a specific subscriber always wins over a general (device-only) record in the same place. This is useful if, say, a shared or loaned device is fine in general but should be blocked for one particular account.

## 6. Technical reference
---

The details below are for operators writing tooling around the `eir` collection, or curious about the internals — you don't need them to use the feature.

**Lookup precedence.** The 5G-EIR first looks in `equipment_file`, and then in MongoDB if `db_uri` is set. A general record in the file is used even if MongoDB has a record naming the subscriber. If neither is configured, the EIR starts with a warning and treats every device as unknown.

In each of them, for a given `(supi, pei)`, the 5G-EIR checks, in order:
1. An exact `supi` + `pei` match.
2. A `pei`-only match (a record without `supi`). In MongoDB, `supi` can also be `null`. In `equipment.yaml`, leave it out.
3. If neither exists, the device is treated as unknown (`404`, cause `ERROR_EQUIPMENT_UNKNOWN`).

A record with an unrecognized `status`, or more than one record matching the same
lookup, causes an HTTP `500` response. A malformed subscriber-specific match does
not fall back to a general record. The AMF applies `failure_action` to these errors;
with `allow`, registration can still proceed.

### Data integrity

After connecting to the database configured in `eir.yaml`, the 5G-EIR checks and
prepares its collection before opening its SBI service. Only the EIR NF performs
this setup; starting other Open5GS NFs does not create EIR constraints.

- If the `eir` collection is absent, EIR creates it with the default validator.
- If a suitable unique index on `(pei, supi)` is absent, EIR attempts to add it.
  An equivalent existing index is accepted even when its name differs.
- If an existing collection has no validator or explicit validation settings,
  EIR attempts to add the default validator.
- Existing indexes are never dropped or changed. Existing validators and
  explicit validation settings are preserved, including an empty validator,
  `validationLevel: "off"`, or `validationAction: "warn"`.

**Default unique index.** EIR creates the following index when needed. You do not
need to run this command after successful automatic preparation; it is shown for
reference and for operators who prepare the database themselves:

```javascript
db.eir.createIndex(
  { pei: 1, supi: 1 },
  { name: "pei_supi_unique", unique: true, collation: { locale: "simple" } }
)
```

This supports the lookup queries and prevents concurrent writers from creating
multiple records for the same `(pei, supi)`. It allows both a general record and
subscriber-specific overrides for a PEI. A missing `supi` and an explicit `null`
share the same index key, allowing only one general record per PEI. Do not use an
empty string for a general record's SUPI.

For an existing collection, review its indexes with `db.eir.getIndexes()` and
resolve duplicate records if automatic index creation fails. An older
non-partial unique index on `pei` alone prevents subscriber-specific overrides;
replacing that index requires an explicit operator migration. An index that
applies only to some records or uses different comparison rules is not assumed
to provide the default uniqueness constraint.

**Default validator and customization.** The default validator requires a string
PEI and a supported status, and permits a string, omitted, or null SUPI. EIR adds
these rules automatically when validation settings are absent. You can use the
following command to install or customize the rules yourself:

```javascript
db.runCommand({
  collMod: "eir",
  validator: {
    $jsonSchema: {
      bsonType: "object",
      required: ["pei", "status"],
      properties: {
        pei: { bsonType: "string" },
        supi: { bsonType: ["string", "null"] },
        status: { enum: ["WHITELISTED", "BLACKLISTED", "GREYLISTED"] }
      }
    }
  },
  validationLevel: "strict",
  validationAction: "error"
})
```

This command replaces the collection's existing validator. Inspect
`db.getCollectionInfos({ name: "eir" })` first and preserve any additional
operator rules. Your validator and validation settings remain in place across
EIR restarts. Complete schema customization before starting EIR: checking for
missing settings and adding them are separate operations, so concurrent schema
changes during startup are not coordinated.

Automatic preparation needs metadata-read permissions and, when settings are
missing, permission to create the collection or indexes and modify validation.
You can instead prepare the database using an administration account and run EIR
with record-read and metadata-read permissions. A metadata lookup failure is
reported as a failure, never interpreted as an absent index or validator.

If checking or creating constraints fails, EIR logs a warning and continues.
INFO logs identify constraints prepared at startup and existing settings that
were preserved. Check these messages together with any setup warnings.
Preparation commands limit server-side work to five seconds. For a large
existing collection, create the index manually if this limit is exceeded.
Correct missing permissions, duplicate records, or conflicting settings, then
restart EIR or complete the setup manually. A database connection failure still
prevents startup. Successful EIR startup alone does not guarantee that every
constraint was installed.

Neither startup nor the validator repairs or removes existing invalid records.
Runtime checks remain necessary for legacy or imported data. Without a suitable
index, lookups may scan the collection, and runtime duplicate detection cannot
prevent concurrent conflicting writes. Provisioning tools must also validate
the supported PEI/SUPI formats described below.

**Registration timing.** The AMF checks non-emergency registration after Security
Mode Complete, including mobility/periodic registration and the inter-AMF path
when they run Security Mode Control. Emergency registration and Service Request
do not trigger the check. A registration that reuses a valid NAS security
context and skips Security Mode Control also skips the check. An absent or
unsupported PEI follows `missing_pei_action`. The MME checks non-emergency
attach after Security Mode Complete; TAU remains outside its check scope.

**Current limitations.** This implementation supports `imei-` (15 digits), `imeisv-` (16 digits), and IMSI-based SUPIs (`imsi-`, 6–15 digits). Matching uses the supplied PEI string exactly; IMEI and IMEISV are not normalized to the same device identity. GPSI-based lookup, other PEI/SUPI formats, and optional feature negotiation are not implemented. It does not include CEIR federation, TAC-range/wildcard rules, bulk import, or a WebUI for managing `eir` records.

## 7. EPC (4G): the same EIR over S13
---

`open5gs-eird` also answers the MME over S13 (Diameter, TS 29.272), so one
list of devices serves both cores. S13 is disabled by default: uncomment
`freeDiameter: /etc/freeDiameter/eir.conf` in `eir.yaml` to enable it
(identity `eir.localdomain`, listening on `127.0.0.21`, MME peer
`mme.localdomain`). An inline `freeDiameter:` mapping (identity, realm, listen_on,
load_extension, connect) is accepted as well, as for the HSS. In an EPC-only
deployment the `sbi:` section can be dropped entirely: with no SBI server the
EIR serves S13 alone and never looks for an NRF or an SCP.

On the MME side, enable the check in `mme.yaml` and let its freeDiameter
configuration know the EIR peer:

```yaml
mme:
  eir:
    enabled: true
    realm: localdomain
    host: eir.localdomain
    unknown_action: allow
    failure_action: allow
    missing_pei_action: allow
```

```
# /etc/freeDiameter/mme.conf
ConnectPeer = "eir.localdomain" { ConnectTo = "127.0.0.21"; No_TLS; };
```

The MME sends the IMEI (14 digits) and Software Version Number (2 digits) it
received in Security Mode Complete; the EIR looks up `imeisv-<16 digits>`, so
one record admits or blocks a device from both the AMF and the MME. The IMSI is
sent in the optional User-Name AVP; without it only the records that have no
`supi` apply. A request without Software-Version is looked up as `imei-<15 digits>` with the check
digit computed. The verdicts follow the N5g-eir table: `WHITELISTED` and
`GREYLISTED` attach, `BLACKLISTED` is rejected with EMM cause #6 (Illegal ME),
an unknown device is answered with `DIAMETER_ERROR_EQUIPMENT_UNKNOWN` (5422)
and follows `unknown_action` (#7), and any other failure follows
`failure_action` (#17). As in the AMF, the check runs after Security Mode
Complete, on attach only and never on an emergency attach; an attach that
reuses a valid NAS security context skips SMC and therefore the check. Each
eligible attach with a usable IMEISV queries the EIR; the MME keeps no cache
of verdicts. An answer is used only if it still matches the pending attach
and its serving S1 context. `tests/eir` exercises this path end to end.

From the build directory, run `meson test -v --suite eir` to execute the EIR
integration and state-machine tests. The integration tests need MongoDB. They
default to `configs/sample.yaml`, which enables EIR in the AMF and MME with fixed `reject`
policies, uses the SCP for N5g-eir and enables S13. The EIR tests populate the
EIR collection with PEI/SUPI records to exercise accepted and rejected
equipment, subscriber-specific overrides, unknown
equipment and EIR errors without changing the configuration.

When the selected test configuration includes EIR endpoint metadata, the common
subscriber fixture also creates a SUPI-specific `WHITELISTED` equipment record
for ordinary tests and removes its own record during cleanup. EIR tests manage
their equipment records themselves, so their blacklist, unknown-equipment and
failure cases keep their expected rejection behavior. Configurations without
EIR metadata retain the existing subscriber-only fixture behavior.

The registration and handover tests default to `configs/registration.yaml`. It
enables EIR in the same way as `sample.yaml`, but uses `subscriber_file` and
`equipment_file` instead of MongoDB. The fixture then creates no record, because
the equipment of the test UEs is already in `configs/equipment.yaml`.

This makes the EIR-enabled sample and roaming examples usable by ordinary
tests without changing the AMF policy between runs. Those runs now exercise
registration with an accepted EIR record; they are no longer EIR-disabled
baseline runs. The other test defaults, including `vonr.yaml` and `slice.yaml`,
do not enable EIR.

The test binary uses the usual ABTS positional test names; no mode or policy
environment variable is needed. Meson selects the following groups:

| Meson test | ABTS test names |
|---|---|
| `eir-4g` | `attach-test` |
| `eir-5g` | `dbi-test`, `service-test`, `registration-test` |
| `eir-s13` | `epc-guti-test` |
| `eir-n5g` | `amf-guti-test` |

For example, run the registration and AMF GUTI cases directly with:

```bash
./tests/eir/eir registration-test amf-guti-test
```

A user-supplied `-c` replaces the default configuration and is passed to child
NFs. For an external core, use the matching `no_*` flags, including `no_eir`,
to prevent starting those NFs locally. The configuration must identify the
external endpoints required by the selected tests, and the serving AMF/MME
must have EIR enabled with the same fixed policies.

The GUTI integration tests always run with EIR enabled, including the equipment
rejection cases. EIR-disabled behavior and `allow` policies are covered by
`eir-fsm`, which exercises policy decisions and the production AMF/MME state
machines with peer messages replaced by test fixtures. It also checks EIR
eligibility and session preservation and release during registration or attach.
These FSM tests do not provide equivalent end-to-end SBI or Diameter coverage
for EIR-disabled or allow-policy configurations.

### Roaming integration tests

All nine SEPP core examples for PLMNs `999/70`, `001/01` and `315/010` enable
EIR in the AMF with the same fixed `reject` policies as `sample.yaml`. Each core
starts its own N5g-eir service. All nine gNB configurations use `no_eir: true`
to keep that service external and identify the serving core's EIR and NRF for
the direct SBI tests, including the configurations for non-roaming UEs.

The `5gc-sepp*` and `5gc-tls-sepp*` examples register EIR through the local SCP.
The `5gc-no-scp-sepp*` examples register it directly with the local NRF. TLS
examples protect the SEPP N32/N32-f links; their local EIR and NRF SBI listeners
remain HTTP, so the same gNB configurations apply to all three core variants.

Complete the DNS and network setup in the [roaming tutorial]({{ site.baseurl }}/docs/tutorial/05-roaming/)
first, including the selected home PLMNs' TUN subnets and routes. The GUTI
tunnel probes target `10.45.0.1`; keep that address configured and reachable
from the UE subnets even when testing only `001/01` and `315/010`.
Rebuild the examples with `ninja -C build`, then run the following from
the build directory. Start the required cores in separate terminals:

```bash
sudo ./tests/app/5gc -c ./configs/examples/5gc-sepp1-999-70.yaml
sudo ./tests/app/5gc -c ./configs/examples/5gc-sepp2-001-01.yaml
sudo ./tests/app/5gc -c ./configs/examples/5gc-sepp3-315-010.yaml
```

For no-SCP or TLS tests, use the corresponding `5gc-no-scp-sepp*` or
`5gc-tls-sepp*` core files. Stop the previous cores before switching variants;
they use the same addresses. Start only the cores needed for the selected
home and visited PLMNs.

With a subscriber from `001/01` visiting `999/70`, run the following commands
sequentially against the same running cores. The first two select basic
registration and VoNR cases, handover selects the 5G Xn and N2 groups, and
slice selects only `holding-test`:

```bash
meson test -v -t 3 registration \
  --test-args="-c ./configs/examples/gnb-999-70-ue-001-01.yaml simple-test"
meson test -v -t 3 vonr \
  --test-args="-c ./configs/examples/gnb-999-70-ue-001-01.yaml simple-test"
meson test -v -t 3 handover-5gc \
  --test-args="-c ./configs/examples/gnb-999-70-ue-001-01.yaml"
meson test -v -t 3 eir-5g eir-n5g \
  --test-args="-c ./configs/examples/gnb-999-70-ue-001-01.yaml"
meson test -v -t 3 slice \
  --test-args="-c ./configs/examples/gnb-999-70-ue-001-01.yaml holding-test"
```

To run the complete registration and VoNR groups, omit the positional
`simple-test` selection:

```bash
meson test -v -t 3 registration vonr \
  --test-args="-c ./configs/examples/gnb-999-70-ue-001-01.yaml"
```

The common equipment fixtures address EIR prerequisites; they do not establish
that every registration, VoNR or handover case supports every home-routed
roaming topology. Each selected case retains its protocol assertions.

For the reverse direction, select `gnb-001-01-ue-999-70.yaml`. For example:

```bash
meson test -v -t 3 eir-5g eir-n5g \
  --test-args="-c ./configs/examples/gnb-001-01-ue-999-70.yaml"
```

Any of the nine `gnb-<serving-PLMN>-ue-<home-PLMN>.yaml` files can be selected
the same way. For example, `gnb-999-70-ue-315-010.yaml` uses a subscriber from
`315/010` visiting `999/70`. The common UE fixture trims the leading padding
zero from ordinary ten-digit MSINs when the MNC has three digits, keeping
the IMSI at 15 digits without changing encrypted SUCI vectors.

Select `eir-5g eir-n5g` instead of `--suite eir`, which also includes
4G and FSM tests. Run the configurations sequentially because their equipment
fixtures share records. The test runner and both cores must use the same
MongoDB database, as configured in these examples.

Equipment checks use the serving EIR. When the home and serving PLMNs differ,
home-network authentication and the GUTI tests' home-routed PDU sessions
exercise the SEPP roaming paths. The existing cases cover registration
verdicts and session preservation or
release during GUTI re-registration, including two-session cases.

Keep the same EIR-enabled core configurations for all the commands above.
Ordinary tests obtain their accepted equipment records through the common
subscriber fixture, while EIR tests create the verdicts required by each case.
