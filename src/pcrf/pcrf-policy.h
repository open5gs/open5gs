/*
 * Copyright (C) 2026 by Open5GS contributors
 *
 * This file is part of Open5GS.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

/*
 * Gx policy engine (pcrf.policy_engine in pcrf.yaml).
 *
 * Without the policy_engine section the PCRF behaves as before.
 * With it:
 *  - the subscriber profile becomes optional (no_profile: policy) and a
 *    configurable template is used instead of rejecting the CCR;
 *  - profiles can be fetched from several collections by IMSI or MSISDN;
 *  - ordered rules matched on serving PLMN / IMSI / MSISDN / APN can
 *    mirror the QoS requested by the PCEF, override it, and/or let a
 *    fetched profile take precedence, independently per QoS element.
 */

#ifndef PCRF_POLICY_H
#define PCRF_POLICY_H

#include "pcrf-context.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PCRF_POLICY_MAX_RULE        32
#define PCRF_POLICY_MAX_ITEM        16
#define PCRF_POLICY_MAX_SOURCE      4

/* QoS elements, used as bit flags in mirror/profile lists */
#define PCRF_POLICY_QCI             (1 << 0)
#define PCRF_POLICY_ARP             (1 << 1)
#define PCRF_POLICY_AMBR            (1 << 2)

/* ARP fields, used as bit flags: only the fields given are applied */
#define PCRF_POLICY_ARP_PRIORITY    (1 << 0)
#define PCRF_POLICY_ARP_CAPABILITY  (1 << 1)
#define PCRF_POLICY_ARP_VULNERABILITY (1 << 2)
#define PCRF_POLICY_ARP_ALL         (PCRF_POLICY_ARP_PRIORITY | \
        PCRF_POLICY_ARP_CAPABILITY | PCRF_POLICY_ARP_VULNERABILITY)

#define PCRF_POLICY_KEY_IMSI        1
#define PCRF_POLICY_KEY_MSISDN      2

#define PCRF_POLICY_PLMN_SGSN_MCC_MNC   1
#define PCRF_POLICY_PLMN_IMSI           2

typedef struct pcrf_policy_arp_s {
    uint8_t     priority_level;
    uint8_t     pre_emption_capability;     /* 5GC encoding (types.h) */
    uint8_t     pre_emption_vulnerability;
} pcrf_policy_arp_t;

typedef struct pcrf_policy_qos_s {
    bool        qci_present;
    uint8_t     qci;

    bool        arp_present;
    pcrf_policy_arp_t arp;
    uint8_t     arp_fields;     /* PCRF_POLICY_ARP_* actually given */

    bool        ambr_present;
    ogs_bitrate_t ambr;         /* bps, 0 = not given */
} pcrf_policy_qos_t;

/* What the PCEF sent; kept in the Gx session so CCR-U can omit AVPs */
typedef struct pcrf_policy_req_s {
    char        plmn[OGS_PLMNIDSTRLEN];  /* 3GPP-SGSN-MCC-MNC, "" if absent */
    pcrf_policy_qos_t qos;
} pcrf_policy_req_t;

typedef struct pcrf_policy_rule_s {
    const char  *name;

    const char  *plmn[PCRF_POLICY_MAX_ITEM];
    int         num_of_plmn;
    const char  *imsi[PCRF_POLICY_MAX_ITEM];      /* prefixes */
    int         num_of_imsi;
    const char  *msisdn[PCRF_POLICY_MAX_ITEM];    /* prefixes */
    int         num_of_msisdn;
    const char  *apn[PCRF_POLICY_MAX_ITEM];
    int         num_of_apn;

    int         mirror;         /* PCRF_POLICY_* mask */
    int         profile;        /* PCRF_POLICY_* mask */
    pcrf_policy_qos_t override;
} pcrf_policy_rule_t;

typedef struct pcrf_policy_source_s {
    const char  *collection;
    int         key;            /* PCRF_POLICY_KEY_* */
    void        *mongoc_collection;
} pcrf_policy_source_t;

typedef struct pcrf_policy_conf_s {
    bool        enabled;
    bool        no_profile_policy;  /* false: reject like stock */
    bool        trace;              /* log every decision at INFO */

    int         plmn_source[2];
    int         num_of_plmn_source;

    pcrf_policy_source_t source[PCRF_POLICY_MAX_SOURCE];
    int         num_of_source;

    pcrf_policy_qos_t template;

    pcrf_policy_rule_t rule[PCRF_POLICY_MAX_RULE];
    int         num_of_rule;
} pcrf_policy_conf_t;

pcrf_policy_conf_t *pcrf_policy_conf(void);
int pcrf_policy_parse_config(ogs_yaml_iter_t *parent);
void pcrf_policy_final(void);

int pcrf_policy_parse_ccr(struct msg *qry,
        char **imsi_bcd, char **msisdn_bcd, pcrf_policy_req_t *req);

int pcrf_policy_session_data(const char *imsi_bcd, const char *msisdn_bcd,
        const char *apn, const pcrf_policy_req_t *req,
        ogs_session_data_t *session_data);

#ifdef __cplusplus
}
#endif

#endif /* PCRF_POLICY_H */
