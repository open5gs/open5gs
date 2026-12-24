---
title: PCC Rules in the PCF and PCRF
---

This page explains how Open5GS builds PCC rules: where they come from, which keys are accepted, and what the rules are called on the wire. It applies to the PCF (5GC, N7) and the PCRF (EPC, Gx).

## 1. Where the rules come from

The PCF and PCRF look for a subscriber's policy in three places, and use only the first that has the subscriber:

1. **The `policy:` section in the YAML configuration.** It is either in `policy.yaml`, which the PCF and PCRF can share, or in `pcf.yaml` / `pcrf.yaml`. The PCF or PCRF does not start if it finds one in both. The first `policy:` entry that matches the subscriber is used, and the session and its PCC rules come from the YAML. The PCF matches on `supi_range`, `plmn_id`, or both (an entry with both must match both). The PCRF matches on `supi_range` only. It skips an entry with a `plmn_id` in `policy.yaml`. In `pcrf.yaml`, an entry without a `supi_range` or with a `plmn_id` stops the PCRF from starting.
2. **The subscriber file (`subscriber.yaml`).** Used only when no `policy:` entry matches. Set `subscriber_file` at the top level of `pcf.yaml` and `pcrf.yaml`. The HSS and UDR can share the file.
3. **The subscriber database (WebUI / MongoDB).** Used only when no `policy:` entry matches and the subscriber is not in the subscriber file.

The PCF or PCRF does not start if none of them is configured.

So if you add PCC rules to a subscriber in the WebUI but a `policy:` entry in the YAML also covers that subscriber, or the subscriber is also in the subscriber file, the WebUI rules are not used. There is no fallback either: if the matching entry has no session for the requested DNN/APN (or, on the PCF, no matching slice), the request fails with `No SESSION` (or `No SLICE`) in the log instead of using the subscriber file or the WebUI data.

## 2. Configuring rules in YAML

Rules sit under a session (DNN/APN) in `pcc_rule`. Each rule accepts two keys, `qos` and `flow`. The layout above the session depends on the file.

**Both functions (`policy.yaml`)**: set `policy_file` at the top level of `pcf.yaml` and `pcrf.yaml`, outside the `pcf:` and `pcrf:` sections:

```yaml
policy_file: /etc/open5gs/policy.yaml
```

In `policy.yaml`, `policy:` is at the top level and has the same layout as in `pcf.yaml` below, with sessions under a `slice:`. The PCRF uses the first slice with `default_indicator: true`. The installed `policy.yaml` describes all keys and has examples.

In `pcf.yaml` and `pcrf.yaml`, `policy:` goes inside the function's own section, `pcf:` in `pcf.yaml` and `pcrf:` in `pcrf.yaml`. A `policy:` at the top level of these files is ignored without any message, and the subscribers are then looked up in the subscriber file and the database.

**PCF (`pcf.yaml`)**: sessions sit under a `slice:`.

```yaml
pcf:
  policy:
    - supi_range:
        - 999700000000001-999709999999999
      slice:
        - sst: 1
          default_indicator: true
          session:
            - name: internet
              type: 3
              ambr:
                downlink: { value: 1, unit: 3 }
                uplink: { value: 1, unit: 3 }
              qos:
                index: 9
                arp: { priority_level: 8, pre_emption_vulnerability: 1, pre_emption_capability: 1 }
              pcc_rule:
                - qos:
                    index: 1
                    arp: { priority_level: 1, pre_emption_vulnerability: 1, pre_emption_capability: 1 }
                    mbr:
                      downlink: { value: 82, unit: 1 }
                      uplink: { value: 82, unit: 1 }
                    gbr:
                      downlink: { value: 82, unit: 1 }
                      uplink: { value: 82, unit: 1 }
                  flow:
                    - direction: 2
                      description: "permit out udp from 10.200.136.98/32 23455 to assigned 1-65535"
                    - direction: 1
                      description: "permit out udp from 10.200.136.98/32 1-65535 to assigned 50021"
```

**PCRF (`pcrf.yaml`)**: there is no `slice:` level. `session:` sits directly under the policy entry (the PCRF creates one default slice itself). The same session written for the PCRF:

```yaml
pcrf:
  policy:
    - supi_range:
        - 999700000000001-999709999999999
      session:
        - name: internet
          type: 3
          ambr:
            downlink: { value: 1, unit: 3 }
            uplink: { value: 1, unit: 3 }
          qos:
            index: 9
            arp: { priority_level: 8, pre_emption_vulnerability: 1, pre_emption_capability: 1 }
          pcc_rule:
            - qos:
                index: 1
                arp: { priority_level: 1, pre_emption_vulnerability: 1, pre_emption_capability: 1 }
                mbr:
                  downlink: { value: 82, unit: 1 }
                  uplink: { value: 82, unit: 1 }
                gbr:
                  downlink: { value: 82, unit: 1 }
                  uplink: { value: 82, unit: 1 }
              flow:
                - direction: 2
                  description: "permit out udp from 10.200.136.98/32 23455 to assigned 1-65535"
                - direction: 1
                  description: "permit out udp from 10.200.136.98/32 1-65535 to assigned 50021"
```

If you copy the PCF layout into `pcrf.yaml`, the PCRF does not start: the log shows ``Unknown key `slice` ``.

Things to know:

An invalid policy stops the PCF or PCRF from starting. The log shows the key and the policy it is in.

- **Only `qos` and `flow` can be set in a rule.** Any other key, for example `name`, is an error: ``Unknown key `name` ``. This applies to all keys in a policy.
- **QCI and all three ARP values are mandatory.** If `qos.index`, `arp.priority_level`, `arp.pre_emption_capability` or `arp.pre_emption_vulnerability` is missing, the log shows for example ``No `arp` ``. Earlier versions skipped such a rule.
- **`direction` must be 1 (downlink), 2 (uplink) or 3 (bidirectional).** Any other value is an error. Each flow needs both `direction` and `description`.
- **Limits:** up to 8 PCC rules per session and up to 15 flows per rule. With more, the log shows ``Too many entries in `pcc_rule` `` or ``Too many entries in `flow` ``.

## 3. How the rules are named

Rule names are generated, not configured. They are built from the session (DNN/APN) name and the rule's position in the list:

| Interface | Field | Name |
| --- | --- | --- |
| EPC, Gx | Charging-Rule-Name | `<dnn>-g<N>` |
| 5GC, N7 | PCC-Rule-Id | `<dnn>-n<N>` |

The precedence is `N` as well. For session `internet`, the first rule is `internet-g1` on Gx and `internet-n1` on N7, the second `internet-g2` / `internet-n2`, and so on.

Rules provisioned per subscriber in the WebUI are named the same way.

If you need a specific rule name, for example to match a predefined rule on a gateway, that is not configurable today.
