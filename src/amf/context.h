/*
 * Copyright (C) 2019-2025 by Sukchan Lee <acetcom@gmail.com>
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

#ifndef AMF_CONTEXT_H
#define AMF_CONTEXT_H

#include "ogs-runtime.h"
#include "ogs-sbi.h"
#include "ogs-sctp.h"
#include "ogs-ngap.h"
#include "ogs-nas-5gs.h"

#include "amf-sm.h"
#include "timer.h"
#include "metrics.h"

#ifdef __cplusplus
extern "C" {
#endif

extern int __amf_log_domain;
extern int __gmm_log_domain;

#undef OGS_LOG_DOMAIN
#define OGS_LOG_DOMAIN __amf_log_domain

typedef struct ran_ue_s ran_ue_t;
typedef struct amf_ue_s amf_ue_t;

typedef uint32_t amf_m_tmsi_t;

typedef enum {
    UE_CONTEXT_INITIAL_STATE = 0,
    UE_CONTEXT_TRANSFER_OLD_AMF_STATE,
    UE_CONTEXT_TRANSFER_NEW_AMF_STATE,
    REGISTRATION_STATUS_UPDATE_OLD_AMF_STATE,
    REGISTRATION_STATUS_UPDATE_NEW_AMF_STATE,
} amf_ue_context_transfer_state_t;

typedef struct amf_context_s {
    /* Served GUAMI */
    int num_of_served_guami;
    ogs_guami_t served_guami[OGS_MAX_NUM_OF_SERVED_GUAMI];

    /* Served TAI */
    int num_of_served_tai;
    struct {
        ogs_5gs_tai0_list_t list0;
        ogs_5gs_tai1_list_t list1;
        ogs_5gs_tai2_list_t list2;
    } served_tai[OGS_MAX_NUM_OF_SUPPORTED_TA];

    /* PLMN Support */
    int num_of_plmn_support;
    struct {
        ogs_plmn_id_t plmn_id;
        int num_of_s_nssai;
        ogs_s_nssai_t s_nssai[OGS_MAX_NUM_OF_SLICE_SUPPORT];
    } plmn_support[OGS_MAX_NUM_OF_PLMN];

    /* Access Control */
    int             default_reject_cause;
    int             num_of_access_control;
    struct {
        int reject_cause;
        ogs_plmn_id_t plmn_id;
    } access_control[OGS_MAX_NUM_OF_PLMN];

    /* defined in 'nas_ies.h'
     * #define NAS_SECURITY_ALGORITHMS_EIA0        0
     * #define NAS_SECURITY_ALGORITHMS_128_EEA1    1
     * #define NAS_SECURITY_ALGORITHMS_128_EEA2    2
     * #define NAS_SECURITY_ALGORITHMS_128_EEA3    3 */
    int             num_of_ciphering_order;
    uint8_t         ciphering_order[OGS_MAX_NUM_OF_ALGORITHM];
    /* defined in 'nas_ies.h'
     * #define NAS_SECURITY_ALGORITHMS_EIA0        0
     * #define NAS_SECURITY_ALGORITHMS_128_EIA1    1
     * #define NAS_SECURITY_ALGORITHMS_128_EIA1    2
     * #define NAS_SECURITY_ALGORITHMS_128_EIA3    3 */
    int             num_of_integrity_order;
    uint8_t         integrity_order[OGS_MAX_NUM_OF_ALGORITHM];

    /* Network Name */    
    ogs_nas_network_name_t short_name;  /* Network short name */
    ogs_nas_network_name_t full_name;   /* Network Full Name */

    /* AMF Name */
    const char *amf_name;

    /* NGSetupResponse */
    uint8_t         relative_capacity;

    /* Generator for unique identification */
    uint64_t        amf_ue_ngap_id; /* amf_ue_ngap_id generator */

    ogs_list_t      gnb_list;       /* GNB NGAP Client List */
    unsigned int    num_of_setup_gnb; /* Associations admitted by NG Setup */
    ogs_list_t      amf_ue_list;

    ogs_hash_t      *gnb_addr_hash; /* hash table for GNB Address */
    ogs_hash_t      *gnb_id_hash;   /* hash table for GNB-ID */
    ogs_hash_t      *guti_ue_hash;  /* hash table (GUTI : AMF_UE) */
    ogs_hash_t      *suci_hash;     /* hash table (SUCI) */
    ogs_hash_t      *supi_hash;     /* hash table (SUPI) */

    uint16_t        ngap_port;      /* Default NGAP Port */

    ogs_list_t      ngap_list;      /* AMF NGAP IPv4 Server List */
    ogs_list_t      ngap_list6;     /* AMF NGAP IPv6 Server List */

    struct {
        struct {
            ogs_time_t value;       /* Timer Value(Seconds) */
        } t3502, t3512;
    } time;

    struct {
        bool enabled;
        ogs_eir_action_e unknown_action;
        ogs_eir_action_e failure_action;
        ogs_eir_action_e missing_pei_action;
    } eir;

} amf_context_t;

typedef struct amf_broadcast_plmn_s {
    ogs_plmn_id_t plmn_id;
    int num_of_s_nssai;
    ogs_s_nssai_t s_nssai[OGS_MAX_NUM_OF_SLICE_SUPPORT];
} amf_broadcast_plmn_t;

typedef struct amf_supported_ta_s {
    ogs_uint24_t tac;
    int num_of_bplmn_list;
    amf_broadcast_plmn_t bplmn_list[OGS_MAX_NUM_OF_BPLMN];
} amf_supported_ta_t;

/*
 * [Issue #5337] One pending partial NG Reset (partOfNG_Interface).
 *
 * The NG RESET ACKNOWLEDGE for a partial NG Reset is built when the request
 * is received, but it may only be sent after every listed RAN UE context has
 * been removed (TS 38.413 8.7.4.2.2), which can wait for asynchronous
 * session deactivation towards the SMF. A gNB may send another partial
 * NG Reset in the meantime, so each request keeps its own acknowledgement
 * and is matched to its RAN UE contexts by 'id' (see ran_ue->ng_reset_id).
 */
/*
 * [Issue #5337] Upper bound of pending partial NG Resets per gNB.
 * Each one keeps an NG RESET ACKNOWLEDGE buffer until its RAN UE contexts
 * are released, so the gNB must not be able to grow the list without limit.
 */
#define AMF_MAX_NUM_OF_PENDING_NG_RESET 64

/*
 * [Issue #5337] ran_ue->ng_reset_id value of a RAN UE that no pending
 * partial NG Reset has listed. amf_ng_reset_add() never assigns it.
 */
#define AMF_NG_RESET_ID_NONE 0

typedef struct amf_ng_reset_s {
    ogs_lnode_t     lnode;

    uint64_t        id;     /* Non-zero, unique within the gNB */
    ogs_pkbuf_t     *ack;   /* NG RESET ACKNOWLEDGE to be sent */
} amf_ng_reset_t;

typedef struct amf_gnb_s {
    ogs_lnode_t     lnode;

    ogs_pool_id_t   id;

    ogs_fsm_t       sm;         /* A state machine */

    bool            setup_complete;
    bool            gnb_id_presence;
    uint32_t        gnb_id;     /* gNB_ID received from gNB */
    uint8_t         gnb_id_length; /* gNB-ID BIT STRING length(22..32) */
    /* Optional human-readable RAN node name from the NGSetupRequest
     * RANNodeName IE (NGAP id_RANNodeName).  Empty string when the gNB
     * doesn't include the IE.  Capped at 64 octets to match the typical
     * deployment use of short identifiers; the spec PrintableString
     * upper bound is 150 but real-world names are short. */
    char            ran_node_name[64];
    ogs_plmn_id_t   plmn_id;    /* gNB PLMN-ID received from gNB */
    ogs_sctp_sock_t sctp;       /* SCTP socket */

    int             max_num_of_ostreams;/* SCTP Max num of outbound streams */
    uint16_t        ostream_id;         /* gnb_ostream_id generator */

    int             num_of_supported_ta_list;
    amf_supported_ta_t supported_ta_list[OGS_MAX_NUM_OF_SUPPORTED_TA];

    OpenAPI_rat_type_e rat_type;

    /*
     * [Issue #5337] Pending partial NG Resets in arrival order.
     * A single acknowledgement slot was overwritten by a second partial
     * NG Reset, so the first request was never acknowledged.
     */
    ogs_list_t      ng_reset_list;
    uint64_t        ng_reset_last_id; /* amf_ng_reset_t ID generator */

    /* Earliest monotonic time at which the AMF Configuration Update
     * procedure may be re-initiated towards this gNB. Set from the
     * Time To Wait IE of an AMF CONFIGURATION UPDATE FAILURE
     * (TS 38.413 8.7.3.3). Zero when no back-off is in effect. */
    ogs_time_t      amf_config_update_wait_until;

    ogs_list_t      ran_ue_list;

} amf_gnb_t;

struct ran_ue_s {
    ogs_lnode_t     lnode;
    uint32_t        index;
    ogs_pool_id_t   id;

    /* UE identity */
#define INVALID_UE_NGAP_ID 0xffffffffffffffffULL /* Initial value of ran_ue_ngap_id */
    uint64_t        ran_ue_ngap_id; /* RAN-UE-NGAP-ID received from RAN */
#define MAX_AMF_UE_NGAP_ID 0xffffffffffULL
    uint64_t        amf_ue_ngap_id; /* AMF-UE-NGAP-ID received from AMF */

    uint16_t        gnb_ostream_id; /* SCTP output stream id for eNB */

    /* UE context */
    bool            ue_context_requested;
    bool            initial_context_setup_request_sent;

#define CONTEXT_SETUP_ESTABLISHED(__aMF) \
    CM_CONNECTED(__aMF) && \
    (ran_ue_find_by_id((__aMF)->ran_ue_id)-> \
     initial_context_setup_response_received == true)
    bool            initial_context_setup_response_received;
    bool            ue_ambr_sent;

    /* Handover Info */
    ogs_pool_id_t   source_ue_id;
    ogs_pool_id_t   target_ue_id;

    /* Use amf_ue->nr_tai, amf_ue->nr_cgi.
     * Do not access ran_ue->saved.tai ran_ue->saved.nr_cgi.
     * 
     * Save TAI and CGI. And then, this will copy 'amf_ue_t' context later */
    struct {
        ogs_5gs_tai_t   nr_tai;
        ogs_nr_cgi_t    nr_cgi;
        uint8_t         nr_cgi_gnb_id_length;
    } saved;

    /* NG Holding timer for removing this context */
    ogs_timer_t     *t_ng_holding;

    /* Store by UE Context Release Command
     * Retrieve by UE Context Release Complete */
#define NGAP_UE_CTX_REL_INVALID_ACTION                      0
#define NGAP_UE_CTX_REL_NG_CONTEXT_REMOVE                   1
#define NGAP_UE_CTX_REL_NG_REMOVE_AND_UNLINK                2
#define NGAP_UE_CTX_REL_UE_CONTEXT_REMOVE                   3
#define NGAP_UE_CTX_REL_NG_HANDOVER_COMPLETE                4
#define NGAP_UE_CTX_REL_NG_HANDOVER_CANCEL                  5
#define NGAP_UE_CTX_REL_NG_HANDOVER_FAILURE                 6
    uint8_t         ue_ctx_rel_action;
    /* A UEContextReleaseCommand has been sent for this NG context. */
    bool            ue_ctx_rel_command_sent;

/*
 * A RAN-NG context may outlive the procedure that created it. During
 * handover the target ran_ue is linked to the amf_ue before the UE has
 * moved, and it is only unlinked and removed when the gNB answers
 * UEContextReleaseCommand with UEContextReleaseComplete.
 *
 * A gNB that owns such a context - for example a handover target after
 * HandoverCancel - must not be able to drive UE/session procedures with
 * it, since that would let it act on a UE that is still served by
 * another gNB. Use this to require that the context is both the serving
 * one and not already being released.
 */
#define RAN_UE_IS_SERVING(__aMF, __rAN) \
    ((__rAN)->id == (__aMF)->ran_ue_id && \
     (__rAN)->ue_ctx_rel_action == NGAP_UE_CTX_REL_INVALID_ACTION)

    /*
     * [Issue #5337] ID of the pending partial NG Reset (amf_ng_reset_t)
     * that listed this RAN UE context, or AMF_NG_RESET_ID_NONE.
     * The pool allocation zeroes it, so a new context starts as NONE.
     * The acknowledgement of that NG Reset waits until this context
     * is removed.
     */
    uint64_t        ng_reset_id;

    struct {
        uint16_t    activated; /* Activated PSI Mask */
        /*
         * [Issue #5333] Target ran_ue only: PSIs sent PREPARING to the SMF
         * for this handover attempt.
         *
         * On HANDOVER FAILURE the AMF requests the SMF to cancel the
         * handover (TS 29.502 5.2.2.3.4.2), and only for these sessions:
         * the source may hand over just some of the UE's sessions, and
         * CANCELLED is not a no-op in the SMF. It clears the handover
         * prepared flags and, if an indirect forwarding tunnel exists,
         * removes it from the UPF (smf/nsmf-handler.c). Sending it for a
         * session outside this handover would change that session's state,
         * e.g. remove an indirect tunnel left by a previous handover.
         *
         * 16 bits because 5GS NAS PSIs are 1 to 15 (TS 24.007).
         */
        uint16_t    handover_requested;
    } psimask;

    /* UEContextReleaseRequest or InitialContextSetupFailure */
    struct {
        NGAP_Cause_PR group;
        long cause;
    } deactivation;

    /* Related Context */
    ogs_pool_id_t   gnb_id;
    ogs_pool_id_t   amf_ue_id;

    /*
     * The AMF-UE context holding this NG context.
     *
     * HOLDING_NG_CONTEXT() invalidates amf_ue_id, so this is the only way
     * back to the UE when the context is finally removed. A valid value
     * is also what tells NGAP_UE_CTX_REL_NG_CONTEXT_REMOVE that this
     * context was held.
     */
    ogs_pool_id_t   holding_amf_ue_id;
}; 

typedef struct amf_ue_memento_s {
    uint8_t ue_ksi, ue_tsc, amf_ksi, amf_tsc;

    /* UE security capability info: supported security features. */
    ogs_nas_ue_security_capability_t ue_security_capability;
    /* UE network capability info: supported network features. */
    ogs_nas_ue_network_capability_t ue_network_capability;

    /* Random challenge value */
    uint8_t rand[OGS_RAND_LEN];
    /* Authentication token */
    uint8_t autn[OGS_AUTN_LEN];
    /* Expected auth response. */
    uint8_t xres_star[OGS_MAX_RES_LEN];

    /* NAS backoff parameter value. */
    uint8_t abba[OGS_NAS_MAX_ABBA_LEN];
    uint8_t abba_len;

    /* Hash of XRES*. */
    uint8_t hxres_star[OGS_MAX_RES_LEN];
    /* Key for AMF derived from NAS key. */
    uint8_t kamf[OGS_SHA256_DIGEST_SIZE];

    /* Integrity and ciphering keys */
    uint8_t knas_int[OGS_SHA256_DIGEST_SIZE/2];
    uint8_t knas_enc[OGS_SHA256_DIGEST_SIZE/2];
    /* Downlink counter */
    uint32_t dl_count;
    /* Uplink counter (24-bit stored in uint32_t) */
    uint32_t ul_count;
    bool ul_count_accepted;
    /* gNB key derived from kasme */
    uint8_t kgnb[OGS_SHA256_DIGEST_SIZE];

    /*
     * Next Hop Channing Counter
     *
     * Note that the "nhcc" field is not included in the backup
     * because it is a transient counter used only during next-hop key
     * derivation. In our design, only the persistent keying material
     * and related values that are required to recreate the security context
     * are backed up. The nhcc value is recalculated or updated dynamically
     * when the next hop key is derived (e.g. via ogs_kdf_nh_enb()),
     * so it is not necessary to store it in the backup.
     *
     * If there is a requirement to preserve the exact nhcc value across state
     * transitions, you could add it to the backup structure, but typically
     * it is treated as a computed, temporary value that can be reinitialized
     * safely without compromising the security context.
     * struct {
     *   ED2(uint8_t nhcc_spare:5;,
     *   uint8_t nhcc:3;)
     * };
     */

    /* Next hop key */
    uint8_t         nh[OGS_SHA256_DIGEST_SIZE];

    /* Selected algorithms (set by UDM/subscription) */
    uint8_t         selected_enc_algorithm;
    uint8_t         selected_int_algorithm;
} amf_ue_memento_t;

struct amf_ue_s {
    ogs_sbi_object_t sbi;
    ogs_pool_id_t id;

    ogs_fsm_t sm;

    struct {
        uint8_t message_type; /* Type of last specific NAS message received */
        int access_type; /* 3GPP or Non-3GPP */

        /* AMF-selected context identifier and the last received request's
         * identifier. Authentication must not overwrite the received value. */
        struct {
        ED3(uint8_t tsc:1;,
            uint8_t ksi:3;,
            uint8_t spare:4;)
        } amf, ue;

        ogs_nas_5gs_registration_type_t registration;
        ogs_nas_de_registration_type_t de_registration;

        struct {
        ED4(uint8_t uplink_data_status:1;,
            uint8_t pdu_session_status:1;,
            uint8_t allowed_pdu_session_status:1;,
            uint8_t reserved:5;)
        } present;

    } __attribute__ ((packed)) nas;

    /* UE identity */
#define AMF_UE_HAVE_SUCI(__aMF) \
    ((__aMF) && ((__aMF)->suci))
#define AMF_UE_HAVE_SUPI(__aMF) \
    ((__aMF) && ((__aMF)->supi))
    char            *suci; /* TS33.501 : SUCI */
    char            *supi; /* TS33.501 : SUPI */
    ogs_nas_5gs_mobile_identity_suci_t nas_mobile_identity_suci;

    /* Home PLMN ID */
    ogs_plmn_id_t   home_plmn_id;

    char            *pei;
    bool            eir_check_pending;
    uint8_t         masked_imeisv[OGS_MAX_IMEISV_LEN];
    int             masked_imeisv_len;
    char            imeisv_bcd[OGS_MAX_IMEISV_BCD_LEN+1];
    ogs_nas_mobile_identity_imeisv_t nas_mobile_identity_imeisv;

    int             num_of_msisdn;
    char            *msisdn[OGS_MAX_NUM_OF_MSISDN];

    struct {
        amf_m_tmsi_t *m_tmsi;
        ogs_nas_5gs_guti_t guti;
    } current, next;

    /* UE context transfer and Registration status update */
    ogs_nas_5gs_guti_t old_guti;
    amf_ue_context_transfer_state_t amf_ue_context_transfer_state;
    OpenAPI_list_t *to_release_session_list;

    /* UE Info */
    ogs_guami_t     *guami;
    uint16_t        gnb_ostream_id;
    ogs_5gs_tai_t   nr_tai;
    ogs_nr_cgi_t    nr_cgi;
    uint8_t         nr_cgi_gnb_id_length;
    ogs_time_t      ue_location_timestamp;
    ogs_plmn_id_t   last_visited_plmn_id;
    ogs_nas_ue_usage_setting_t ue_usage_setting;

    struct {
        int num_of_s_nssai;
        ogs_nas_s_nssai_ie_t s_nssai[OGS_MAX_NUM_OF_SLICE];
    } requested_nssai, allowed_nssai;

    struct {
        int num_of_s_nssai;
        ogs_nas_rejected_s_nssai_t s_nssai[OGS_MAX_NUM_OF_SLICE];
    } rejected_nssai;

    /* PCF sends the RESPONSE
     * of [POST] /npcf-am-polocy-control/v1/policies */
#define PCF_AM_POLICY_ASSOCIATED(__aMF) \
    ((__aMF) && ((__aMF)->policy_association.id))
#define PCF_AM_POLICY_CLEAR(__aMF) \
    do { \
        ogs_assert((__aMF)); \
        if ((__aMF)->policy_association.resource_uri) \
            ogs_free((__aMF)->policy_association.resource_uri); \
        (__aMF)->policy_association.resource_uri = NULL; \
        if ((__aMF)->policy_association.id) \
            ogs_free((__aMF)->policy_association.id); \
        (__aMF)->policy_association.id = NULL; \
    } while(0)
#define PCF_AM_POLICY_STORE(__aMF, __rESOURCE_URI, __iD) \
    do { \
        ogs_assert((__aMF)); \
        ogs_assert((__rESOURCE_URI)); \
        ogs_assert((__iD)); \
        PCF_AM_POLICY_CLEAR(__aMF); \
        (__aMF)->policy_association.resource_uri = ogs_strdup(__rESOURCE_URI); \
        ogs_assert((__aMF)->policy_association.resource_uri); \
        (__aMF)->policy_association.id = ogs_strdup(__iD); \
        ogs_assert((__aMF)->policy_association.id); \
    } while(0)
    struct {
        char *resource_uri;
        char *id;
        ogs_sbi_client_t *client;
    } policy_association;

    /* 5GMM Capability */
    struct {
        bool lte_positioning_protocol_capability;
        bool ho_attach;
        bool s1_mode;
    } gmm_capability;

/* Received ngKSI values are checked separately by the NAS procedures. */
#define SECURITY_CONTEXT_IS_VALID(__aMF) \
    ((__aMF) && \
    ((__aMF)->security_context_available == 1) && \
     ((__aMF)->mac_failed == 0) && \
     ((__aMF)->nas.amf.ksi != OGS_NAS_KSI_NO_KEY_IS_AVAILABLE))
#define CLEAR_SECURITY_CONTEXT(__aMF) \
    do { \
        ogs_assert((__aMF)); \
        (__aMF)->security_context_available = 0; \
        (__aMF)->mac_failed = 0; \
    } while(0)
    int             security_context_available;
    int             mac_failed;
    /* The secure exchange of NAS messages is established on the connection */
    bool            integrity_verified;

    /* Authentication synch failure counter */
    uint8_t auth_synch_fail_count;

    /* Authentication ngKSI-already-in-use failure counter */
    uint8_t auth_ngksi_fail_count;

    /* flag: 1 = allow restoration of context, 0 = disallow */
    bool            can_restore_context;

    /* Same-AMF re-registration release waits for SMC and optional EIR. */
    bool            registration_session_release_after_authentication;
    bool            registration_session_release_pending;

    /* Memento of context fields */
    amf_ue_memento_t memento;

    /* Security Context */
    ogs_nas_ue_security_capability_t ue_security_capability;
    ogs_nas_ue_network_capability_t ue_network_capability;

    /* Transient Path Switch state */
    bool send_ue_security_capability_in_path_switch_ack;
#define CHECK_5G_AKA_CONFIRMATION(__aMF) \
    ((__aMF) && ((__aMF)->confirmation_for_5g_aka.resource_uri))
#define CLEAR_5G_AKA_CONFIRMATION(__aMF) \
    do { \
        ogs_assert((__aMF)); \
        if ((__aMF)->confirmation_for_5g_aka.resource_uri) \
            ogs_free((__aMF)->confirmation_for_5g_aka.resource_uri); \
        (__aMF)->confirmation_for_5g_aka.resource_uri = NULL; \
    } while(0)
#define CLEAR_5G_AKA_PENDING(__aMF) \
    do { \
        ogs_assert((__aMF)); \
        if ((__aMF)->confirmation_for_5g_aka.pending_uri) \
            ogs_free((__aMF)->confirmation_for_5g_aka.pending_uri); \
        (__aMF)->confirmation_for_5g_aka.pending_uri = NULL; \
    } while(0)
    struct {
        char *resource_uri; /* Confirmed context for deregistration. */
        char *pending_uri;  /* Challenge awaiting confirmation. */
        ogs_pool_id_t xact_id;
        /*
         * AUSF DELETE of resource_uri sent by a UE-initiated
         * deregistration. Its response or timeout clears it. A new AKA
         * confirmation also clears it, so a late DELETE response cannot
         * clear a URI that the AUSF has reused for the new confirmation.
         */
        ogs_pool_id_t delete_xact_id;
        uint8_t auts[OGS_AUTS_LEN]; /* Retry after the failure PUT completes. */
        ogs_sbi_client_t *client; /* Current vector endpoint. */
        ogs_sbi_client_t *confirmed_client; /* Keep DELETE endpoint alive. */
    } confirmation_for_5g_aka;
    /* Random challenge value */
    uint8_t         rand[OGS_RAND_LEN];
    /* Authentication token */
    uint8_t         autn[OGS_AUTN_LEN];
    /* Expected auth response. */
    uint8_t         xres_star[OGS_MAX_RES_LEN];

    /* NAS backoff parameter value. */
    uint8_t         abba[OGS_NAS_MAX_ABBA_LEN];
    uint8_t         abba_len;

    /* Hash of XRES*. */
    uint8_t         hxres_star[OGS_MAX_RES_LEN];
    /* Key for AMF derived from NAS key. */
    uint8_t         kamf[OGS_SHA256_DIGEST_SIZE];
    OpenAPI_auth_result_e auth_result;

    /* Integrity and ciphering keys */
    uint8_t         knas_int[OGS_SHA256_DIGEST_SIZE/2];
    uint8_t         knas_enc[OGS_SHA256_DIGEST_SIZE/2];
    /* Downlink counter */
    uint32_t        dl_count;
    /* Uplink counter (24-bit stored in uint32_t) */
    union {
        struct {
        ED3(uint8_t spare;,
            uint16_t overflow;,
            uint8_t sqn;)
        } __attribute__ ((packed));
        uint32_t i32;
    } ul_count;
    /*
     * Set once an uplink NAS message has been accepted in the current
     * 5G NAS security context. While it is false, 'ul_count' does not yet
     * hold a "last accepted" value and the replay check is not applied.
     *
     * Both are cleared by the AMF when it takes a new security context
     * into use, never by the security header type of a received message.
     */
    bool            ul_count_accepted;
    /* gNB key derived from kasme */
    uint8_t         kgnb[OGS_SHA256_DIGEST_SIZE];

    struct {
    ED2(uint8_t nhcc_spare:5;,
        uint8_t nhcc:3;) /* Next Hop Channing Counter */
    };
    /* Next hop key */
    uint8_t         nh[OGS_SHA256_DIGEST_SIZE]; /* NH Security Key */

    /* Selected algorithms (set by UDM/subscription) */
    /* defined in 'lib/nas/common/types.h'
     * #define OGS_NAS_SECURITY_ALGORITHMS_NEA0        0
     * #define OGS_NAS_SECURITY_ALGORITHMS_128_NEA1    1
     * #define OGS_NAS_SECURITY_ALGORITHMS_128_NEA2    2
     * #define OGS_NAS_SECURITY_ALGORITHMS_128_NEA3    3 */
    uint8_t         selected_enc_algorithm;
    /* defined in 'lib/nas/common/types.h'
     * #define OGS_NAS_SECURITY_ALGORITHMS_NIA0        0
     * #define OGS_NAS_SECURITY_ALGORITHMS_128_NIA1    1
     * #define OGS_NAS_SECURITY_ALGORITHMS_128_NIA1    2
     * #define OGS_NAS_SECURITY_ALGORITHMS_128_NIA3    3 */
    uint8_t         selected_int_algorithm;

    /* SubscribedInfo */
    ogs_bitrate_t   ue_ambr;
    int num_of_slice;
    OpenAPI_list_t *rat_restrictions;
    ogs_slice_data_t slice[OGS_MAX_NUM_OF_SLICE];

    uint64_t        am_policy_control_features; /* SBI Features */

#define CM_CONNECTED(__aMF) \
    ((__aMF) && \
     ((__aMF)->ran_ue_id >= OGS_MIN_POOL_ID) && \
     ((__aMF)->ran_ue_id <= OGS_MAX_POOL_ID) && \
     (ran_ue_find_by_id((__aMF)->ran_ue_id)))
#define CM_IDLE(__aMF) \
    ((__aMF) && \
     (((__aMF)->ran_ue_id < OGS_MIN_POOL_ID) || \
      ((__aMF)->ran_ue_id > OGS_MAX_POOL_ID) || \
      (ran_ue_find_by_id((__aMF)->ran_ue_id) == NULL)))
    /* NG UE context */
    ogs_pool_id_t   ran_ue_id;

/*
 * Put the NG context __sERVING is using on hold, and record the hold in
 * __hOLDER.
 *
 * __hOLDER and __sERVING are the same AMF-UE context in the ordinary
 * case, which HOLDING_NG_CONTEXT() below spells out. They differ only in
 * amf_ue_release_old_context(), where the NG context and the sessions
 * still belong to the old AMF-UE while the hold has to be recorded in the
 * new one, because the old context is removed as soon as its sessions
 * have been moved across.
 *
 * Each half of this names the UE after the context it is about: the NG
 * context released on the way in is __hOLDER's, the one put on hold is
 * __sERVING's. They are the same suci unless the two differ.
 */
#define HOLDING_NG_CONTEXT_FOR(__hOLDER, __sERVING) \
    do { \
        ran_ue_t *ran_ue_holding = NULL; \
        \
        /* Whatever __hOLDER is already holding, named after __hOLDER */ \
        ran_ue_holding = ran_ue_find_by_id((__hOLDER)->ran_ue_holding_id); \
        if (ran_ue_holding) { \
            int r; \
            ogs_warn("[%s] Holding NG context already exists", \
                    (__hOLDER)->suci); \
            ogs_warn("[%s]    RAN_UE_NGAP_ID[%lld] AMF_UE_NGAP_ID[%lld]", \
                    (__hOLDER)->suci, \
                    (long long)ran_ue_holding->ran_ue_ngap_id, \
                    (long long)ran_ue_holding->amf_ue_ngap_id); \
            r = ngap_send_ran_ue_context_release_command( \
                    ran_ue_holding, \
                    NGAP_Cause_PR_nas, NGAP_CauseNas_normal_release, \
                    NGAP_UE_CTX_REL_NG_CONTEXT_REMOVE, 0); \
            ogs_expect(r == OGS_OK); \
        } else if ((__hOLDER)->ran_ue_holding_id != OGS_INVALID_POOL_ID) { \
            ogs_warn("[%s] Holding NG context has already been removed", \
                    (__hOLDER)->suci); \
        } \
        (__hOLDER)->ran_ue_holding_id = OGS_INVALID_POOL_ID; \
        \
        /* The context being held is __sERVING's, and is named after it */ \
        ran_ue_holding = ran_ue_find_by_id((__sERVING)->ran_ue_id); \
        if (ran_ue_holding) { \
            /* The sessions are __sERVING's, the hold is __hOLDER's */ \
            amf_ue_note_stale_user_plane((__sERVING), ran_ue_holding); \
            ran_ue_holding->holding_amf_ue_id = (__hOLDER)->id; \
            \
            ran_ue_holding->amf_ue_id = OGS_INVALID_POOL_ID; \
            \
            ogs_warn("[%s] Holding NG Context", (__sERVING)->suci); \
            ogs_warn("[%s]    RAN_UE_NGAP_ID[%lld] AMF_UE_NGAP_ID[%lld]", \
                    (__sERVING)->suci, \
                    (long long)ran_ue_holding->ran_ue_ngap_id, \
                    (long long)ran_ue_holding->amf_ue_ngap_id); \
            \
            ran_ue_holding->ue_ctx_rel_action = \
                NGAP_UE_CTX_REL_NG_CONTEXT_REMOVE; \
            ogs_timer_start(ran_ue_holding->t_ng_holding, \
                    amf_timer_cfg(AMF_TIMER_NG_HOLDING)->duration); \
            \
            (__hOLDER)->ran_ue_holding_id = (__sERVING)->ran_ue_id; \
        } else \
            ogs_error("[%s] NG Context has already been removed", \
                    (__sERVING)->suci); \
    } while(0)
#define HOLDING_NG_CONTEXT(__aMF) \
    HOLDING_NG_CONTEXT_FOR((__aMF), (__aMF))
#define CLEAR_NG_CONTEXT(__aMF) \
    do { \
        ran_ue_t *ran_ue_holding = NULL; \
        \
        ran_ue_holding = ran_ue_find_by_id((__aMF)->ran_ue_holding_id); \
        if (ran_ue_holding && ran_ue_holding->ue_ctx_rel_command_sent) { \
            ogs_warn("[%s] Held NG Context is already being released", \
                    (__aMF)->suci); \
        } else if (ran_ue_holding) { \
            int r; \
            ogs_warn("[%s] Clear NG Context", (__aMF)->suci); \
            ogs_warn("[%s]    RAN_UE_NGAP_ID[%lld] AMF_UE_NGAP_ID[%lld]", \
                    (__aMF)->suci, \
                    (long long)ran_ue_holding->ran_ue_ngap_id, \
                    (long long)ran_ue_holding->amf_ue_ngap_id); \
            \
            r = ngap_send_ran_ue_context_release_command( \
                    ran_ue_holding, \
                    NGAP_Cause_PR_nas, NGAP_CauseNas_normal_release, \
                    NGAP_UE_CTX_REL_NG_CONTEXT_REMOVE, 0); \
            ogs_expect(r == OGS_OK); \
            ogs_assert(r != OGS_ERROR); \
        } \
        (__aMF)->ran_ue_holding_id = OGS_INVALID_POOL_ID; \
    } while(0)
    ogs_pool_id_t   ran_ue_holding_id;

    /*
     * N2 handovers this UE has been through, counted where the AMF is certain.
     *
     * A handover that is commanded and then simply never completes is not
     * counted anywhere: the AMF has no guard timer for one, and the UE
     * re-attaching afterwards is indistinguishable from an ordinary power
     * cycle. attempted less completed less rejected is therefore the number
     * that failed silently, which is the number worth looking at.
     */
    uint32_t        ho_attempted;
    uint32_t        ho_completed;
    uint32_t        ho_rejected;

#define CLEAR_AMF_UE_ALL_TIMERS(__aMF) \
    do { \
        CLEAR_AMF_UE_TIMER((__aMF)->t3513); \
        CLEAR_AMF_UE_TIMER((__aMF)->t3522); \
        CLEAR_AMF_UE_TIMER((__aMF)->t3550); \
        CLEAR_AMF_UE_TIMER((__aMF)->t3555); \
        CLEAR_AMF_UE_TIMER((__aMF)->t3560); \
        CLEAR_AMF_UE_TIMER((__aMF)->t3570); \
        CLEAR_AMF_UE_TIMER((__aMF)->mobile_reachable); \
        CLEAR_AMF_UE_TIMER((__aMF)->implicit_deregistration); \
    } while(0);
#define CLEAR_AMF_UE_TIMER(__aMF_UE_TIMER) \
    do { \
        ogs_timer_stop((__aMF_UE_TIMER).timer); \
        if ((__aMF_UE_TIMER).pkbuf) { \
            ogs_pkbuf_free((__aMF_UE_TIMER).pkbuf); \
            (__aMF_UE_TIMER).pkbuf = NULL; \
        } \
        (__aMF_UE_TIMER).retry_count = 0; \
    } while(0);
    struct {
        ogs_pkbuf_t     *pkbuf;
        ogs_timer_t     *timer;
        uint32_t        retry_count;;
    } t3513, t3522, t3550, t3555, t3560, t3570, mobile_reachable, implicit_deregistration;

    /* UE Radio Capability */
    OCTET_STRING_t  ueRadioCapability;

    /* Handover Info */
    struct {
        NGAP_HandoverType_t type;
        OCTET_STRING_t container;
        NGAP_Cause_PR group;
        long cause;
    } handover;

    /* SubscriptionId of Subscription to Data Change Notification to UDM */
#define UDM_SDM_SUBSCRIBED(__aMF) \
    ((__aMF) && ((__aMF)->data_change_subscription.id))
#define UDM_SDM_CLEAR(__aMF) \
    do { \
        ogs_assert((__aMF)); \
        if ((__aMF)->data_change_subscription.resource_uri) \
            ogs_free((__aMF)->data_change_subscription.resource_uri); \
        (__aMF)->data_change_subscription.resource_uri = NULL; \
        if ((__aMF)->data_change_subscription.id) \
            ogs_free((__aMF)->data_change_subscription.id); \
        (__aMF)->data_change_subscription.id = NULL; \
    } while(0)
#define UDM_SDM_STORE(__aMF, __rESOURCE_URI, __iD) \
    do { \
        ogs_assert((__aMF)); \
        ogs_assert((__rESOURCE_URI)); \
        ogs_assert((__iD)); \
        UDM_SDM_CLEAR(__aMF); \
        (__aMF)->data_change_subscription.resource_uri = \
            ogs_strdup(__rESOURCE_URI); \
        ogs_assert((__aMF)->data_change_subscription.resource_uri); \
        (__aMF)->data_change_subscription.id = ogs_strdup(__iD); \
        ogs_assert((__aMF)->data_change_subscription.id); \
    } while(0)
    struct {
        char *resource_uri;
        char *id;
        ogs_sbi_client_t *client;
    } data_change_subscription;

    struct {
        /*
         * De-Registered Request
         * De-Registered Accept
         */
        bool n1_done;

        /*
         * Nudm_SDM_Unsubscribe
         * PATCH Nudm_UECM/registration/amf-3gpp-access
         * PDU Session Release
         * N4 Release
         * DELETE Nbpsf-management
         * DELETE Npcf-am_policy-control
         */
        bool sbi_done;
    } explict_de_registered;

    ogs_list_t      sess_list;
};

typedef struct amf_sess_s {
    ogs_sbi_object_t sbi;
    ogs_pool_id_t id;

    uint8_t psi;            /* PDU Session Identity */
    uint8_t pti;            /* Procedure Trasaction Identity */
    uint8_t request_type;   /* Request type */

#define SESSION_CONTEXT_IN_SMF(__sESS)  \
    ((__sESS) && (__sESS)->sm_context_ref)
#define STORE_SESSION_CONTEXT(__sESS, __rESOURCE_URI, __rEF) \
    do { \
        ogs_assert(__sESS); \
        ogs_assert(__rESOURCE_URI); \
        ogs_assert(__rEF); \
        CLEAR_SESSION_CONTEXT(__sESS); \
        (__sESS)->sm_context_resource_uri = ogs_strdup(__rESOURCE_URI); \
        ogs_assert((__sESS)->sm_context_resource_uri); \
        (__sESS)->sm_context_ref = ogs_strdup(__rEF); \
        ogs_assert((__sESS)->sm_context_ref); \
    } while(0);
#define CLEAR_SESSION_CONTEXT(__sESS) \
    do { \
        ogs_assert(__sESS); \
        if ((__sESS)->sm_context_ref) \
            ogs_free((__sESS)->sm_context_ref); \
        (__sESS)->sm_context_ref = NULL; \
        if ((__sESS)->sm_context_resource_uri) \
            ogs_free((__sESS)->sm_context_resource_uri); \
        (__sESS)->sm_context_resource_uri = NULL; \
    } while(0);

    /* SMF sends the RESPONSE
     * of [POST] /nsmf-pdusession/v1/sm-contexts */
    char *sm_context_resource_uri;
    char *sm_context_ref;
    struct {
        ogs_sbi_client_t *client;
    } sm_context;

    bool pdu_session_release_complete_received;
    /* The RAN has answered, or the SMF requested only N1. */
    bool pdu_session_resource_release_complete;

    /* PDUSessionResourceSetupRequest sent, its response not yet */
    bool pdu_session_resource_setup_request_pending;

    /* SMF sends the REQUEST
     * of [POST] /namf-comm/v1/ue-contexts/{supi}/n1-n2-messages */
    ogs_pkbuf_t *pdu_session_establishment_accept;

    /*
     * [AMF]
     *   1. PDUSessionResourceReleaseResponse
     *      REQUEST [POST] /nsmf-pdusession/v1/sm-contexts/{smContextRef}/modify
     *   2. PDU Session release complete
     *      REQUEST [POST] /nsmf-pdusession/v1/sm-contexts/{smContextRef}/modify
     *
     * [SMF]
     *   1. RESPONSE /nsmf-pdusession/v1/sm-contexts/{smContextRef}/modify
     *      sess->n2_released = true;
     *
     *   2. RESPONSE /nsmf-pdusession/v1/sm-contexts/{smContextRef}/modify
     *      sess->n1_released = true;
     *
     *   3. NOTIFY /namf-callback/v1/{supi}/sm-context-status/{psi})
     *      sess->resource_status = OpenAPI_resource_status_RELEASED;
     *
     * if (sess->n1_released == true &&
     *     sess->n2_released == true &&
     *     sess->resource_status == OpenAPI_resource_status_RELEASED) {
     *
     *     REMOVE_SESSION_CONTEXT()
     * }
     */
    OpenAPI_resource_status_e resource_status;
    bool n1_released;
    bool n2_released;

    /*
     * To check if Reactivation Request has been used.
     *
     * During the PFCP recovery process,
     * when a Reactivation Request is sent to PDU session release command,
     * the UE simultaneously sends PDU session release complete and
     * PDU session establishment request.
     *
     * In this case, old_gsm_type is PDU session release command and
     * current_gsm_type is PDU session establishment request.
     */
    uint8_t old_gsm_type, current_gsm_type;

    struct {
        ogs_pkbuf_t *pdu_session_resource_setup_request;
        ogs_pkbuf_t *pdu_session_resource_modification_command;
        ogs_pkbuf_t *path_switch_request_ack;
        ogs_pkbuf_t *path_switch_request_unsuccessful;
        ogs_pkbuf_t *handover_request;
        ogs_pkbuf_t *handover_command;
    } transfer;
#define AMF_SESS_STORE_N2_TRANSFER(__sESS, __n2Type, __n2Buf) \
    do { \
        ogs_assert(__sESS); \
        if ((__sESS)->transfer.__n2Type) { \
            amf_ue_t *amf_ue = amf_ue_find_by_id((__sESS)->amf_ue_id); \
            if (amf_ue) \
                ogs_warn("[%s:%d] " \
                        "N2 transfer message duplicated. Overwritten", \
                        amf_ue->supi, (__sESS)->psi); \
            ogs_pkbuf_free((__sESS)->transfer.__n2Type); \
        } \
        (__sESS)->transfer.__n2Type = __n2Buf; \
        ogs_assert((__sESS)->transfer.__n2Type); \
    } while(0);

#define AMF_SESS_CLEAR_N2_TRANSFER(__sESS, __n2Type) \
    do { \
        if ((__sESS)->transfer.__n2Type) \
            ogs_pkbuf_free((__sESS)->transfer.__n2Type); \
        (__sESS)->transfer.__n2Type = NULL; \
    } while(0);

#define AMF_UE_CLEAR_N2_TRANSFER(__aMF, __n2Type) \
    do { \
        amf_sess_t *sess = NULL; \
        ogs_list_for_each(&((__aMF)->sess_list), sess) { \
            AMF_SESS_CLEAR_N2_TRANSFER(sess, __n2Type) \
        } \
    } while(0);

    struct {
        /* Paging Ongoing */
        bool ongoing;
        /* Location in N1N2MessageTransferRspData */
        char *location;
        /* last Received n1-n2-trasfer-failure-notification-uri from SMF */
        char *n1n2_failure_txf_notif_uri;
        /* notification client */
        ogs_sbi_client_t *client;
    } paging;
#define AMF_SESS_STORE_PAGING_INFO(__sESS, __lOCATION, __uRI) \
    do { \
        ogs_assert(__sESS); \
        ogs_assert(__lOCATION); \
        AMF_SESS_CLEAR_PAGING_INFO(__sESS) \
        (__sESS)->paging.ongoing = true; \
        ((__sESS)->paging.location) = ogs_strdup(__lOCATION); \
        ogs_assert((__sESS)->paging.location); \
        if (__uRI) { \
            ((__sESS)->paging.n1n2_failure_txf_notif_uri) = ogs_strdup(__uRI); \
            ogs_assert((__sESS)->paging.n1n2_failure_txf_notif_uri); \
        } \
    } while(0);
#define AMF_SESS_CLEAR_PAGING_INFO(__sESS) \
    do { \
        if ((__sESS)->paging.ongoing == true) { \
            ogs_assert((__sESS)->paging.location); \
            ogs_free((__sESS)->paging.location); \
            ((__sESS)->paging.location) = NULL; \
            if ((__sESS)->paging.n1n2_failure_txf_notif_uri) { \
                ogs_free((__sESS)->paging.n1n2_failure_txf_notif_uri); \
                ((__sESS)->paging.n1n2_failure_txf_notif_uri) = NULL; \
            } \
            ((__sESS)->paging.ongoing) = false; \
        } \
    } while(0);
#define AMF_UE_CLEAR_PAGING_INFO(__aMF) \
    do { \
        amf_sess_t *sess = NULL; \
        ogs_list_for_each(&((__aMF)->sess_list), sess) { \
            AMF_SESS_CLEAR_PAGING_INFO(sess); \
        } \
    } while(0);

    struct {
        uint8_t type;
        ogs_pkbuf_t *n1buf;
        ogs_pkbuf_t *n2buf;
    } gsm_message;

#define AMF_SESS_STORE_5GSM_MESSAGE(__sESS, __tYPE, __n1Buf, __n2Buf) \
    do { \
        amf_ue_t *amf_ue = NULL; \
        ogs_assert(__sESS); \
        amf_ue = amf_ue_find_by_id((__sESS)->amf_ue_id); \
        if ((__sESS)->gsm_message.n1buf) { \
            if (amf_ue) \
                ogs_warn("[%s:%d] N1 message duplicated. Overwritten", \
                        amf_ue->supi, (__sESS)->psi); \
            ogs_pkbuf_free((__sESS)->gsm_message.n1buf); \
        } \
        (__sESS)->gsm_message.n1buf = __n1Buf; \
        \
        if ((__sESS)->gsm_message.n2buf) { \
            if (amf_ue) \
                ogs_warn("[%s:%d] N2 message duplicated. Overwritten", \
                        amf_ue->supi, (__sESS)->psi); \
            ogs_pkbuf_free((__sESS)->gsm_message.n2buf); \
        } \
        (__sESS)->gsm_message.n2buf = __n2Buf; \
        \
        ogs_assert((__sESS)->gsm_message.n1buf || (__sESS)->gsm_message.n2buf); \
        \
        (__sESS)->gsm_message.type = __tYPE; \
    } while(0);

#define AMF_SESS_CLEAR_5GSM_MESSAGE(__sESS) \
    do { \
        if ((__sESS)->gsm_message.n1buf) \
            ogs_pkbuf_free((__sESS)->gsm_message.n1buf); \
        (__sESS)->gsm_message.n1buf = NULL; \
        if ((__sESS)->gsm_message.n2buf) \
            ogs_pkbuf_free((__sESS)->gsm_message.n2buf); \
        (__sESS)->gsm_message.n2buf = NULL; \
        (__sESS)->gsm_message.type = 0; \
    } while(0);

#define AMF_UE_CLEAR_5GSM_MESSAGE(__aMF) \
    do { \
        amf_sess_t *sess = NULL; \
        ogs_list_for_each(&((__aMF)->sess_list), sess) { \
            AMF_SESS_CLEAR_5GSM_MESSAGE(sess) \
        } \
    } while(0);

    struct {
        char *nsi_id;
        char *nrf_uri;
        struct {
            ogs_sbi_client_t *client;
        } nrf;
        char *hnrf_uri;
    } nssf;

    /* last payload for sending back to the UE */
    uint8_t         payload_container_type;
    ogs_pkbuf_t     *payload_container;

    /* amf_bearer_first(sess) : Default Bearer Context */
    ogs_list_t      bearer_list;

    /* AMF-UE identifier associated with this session. */
    ogs_pool_id_t   amf_ue_id;

    /*
     * RAN-UE identifier currently associated with this session.
     *
     * NOTE:
     * This field represents the latest RAN UE NGAP ID known for the session.
     * It may change during procedures such as NG context release and
     * re-establishment.
     *
     * IMPORTANT:
     * - During SBI Client operations (e.g., AMF sending requests to SMF/PCF),
     *   the RAN-UE may change before the asynchronous SBI response arrives.
     *   To avoid using a stale or incorrect RAN-UE, the SBI transaction
     *   (ogs_sbi_xact_t) stores a snapshot in xact->user_data.
     *
     *   When handling SBI Client responses, the AMF MUST use the snapshot
     *   stored in the SBI transaction instead of this session field.
     *
     * - For SBI Server operations (e.g., Namf callbacks where the AMF
     *   receives requests from SMF), there is no transaction-specific
     *   snapshot. In such cases, the current session value (sess->ran_ue_id)
     *   is used.
     *
     * This design helps prevent RAN-UE mismatches observed in Issue #2839,
     * where concurrent UE procedures could result in NAS being sent to the
     * wrong RAN UE.
     */
    ogs_pool_id_t   ran_ue_id;

    /*
     * A held NG context that the SMF may still believe this session's user
     * plane is established on.
     *
     * Set when that NG context is put on hold, and cleared only where the
     * SMF has said otherwise: on a successful Update SM Context response,
     * when the SM Context is released, or when the context it names is
     * removed and the note can no longer mean anything. It is deliberately
     * NOT cleared when a request is dispatched - OGS_OK from
     * amf_sess_sbi_discover_and_send() means the transaction started, not
     * that the SMF took it - so a request that never arrives leaves this
     * standing.
     *
     * Unlike ran_ue_id above it is therefore not a "latest known" value.
     */
    ogs_pool_id_t   stale_ran_ue_id;

    ogs_s_nssai_t s_nssai;
    ogs_s_nssai_t mapped_hplmn;
    bool mapped_hplmn_presence;
    char *dnn;
    bool lbo_roaming_allowed;

} amf_sess_t;

void amf_context_init(void);
void amf_context_final(void);
amf_context_t *amf_self(void);

int amf_context_parse_config(void);
int amf_context_nf_info(void);

amf_gnb_t *amf_gnb_add(ogs_sock_t *sock, ogs_sockaddr_t *addr);
void amf_gnb_mark_setup_complete(amf_gnb_t *gnb);
void amf_gnb_remove(amf_gnb_t *gnb);
amf_ng_reset_t *amf_ng_reset_add(amf_gnb_t *gnb, ogs_pkbuf_t *ack);
void amf_ng_reset_remove(amf_gnb_t *gnb, amf_ng_reset_t *ng_reset);
void amf_gnb_remove_all(void);
amf_gnb_t *amf_gnb_find_by_addr(ogs_sockaddr_t *addr);
amf_gnb_t *amf_gnb_find_by_gnb_id(uint32_t gnb_id);
int amf_gnb_set_gnb_id(amf_gnb_t *gnb, uint32_t gnb_id, uint8_t gnb_id_length);
int amf_gnb_sock_type(ogs_sock_t *sock);
amf_gnb_t *amf_gnb_find_by_id(ogs_pool_id_t id);

ran_ue_t *ran_ue_add(amf_gnb_t *gnb, uint64_t ran_ue_ngap_id);
void ran_ue_remove(ran_ue_t *ran_ue);
void ran_ue_switch_to_gnb(ran_ue_t *ran_ue, amf_gnb_t *new_gnb);
ran_ue_t *ran_ue_find_by_ran_ue_ngap_id(
        amf_gnb_t *gnb, uint64_t ran_ue_ngap_id);
ran_ue_t *ran_ue_find(uint32_t index);
ran_ue_t *ran_ue_find_by_amf_ue_ngap_id(uint64_t amf_ue_ngap_id);
ran_ue_t *ran_ue_find_by_id(ogs_pool_id_t id);

void amf_ue_new_guti(amf_ue_t *amf_ue);
void amf_ue_publish_next_guti(amf_ue_t *amf_ue);
void amf_ue_unpublish_next_guti(amf_ue_t *amf_ue);
void amf_ue_confirm_guti(amf_ue_t *amf_ue);

amf_ue_t *amf_ue_add(ran_ue_t *ran_ue);
void amf_ue_remove(amf_ue_t *amf_ue);
void amf_ue_remove_all(void);

void amf_ue_fsm_init(amf_ue_t *amf_ue);
void amf_ue_fsm_fini(amf_ue_t *amf_ue);

amf_ue_t *amf_ue_find_by_guti(ogs_nas_5gs_guti_t *nas_guti);
bool amf_ue_is_pending_guti(
        const amf_ue_t *amf_ue, ogs_nas_5gs_guti_t *guti);
amf_ue_t *amf_ue_find_by_suci(char *suci);
amf_ue_t *amf_ue_find_by_supi(char *supi);
amf_ue_t *amf_ue_find_by_ue_context_id(char *ue_context_id);

typedef enum {
    AMF_UE_MATCH_NONE,
    AMF_UE_MATCH_GUTI,          /* Includes a 5G-S-TMSI match. */
    AMF_UE_MATCH_PENDING_GUTI,
    AMF_UE_MATCH_SUCI,
} amf_ue_match_e;

/* If supplied, match tells which identity matched the UE. */
amf_ue_t *amf_ue_find_by_message(
        ogs_nas_5gs_message_t *message, amf_ue_match_e *match);

/*
 * A UE names its SUCI before it is authenticated, so the AMF takes the
 * identity in steps. The MME does the same, see mme_ue_set_imsi() :
 *
 *   AMF                                      MME
 *   Registration Request, Identity Resp.     Attach Request, Identity Response
 *     amf_ue_set_suci()                        mme_ue_set_imsi()
 *   AKA                                      AKA
 *     amf_ue_set_supi()
 *   Security Mode Complete                   Security Mode Complete
 *     amf_ue_confirm_supi()                    mme_ue_confirm_imsi()
 *
 * If the context comes from the old AMF, the SUPI is already authenticated.
 * UE context transfer calls amf_ue_set_supi() and amf_ue_confirm_supi().
 */

/* Set the SUCI. An old UE context with the same SUCI is still in use.
 * Return OGS_ERROR if the SUCI is invalid. Neither UE context is changed
 * then. */
int amf_ue_set_suci(amf_ue_t *amf_ue,
        ogs_nas_5gs_mobile_identity_t *mobile_identity);
/* Set the SUPI. An old UE context with the same SUPI is still in use. */
void amf_ue_set_supi(amf_ue_t *amf_ue, char *supi);
/* Replace the old UE context with the same SUPI. */
void amf_ue_confirm_supi(amf_ue_t *amf_ue);

OpenAPI_rat_type_e amf_ue_rat_type(amf_ue_t *amf_ue);

/* 
 * o RECV Initial UE-Message : S-TMSI
 * o RECV Attach Request : IMSI, GUTI
 * o RECV TAU Request : GUTI
 * ### AMF_UE_ASSOCIATE_GNB_UE() ###
 * ### AMF_UE_ECM_CONNECTED() ###
 *
 * o RECV Initial Context Setup Failure in EMM Registered State
 * ### AMF_UE_DEASSOCIATE_GNB_UE() ###
 * ### GNB_UE_REMOVE() ###
 * ### AMF_UE_DEASSOCIATE() ###
 *
 * o SEND UE Context Release Command with NO_ACTION
 *   - RECV UE Context Release Complete
 * ### GNB_UE_REMOVE() ###
 * ### AMF_UE_DEASSOCIATE() ###
 *
 * o SEND UE Context Release Command with REMOVE_AMF_UE_CONTEXT
 *   - RECV UE Context Release Complete
 * ### GNB_UE_REMOVE() ###
 * ### AMF_UE_REMOVE() ###
 *
 *
 * o RECV Handover Required
 * ### SOURCE_UE_ASSOCIATE_TARGET_UE() ####
 *   - SEND Handover Request
 *
 * o RECV Handover Notify
 * ### AMF_UE_ASSOCIATE_GNB_UE(TARGET) ###
 * ### AMF_UE_ECM_CONNECTED(TARGET) ###
 *   - Modify Bearer Request/Response
 *   - UE Context Release Command/Complete
 * ### SOURCE_UE_DEASSOCIATE_TARGET_UE() ####
 * ### GNB_UE_REMOVE() ####
 *   - Delete Indirect Data Forwarding Tunnel Request/Response
 *
 * o RECV Handover Cancel
 *   - UE Context Release Command/Complete
 * ### SOURCE_UE_DEASSOCIATE_TARGET_UE() ####
 * ### GNB_UE_REMOVE() ####
 *   - Delete Indirect Data Forwarding Tunnel Request/Response
 *
 * o RECV Handover Failure
 *   - UE Context Release Command/Complete
 * ### SOURCE_UE_DEASSOCIATE_TARGET_UE() ####
 * ### GNB_UE_REMOVE() ####
 *   - Delete Indirect Data Forwarding Tunnel Request/Response
 */
void amf_ue_associate_ran_ue(amf_ue_t *amf_ue, ran_ue_t *ran_ue);
void amf_ue_deassociate_ran_ue(amf_ue_t *amf_ue, ran_ue_t *ran_ue);

/* Note the sessions of amf_ue whose user plane stays behind on ran_ue */
void amf_ue_note_stale_user_plane(amf_ue_t *amf_ue, ran_ue_t *ran_ue);
void source_ue_associate_target_ue(ran_ue_t *source_ue, ran_ue_t *target_ue);
void source_ue_deassociate_target_ue(ran_ue_t *ran_ue);

amf_sess_t *amf_sess_add(amf_ue_t *amf_ue, uint8_t psi);

/*
 * If there is SBI transaction,
 * we will not remove session context at this point.
 */
#define AMF_SESS_CLEAR(__sESS) \
    do { \
        ogs_sbi_object_t *sbi_object = NULL; \
        ogs_assert(__sESS); \
        sbi_object = &(__sESS)->sbi; \
        ogs_assert(sbi_object); \
        \
        if (ogs_list_count(&sbi_object->xact_list)) { \
            ogs_sbi_xact_t *xact = NULL; \
            ogs_error("SBI running [%d]", \
                    ogs_list_count(&sbi_object->xact_list)); \
            ogs_list_for_each(&sbi_object->xact_list, xact) \
                OGS_SBI_XACT_LOG(xact); \
        } else { \
            amf_sess_remove(__sESS); \
        } \
    } while(0)
void amf_sess_remove(amf_sess_t *sess);
void amf_sess_remove_all(amf_ue_t *amf_ue);
amf_sess_t *amf_sess_find_by_psi(amf_ue_t *amf_ue, uint8_t psi);
amf_sess_t *amf_sess_find_by_dnn(amf_ue_t *amf_ue, char *dnn);

amf_ue_t *amf_ue_find_by_id(ogs_pool_id_t id);
amf_sess_t *amf_sess_find_by_id(ogs_pool_id_t id);

#define AMF_SESSION_SYNC_DONE(__aMF, __sTATE) \
    (amf_sess_xact_state_count(__aMF, __sTATE) == 0)
int amf_sess_xact_count(amf_ue_t *amf_ue);
int amf_sess_xact_state_count(amf_ue_t *amf_ue, int state);

#define AMF_SESSION_RELEASE_PENDING(__aMF) \
    (amf_ue_have_session_release_pending(__aMF) == true)

#define PDU_RES_SETUP_REQ_TRANSFER_NEEDED(__aMF) \
    (amf_pdu_res_setup_req_transfer_needed(__aMF) == true)
bool amf_pdu_res_setup_req_transfer_needed(amf_ue_t *amf_ue);
#define HANDOVER_REQUEST_TRANSFER_NEEDED(__aMF) \
    (amf_handover_request_transfer_needed(__aMF) == true)
bool amf_handover_request_transfer_needed(amf_ue_t *amf_ue);

#define PAGING_ONGOING(__aMF) \
    (amf_paging_ongoing(__aMF) == true)
bool amf_paging_ongoing(amf_ue_t *amf_ue);
#define DOWNLINK_SIGNALLING_PENDING(__aMF) \
    (amf_downlink_signalling_pending(__aMF) == true)
bool amf_downlink_signalling_pending(amf_ue_t *amf_ue);

int amf_find_served_tai(ogs_5gs_tai_t *nr_tai);
ogs_s_nssai_t *amf_find_s_nssai(
        ogs_plmn_id_t *served_plmn_id, ogs_s_nssai_t *s_nssai);

amf_m_tmsi_t *amf_m_tmsi_alloc(void);
int amf_m_tmsi_free(amf_m_tmsi_t *tmsi);

uint8_t amf_selected_int_algorithm(amf_ue_t *amf_ue);
uint8_t amf_selected_enc_algorithm(amf_ue_t *amf_ue);

void amf_ue_save_memento(amf_ue_t *amf_ue, amf_ue_memento_t *memento);
void amf_ue_restore_memento(amf_ue_t *amf_ue, const amf_ue_memento_t *memento);

void amf_clear_subscribed_info(amf_ue_t *amf_ue);

bool amf_update_allowed_nssai(amf_ue_t *amf_ue);
bool amf_ue_is_rat_restricted(amf_ue_t *amf_ue);
int amf_instance_get_load(void);
void amf_ue_save_to_release_session_list(amf_ue_t *amf_ue);

#ifdef __cplusplus
}
#endif

#endif /* AMF_CONTEXT_H */
