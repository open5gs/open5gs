---
title: PCC Rules in the PCF and PCRF
---

This page explains how Open5GS builds PCC rules: where they come from, which keys are accepted, and what the rules are called on the wire. It applies to the PCF (5GC, N7) and the PCRF (EPC, Gx).

## 1. Where the rules come from

The PCF and PCRF look for a subscriber's policy in two places, and use only one of them:

1. **The `policy:` section in the YAML configuration.** It is either in `policy.yaml`, which the PCF and PCRF can share, or in `pcf.yaml` / `pcrf.yaml`. The PCF or PCRF does not start if it finds one in both. The first `policy:` entry that matches the subscriber is used, and the session and its PCC rules come from the YAML. The PCF matches on `supi_range`, `plmn_id`, or both (an entry with both must match both). The PCRF matches on `supi_range` only. It skips an entry with a `plmn_id` in `policy.yaml`. In `pcrf.yaml`, an entry without a `supi_range` stops the PCRF from starting (`No SUPI Range`).
2. **The subscriber database (WebUI / MongoDB).** Used only when no `policy:` entry matches.

So if you add PCC rules to a subscriber in the WebUI but a `policy:` entry in the YAML also covers that subscriber, the WebUI rules are not used. There is no fallback either: if the matching entry has no session for the requested DNN/APN (or, on the PCF, no matching slice), the request fails with `No SESSION` (or `No SLICE`) in the log instead of using the WebUI data.

## 2. Configuring rules in YAML

Rules sit under a session (DNN/APN) in `pcc_rule`. Each rule accepts two keys, `qos` and `flow`. The layout above the session depends on the file.

**Both functions (`policy.yaml`)**: set `policy_file` at the top level of `pcf.yaml` and `pcrf.yaml`, outside the `pcf:` and `pcrf:` sections:

```yaml
policy_file: /etc/open5gs/policy.yaml
```

In `policy.yaml`, `policy:` is at the top level and has the same layout as in `pcf.yaml` below, with sessions under a `slice:`. The PCRF uses the first slice with `default_indicator: true`. The installed `policy.yaml` describes all keys and has examples.

In `pcf.yaml` and `pcrf.yaml`, `policy:` goes inside the function's own section, `pcf:` in `pcf.yaml` and `pcrf:` in `pcrf.yaml`. A `policy:` at the top level of these files is ignored without any message, and the subscribers are then looked up in the database.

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

If you copy the PCF layout into `pcrf.yaml`, the PCRF ignores the `slice:` key, so the policy entry has no session, and the PCRF does not start: the log shows `At least 1 Session is required`.

Things to know:

- **Only `qos` and `flow` are read.** Any other key in a rule, for example `name`, is skipped and the log shows `unknown key`.
- **QCI and all three ARP values are mandatory.** If `qos.index`, `arp.priority_level`, `arp.pre_emption_capability` or `arp.pre_emption_vulnerability` is missing, the rule is not installed and the log shows `Mandatory is MISSING - QCI[..], ARP[..:..:..]`.
- **`direction` must be 1 (downlink) or 2 (uplink).** Any other value stops the configuration from loading with `Unknown Direction`. A flow without both `direction` and `description` is ignored.
- **Limits:** up to 8 PCC rules per session and up to 15 flows per rule. A 9th rule is not skipped: the configuration does not load and the log shows `Too many PCC rules`. A 16th flow does the same with `Too many flows in a PCC rule`.

## 3. How the rules are named

Rule names are generated, not configured. They are built from the session (DNN/APN) name and the rule's position in the list:

| Interface | Field | Name |
| --- | --- | --- |
| EPC, Gx | Charging-Rule-Name | `<dnn>-g<N>` |
| 5GC, N7 | PCC-Rule-Id | `<dnn>-n<N>` |

The precedence is `N` as well. For session `internet`, the first rule is `internet-g1` on Gx and `internet-n1` on N7, the second `internet-g2` / `internet-n2`, and so on. A rule skipped because of a missing mandatory value does not use up a number.

Rules provisioned per subscriber in the WebUI are named the same way.

If you need a specific rule name, for example to match a predefined rule on a gateway, that is not configurable today.
