/*
 * Copyright (C) 2019-2023 by Sukchan Lee <acetcom@gmail.com>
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

#include "runtime/ogs-runtime.h"
#include "ogs-pfcp.h"

int __ogs_pfcp_domain;
static ogs_pfcp_context_t self;
static int context_initialized = 0;

static OGS_POOL(ogs_pfcp_node_pool, ogs_pfcp_node_t);

static OGS_POOL(ogs_pfcp_far_pool, ogs_pfcp_far_t);
static OGS_POOL(ogs_pfcp_urr_pool, ogs_pfcp_urr_t);
static OGS_POOL(ogs_pfcp_qer_pool, ogs_pfcp_qer_t);
static OGS_POOL(ogs_pfcp_bar_pool, ogs_pfcp_bar_t);

static OGS_POOL(ogs_pfcp_pdr_pool, ogs_pfcp_pdr_t);
static OGS_POOL(ogs_pfcp_pdr_teid_pool, ogs_pool_id_t);
static ogs_pool_id_t *pdr_random_to_index;

static OGS_POOL(ogs_pfcp_rule_pool, ogs_pfcp_rule_t);

static OGS_POOL(ogs_pfcp_dev_pool, ogs_pfcp_dev_t);
static OGS_POOL(ogs_pfcp_subnet_pool, ogs_pfcp_subnet_t);

void ogs_pfcp_context_init(void)
{
    int i;
    ogs_assert(context_initialized == 0);

    /* Initialize SMF context */
    memset(&self, 0, sizeof(ogs_pfcp_context_t));

    self.local_recovery = ogs_time_ntp32_now();

    ogs_log_install_domain(&__ogs_pfcp_domain, "pfcp", ogs_core()->log.level);

    ogs_pool_init(&ogs_pfcp_node_pool, ogs_runtime()->pool.nf);

    ogs_pool_init(&ogs_pfcp_far_pool,
            ogs_runtime()->pool.sess * OGS_MAX_NUM_OF_FAR);
    ogs_pool_init(&ogs_pfcp_urr_pool,
            ogs_runtime()->pool.sess * OGS_MAX_NUM_OF_URR);
    ogs_pool_init(&ogs_pfcp_qer_pool,
            ogs_runtime()->pool.sess * OGS_MAX_NUM_OF_QER);
    ogs_pool_init(&ogs_pfcp_bar_pool,
            ogs_runtime()->pool.sess * OGS_MAX_NUM_OF_BAR);

    ogs_pool_init(&ogs_pfcp_pdr_pool,
            ogs_runtime()->pool.sess * OGS_MAX_NUM_OF_PDR);
    ogs_pool_init(&ogs_pfcp_pdr_teid_pool, ogs_pfcp_pdr_pool.size);
    /*
     * Keep the fixed set of 1..size for the PDR TEID.
     *
     * After a UPF/SGW-U restart, PFCP restoration sends the old TEIDs
     * with CH=0. ogs_pfcp_pdr_swap_teid() accepts only 1..size
     * (#3574, #3747) and finds them in pdr_random_to_index[].
     */
    ogs_pool_sequence_id_shuffle(&ogs_pfcp_pdr_teid_pool);

    pdr_random_to_index = ogs_calloc(
            sizeof(ogs_pool_id_t), ogs_pfcp_pdr_pool.size+1);
    ogs_assert(pdr_random_to_index);
    for (i = 0; i < ogs_pfcp_pdr_pool.size; i++)
        pdr_random_to_index[ogs_pfcp_pdr_teid_pool.array[i]] = i;

    ogs_pool_init(&ogs_pfcp_rule_pool,
            ogs_runtime()->pool.sess *
            OGS_MAX_NUM_OF_PDR * OGS_MAX_NUM_OF_FLOW_IN_PDR);

    ogs_pool_init(&ogs_pfcp_dev_pool, OGS_MAX_NUM_OF_DEV);
    ogs_pool_init(&ogs_pfcp_subnet_pool, OGS_MAX_NUM_OF_SUBNET);

    self.object_teid_hash = ogs_hash_make();
    ogs_assert(self.object_teid_hash);
    self.far_f_teid_hash = ogs_hash_make();
    ogs_assert(self.far_f_teid_hash);
    self.far_teid_hash = ogs_hash_make();
    ogs_assert(self.far_teid_hash);

    context_initialized = 1;
}

void ogs_pfcp_context_final(void)
{
    ogs_assert(context_initialized == 1);

    ogs_assert(self.object_teid_hash);
    ogs_hash_destroy(self.object_teid_hash);
    ogs_assert(self.far_f_teid_hash);
    ogs_hash_destroy(self.far_f_teid_hash);
    ogs_assert(self.far_teid_hash);
    ogs_hash_destroy(self.far_teid_hash);

    ogs_pfcp_dev_remove_all();
    ogs_pfcp_subnet_remove_all();

    ogs_pool_final(&ogs_pfcp_dev_pool);
    ogs_pool_final(&ogs_pfcp_subnet_pool);
    ogs_pool_final(&ogs_pfcp_rule_pool);

    ogs_pool_final(&ogs_pfcp_pdr_pool);
    ogs_pool_final(&ogs_pfcp_pdr_teid_pool);
    ogs_free(pdr_random_to_index);

    ogs_pool_final(&ogs_pfcp_far_pool);
    ogs_pool_final(&ogs_pfcp_urr_pool);
    ogs_pool_final(&ogs_pfcp_qer_pool);
    ogs_pool_final(&ogs_pfcp_bar_pool);

    ogs_pfcp_node_remove_all(&self.pfcp_peer_list);

    ogs_pool_final(&ogs_pfcp_node_pool);

    context_initialized = 0;
}

ogs_pfcp_context_t *ogs_pfcp_self(void)
{
    return &self;
}

static int ogs_pfcp_context_prepare(void)
{
    self.pfcp_port = OGS_PFCP_UDP_PORT;

    self.tun_ifname = "ogstun";

    return OGS_OK;
}

static int ogs_pfcp_check_subnet_overlapping(void)
{
    ogs_pfcp_subnet_t *subnet = NULL;
    ogs_pfcp_subnet_t *next_subnet = NULL;
    char buf1[OGS_ADDRSTRLEN];
    char buf2[OGS_ADDRSTRLEN];
    int rv = OGS_OK;

    ogs_list_for_each(&self.subnet_list, subnet){
        for (next_subnet = ogs_list_next(subnet); (next_subnet);
                next_subnet = ogs_list_next(next_subnet)) {
            if ((strlen(subnet->dnn) == 0 ||
                 strlen(next_subnet->dnn) == 0 ||
                (strcmp(subnet->dnn, next_subnet->dnn)) == 0) &&
                subnet->gw.family == next_subnet->gw.family) {
                uint32_t *addr1 = subnet->sub.sub;
                uint32_t *addr2 = next_subnet->sub.sub;
                uint32_t mask[4];
                int i;
                /* Get smaller subnet mask for IPv4 or IPv6 */
                for (i = 0; i < 4 ; i++) {
                    mask[i] = (subnet->sub.mask[i] & next_subnet->sub.mask[i]);
                }
                /* Compare masked subnets if they overlap */
                if (subnet->gw.family == AF_INET) {
                    if ((addr1[0] & mask[0]) == (addr2[0] & mask[0])) {
                        ogs_error("Overlapping subnets in SMF configuration file: %s/%d and %s/%d",
                                OGS_INET_NTOP(&subnet->gw.sub[0], buf1),
                                subnet->prefixlen,
                                OGS_INET_NTOP(&next_subnet->gw.sub[0], buf2),
                                next_subnet->prefixlen);
                        rv = OGS_ERROR;
                    }
                } else if (subnet->gw.family == AF_INET6) {
                    if (((addr1[0] & mask[0]) == (addr2[0] & mask[0])) &&
                        ((addr1[1] & mask[1]) == (addr2[1] & mask[1])) &&
                        ((addr1[2] & mask[2]) == (addr2[2] & mask[2])) &&
                        ((addr1[3] & mask[3]) == (addr2[3] & mask[3]))) {
                        ogs_error("Overlapping subnets in SMF configuration file: %s/%d and %s/%d",
                                OGS_INET6_NTOP(&subnet->gw.sub[0], buf1),
                                subnet->prefixlen,
                                OGS_INET6_NTOP(&next_subnet->gw.sub[0], buf2),
                                next_subnet->prefixlen);
                        rv = OGS_ERROR;
                    }
                } else {
                    ogs_error("Invalid family in subnet configuration [%d]",
                            subnet->gw.family);
                    rv = OGS_ERROR;
                }
            }
        }
    }

    return rv;
}

static int ogs_pfcp_context_validation(const char *local)
{
    if (ogs_list_first(&self.pfcp_list) == NULL &&
        ogs_list_first(&self.pfcp_list6) == NULL) {
        ogs_error("No %s.pfcp.address: in '%s'", local, ogs_config()->file);
        return OGS_ERROR;
    }
    if (ogs_pfcp_check_subnet_overlapping() != OGS_OK)
        return OGS_ERROR;

    return OGS_OK;
}

int ogs_pfcp_context_parse_config(const char *local, const char *remote)
{
    int rv;
    yaml_document_t *document = NULL;
    ogs_yaml_iter_t root_iter;
    int idx = 0;

    document = ogs_config()->document;
    if (!document) {
        ogs_error("Missing PFCP configuration document");
        return OGS_ERROR;
    }

    rv = ogs_pfcp_context_prepare();
    if (rv != OGS_OK) return rv;

    ogs_yaml_iter_init(&root_iter, document);
    while (ogs_yaml_iter_next(&root_iter)) {
        const char *root_key = ogs_yaml_iter_key(&root_iter);
        if (!root_key) {
            ogs_error("Invalid top-level configuration key");
            return OGS_ERROR;
        }
        if ((!strcmp(root_key, local)) &&
            idx++ == ogs_config()->section_id) {
            ogs_yaml_iter_t local_iter;
            ogs_yaml_iter_recurse(&root_iter, &local_iter);
            while (ogs_yaml_iter_next(&local_iter)) {
                const char *local_key = ogs_yaml_iter_key(&local_iter);
                if (!local_key) {
                    ogs_error("Invalid key in %s", local);
                    return OGS_ERROR;
                }
                if (!strcmp(local_key, "pfcp")) {
                    ogs_yaml_iter_t pfcp_iter;
                    ogs_yaml_iter_recurse(&local_iter, &pfcp_iter);
                    while (ogs_yaml_iter_next(&pfcp_iter)) {
                        const char *pfcp_key = ogs_yaml_iter_key(&pfcp_iter);
                        if (!pfcp_key) {
                            ogs_error("Invalid key in pfcp");
                            return OGS_ERROR;
                        }
                        if (!strcmp(pfcp_key, "server")) {
                            ogs_yaml_iter_t server_iter, server_array;
                            ogs_yaml_iter_recurse(&pfcp_iter, &server_array);
                            do {
                                int family = AF_UNSPEC;
                                int i, num = 0;
                                const char *hostname[OGS_MAX_NUM_OF_HOSTNAME];
                                int num_of_advertise = 0;
                                const char *advertise[OGS_MAX_NUM_OF_HOSTNAME];
                                uint16_t port = self.pfcp_port;
                                const char *dev = NULL;
                                ogs_sockaddr_t *addr = NULL;

                                ogs_sockopt_t option;
                                bool is_option = false;

                                if (ogs_yaml_iter_type(&server_array) ==
                                        YAML_MAPPING_NODE) {
                                    memcpy(&server_iter, &server_array,
                                            sizeof(ogs_yaml_iter_t));
                                } else if (ogs_yaml_iter_type(&server_array) ==
                                    YAML_SEQUENCE_NODE) {
                                    if (!ogs_yaml_iter_next(&server_array))
                                        break;
                                    ogs_yaml_iter_recurse(
                                            &server_array, &server_iter);
                                } else if (ogs_yaml_iter_type(&server_array) ==
                                    YAML_SCALAR_NODE) {
                                    break;
                                } else {
                                    ogs_error("Invalid pfcp.server configuration");
                                    return OGS_ERROR;
                                }

                                while (ogs_yaml_iter_next(&server_iter)) {
                                    const char *server_key =
                                        ogs_yaml_iter_key(&server_iter);
                                    if (!server_key) {
                                        ogs_error("Invalid key in pfcp.server");
                                        return OGS_ERROR;
                                    }
                                    if (!strcmp(server_key, "family")) {
                                        const char *v =
                                            ogs_yaml_iter_value(&server_iter);
                                        if (!v) {
                                            ogs_error("Cannot read "
                                                    "pfcp.server.family");
                                            return OGS_ERROR;
                                        }
                                        family = atoi(v);
                                        if (family != AF_UNSPEC &&
                                            family != AF_INET &&
                                            family != AF_INET6) {
                                            ogs_warn("Ignore family(%d) : "
                                                "AF_UNSPEC(%d), "
                                                "AF_INET(%d), AF_INET6(%d) ",
                                                family,
                                                AF_UNSPEC, AF_INET, AF_INET6);
                                            family = AF_UNSPEC;
                                        }
                                    } else if (!strcmp(server_key, "address")) {
                                        ogs_yaml_iter_t hostname_iter;
                                        if (ogs_yaml_iter_recurse_values(
                                                    &server_iter,
                                                    &hostname_iter) != OGS_OK) {
                                            ogs_error("Cannot read "
                                                    "pfcp.server.address");
                                            return OGS_ERROR;
                                        }

                                        do {
                                            if (ogs_yaml_iter_type(
                                                        &hostname_iter) ==
                                                    YAML_SEQUENCE_NODE) {
                                                if (!ogs_yaml_iter_next(
                                                            &hostname_iter))
                                                    break;
                                            }

                                            if (num >=
                                                    OGS_ARRAY_SIZE(hostname)) {
                                                ogs_error("Too many "
                                                    "pfcp.server.address entries "
                                                    "(max %zu)",
                                                    OGS_ARRAY_SIZE(hostname));
                                                return OGS_ERROR;
                                            }
                                            hostname[num++] =
                                                ogs_yaml_iter_value(
                                                        &hostname_iter);
                                        } while (ogs_yaml_iter_type(
                                                    &hostname_iter) ==
                                                YAML_SEQUENCE_NODE);
                                    } else if (!strcmp(
                                                server_key, "advertise")) {
                                        ogs_yaml_iter_t hostname_iter;
                                        if (ogs_yaml_iter_recurse_values(
                                                    &server_iter,
                                                    &hostname_iter) != OGS_OK) {
                                            ogs_error("Cannot read "
                                                    "pfcp.server.advertise");
                                            return OGS_ERROR;
                                        }

                                        do {
                                            if (ogs_yaml_iter_type(
                                                        &hostname_iter) ==
                                                    YAML_SEQUENCE_NODE) {
                                                if (!ogs_yaml_iter_next(
                                                            &hostname_iter))
                                                    break;
                                            }

                                            if (num_of_advertise >=
                                                    OGS_ARRAY_SIZE(advertise)) {
                                                ogs_error("Too many "
                                                    "pfcp.server.advertise entries "
                                                    "(max %zu)",
                                                    OGS_ARRAY_SIZE(advertise));
                                                return OGS_ERROR;
                                            }
                                            advertise[num_of_advertise++] =
                                                ogs_yaml_iter_value(
                                                        &hostname_iter);
                                        } while (ogs_yaml_iter_type(
                                                    &hostname_iter) ==
                                                YAML_SEQUENCE_NODE);
                                    } else if (!strcmp(server_key, "port")) {
                                        const char *v =
                                            ogs_yaml_iter_value(&server_iter);
                                        if (!v) {
                                            ogs_error("Cannot read "
                                                    "pfcp.server.port");
                                            return OGS_ERROR;
                                        }
                                        port = atoi(v);
                                        self.pfcp_port = port;
                                    } else if (!strcmp(server_key, "dev")) {
                                        dev = ogs_yaml_iter_value(&server_iter);
                                        if (!dev) {
                                            ogs_error("Cannot read "
                                                    "pfcp.server.dev");
                                            return OGS_ERROR;
                                        }
                                    } else if (!strcmp(server_key, "option")) {
                                        rv = ogs_config_parse_sockopt(
                                                &server_iter, &option);
                                        if (rv != OGS_OK) {
                                            ogs_error("ogs_config_parse_"
                                                    "sockopt() failed");
                                            return rv;
                                        }
                                        is_option = true;
                                    } else if (!strcmp(server_key, "apn") ||
                                                !strcmp(server_key, "dnn")) {
                                        /* Skip */
                                    } else
                                        ogs_warn("unknown key `%s`",
                                                server_key);
                                }

                                /* Add address information */
                                addr = NULL;
                                for (i = 0; i < num; i++) {
                                    rv = ogs_addaddrinfo(&addr,
                                            family, hostname[i], port, 0);
                                    if (rv != OGS_OK) {
                                        if (addr) ogs_freeaddrinfo(addr);
                                        return OGS_ERROR;
                                    }
                                }

                                /* Add each address as a separate socknode */
                                if (addr) {
                                    ogs_sockaddr_t *current = addr;
                                    while (current) {
                                        if (current->ogs_sa_family ==
                                                AF_INET &&
                                            ogs_global_conf()->
                                                parameter.no_ipv4 == 0) {
                                            ogs_socknode_add(&self.pfcp_list,
                                                             AF_INET, current,
                                                             is_option ?
                                                             &option : NULL);
                                        }
                                        if (current->ogs_sa_family ==
                                                AF_INET6 &&
                                            ogs_global_conf()->
                                                parameter.no_ipv6 == 0) {
                                            ogs_socknode_add(&self.pfcp_list6,
                                                             AF_INET6, current,
                                                             is_option ?
                                                             &option : NULL);
                                        }
                                        current = current->next;
                                    }
                                    ogs_freeaddrinfo(addr);
                                }

                                /* Process advertise addresses if needed */
                                addr = NULL;
                                for (i = 0; i < num_of_advertise; i++) {
                                    rv = ogs_addaddrinfo(&addr,
                                            family, advertise[i], port, 0);
                                    if (rv != OGS_OK) {
                                        if (addr) ogs_freeaddrinfo(addr);
                                        return OGS_ERROR;
                                    }
                                }

                                if (addr) {
                                    if (ogs_global_conf()->
                                            parameter.no_ipv4 == 0 &&
                                        !self.pfcp_advertise) {
                                        ogs_copyaddrinfo(
                                                &self.pfcp_advertise, addr);
                                        ogs_filteraddrinfo(
                                                &self.pfcp_advertise, AF_INET);
                                    }
                                    if (ogs_global_conf()->
                                            parameter.no_ipv6 == 0 &&
                                        !self.pfcp_advertise6) {
                                        ogs_copyaddrinfo(
                                                &self.pfcp_advertise6, addr);
                                        ogs_filteraddrinfo(
                                                &self.pfcp_advertise6,
                                                AF_INET6);
                                    }
                                    ogs_freeaddrinfo(addr);
                                }

                                /* Bind to device if specified */
                                if (dev) {
                                    rv = ogs_socknode_probe(
                                            ogs_global_conf()->
                                            parameter.no_ipv4 ?
                                                NULL : &self.pfcp_list,
                                            ogs_global_conf()->
                                            parameter.no_ipv6 ?
                                                NULL : &self.pfcp_list6,
                                            dev, self.pfcp_port,
                                            is_option ? &option : NULL);
                                    if (rv != OGS_OK) {
                                        ogs_error("Cannot probe PFCP device [%s]", dev);
                                        return OGS_ERROR;
                                    }
                                }

                            } while (ogs_yaml_iter_type(&server_array) ==
                                    YAML_SEQUENCE_NODE);
                        } else if (!strcmp(pfcp_key, "client")) {
                            ogs_yaml_iter_t client_iter;
                            ogs_yaml_iter_recurse(&pfcp_iter, &client_iter);
                            while (ogs_yaml_iter_next(&client_iter)) {
                                const char *client_key =
                                    ogs_yaml_iter_key(&client_iter);
                                if (!client_key) {
                                    ogs_error("Invalid key in pfcp.client");
                                    return OGS_ERROR;
                                }
                                if (!strcmp(client_key, remote)) {
                                    ogs_yaml_iter_t remote_array, remote_iter;
                                    ogs_yaml_iter_recurse(
                                            &client_iter, &remote_array);
                                    do {
                                        ogs_pfcp_node_t *node = NULL;
                                        ogs_sockaddr_t *addr = NULL;
                                        int family = AF_UNSPEC;
                                        int i, num = 0;
                                        const char *hostname[
                                            OGS_MAX_NUM_OF_HOSTNAME];
                                        uint16_t port = self.pfcp_port;
                                        uint16_t tac[OGS_MAX_NUM_OF_TAI] = {0,};
                                        int num_of_tac = 0;
                                        const char *dnn[OGS_MAX_NUM_OF_DNN];
                                        int num_of_dnn = 0;
                                        uint32_t e_cell_id[
                                            OGS_MAX_NUM_OF_CELL_ID] = {0,};
                                        int num_of_e_cell_id = 0;
                                        uint64_t nr_cell_id[
                                            OGS_MAX_NUM_OF_CELL_ID] = {0,};
                                        int num_of_nr_cell_id = 0;

                                        if (ogs_yaml_iter_type(&remote_array) ==
                                                YAML_MAPPING_NODE) {
                                            memcpy(&remote_iter, &remote_array,
                                                    sizeof(ogs_yaml_iter_t));
                                        } else if (ogs_yaml_iter_type(
                                                    &remote_array) ==
                                                YAML_SEQUENCE_NODE) {
                                            if (!ogs_yaml_iter_next(
                                                        &remote_array))
                                                break;
                                            ogs_yaml_iter_recurse(&remote_array,
                                                    &remote_iter);
                                        } else if (ogs_yaml_iter_type(
                                                    &remote_array) ==
                                                YAML_SCALAR_NODE) {
                                            break;
                                        } else {
                                            ogs_error("Invalid pfcp.client configuration");
                                            return OGS_ERROR;
                                        }

                                        while (ogs_yaml_iter_next(
                                                    &remote_iter)) {
                                            const char *remote_key =
                                                ogs_yaml_iter_key(&remote_iter);
                                            if (!remote_key) {
                                                ogs_error("Invalid key in "
                                                        "pfcp.client.%s",
                                                        remote);
                                                return OGS_ERROR;
                                            }
                                            if (!strcmp(remote_key, "family")) {
                                                const char *v =
                                                    ogs_yaml_iter_value(
                                                            &remote_iter);
                                                if (!v) {
                                                    ogs_error("Cannot read "
                                                            "pfcp.client.%s.%s",
                                                            remote, remote_key);
                                                    return OGS_ERROR;
                                                }
                                                family = atoi(v);
                                                if (family != AF_UNSPEC &&
                                                    family != AF_INET &&
                                                    family != AF_INET6) {
                                                    ogs_warn(
                                                        "Ignore family(%d) : "
                                                        "AF_UNSPEC(%d), "
                                                        "AF_INET(%d), "
                                                        "AF_INET6(%d) ",
                                                        family, AF_UNSPEC,
                                                        AF_INET, AF_INET6);
                                                    family = AF_UNSPEC;
                                                }
                                            } else if (!strcmp(remote_key,
                                                        "address")) {
                                                ogs_yaml_iter_t hostname_iter;
                                                if (ogs_yaml_iter_recurse_values(
                                                            &remote_iter,
                                                            &hostname_iter) !=
                                                        OGS_OK) {
                                                    ogs_error("Cannot read "
                                                            "pfcp.client.%s.%s",
                                                            remote, remote_key);
                                                    return OGS_ERROR;
                                                }

                                                do {
                                                    if (ogs_yaml_iter_type(
                                                            &hostname_iter) ==
                                                        YAML_SEQUENCE_NODE) {
                                                        if (!ogs_yaml_iter_next(
                                                                &hostname_iter))
                                                            break;
                                                    }

                                                    if (num >=
                                                            OGS_ARRAY_SIZE(hostname)) {
                                                        ogs_error("Too many "
                                                            "pfcp.client.%s.%s entries "
                                                            "(max %zu)",
                                                            remote, remote_key,
                                                            OGS_ARRAY_SIZE(hostname));
                                                        return OGS_ERROR;
                                                    }
                                                    hostname[num++] =
                                                        ogs_yaml_iter_value(
                                                            &hostname_iter);
                                                } while (ogs_yaml_iter_type(
                                                            &hostname_iter) ==
                                                        YAML_SEQUENCE_NODE);
                                            } else if (!strcmp(remote_key,
                                                        "advertise")) {
                                                /* Nothing in client */
                                            } else if (!strcmp(remote_key,
                                                        "port")) {
                                                const char *v =
                                                    ogs_yaml_iter_value(
                                                            &remote_iter);
                                                if (!v) {
                                                    ogs_error("Cannot read "
                                                            "pfcp.client.%s.%s",
                                                            remote, remote_key);
                                                    return OGS_ERROR;
                                                }
                                                port = atoi(v);
                                            } else if (!strcmp(remote_key,
                                                        "tac")) {
                                                ogs_yaml_iter_t tac_iter;
                                                if (ogs_yaml_iter_recurse_values(
                                                            &remote_iter,
                                                            &tac_iter) !=
                                                        OGS_OK) {
                                                    ogs_error("Cannot read "
                                                            "pfcp.client.%s.%s",
                                                            remote, remote_key);
                                                    return OGS_ERROR;
                                                }

                                                do {
                                                    const char *v = NULL;

                                                    if (ogs_yaml_iter_type(
                                                                &tac_iter) ==
                                                        YAML_SEQUENCE_NODE) {
                                                        if (!ogs_yaml_iter_next(
                                                                    &tac_iter))
                                                            break;
                                                    }

                                                    if (num_of_tac >=
                                                            OGS_ARRAY_SIZE(tac)) {
                                                        ogs_error("Too many "
                                                            "pfcp.client.%s.%s entries "
                                                            "(max %zu)",
                                                            remote, remote_key,
                                                            OGS_ARRAY_SIZE(tac));
                                                        return OGS_ERROR;
                                                    }
                                                    v = ogs_yaml_iter_value(
                                                            &tac_iter);
                                                    tac[num_of_tac] =
                                                        atoi(v);
                                                    num_of_tac++;
                                                } while (ogs_yaml_iter_type(
                                                            &tac_iter) ==
                                                        YAML_SEQUENCE_NODE);
                                            } else if (!strcmp(
                                                        remote_key, "apn") ||
                                                    !strcmp(
                                                        remote_key, "dnn")) {
                                                ogs_yaml_iter_t dnn_iter;
                                                if (ogs_yaml_iter_recurse_values(
                                                            &remote_iter,
                                                            &dnn_iter) !=
                                                        OGS_OK) {
                                                    ogs_error("Cannot read "
                                                            "pfcp.client.%s.%s",
                                                            remote, remote_key);
                                                    return OGS_ERROR;
                                                }

                                                do {
                                                    const char *v = NULL;

                                                    if (ogs_yaml_iter_type(
                                                                &dnn_iter) ==
                                                        YAML_SEQUENCE_NODE) {
                                                        if (!ogs_yaml_iter_next(
                                                                    &dnn_iter))
                                                            break;
                                                    }

                                                    if (num_of_dnn >=
                                                            OGS_ARRAY_SIZE(dnn)) {
                                                        ogs_error("Too many "
                                                            "pfcp.client.%s.%s entries "
                                                            "(max %zu)",
                                                            remote, remote_key,
                                                            OGS_ARRAY_SIZE(dnn));
                                                        return OGS_ERROR;
                                                    }
                                                    v = ogs_yaml_iter_value(
                                                            &dnn_iter);
                                                    dnn[num_of_dnn] = v;
                                                    num_of_dnn++;
                                                } while (ogs_yaml_iter_type(
                                                            &dnn_iter) ==
                                                        YAML_SEQUENCE_NODE);
                                            } else if (!strcmp(remote_key,
                                                        "e_cell_id")) {
                                                ogs_yaml_iter_t e_cell_id_iter;
                                                if (ogs_yaml_iter_recurse_values(
                                                            &remote_iter,
                                                            &e_cell_id_iter) !=
                                                        OGS_OK) {
                                                    ogs_error("Cannot read "
                                                            "pfcp.client.%s.%s",
                                                            remote, remote_key);
                                                    return OGS_ERROR;
                                                }

                                                do {
                                                    const char *v = NULL;

                                                    if (ogs_yaml_iter_type(
                                                            &e_cell_id_iter) ==
                                                        YAML_SEQUENCE_NODE) {
                                                        if (!ogs_yaml_iter_next(
                                                            &e_cell_id_iter))
                                                            break;
                                                    }

                                                    if (num_of_e_cell_id >=
                                                            OGS_ARRAY_SIZE(e_cell_id)) {
                                                        ogs_error("Too many "
                                                            "pfcp.client.%s.%s entries "
                                                            "(max %zu)",
                                                            remote, remote_key,
                                                            OGS_ARRAY_SIZE(e_cell_id));
                                                        return OGS_ERROR;
                                                    }
                                                    v = ogs_yaml_iter_value(
                                                            &e_cell_id_iter);
                                                    {
                                                        uint64_t cell_id = 0;

                                                        /* E-UTRAN Cell Identity is 28 bits */
                                                        if (ogs_uint64_from_string_hexadecimal(
                                                                    &cell_id, v) == false ||
                                                                cell_id > 0xfffffff) {
                                                            ogs_error("Invalid e_cell_id [%s]",
                                                                    v ? v : "NULL");
                                                            return OGS_ERROR;
                                                        }
                                                        e_cell_id[num_of_e_cell_id] =
                                                            (uint32_t)cell_id;
                                                    }
                                                    num_of_e_cell_id++;
                                                } while (ogs_yaml_iter_type(
                                                            &e_cell_id_iter) ==
                                                        YAML_SEQUENCE_NODE);
                                            } else if (!strcmp(remote_key,
                                                        "nr_cell_id")) {
                                                ogs_yaml_iter_t nr_cell_id_iter;
                                                if (ogs_yaml_iter_recurse_values(
                                                            &remote_iter,
                                                            &nr_cell_id_iter) !=
                                                        OGS_OK) {
                                                    ogs_error("Cannot read "
                                                            "pfcp.client.%s.%s",
                                                            remote, remote_key);
                                                    return OGS_ERROR;
                                                }

                                                do {
                                                    const char *v = NULL;

                                                    if (ogs_yaml_iter_type(
                                                            &nr_cell_id_iter) ==
                                                        YAML_SEQUENCE_NODE) {
                                                        if (!ogs_yaml_iter_next(
                                                            &nr_cell_id_iter))
                                                            break;
                                                    }

                                                    if (num_of_nr_cell_id >=
                                                            OGS_ARRAY_SIZE(nr_cell_id)) {
                                                        ogs_error("Too many "
                                                            "pfcp.client.%s.%s entries "
                                                            "(max %zu)",
                                                            remote, remote_key,
                                                            OGS_ARRAY_SIZE(nr_cell_id));
                                                        return OGS_ERROR;
                                                    }
                                                    v = ogs_yaml_iter_value(
                                                            &nr_cell_id_iter);
                                                    {
                                                        uint64_t cell_id = 0;

                                                        /* NR Cell Identity is 36 bits */
                                                        if (ogs_uint64_from_string_hexadecimal(
                                                                    &cell_id, v) == false ||
                                                                cell_id > 0xfffffffffULL) {
                                                            ogs_error("Invalid nr_cell_id [%s]",
                                                                    v ? v : "NULL");
                                                            return OGS_ERROR;
                                                        }
                                                        nr_cell_id[num_of_nr_cell_id] =
                                                            (uint64_t)cell_id;
                                                    }
                                                    num_of_nr_cell_id++;
                                                } while (ogs_yaml_iter_type(
                                                        &nr_cell_id_iter) ==
                                                        YAML_SEQUENCE_NODE);
                                            } else
                                                ogs_warn("unknown key `%s`",
                                                        remote_key);
                                        }

                                        addr = NULL;
                                        for (i = 0; i < num; i++) {
                                            rv = ogs_addaddrinfo(&addr, family,
                                                    hostname[i], port, 0);
                                            if (rv != OGS_OK) {
                                                if (addr) ogs_freeaddrinfo(addr);
                                                return OGS_ERROR;
                                            }
                                        }

                                        ogs_filter_ip_version(&addr,
                                                ogs_global_conf()->parameter.
                                                no_ipv4,
                                                ogs_global_conf()->parameter.
                                                no_ipv6,
                                                ogs_global_conf()->parameter.
                                                prefer_ipv4);

                                        if (addr == NULL) continue;

                                        node = ogs_pfcp_node_new(addr);
                                        if (!node) {
                                            ogs_freeaddrinfo(addr);
                                            return OGS_ERROR;
                                        }
                                        ogs_list_add(
                                                &self.pfcp_peer_list, node);

                                        node->num_of_tac = num_of_tac;
                                        if (num_of_tac != 0)
                                            memcpy(node->tac,
                                                    tac, sizeof(node->tac));

                                        node->num_of_dnn = num_of_dnn;
                                        if (num_of_dnn != 0)
                                            memcpy(node->dnn,
                                                    dnn, sizeof(node->dnn));

                                        node->num_of_e_cell_id =
                                            num_of_e_cell_id;
                                        if (num_of_e_cell_id != 0)
                                            memcpy(node->e_cell_id, e_cell_id,
                                                    sizeof(node->e_cell_id));

                                        node->num_of_nr_cell_id =
                                            num_of_nr_cell_id;
                                        if (num_of_nr_cell_id != 0)
                                            memcpy(node->nr_cell_id, nr_cell_id,
                                                    sizeof(node->nr_cell_id));

                                    } while (ogs_yaml_iter_type(
                                                &remote_array) ==
                                            YAML_SEQUENCE_NODE);
                                }
                            }
                        } else
                            ogs_warn("unknown key `%s`", pfcp_key);
                    }
                } else if (!strcmp(local_key, "session")) {
                    ogs_yaml_iter_t subnet_array, subnet_iter;
                    ogs_yaml_iter_recurse(&local_iter, &subnet_array);

                    do {
                        ogs_pfcp_subnet_t *subnet = NULL;
                        const char *ipstr = NULL;
                        const char *gateway = NULL;
                        const char *mask_or_numbits = NULL;
                        const char *dnn = NULL;
                        const char *dev = self.tun_ifname;
                        const char *low[OGS_MAX_NUM_OF_SUBNET_RANGE];
                        const char *high[OGS_MAX_NUM_OF_SUBNET_RANGE];
                        int i, num = 0;

                        memset(low, 0, sizeof(low));
                        memset(high, 0, sizeof(high));

                        if (ogs_yaml_iter_type(&subnet_array) ==
                                YAML_MAPPING_NODE) {
                            memcpy(&subnet_iter, &subnet_array,
                                    sizeof(ogs_yaml_iter_t));
                        } else if (ogs_yaml_iter_type(&subnet_array) ==
                                YAML_SEQUENCE_NODE) {
                            if (!ogs_yaml_iter_next(&subnet_array))
                                break;
                            ogs_yaml_iter_recurse(&subnet_array, &subnet_iter);
                        } else if (ogs_yaml_iter_type(&subnet_array) ==
                                YAML_SCALAR_NODE) {
                            break;
                        } else {
                            ogs_error("Invalid session configuration");
                            return OGS_ERROR;
                        }

                        while (ogs_yaml_iter_next(&subnet_iter)) {
                            const char *subnet_key =
                                ogs_yaml_iter_key(&subnet_iter);
                            if (!subnet_key) {
                                ogs_error("Invalid key in session");
                                return OGS_ERROR;
                            }
                            if (!strcmp(subnet_key, "subnet")) {
                                char *v =
                                    (char *)ogs_yaml_iter_value(&subnet_iter);
                                if (!v) {
                                    ogs_error("Cannot read session.subnet");
                                    return OGS_ERROR;
                                }
                                ipstr = (const char *)strsep(&v, "/");
                                if (ipstr) {
                                    mask_or_numbits = (const char *)v;
                                }
                            } else if (!strcmp(subnet_key, "gateway")) {
                                gateway = ogs_yaml_iter_value(&subnet_iter);
                                if (!gateway) {
                                    ogs_error("Cannot read session.gateway");
                                    return OGS_ERROR;
                                }
                            } else if (!strcmp(subnet_key, "apn") ||
                                        !strcmp(subnet_key, "dnn")) {
                                dnn = ogs_yaml_iter_value(&subnet_iter);
                                if (!dnn) {
                                    ogs_error("Cannot read session.%s",
                                            subnet_key);
                                    return OGS_ERROR;
                                }
                            } else if (!strcmp(subnet_key, "dev")) {
                                dev = ogs_yaml_iter_value(&subnet_iter);
                                if (!dev) {
                                    ogs_error("Cannot read session.dev");
                                    return OGS_ERROR;
                                }
                            } else if (!strcmp(subnet_key, "range")) {
                                ogs_yaml_iter_t range_iter;
                                if (ogs_yaml_iter_recurse_values(
                                            &subnet_iter,
                                            &range_iter) != OGS_OK) {
                                    ogs_error("Cannot read session.range");
                                    return OGS_ERROR;
                                }
                                do {
                                    char *v = NULL;

                                    if (ogs_yaml_iter_type(&range_iter) ==
                                            YAML_SEQUENCE_NODE) {
                                        if (!ogs_yaml_iter_next(&range_iter))
                                            break;
                                    }

                                    v = (char *)
                                        ogs_yaml_iter_value(&range_iter);
                                    if (num >=
                                            OGS_ARRAY_SIZE(low)) {
                                        ogs_error("Too many "
                                            "session.range entries "
                                            "(max %zu)",
                                            OGS_ARRAY_SIZE(low));
                                        return OGS_ERROR;
                                    }
                                    low[num] =
                                        (const char *)strsep(&v, "-");
                                    if (low[num] && strlen(low[num]) == 0)
                                        low[num] = NULL;

                                    high[num] = (const char *)v;
                                    if (high[num] && strlen(high[num]) == 0)
                                        high[num] = NULL;

                                    if (low[num] || high[num]) num++;
                                } while (
                                    ogs_yaml_iter_type(&range_iter) ==
                                    YAML_SEQUENCE_NODE);
                            } else
                                ogs_warn("unknown key `%s`", subnet_key);
                        }

                        subnet = ogs_pfcp_subnet_add(
                                ipstr, mask_or_numbits, gateway, dnn, dev);
                        if (!subnet) return OGS_ERROR;

                        subnet->num_of_range = num;
                        for (i = 0; i < subnet->num_of_range; i++) {
                            subnet->range[i].low = low[i];
                            subnet->range[i].high = high[i];
                        }

                    } while (ogs_yaml_iter_type(&subnet_array) ==
                            YAML_SEQUENCE_NODE);
                }
            }
        }
    }

    rv = ogs_pfcp_context_validation(local);
    if (rv != OGS_OK) return rv;

    return OGS_OK;
}

/******************************************************************************
 * ogs_pfcp_node_new()
 *  - Initialize node_id.type to OGS_PFCP_NODE_ID_UNKNOWN
 *  - So the node can later be updated with a real Node ID via
 *    ogs_pfcp_node_merge() once we learn it from PFCP messages.
 ******************************************************************************/
ogs_pfcp_node_t *ogs_pfcp_node_new(ogs_sockaddr_t *config_addr)
{
    int rv;
    ogs_pfcp_node_t *node = NULL;

    ogs_pool_alloc(&ogs_pfcp_node_pool, &node);
    if (!node) {
        ogs_error("No memory: ogs_pool_alloc() failed [%s]",
                ogs_sockaddr_to_string_static(config_addr));
        return NULL;
    }
    memset(node, 0, sizeof(ogs_pfcp_node_t));

    /* Store config_addr, if any */
    node->config_addr = config_addr;

    /* If config_addr is given, copy it immediately into addr_list */
    if (config_addr) {
        rv = ogs_copyaddrinfo(&node->addr_list, config_addr);
        if (rv != OGS_OK) {
            ogs_error("ogs_copyaddrinfo() failed");
            ogs_pool_free(&ogs_pfcp_node_pool, node);
            return NULL;
        }
    }

    /*
     * Initialize node->node_id to UNKNOWN, meaning "no Node ID assigned yet".
     */
    memset(&node->node_id, 0, sizeof(node->node_id));
    node->node_id.type = OGS_PFCP_NODE_ID_UNKNOWN;

    ogs_list_init(&node->local_list);
    ogs_list_init(&node->remote_list);

    return node;
}

void ogs_pfcp_node_free(ogs_pfcp_node_t *node)
{
    ogs_assert(node);

    ogs_pfcp_xact_delete_all(node);

    ogs_freeaddrinfo(node->config_addr);
    ogs_freeaddrinfo(node->addr_list);

    ogs_pool_free(&ogs_pfcp_node_pool, node);
}

/******************************************************************************
 * ogs_pfcp_node_add()
 *  - Create a new PFCP node, then call ogs_pfcp_node_merge() to handle
 *    IPv4/IPv6 or FQDN logic.
 ******************************************************************************/
ogs_pfcp_node_t *ogs_pfcp_node_add(ogs_list_t *list,
    ogs_pfcp_node_id_t *node_id, ogs_sockaddr_t *from)
{
    ogs_pfcp_node_t *node = NULL;

    ogs_assert(list);
    ogs_assert(node_id && from);

    /*
     * We only handle IPv4, IPv6, and FQDN types here. If the incoming
     * node_id has any other type, we treat it as invalid. This ensures
     * we do not merge a node with an unsupported PFCP Node ID.
     */
    if (node_id->type != OGS_PFCP_NODE_ID_IPV4 &&
        node_id->type != OGS_PFCP_NODE_ID_IPV6 &&
        node_id->type != OGS_PFCP_NODE_ID_FQDN) {
        ogs_error("Invalid PFCP Node Type = %d", node_id->type);
        return NULL;
    }

    /* Create node with no config_addr initially */
    node = ogs_pfcp_node_new(NULL);
    if (!node) {
        ogs_error("No memory: ogs_pfcp_node_add() failed node_id:%s from:%s",
                ogs_pfcp_node_id_to_string_static(node_id),
                ogs_sockaddr_to_string_static(from));
        return NULL;
    }

    /* Set node->node_id, reset last_dns_refresh. */
    memcpy(&node->node_id, node_id, sizeof(node->node_id));
    node->last_dns_refresh = 0;

    /* Merge addresses => fill node->addr_list if conditions are met */
    if (ogs_pfcp_node_merge(node, node_id, from) != OGS_OK) {
        ogs_error("ogs_pfcp_node_merge() failed node_id [%s] from [%s]",
                ogs_pfcp_node_id_to_string_static(node_id),
                ogs_sockaddr_to_string_static(from));
        ogs_pool_free(&ogs_pfcp_node_pool, node);
        return NULL;
    }

    ogs_list_add(list, node);

    return node;
}

/******************************************************************************
 * ogs_pfcp_node_find()
 *  - No DNS logic here. Merely finds a node by node_id (if provided) and
 *    checks if 'from' address is in node->addr_list.
 ******************************************************************************/
ogs_pfcp_node_t *ogs_pfcp_node_find(ogs_list_t *list,
    ogs_pfcp_node_id_t *node_id, ogs_sockaddr_t *from)
{
    ogs_pfcp_node_t *cur;

    ogs_assert(list);
    ogs_assert(node_id || from);

    ogs_list_for_each(list, cur) {
        /*
         * If the node currently has a known Node ID (not UNKNOWN)
         * and the caller provided a node_id to match, then compare them.
         * If they do not match, skip this node. This allows config-based nodes
         * (with an UNKNOWN node_id) to be found by IP address alone,
         * while nodes with a definite ID must match the incoming node_id.
         */
        if (cur->node_id.type != OGS_PFCP_NODE_ID_UNKNOWN && node_id) {
            if (!ogs_pfcp_node_id_compare(&cur->node_id, node_id))
                continue;
        }
        if (!from)
            return cur;

        /* Check if 'from' is in cur->addr_list. */
        if (ogs_sockaddr_check_any_match(cur->addr_list, NULL,
                                         from, /* compare_port= */ true)) {
            return cur;
        }
    }

    /* No match found. */
    return NULL;
}

/******************************************************************************
 * ogs_pfcp_node_merge():
 *  - If node_id changes to FQDN, we check last_dns_refresh.
 *    => If 0, do an immediate DNS resolution (first time).
 *    => If >= 300 seconds passed, do a periodic refresh.
 *    => Otherwise, skip.
 *  - If node_id changes to IPv4/IPv6, convert IP addresses immediately.
 *  - Merge the 'from' address into addr_list if provided.
 ******************************************************************************/
int ogs_pfcp_node_merge(ogs_pfcp_node_t *node,
    ogs_pfcp_node_id_t *node_id, ogs_sockaddr_t *from)
{
    ogs_sockaddr_t single;
    ogs_sockaddr_t *tmp_list = NULL;

    ogs_assert(node);
    ogs_assert(node_id || from);

    if (node_id) {
        /*
         * We only handle IPv4, IPv6, and FQDN types here. If the incoming
         * node_id has any other type, we treat it as invalid. This ensures
         * we do not merge a node with an unsupported PFCP Node ID.
         */
        if (node_id->type != OGS_PFCP_NODE_ID_IPV4 &&
            node_id->type != OGS_PFCP_NODE_ID_IPV6 &&
            node_id->type != OGS_PFCP_NODE_ID_FQDN) {
            ogs_error("Invalid PFCP Node Type = %d", node_id->type);
            return OGS_ERROR;
        }

        /* Check if node_id is different from node->node_id. */
        if (!ogs_pfcp_node_id_compare(&node->node_id, node_id)) {
            /* Update the node's ID and reset the refresh timestamp. */
            memcpy(&node->node_id, node_id, sizeof(node->node_id));
            node->last_dns_refresh = 0;
        }

        /* If FQDN, do a DNS lookup (immediate or periodic). */
        if (node->node_id.type == OGS_PFCP_NODE_ID_FQDN) {
/*
 * We perform a DNS resolution if 'last_dns_refresh' is zero, which means
 * this FQDN node has never been resolved yet (first-time resolution), or if
 * at least 300 seconds have passed since the last refresh. Without checking
 * '== 0', a newly created FQDN node might skip resolution if 'now' is less
 * than the 300-second threshold.
 */
            ogs_time_t now = ogs_time_now();

/* For 300-second refresh interval in microseconds. */
#define OGS_PFCP_NODE_DNS_REFRESH_INTERVAL \
    ((ogs_time_t)(300) * OGS_USEC_PER_SEC)
            if (node->last_dns_refresh == 0 ||
                (now - node->last_dns_refresh) >=
                  OGS_PFCP_NODE_DNS_REFRESH_INTERVAL) {

                tmp_list = ogs_pfcp_node_id_to_addrinfo(&node->node_id);
                if (!tmp_list) {
                    ogs_error("DNS resolution failed for FQDN [%s]",
                              node->node_id.fqdn);
                    return OGS_ERROR;
                }

                ogs_freeaddrinfo(node->addr_list);
                node->addr_list = tmp_list;
                node->last_dns_refresh = now;
                node->current_addr = NULL;
                tmp_list = NULL;
            }
        }
        /* If IPv4/IPv6, convert immediately. */
        else if (node->node_id.type == OGS_PFCP_NODE_ID_IPV4 ||
                 node->node_id.type == OGS_PFCP_NODE_ID_IPV6) {
            tmp_list = ogs_pfcp_node_id_to_addrinfo(&node->node_id);
            if (!tmp_list) {
                ogs_error("Failed to convert node ID to address info");
                return OGS_ERROR;
            }
            ogs_merge_addrinfo(&node->addr_list, tmp_list);
            ogs_freeaddrinfo(tmp_list);
            tmp_list = NULL;
        }
        else {
            /* Not IPv4, IPv6, or FQDN => invalid node type. */
            ogs_error("Invalid Node ID type [%d]", node->node_id.type);
            return OGS_ERROR;
        }
    }

    /* Merge 'from' into addr_list if provided. */
    if (from) {
        memcpy(&single, from, sizeof(single));
        single.next = NULL;
        ogs_merge_addrinfo(&node->addr_list, &single);
    }

    return OGS_OK;
}

/* Take the next address of the node in round-robin sequence. */
ogs_sockaddr_t *ogs_pfcp_node_next_addr(ogs_pfcp_node_t *node)
{
    ogs_sockaddr_t *addr = NULL;

    ogs_assert(node);
    ogs_assert(node->addr_list);

    addr = node->current_addr;
    if (!addr)
        addr = node->addr_list;

    /* At the end of the list, NULL starts again from the first address. */
    node->current_addr = addr->next;

    return addr;
}

void ogs_pfcp_node_remove(ogs_list_t *list, ogs_pfcp_node_t *node)
{
    ogs_assert(list);
    ogs_assert(node);

    ogs_list_remove(list, node);
    ogs_pfcp_node_free(node);
}

void ogs_pfcp_node_remove_all(ogs_list_t *list)
{
    ogs_pfcp_node_t *node = NULL, *next_node = NULL;

    ogs_assert(list);

    ogs_list_for_each_safe(list, next_node, node)
        ogs_pfcp_node_remove(list, node);
}

/******************************************************************************
 * Compare two node IDs for equality. Returns true if they match, else false.
 ******************************************************************************/
bool ogs_pfcp_node_id_compare(
        const ogs_pfcp_node_id_t *id1, const ogs_pfcp_node_id_t *id2)
{
    if (id1->type != id2->type)
        return false; /* Types do not match */

    switch (id1->type) {
        case OGS_PFCP_NODE_ID_IPV4:
            if (id1->addr != id2->addr) return false;
            return true;

        case OGS_PFCP_NODE_ID_IPV6:
            if (memcmp(id1->addr6, id2->addr6, OGS_IPV6_LEN) != 0)
                return false;
            return true;

        case OGS_PFCP_NODE_ID_FQDN:
            if (strcmp(id1->fqdn, id2->fqdn) != 0)
                return false;
            return true;

        default:
            ogs_error("Unexpected Node Type [%d]", id1->type);
            ogs_abort();
            return false; /* Unknown types do not match */
    }
}

/*
 * An entry without `interface` or `dnn` matches all interfaces or DNNs, but
 * an entry with the same value is preferred. `interface` is compared first.
 * If two entries are equally good, the first one in the file is used.
 *
 * 'dnn' is NULL if it was not received, since Network Instance is optional.
 * The SMF does not send it for the tunnel to itself. An address for a specific
 * DNN is the last choice then, even if its `interface` is the same. It is not
 * excluded, because all entries may have `dnn`.
 */
static ogs_gtpu_resource_t *find_gtpu_resource_by_interface(ogs_list_t *list,
        const char *dnn, ogs_gtpu_interface_e interface, bool ipv4, bool ipv6)
{
    ogs_gtpu_resource_t *resource = NULL, *best = NULL;
    int score, best_score = -1;

    ogs_assert(list);

    ogs_list_for_each(list, resource) {
        /* IPv4 and IPv6 addresses can be in different entries */
        if (!(ipv4 && resource->info.v4) && !(ipv6 && resource->info.v6))
            continue;

        score = 0;

        if (resource->interface != OGS_GTPU_INTERFACE_ANY) {
            if (resource->interface != interface)
                continue;
            score += 2;
        }

        if (!dnn) {
            /* More than the score of `interface` */
            if (!strlen(resource->dnn))
                score += 4;
        } else if (strlen(resource->dnn)) {
            if (ogs_strcasecmp(resource->dnn, dnn) != 0)
                continue;
            score += 1;
        }

        if (score > best_score) {
            best = resource;
            best_score = score;
        }
    }

    return best;
}

/*
 * Find the gtpu.server entry for a tunnel of the UPF or SGW-U.
 *
 * 'pfcp_interface' and 'interface_type' are the Source Interface of a PDR
 * or the Destination Interface of a FAR. The type is optional, and it is 0
 * (S1-U) if it was not received.
 *
 * Returns NULL if no entry can be used. The caller shall reject the tunnel,
 * because an address of another interface or DNN is on the wrong network.
 */
ogs_gtpu_resource_t *ogs_pfcp_find_gtpu_resource(ogs_list_t *list,
        const char *dnn, ogs_pfcp_interface_t pfcp_interface,
        ogs_pfcp_3gpp_interface_type_t interface_type, bool ipv4, bool ipv6)
{
    ogs_gtpu_resource_t *resource = NULL;

    ogs_assert(list);

    /*
     * N9 is Core in the visited UPF but Access in the home UPF, where only
     * the type is different from N3. N6 has no GTP-U tunnel, so Core is
     * always N9 in the UPF and S5-U in the SGW-U.
     */
    if (pfcp_interface == OGS_PFCP_INTERFACE_CORE ||
        interface_type == OGS_PFCP_3GPP_INTERFACE_TYPE_N9 ||
        interface_type == OGS_PFCP_3GPP_INTERFACE_TYPE_N9_FOR_ROAMING ||
        interface_type == OGS_PFCP_3GPP_INTERFACE_TYPE_N9_FOR_DATA_FORWARDING)
        return find_gtpu_resource_by_interface(
                list, dnn, OGS_GTPU_INTERFACE_N9_S5U, ipv4, ipv6);

    resource = find_gtpu_resource_by_interface(
            list, dnn, OGS_GTPU_INTERFACE_N3_S1U, ipv4, ipv6);

    /*
     * The tunnel to the SMF is neither N3 nor N9. A home UPF may have only
     * an N9 address, so use it for this tunnel as well.
     */
    if (!resource && pfcp_interface == OGS_PFCP_INTERFACE_CP_FUNCTION)
        resource = find_gtpu_resource_by_interface(
                list, dnn, OGS_GTPU_INTERFACE_N9_S5U, ipv4, ipv6);

    return resource;
}

/*
 * GTP-U peer nodes in gtpu_peer_list are created on demand by
 * ogs_pfcp_setup_far_gtpu_node()/ogs_pfcp_setup_pdr_gtpu_node() and
 * shared by all FARs/PDRs carrying the same IP. In the UPF and SGW-U, the
 * local socket shall be the same as well. gnode->gtpu_ref_count
 * counts those FARs/PDRs; when the last one is removed, the peer is
 * removed from gtpu_peer_list and returned to the pool. Without this,
 * a peer whose eNB/gNB was renumbered would occupy a pool entry until
 * the process exits and repeated IP changes would eventually exhaust
 * `global.max.gtp_peer`.
 */
static void gtpu_peer_release(ogs_gtp_node_t *gnode)
{
    ogs_assert(gnode);
    ogs_assert(gnode->gtpu_ref_count > 0);

    if (--gnode->gtpu_ref_count == 0)
        ogs_gtp_node_remove(&ogs_gtp_self()->gtpu_peer_list, gnode);
}

/*
 * A gNB can use a different local address for each DNN. Compare the socket
 * too, or the second DNN would send from the address of the first one.
 */
static ogs_gtp_node_t *gtpu_peer_find(
        ogs_ip_t *ip, ogs_sock_t *sock, ogs_sock_t *sock6)
{
    ogs_gtp_node_t *gnode = NULL;

    ogs_assert(ip);

    ogs_list_for_each(&ogs_gtp_self()->gtpu_peer_list, gnode) {
        if (memcmp(&gnode->ip, ip, sizeof(*ip)) == 0 &&
            (gnode->sock == sock || gnode->sock == sock6))
            return gnode;
    }

    return NULL;
}

int ogs_pfcp_setup_far_gtpu_node(ogs_pfcp_far_t *far)
{
    int rv;
    ogs_ip_t ip;
    ogs_gtp_node_t *gnode = NULL;
    ogs_gtpu_resource_t *resource = NULL;
    ogs_sock_t *sock = NULL, *sock6 = NULL;

    ogs_assert(far);

    ogs_pfcp_outer_header_creation_to_ip(&far->outer_header_creation, &ip);

    /* No Outer Header Creation */
    if (ip.len == 0) return OGS_DONE;

    /*
     * The F-TEID of the opposite direction is allocated by the same rule, so
     * the packets are sent from the address given to the peer. The exception
     * is IPv4 and IPv6 in separate entries, where only the first one is given
     * but the peer may have the other family only.
     */
    resource = ogs_pfcp_find_gtpu_resource(
            &ogs_gtp_self()->gtpu_resource_list,
            far->dnn, far->dst_if, far->dst_if_type, ip.ipv4, ip.ipv6);
    if (!resource) {
        ogs_error("No gtpu.server for FAR-ID[%u] "
                "Destination-Interface[%u] Type[%u] DNN[%s] "
                "IPv4[%d] IPv6[%d]",
                far->id, far->dst_if, far->dst_if_type,
                far->dnn ? far->dnn : "", ip.ipv4, ip.ipv6);
        return OGS_ERROR;
    }
    if (resource->node)
        sock = resource->node->sock;
    if (resource->node6)
        sock6 = resource->node6->sock;

    gnode = gtpu_peer_find(&ip, sock, sock6);
    if (!gnode) {
        gnode = ogs_gtp_node_add_by_ip(
            &ogs_gtp_self()->gtpu_peer_list, &ip, ogs_gtp_self()->gtpu_port);
        if (!gnode) {
            ogs_error("Cannot allocate GTP-U peer "
                    "[FAR-ID:%u TEID:0x%x]",
                    far->id, far->outer_header_creation.teid);
            return OGS_ERROR;
        }

        rv = ogs_gtp_connect(sock, sock6, gnode);
        if (rv != OGS_OK) {
            ogs_error("Cannot connect GTP-U peer "
                    "[FAR-ID:%u TEID:0x%x rv:%d]",
                    far->id, far->outer_header_creation.teid, rv);
            /*
             * ogs_gtp_node_new() zeroes gnode->addr, and only a successful
             * ogs_gtp_connect() fills it in. On failure the node stays in
             * gtpu_peer_list with ogs_sa_family == 0, so the next request
             * carrying the same IP address could find it through
             * gtpu_peer_find(), skip ogs_gtp_connect() entirely
             * and reach ogs_pfcp_far_f_teid_hash_set(), which aborts:
             *
             *   [pfcp] FATAL: Unknown family(0) (../lib/pfcp/context.c)
             *
             * OGS_SETUP_GTP_NODE() has not run yet, so no FAR references
             * this node and removing it here is safe.
             */
            ogs_gtp_node_remove(&ogs_gtp_self()->gtpu_peer_list, gnode);
            return rv;
        }
    }

    /* Update FAR can move to another peer; keep the count per pointer */
    if (far->gnode != gnode) {
        ogs_warn("Set FAR-ID[%u] GTP-U peer [TEID:0x%x]",
                far->id, far->outer_header_creation.teid);
        gnode->gtpu_ref_count++;
        if (far->gnode)
            gtpu_peer_release(far->gnode);
        OGS_SETUP_GTP_NODE(far, gnode);
    }

    return OGS_OK;
}

int ogs_pfcp_setup_pdr_gtpu_node(ogs_pfcp_pdr_t *pdr)
{
    int rv;
    ogs_ip_t ip;
    ogs_gtp_node_t *gnode = NULL;

    ogs_assert(pdr);

    /* No F-TEID */
    if (pdr->f_teid_len == 0) return OGS_DONE;

    rv = ogs_pfcp_f_teid_to_ip(&pdr->f_teid, &ip);
    if (rv != OGS_OK) {
        ogs_error("ogs_pfcp_f_teid_to_ip() failed");
        return rv;
    }

    gnode = ogs_gtp_node_find_by_ip(&ogs_gtp_self()->gtpu_peer_list, &ip);
    if (!gnode) {
        gnode = ogs_gtp_node_add_by_ip(
            &ogs_gtp_self()->gtpu_peer_list, &ip, ogs_gtp_self()->gtpu_port);
        if (!gnode) {
            ogs_error("ogs_gtp_node_add_by_ip() failed");
            return OGS_ERROR;
        }

        rv = ogs_gtp_connect(
                ogs_gtp_self()->gtpu_sock, ogs_gtp_self()->gtpu_sock6, gnode);
        if (rv != OGS_OK) {
            ogs_error("ogs_gtp_connect() failed");
            /* Same rollback as ogs_pfcp_setup_far_gtpu_node() */
            ogs_gtp_node_remove(&ogs_gtp_self()->gtpu_peer_list, gnode);
            return rv;
        }
    }

    /* Update PDR can move to another peer; keep the count per pointer */
    if (pdr->gnode != gnode) {
        gnode->gtpu_ref_count++;
        if (pdr->gnode)
            gtpu_peer_release(pdr->gnode);
        OGS_SETUP_GTP_NODE(pdr, gnode);
    }

    return OGS_OK;
}

void ogs_pfcp_sess_clear(ogs_pfcp_sess_t *sess)
{
    ogs_pfcp_pdr_remove_all(sess);
    ogs_pfcp_far_remove_all(sess);
    ogs_pfcp_urr_remove_all(sess);
    ogs_pfcp_qer_remove_all(sess);
    if (sess->bar) ogs_pfcp_bar_delete(sess->bar);
}

static bool mark_has_id(
        const uint32_t *marked_id, int num_of_marked, uint32_t id)
{
    int i;

    for (i = 0; i < num_of_marked; i++) {
        if (marked_id[i] == id)
            return true;
    }

    return false;
}

/*
 * Record IDs, not object addresses: a freed pool slot may later be reused.
 * This is an inventory for cleanup, not a copy of the rules' contents.
 */
void ogs_pfcp_sess_mark(ogs_pfcp_sess_t *sess, ogs_pfcp_sess_mark_t *mark)
{
    ogs_pfcp_pdr_t *pdr = NULL;
    ogs_pfcp_far_t *far = NULL;
    ogs_pfcp_urr_t *urr = NULL;
    ogs_pfcp_qer_t *qer = NULL;

    ogs_assert(sess);
    ogs_assert(mark);

    memset(mark, 0, sizeof(*mark));

    ogs_list_for_each(&sess->pdr_list, pdr) {
        ogs_assert(mark->num_of_pdr < OGS_ARRAY_SIZE(mark->pdr_id));
        mark->pdr_id[mark->num_of_pdr++] = pdr->id;
    }
    ogs_list_for_each(&sess->far_list, far) {
        ogs_assert(mark->num_of_far < OGS_ARRAY_SIZE(mark->far_id));
        mark->far_id[mark->num_of_far++] = far->id;
    }
    ogs_list_for_each(&sess->urr_list, urr) {
        ogs_assert(mark->num_of_urr < OGS_ARRAY_SIZE(mark->urr_id));
        mark->urr_id[mark->num_of_urr++] = urr->id;
    }
    ogs_list_for_each(&sess->qer_list, qer) {
        ogs_assert(mark->num_of_qer < OGS_ARRAY_SIZE(mark->qer_id));
        mark->qer_id[mark->num_of_qer++] = qer->id;
    }

    mark->has_bar = (sess->bar != NULL);

    ogs_info("Mark rules [PDR:%d FAR:%d URR:%d QER:%d BAR:%d]",
            mark->num_of_pdr, mark->num_of_far,
            mark->num_of_urr, mark->num_of_qer, mark->has_bar);
}

/*
 * Remove rules whose IDs were not present at ogs_pfcp_sess_mark().
 * Modification handlers reject duplicate PDR/FAR/URR/QER Create IDs first,
 * so a marked ID cannot be replaced by a Create in the same request.
 *
 * Delete PDRs before the rules they reference. Existing PDRs cannot acquire
 * new references through Update PDR, and referenced-rule Removes are rejected.
 * Applied Updates and Removes are not restored; retained counts can therefore
 * be smaller than the mark without indicating a cleanup failure.
 * PFCPSMReq-Flags are request-local and must be cleared on surviving FARs.
 * Callers log the SEIDs and the final rule counts around this cleanup.
 */
void ogs_pfcp_sess_clear_since_mark(
        ogs_pfcp_sess_t *sess, const ogs_pfcp_sess_mark_t *mark)
{
    ogs_pfcp_pdr_t *pdr = NULL, *next_pdr = NULL;
    ogs_pfcp_far_t *far = NULL, *next_far = NULL;
    ogs_pfcp_urr_t *urr = NULL, *next_urr = NULL;
    ogs_pfcp_qer_t *qer = NULL, *next_qer = NULL;

    ogs_assert(sess);
    ogs_assert(mark);

    ogs_list_for_each_safe(&sess->pdr_list, next_pdr, pdr) {
        if (!mark_has_id(mark->pdr_id, mark->num_of_pdr, pdr->id)) {
            ogs_error("Rejected modification: remove new PDR-ID[%u]",
                    pdr->id);
            ogs_pfcp_pdr_remove(pdr);
        }
    }
    ogs_list_for_each_safe(&sess->far_list, next_far, far) {
        if (!mark_has_id(mark->far_id, mark->num_of_far, far->id)) {
            ogs_error("Rejected modification: remove new FAR-ID[%u]",
                    far->id);
            ogs_pfcp_far_remove(far);
        } else {
            /*
             * A failed flags pass skips normal End Marker processing.
             * Do not carry that request's flags into the next request.
             */
            if (far->smreq_flags.value)
                ogs_info("Rejected modification: clear FAR-ID[%u] "
                        "request flags[0x%x]",
                        far->id, far->smreq_flags.value);
            far->smreq_flags.value = 0;
        }
    }
    ogs_list_for_each_safe(&sess->urr_list, next_urr, urr) {
        if (!mark_has_id(mark->urr_id, mark->num_of_urr, urr->id)) {
            ogs_error("Rejected modification: remove new URR-ID[%u]",
                    urr->id);
            ogs_pfcp_urr_remove(urr);
        }
    }
    ogs_list_for_each_safe(&sess->qer_list, next_qer, qer) {
        if (!mark_has_id(mark->qer_id, mark->num_of_qer, qer->id)) {
            ogs_error("Rejected modification: remove new QER-ID[%u]",
                    qer->id);
            ogs_pfcp_qer_remove(qer);
        }
    }

    /* An existing BAR may have been replaced; that change is retained. */
    if (!mark->has_bar && sess->bar) {
        ogs_error("Rejected modification: remove new BAR-ID[%u]",
                sess->bar->id);
        ogs_pfcp_bar_delete(sess->bar);
    }
}

static void pdr_log_state(ogs_pfcp_sess_t *sess, const char *reason)
{
    ogs_pfcp_pdr_t *pdr = NULL;

    ogs_assert(sess);
    ogs_assert(reason);

    ogs_error("%s [PDR:%d/%d] [PDR-ID-available:%lld] "
            "[PDR-pool-available:%lld] [PDR-TEID-pool-available:%lld]",
            reason, ogs_list_count(&sess->pdr_list), OGS_MAX_NUM_OF_PDR,
            (long long)sess->pdr_id_pool.avail,
            (long long)ogs_pfcp_pdr_pool.avail,
            (long long)ogs_pfcp_pdr_teid_pool.avail);

    ogs_list_for_each(&sess->pdr_list, pdr) {
        ogs_error("    PDR [id:%u] [teid:0x%x] [src-if:%d] [FAR-id:%u]",
                (unsigned)pdr->id, pdr->teid, pdr->src_if,
                pdr->far ? (unsigned)pdr->far->id : 0);
    }
}

static int precedence_compare(ogs_pfcp_pdr_t *pdr1, ogs_pfcp_pdr_t *pdr2)
{
    if (pdr1->precedence == pdr2->precedence)
        return 0;
    else if (pdr1->precedence < pdr2->precedence)
        return -1;
    else
        return 1;
}

ogs_pfcp_pdr_t *ogs_pfcp_pdr_add(ogs_pfcp_sess_t *sess)
{
    ogs_pfcp_pdr_t *pdr = NULL;

    ogs_assert(sess);

    ogs_pool_alloc(&ogs_pfcp_pdr_pool, &pdr);
    if (pdr == NULL) {
        pdr_log_state(sess, "PDR pool exhausted");
        return NULL;
    }
    memset(pdr, 0, sizeof *pdr);

    pdr->obj.type = OGS_PFCP_OBJ_PDR_TYPE;
    pdr->src_if = OGS_PFCP_INTERFACE_UNKNOWN;

    /* Set TEID */
    ogs_pool_alloc(&ogs_pfcp_pdr_teid_pool, &pdr->teid_node);
    if (pdr->teid_node == NULL) {
        ogs_pool_free(&ogs_pfcp_pdr_pool, pdr);
        pdr_log_state(sess, "PDR TEID pool exhausted");
        return NULL;
    }

    pdr->teid = *(pdr->teid_node);

    /* Set PDR-ID */
    ogs_pool_alloc(&sess->pdr_id_pool, &pdr->id_node);
    if (pdr->id_node == NULL) {
        ogs_pool_free(&ogs_pfcp_pdr_teid_pool, pdr->teid_node);
        ogs_pool_free(&ogs_pfcp_pdr_pool, pdr);
        pdr_log_state(sess, "PDR ID pool exhausted");
        return NULL;
    }

    pdr->id = *(pdr->id_node);
    ogs_assert(pdr->id > 0 && pdr->id <= OGS_MAX_NUM_OF_PDR);

    pdr->sess = sess;
    ogs_list_add(&sess->pdr_list, pdr);

    return pdr;
}

ogs_pfcp_pdr_t *ogs_pfcp_pdr_find(
        ogs_pfcp_sess_t *sess, ogs_pfcp_pdr_id_t id)
{
    ogs_pfcp_pdr_t *pdr = NULL;

    ogs_assert(sess);

    ogs_list_for_each(&sess->pdr_list, pdr)
        if (pdr->id == id) return pdr;

    return NULL;
}

ogs_pfcp_pdr_t *ogs_pfcp_pdr_find_or_add(
        ogs_pfcp_sess_t *sess, ogs_pfcp_pdr_id_t id)
{
    ogs_pfcp_pdr_t *pdr = NULL;

    ogs_assert(sess);

    pdr = ogs_pfcp_pdr_find(sess, id);
    if (!pdr) {
        pdr = ogs_pfcp_pdr_add(sess);
        if (!pdr) {
            ogs_error("ogs_pfcp_pdr_add() failed");
            return NULL;
        }
        pdr->id = id;
    }

    return pdr;
}

int ogs_pfcp_pdr_swap_teid(ogs_pfcp_pdr_t *pdr)
{
    int i = 0;

    ogs_assert(pdr);
    ogs_assert(pdr->f_teid_len > 0);
    ogs_assert(!pdr->f_teid.ch);

    /*
     * Issues #3747, #3574
     *
     * This code validates the F-TEID (Fully encapsulated TEID) information
     * element within a PDR structure before further processing the PFCP
     * message. The validation ensures that the F-TEID is present and
     * within acceptable limits defined by the system.
     */
    if (pdr->f_teid.teid > 0 &&
        pdr->f_teid.teid <= ogs_pfcp_pdr_teid_pool.size) {
        /* PASS OK */
    } else {
        ogs_error("PDR-ID[%d] F-TEID LEN[%d] TEID[0x%x]",
                pdr->id, pdr->f_teid_len, pdr->f_teid.teid);
        return OGS_PFCP_CAUSE_MANDATORY_IE_INCORRECT;
    }

    /* Find out the Array Index for the restored TEID. */
    i = pdr_random_to_index[pdr->f_teid.teid];
    ogs_assert(i < ogs_pfcp_pdr_teid_pool.size);

    ogs_assert(pdr->teid_node);
    /*
     * If SWAP has already done this, it will not try this again.
     * This situation can occur when multiple PDRs are restored
     * with the same TEID.
     */
    if (pdr->f_teid.teid == ogs_pfcp_pdr_teid_pool.array[i]) {
        ogs_pfcp_pdr_teid_pool.array[i] = *(pdr->teid_node);
        *(pdr->teid_node) = pdr->f_teid.teid;
    }

    return OGS_PFCP_CAUSE_REQUEST_ACCEPTED;
}

static void pdr_teid_hash_register(
        ogs_pfcp_object_type_e type, ogs_pfcp_pdr_t *pdr)
{
    void *object = NULL;

    ogs_assert(type == OGS_PFCP_OBJ_PDR_TYPE ||
            type == OGS_PFCP_OBJ_SESS_TYPE);
    ogs_assert(pdr);
    ogs_assert(pdr->sess);
    ogs_assert(!pdr->hash.teid.registered);

    /* Only the registered PDR owns the TEID's entry and removes it. */
    pdr->hash.teid.key = pdr->f_teid.teid;
    pdr->hash.teid.type = type;
    pdr->hash.teid.registered = true;

    object = type == OGS_PFCP_OBJ_PDR_TYPE ?
        (void *)pdr : (void *)pdr->sess;
    ogs_hash_set(self.object_teid_hash,
            &pdr->hash.teid.key, sizeof(pdr->hash.teid.key), object);
    ogs_info("Register local F-TEID[0x%x] [PDR-ID:%u type:%d]",
            pdr->hash.teid.key, pdr->id, type);
}

/*
 * When removing or changing the registered PDR, move a shared TEID
 * to a live PDR so other QFIs can still use the tunnel (#2003).
 */
static void pdr_teid_hash_remove(ogs_pfcp_pdr_t *pdr)
{
    ogs_pfcp_pdr_t *other = NULL;
    ogs_pfcp_object_type_e type;
    uint32_t teid;

    ogs_assert(pdr);
    ogs_assert(pdr->sess);

    if (!pdr->hash.teid.registered)
        /* New PDRs and non-owners of a shared TEID have nothing to remove. */
        return;

    type = pdr->hash.teid.type;
    teid = pdr->hash.teid.key;

    ogs_info("Remove local F-TEID[0x%x] registration [PDR-ID:%u]",
            teid, pdr->id);
    /* NULL removes the entry; it does not leave a NULL-valued lookup. */
    ogs_hash_set(self.object_teid_hash,
            &pdr->hash.teid.key, sizeof(pdr->hash.teid.key), NULL);
    pdr->hash.teid.registered = false;

    ogs_list_for_each(&pdr->sess->pdr_list, other) {
        if (other != pdr && !other->hash.teid.registered &&
                other->f_teid_len &&
                other->f_teid.teid == teid) {
            ogs_warn("Transfer local F-TEID[0x%x] [PDR-ID:%u -> %u]",
                    teid, pdr->id, other->id);
            pdr_teid_hash_register(type, other);
            break;
        }
    }
}

uint8_t ogs_pfcp_object_teid_hash_set(
        ogs_pfcp_object_type_e type, ogs_pfcp_pdr_t *pdr)
{
    ogs_pfcp_object_t *object = NULL;
    ogs_pfcp_sess_t *owner_sess = NULL;

    ogs_assert(type == OGS_PFCP_OBJ_PDR_TYPE ||
            type == OGS_PFCP_OBJ_SESS_TYPE);
    ogs_assert(pdr);
    ogs_assert(pdr->sess);

    if (ogs_pfcp_self()->up_function_features.ftup && pdr->f_teid.ch) {

        ogs_pfcp_pdr_t *choosed_pdr = NULL;

        if (pdr->f_teid.chid) {
            choosed_pdr = ogs_pfcp_pdr_find_by_choose_id(
                    pdr->sess, pdr->f_teid.choose_id);
            if (!choosed_pdr) {
                pdr->chid = true;
                pdr->choose_id = pdr->f_teid.choose_id;
            }
        }

        if (choosed_pdr) {
            pdr->f_teid_len = choosed_pdr->f_teid_len;
            memcpy(&pdr->f_teid, &choosed_pdr->f_teid, pdr->f_teid_len);

        } else {
            ogs_gtpu_resource_t *resource = NULL;
            resource = ogs_pfcp_find_gtpu_resource(
                    &ogs_gtp_self()->gtpu_resource_list,
                    pdr->dnn, pdr->src_if, pdr->src_if_type,
                    pdr->f_teid.ipv4, pdr->f_teid.ipv6);
            if (!resource) {
                ogs_error("No gtpu.server for PDR-ID[%u] "
                        "Source-Interface[%u] Type[%u] DNN[%s] "
                        "IPv4[%d] IPv6[%d]",
                        pdr->id, pdr->src_if, pdr->src_if_type,
                        pdr->dnn ? pdr->dnn : "",
                        pdr->f_teid.ipv4, pdr->f_teid.ipv6);
                return OGS_PFCP_CAUSE_REQUEST_REJECTED;
            }
            if (OGS_OK != ogs_pfcp_user_plane_ip_resource_info_to_f_teid(
                    &resource->info, &pdr->f_teid, &pdr->f_teid_len)) {
                ogs_error("user_plane_ip_resource_info_to_f_teid() "
                        "failed in CH path");
                return OGS_PFCP_CAUSE_REQUEST_REJECTED;
            }
            if (resource->info.teidri)
                pdr->f_teid.teid = OGS_PFCP_GTPU_INDEX_TO_TEID(
                        pdr->teid, resource->info.teidri,
                        resource->info.teid_range);
            else
                pdr->f_teid.teid = pdr->teid;
        }
    }

    /*
     * Validate the new TEID before removing the old registration. A rejected
     * Update can then restore its fields while its old lookup remains valid.
     * Same-session sharing is allowed; another session's entry is untouched.
     */
    object = ogs_pfcp_object_find_by_teid(pdr->f_teid.teid);
    if (object) {
        switch (object->type) {
        case OGS_PFCP_OBJ_PDR_TYPE:
            owner_sess = ((ogs_pfcp_pdr_t *)object)->sess;
            break;
        case OGS_PFCP_OBJ_SESS_TYPE:
            owner_sess = (ogs_pfcp_sess_t *)object;
            break;
        default:
            ogs_fatal("Unknown type [%d]", object->type);
            ogs_assert_if_reached();
        }

        if (owner_sess != pdr->sess) {
            ogs_error("Reject PDR-ID[%u] F-TEID[0x%x]: "
                    "registered by another session",
                    pdr->id, pdr->f_teid.teid);
            return OGS_PFCP_CAUSE_REQUEST_REJECTED;
        }

        ogs_assert(object->type == type);
    }

    if (pdr->hash.teid.registered &&
            pdr->hash.teid.key == pdr->f_teid.teid)
        return OGS_PFCP_CAUSE_REQUEST_ACCEPTED;

    pdr_teid_hash_remove(pdr);

    /* A same-session PDR already owns this shared TEID. */
    if (!object)
        pdr_teid_hash_register(type, pdr);

    return OGS_PFCP_CAUSE_REQUEST_ACCEPTED;
}

ogs_pfcp_object_t *ogs_pfcp_object_find_by_teid(uint32_t teid)
{
    return (ogs_pfcp_object_t *)ogs_hash_get(
            self.object_teid_hash, &teid, sizeof(teid));
}

ogs_pfcp_pdr_t *ogs_pfcp_pdr_find_by_choose_id(
        ogs_pfcp_sess_t *sess, uint8_t choose_id)
{
    ogs_pfcp_pdr_t *pdr = NULL;

    ogs_assert(sess);

    ogs_list_for_each(&sess->pdr_list, pdr)
        if (pdr->chid == true && pdr->choose_id == choose_id)
            return pdr;

    return NULL;
}

void ogs_pfcp_pdr_reorder_by_precedence(
        ogs_pfcp_pdr_t *pdr, ogs_pfcp_precedence_t precedence)
{
    ogs_pfcp_sess_t *sess = NULL;

    ogs_assert(pdr);
    sess = pdr->sess;
    ogs_assert(sess);

    ogs_list_remove(&sess->pdr_list, pdr);

    pdr->precedence = precedence;
    ogs_list_insert_sorted(&sess->pdr_list, pdr, precedence_compare);
}

void ogs_pfcp_pdr_associate_far(ogs_pfcp_pdr_t *pdr, ogs_pfcp_far_t *far)
{
    ogs_assert(pdr);
    ogs_assert(far);

    pdr->far = far;
}
void ogs_pfcp_pdr_associate_urr(ogs_pfcp_pdr_t *pdr, ogs_pfcp_urr_t *urr)
{
    ogs_assert(pdr);
    ogs_assert(urr);
    ogs_assert(pdr->num_of_urr < OGS_ARRAY_SIZE(pdr->urr));
    int i;

    /* Avoid storing duplicate pointers */
    for (i = 0; i < pdr->num_of_urr; i++) {
        if (pdr->urr[i]->id == urr->id)
            return;
    }

    pdr->urr[pdr->num_of_urr++] = urr;
}
void ogs_pfcp_pdr_associate_qer(ogs_pfcp_pdr_t *pdr, ogs_pfcp_qer_t *qer)
{
    ogs_assert(pdr);
    ogs_assert(qer);

    pdr->qer = qer;
}

/* The URRs stay in the session. Other PDRs may still use them. */
void ogs_pfcp_pdr_deassociate_all_urrs(ogs_pfcp_pdr_t *pdr)
{
    int i;

    ogs_assert(pdr);

    for (i = 0; i < pdr->num_of_urr; i++)
        pdr->urr[i] = NULL;
    pdr->num_of_urr = 0;
}

/* The QER stays in the session. Other PDRs may still use it. */
void ogs_pfcp_pdr_deassociate_qer(ogs_pfcp_pdr_t *pdr)
{
    ogs_assert(pdr);

    pdr->qer = NULL;
}

void ogs_pfcp_pdr_remove(ogs_pfcp_pdr_t *pdr)
{
    int i;

    ogs_assert(pdr);
    ogs_assert(pdr->sess);

    pdr_teid_hash_remove(pdr);

    ogs_list_remove(&pdr->sess->pdr_list, pdr);

    ogs_pfcp_rule_remove_all(pdr);

    if (pdr->gnode) {
        gtpu_peer_release(pdr->gnode);
        pdr->gnode = NULL;
    }

    if (pdr->dnn)
        ogs_free(pdr->dnn);

    if (pdr->id_node)
        ogs_pool_free(&pdr->sess->pdr_id_pool, pdr->id_node);

    if (pdr->ipv4_framed_routes) {
        for (i = 0; i < OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI; i++) {
            if (!pdr->ipv4_framed_routes[i])
                break;
            ogs_free(pdr->ipv4_framed_routes[i]);
        }
        ogs_free(pdr->ipv4_framed_routes);
    }

    if (pdr->ipv6_framed_routes) {
        for (i = 0; i < OGS_MAX_NUM_OF_FRAMED_ROUTES_IN_PDI; i++) {
            if (!pdr->ipv6_framed_routes[i])
                break;
            ogs_free(pdr->ipv6_framed_routes[i]);
        }
        ogs_free(pdr->ipv6_framed_routes);
    }

    ogs_pool_free(&ogs_pfcp_pdr_teid_pool, pdr->teid_node);
    ogs_pool_free(&ogs_pfcp_pdr_pool, pdr);
}

void ogs_pfcp_pdr_remove_all(ogs_pfcp_sess_t *sess)
{
    ogs_pfcp_pdr_t *pdr = NULL, *next_pdr = NULL;

    ogs_assert(sess);
    ogs_list_for_each_safe(&sess->pdr_list, next_pdr, pdr)
        ogs_pfcp_pdr_remove(pdr);
}

ogs_pfcp_far_t *ogs_pfcp_far_add(ogs_pfcp_sess_t *sess)
{
    ogs_pfcp_far_t *far = NULL;

    ogs_assert(sess);

    ogs_pool_alloc(&ogs_pfcp_far_pool, &far);
    if (far == NULL) {
        ogs_error("far_pool() failed");
        return NULL;
    }
    memset(far, 0, sizeof *far);

    ogs_pool_alloc(&sess->far_id_pool, &far->id_node);
    if (far->id_node == NULL) {
        ogs_error("far_id_pool() failed");
        ogs_pool_free(&ogs_pfcp_far_pool, far);
        return NULL;
    }

    far->id = *(far->id_node);
    ogs_assert(far->id > 0 && far->id <= OGS_MAX_NUM_OF_FAR);

    far->dst_if = OGS_PFCP_INTERFACE_UNKNOWN;

    far->sess = sess;
    ogs_list_add(&sess->far_list, far);

    return far;
}

ogs_pfcp_far_t *ogs_pfcp_far_find(
        ogs_pfcp_sess_t *sess, ogs_pfcp_far_id_t id)
{
    ogs_pfcp_far_t *far = NULL;

    ogs_assert(sess);

    ogs_list_for_each(&sess->far_list, far)
        if (far->id == id) return far;

    return NULL;
}

ogs_pfcp_far_t *ogs_pfcp_far_find_or_add(
        ogs_pfcp_sess_t *sess, ogs_pfcp_far_id_t id)
{
    ogs_pfcp_far_t *far = NULL;

    ogs_assert(sess);

    far = ogs_pfcp_far_find(sess, id);
    if (!far) {
        far = ogs_pfcp_far_add(sess);
        if (!far) {
            ogs_error("ogs_pfcp_far_add() failed");
            return NULL;
        }
        far->id = id;
    }

    return far;
}

static int far_f_teid_hash_key(
        ogs_pfcp_far_t *far, ogs_pfcp_far_hash_f_teid_t *key)
{
    int len;
    int family;
    ogs_gtp_node_t *gnode = NULL;
    ogs_sockaddr_t *addr = NULL;

    ogs_assert(far);
    ogs_assert(key);

    gnode = far->gnode;
    ogs_assert(gnode);
    addr = &gnode->addr;

    memset(key, 0, sizeof(*key));
    key->teid = far->outer_header_creation.teid;
    len = sizeof(key->teid);

    family = addr->ogs_sa_family;
    switch (family) {
    case AF_INET:
        memcpy(key->addr, &addr->sin.sin_addr, OGS_IPV4_LEN);
        len += OGS_IPV4_LEN;
        break;
    case AF_INET6:
        memcpy(key->addr, &addr->sin6.sin6_addr, OGS_IPV6_LEN);
        len += OGS_IPV6_LEN;
        break;
    default:
        ogs_fatal("Unknown family(%d) [FAR-ID:%u TEID:0x%x]",
                family, far->id, far->outer_header_creation.teid);
        ogs_abort();
    }

    return len;
}

void ogs_pfcp_far_f_teid_hash_set(ogs_pfcp_far_t *far)
{
    ogs_pfcp_far_hash_f_teid_t key;
    int len;

    ogs_assert(far);

    len = far_f_teid_hash_key(far, &key);
    if (far->hash.f_teid.len == len &&
            memcmp(&far->hash.f_teid.key, &key, len) == 0)
        return;

    /*
     * len is nonzero only for the FAR that registered the entry. Remove its
     * old key before testing the new one: a collision must not leave Error
     * Indications for the old tunnel pointing to an already updated FAR.
     */
    if (far->hash.f_teid.len) {
        ogs_hash_set(self.far_f_teid_hash,
                &far->hash.f_teid.key, far->hash.f_teid.len, NULL);
        far->hash.f_teid.len = 0;
    }

    /*
     * QoS flows may share a remote tunnel. This lookup is only for Error
     * Indications, so keep the first FAR without rejecting the request.
     * The final GTP node pass repeats this check on every accepted
     * modification, so this is expected for each additional QoS flow.
     */
    if (ogs_hash_get_or_set(self.far_f_teid_hash, &key, len, far) != far)
        return;

    /* Keep the registered key to remove the entry later. */
    memcpy(&far->hash.f_teid.key, &key, len);
    far->hash.f_teid.len = len;
    ogs_info("Register Error Indication F-TEID[0x%x] [FAR-ID:%u]",
            key.teid, far->id);
}

ogs_pfcp_far_t *ogs_pfcp_far_find_by_gtpu_error_indication(ogs_pkbuf_t *pkbuf)
{
    ogs_pfcp_far_hash_f_teid_t hashkey;
    int hashkey_len;

    uint32_t teid;
    uint16_t len;
    unsigned char *p = NULL;

    ogs_assert(pkbuf);

    p = pkbuf->data;
    ogs_assert(p);

    /* TEID Data I (5 octets) + GTP-U Peer Address Type and Length (3 octets) */
    if (pkbuf->len < 8) {
        ogs_error("Error Indication too short [%d]", pkbuf->len);
        return NULL;
    }

    /*
     * 8.3 Tunnel Endpoint Identifier Data I
     *
     * Octet 1 : Type = 16 (Decimal)
     * Octet 2-5 : Tunnel Endpoint Identitifer Data I
     */
    if (*p != 16) {
        ogs_error("Unknown Type [%d]", *p);
        return NULL;
    }
    p += 1;

    memcpy(&teid, p, 4);
    teid = be32toh(teid);
    p += 4;

    /*
     * 8.4 GTP-U Peer Address
     *
     * Octet 1 : Type = 133 (Decimal)
     * Octet 2-3 : Length
     * Octet 4-n : IPv4 or IPv6 Address
     */
    if (*p != 133) {
        ogs_error("Unknown Type [%d]", *p);
        return NULL;
    }
    p += 1;

    memcpy(&len, p, 2);
    len = be16toh(len);
    p += 2;

    if (len == OGS_IPV4_LEN) {
    } else if (len == OGS_IPV6_LEN) {
    } else {
        ogs_error("Invalid Length [%d]", len);
        return NULL;
    }

    if (pkbuf->len < 8 + len) {
        ogs_error("Truncated GTP-U Peer Address [%d:%d]", pkbuf->len, len);
        return NULL;
    }

    hashkey.teid = teid;
    memcpy(hashkey.addr, p, len);
    hashkey_len = 4 + len;

    return (ogs_pfcp_far_t *)ogs_hash_get(
            self.far_f_teid_hash, &hashkey, hashkey_len);
}

ogs_pfcp_far_t *ogs_pfcp_far_find_by_pfcp_session_report(
        ogs_pfcp_sess_t *sess,
        ogs_pfcp_tlv_error_indication_report_t *error_indication_report)
{
    ogs_pfcp_far_t *far = NULL;
    ogs_pfcp_f_teid_t *remote_f_teid = NULL;

    uint32_t teid;
    char buf[OGS_ADDRSTRLEN];

    ogs_assert(sess);
    ogs_assert(error_indication_report);

    if (error_indication_report->presence == 0) {
        ogs_error("No Error Indication Report");
        return NULL;
    }

    if (error_indication_report->remote_f_teid.presence == 0) {
        ogs_error("No Remote F-TEID");
        return NULL;
    }

    remote_f_teid = error_indication_report->remote_f_teid.data;
    ogs_assert(remote_f_teid);

    /* Flags (1 octet) and TEID (4 octets) must be present */
    if (error_indication_report->remote_f_teid.len < 5) {
        ogs_error("Invalid Remote F-TEID length [%d]",
                error_indication_report->remote_f_teid.len);
        return NULL;
    }

    if (remote_f_teid->ipv4 && remote_f_teid->ipv6) {
        ogs_error("User plane should not set both IPv4 and IPv6");
        return NULL;
    }
    if (!remote_f_teid->ipv4 && !remote_f_teid->ipv6) {
        ogs_error("No IPv4 and IPv6");
        return NULL;
    }
    if (error_indication_report->remote_f_teid.len <
            5 + (remote_f_teid->ipv4 ? OGS_IPV4_LEN : OGS_IPV6_LEN)) {
        ogs_error("Remote F-TEID too short for its address [%d]",
                error_indication_report->remote_f_teid.len);
        return NULL;
    }

    /*
     * TS 29.244 5.10 identifies the affected tunnel by its Remote F-TEID.
     * GTP-U peers at different addresses may allocate the same TEID.
     */
    teid = be32toh(remote_f_teid->teid);
    ogs_list_for_each(&sess->far_list, far) {
        ogs_pfcp_outer_header_creation_t *outer = &far->outer_header_creation;
        ogs_ip_t peer_ip;

        if (teid != outer->teid)
            continue;

        ogs_pfcp_outer_header_creation_to_ip(outer, &peer_ip);
        if (remote_f_teid->ipv4 && outer->gtpu4 &&
                remote_f_teid->addr == peer_ip.addr)
            return far;
        if (remote_f_teid->ipv6 && outer->gtpu6 &&
                memcmp(remote_f_teid->addr6, peer_ip.addr6, OGS_IPV6_LEN) == 0)
            return far;
    }

    ogs_error("Cannot find FAR for Remote F-TEID [TEID:0x%x,ADDR:%s]",
            teid, remote_f_teid->ipv4 ?
                OGS_INET_NTOP(&remote_f_teid->addr, buf) :
                OGS_INET6_NTOP(remote_f_teid->addr6, buf));

    return NULL;
}

void ogs_pfcp_far_teid_hash_set(ogs_pfcp_far_t *far)
{
    ogs_assert(far);

    if (far->hash.teid.len)
        ogs_hash_set(self.far_teid_hash,
                &far->hash.teid.key, far->hash.teid.len, NULL);

    far->hash.teid.key = far->outer_header_creation.teid;
    far->hash.teid.len = sizeof(far->hash.teid.key);

    ogs_hash_set(self.far_teid_hash,
            &far->hash.teid.key, far->hash.teid.len, far);
}

ogs_pfcp_far_t *ogs_pfcp_far_find_by_teid(uint32_t teid)
{
    return (ogs_pfcp_far_t *)ogs_hash_get(
            self.far_teid_hash, &teid, sizeof(teid));
}

void ogs_pfcp_far_remove(ogs_pfcp_far_t *far)
{
    int i;
    ogs_pfcp_sess_t *sess = NULL;

    ogs_assert(far);
    sess = far->sess;
    ogs_assert(sess);

    ogs_list_remove(&sess->far_list, far);

    if (far->hash.teid.len)
        ogs_hash_set(self.far_teid_hash,
                &far->hash.teid.key, far->hash.teid.len, NULL);

    /*
     * Unlike the PDR data-path lookup, this Error Indication mapping ends
     * with its registered FAR. Unregistered sharers have len == 0, so their
     * removal cannot erase another FAR's entry. There is no FAR handoff.
     */
    if (far->hash.f_teid.len) {
        ogs_info("Remove Error Indication F-TEID[0x%x] "
                "[FAR-ID:%u]", far->hash.f_teid.key.teid, far->id);
        ogs_hash_set(self.far_f_teid_hash,
                &far->hash.f_teid.key, far->hash.f_teid.len, NULL);
    }

    if (far->gnode) {
        gtpu_peer_release(far->gnode);
        far->gnode = NULL;
    }

    if (far->dnn)
        ogs_free(far->dnn);

    for (i = 0; i < far->num_of_buffered_gtpu; i++)
        ogs_pkbuf_free(far->buffered_gtpu[i]);

    if (far->id_node)
        ogs_pool_free(&far->sess->far_id_pool, far->id_node);

    ogs_pool_free(&ogs_pfcp_far_pool, far);
}

void ogs_pfcp_far_remove_all(ogs_pfcp_sess_t *sess)
{
    ogs_pfcp_far_t *far = NULL, *next_far = NULL;

    ogs_assert(sess);

    ogs_list_for_each_safe(&sess->far_list, next_far, far)
        ogs_pfcp_far_remove(far);
}

ogs_pfcp_urr_t *ogs_pfcp_urr_add(ogs_pfcp_sess_t *sess)
{
    ogs_pfcp_urr_t *urr = NULL;

    ogs_assert(sess);

    ogs_pool_alloc(&ogs_pfcp_urr_pool, &urr);
    if (urr == NULL) {
        ogs_error("urr_pool() failed");
        return NULL;
    }
    memset(urr, 0, sizeof *urr);

    ogs_pool_alloc(&sess->urr_id_pool, &urr->id_node);
    if (urr->id_node == NULL) {
        ogs_error("urr_id_pool() failed");
        ogs_pool_free(&ogs_pfcp_urr_pool, urr);
        return NULL;
    }

    urr->id = *(urr->id_node);
    ogs_assert(urr->id > 0 && urr->id <= OGS_MAX_NUM_OF_URR);

    urr->sess = sess;
    ogs_list_add(&sess->urr_list, urr);

    return urr;
}

ogs_pfcp_urr_t *ogs_pfcp_urr_find(
        ogs_pfcp_sess_t *sess, ogs_pfcp_urr_id_t id)
{
    ogs_pfcp_urr_t *urr = NULL;

    ogs_assert(sess);

    ogs_list_for_each(&sess->urr_list, urr)
        if (urr->id == id) return urr;

    return NULL;
}

ogs_pfcp_urr_t *ogs_pfcp_urr_find_or_add(
        ogs_pfcp_sess_t *sess, ogs_pfcp_urr_id_t id)
{
    ogs_pfcp_urr_t *urr = NULL;

    ogs_assert(sess);

    urr = ogs_pfcp_urr_find(sess, id);
    if (!urr) {
        urr = ogs_pfcp_urr_add(sess);
        if (!urr) {
            ogs_error("ogs_pfcp_urr_add() failed");
            return NULL;
        }
        urr->id = id;
    }

    return urr;
}

void ogs_pfcp_urr_remove(ogs_pfcp_urr_t *urr)
{
    ogs_pfcp_sess_t *sess = NULL;

    ogs_assert(urr);
    sess = urr->sess;
    ogs_assert(sess);

    ogs_list_remove(&sess->urr_list, urr);

    if (urr->id_node)
        ogs_pool_free(&urr->sess->urr_id_pool, urr->id_node);

    ogs_pool_free(&ogs_pfcp_urr_pool, urr);
}

void ogs_pfcp_urr_remove_all(ogs_pfcp_sess_t *sess)
{
    ogs_pfcp_urr_t *urr = NULL, *next_urr = NULL;

    ogs_assert(sess);

    ogs_list_for_each_safe(&sess->urr_list, next_urr, urr)
        ogs_pfcp_urr_remove(urr);
}

ogs_pfcp_qer_t *ogs_pfcp_qer_add(ogs_pfcp_sess_t *sess)
{
    ogs_pfcp_qer_t *qer = NULL;

    ogs_assert(sess);

    ogs_pool_alloc(&ogs_pfcp_qer_pool, &qer);
    if (qer == NULL) {
        ogs_error("qer_pool() failed");
        return NULL;
    }
    memset(qer, 0, sizeof *qer);

    ogs_pool_alloc(&sess->qer_id_pool, &qer->id_node);
    if (qer->id_node == NULL) {
        ogs_error("qer_id_pool() failed");
        ogs_pool_free(&ogs_pfcp_qer_pool, qer);
        return NULL;
    }

    qer->id = *(qer->id_node);
    ogs_assert(qer->id > 0 && qer->id <= OGS_MAX_NUM_OF_QER);

    qer->sess = sess;
    ogs_list_add(&sess->qer_list, qer);

    return qer;
}

ogs_pfcp_qer_t *ogs_pfcp_qer_find(
        ogs_pfcp_sess_t *sess, ogs_pfcp_qer_id_t id)
{
    ogs_pfcp_qer_t *qer = NULL;

    ogs_assert(sess);

    ogs_list_for_each(&sess->qer_list, qer)
        if (qer->id == id) return qer;

    return NULL;
}

ogs_pfcp_qer_t *ogs_pfcp_qer_find_or_add(
        ogs_pfcp_sess_t *sess, ogs_pfcp_qer_id_t id)
{
    ogs_pfcp_qer_t *qer = NULL;

    ogs_assert(sess);

    qer = ogs_pfcp_qer_find(sess, id);
    if (!qer) {
        qer = ogs_pfcp_qer_add(sess);
        if (!qer) {
            ogs_error("ogs_pfcp_qer_add() failed");
            return NULL;
        }
        qer->id = id;
    }

    return qer;
}

void ogs_pfcp_qer_remove(ogs_pfcp_qer_t *qer)
{
    ogs_pfcp_sess_t *sess = NULL;

    ogs_assert(qer);
    sess = qer->sess;
    ogs_assert(sess);

    ogs_list_remove(&sess->qer_list, qer);

    if (qer->id_node)
        ogs_pool_free(&qer->sess->qer_id_pool, qer->id_node);

    ogs_pool_free(&ogs_pfcp_qer_pool, qer);
}

void ogs_pfcp_qer_remove_all(ogs_pfcp_sess_t *sess)
{
    ogs_pfcp_qer_t *qer = NULL, *next_qer = NULL;

    ogs_assert(sess);

    ogs_list_for_each_safe(&sess->qer_list, next_qer, qer)
        ogs_pfcp_qer_remove(qer);
}

ogs_pfcp_bar_t *ogs_pfcp_bar_new(ogs_pfcp_sess_t *sess)
{
    ogs_pfcp_bar_t *bar = NULL;

    ogs_assert(sess);
    ogs_assert(sess->bar == NULL); /* Only One BAR is supported */

    ogs_pool_alloc(&ogs_pfcp_bar_pool, &bar);
    ogs_assert(bar);
    memset(bar, 0, sizeof *bar);

    ogs_pool_alloc(&sess->bar_id_pool, &bar->id_node);
    ogs_assert(bar->id_node);

    bar->id = *(bar->id_node);
    ogs_assert(bar->id > 0 && bar->id <= OGS_MAX_NUM_OF_BAR);

    bar->sess = sess;
    sess->bar = bar;

    return bar;
}

void ogs_pfcp_bar_delete(ogs_pfcp_bar_t *bar)
{
    ogs_pfcp_sess_t *sess = NULL;

    ogs_assert(bar);
    sess = bar->sess;
    ogs_assert(sess);

    if (bar->id_node)
        ogs_pool_free(&bar->sess->bar_id_pool, bar->id_node);

    bar->sess = NULL;
    sess->bar = NULL;

    ogs_pool_free(&ogs_pfcp_bar_pool, bar);
}

ogs_pfcp_rule_t *ogs_pfcp_rule_add(ogs_pfcp_pdr_t *pdr)
{
    ogs_pfcp_rule_t *rule = NULL;

    ogs_assert(pdr);

    ogs_pool_alloc(&ogs_pfcp_rule_pool, &rule);
    ogs_assert(rule);
    memset(rule, 0, sizeof *rule);

    rule->pdr = pdr;
    ogs_list_add(&pdr->rule_list, rule);

    return rule;
}

ogs_pfcp_rule_t *ogs_pfcp_rule_find_by_sdf_filter_id(
        ogs_pfcp_sess_t *sess, uint32_t sdf_filter_id)
{
    ogs_pfcp_pdr_t *pdr = NULL;
    ogs_pfcp_rule_t *rule = NULL;

    ogs_assert(sess);

    ogs_list_for_each(&sess->pdr_list, pdr) {
        ogs_list_for_each(&pdr->rule_list, rule) {
            if (rule->bid && rule->sdf_filter_id == sdf_filter_id)
                return rule;
        }
    }

    return NULL;
}

void ogs_pfcp_rule_remove(ogs_pfcp_rule_t *rule)
{
    ogs_pfcp_pdr_t *pdr = NULL;

    ogs_assert(rule);
    pdr = rule->pdr;
    ogs_assert(pdr);

    ogs_list_remove(&pdr->rule_list, rule);
    ogs_pool_free(&ogs_pfcp_rule_pool, rule);
}

void ogs_pfcp_rule_remove_all(ogs_pfcp_pdr_t *pdr)
{
    ogs_pfcp_rule_t *rule = NULL, *next_rule = NULL;

    ogs_assert(pdr);

    ogs_list_for_each_safe(&pdr->rule_list, next_rule, rule)
        ogs_pfcp_rule_remove(rule);
}

int ogs_pfcp_ue_pool_generate(void)
{
    int i, rv;
    ogs_pfcp_subnet_t *subnet = NULL;

    ogs_list_for_each(&self.subnet_list, subnet) {
        int maxbytes = 0;
        int lastindex = 0;
        uint32_t start[4], end[4], broadcast[4];
        int rangeindex, num_of_range;
        int poolindex;
        int inc;

        if (subnet->family == AF_INET) {
            maxbytes = 4;
            lastindex = 0;
        } else if (subnet->family == AF_INET6) {
            maxbytes = 8; /* Default Prefixlen 64bits */
            lastindex = 1;
        } else {
            /* subnet->family might be AF_UNSPEC. So, skip it */
            continue;
        }

        for (i = 0; i < 4; i++) {
            broadcast[i] = subnet->sub.sub[i] + ~subnet->sub.mask[i];
        }

        num_of_range = subnet->num_of_range;
        if (!num_of_range) num_of_range = 1;

        poolindex = 0;
        for (rangeindex = 0; rangeindex < num_of_range; rangeindex++) {

            if (subnet->num_of_range &&
                subnet->range[rangeindex].low) {
                ogs_ipsubnet_t low;
                rv = ogs_ipsubnet(&low, subnet->range[rangeindex].low, NULL);
                ogs_assert(rv == OGS_OK);
                memcpy(start, low.sub, maxbytes);
            } else {
                memcpy(start, subnet->sub.sub, maxbytes);
            }

            if (subnet->num_of_range &&
                subnet->range[rangeindex].high) {
                ogs_ipsubnet_t high;
                rv = ogs_ipsubnet(&high, subnet->range[rangeindex].high, NULL);
                ogs_assert(rv == OGS_OK);
                high.sub[lastindex] += htobe32(1);
                memcpy(end, high.sub, maxbytes);
            } else {
                memcpy(end, broadcast, maxbytes);
            }

            inc = 0;
            while(poolindex < ogs_runtime()->pool.sess) {
                ogs_pfcp_ue_ip_t *ue_ip = NULL;

                ue_ip = &subnet->pool.array[poolindex];
                ogs_assert(ue_ip);
                memset(ue_ip, 0, sizeof *ue_ip);
                ue_ip->subnet = subnet;

                memcpy(ue_ip->addr, start, maxbytes);
                ue_ip->addr[lastindex] += htobe32(inc);
                inc++;

                if (memcmp(ue_ip->addr, end, maxbytes) == 0)
                    break;

                /* Exclude Network Address */
                if (memcmp(ue_ip->addr, subnet->sub.sub, maxbytes) == 0)
                    continue;

                /* Exclude TUN IP Address */
                if (memcmp(ue_ip->addr, subnet->gw.sub, maxbytes) == 0)
                    continue;

                /* Allocate Full IPv6 Address */
                if (lastindex == 1)
                    ue_ip->addr[3] += htobe32(inc);

                ogs_trace("[%d] - %x:%x:%x:%x",
                        poolindex,
                        ue_ip->addr[0], ue_ip->addr[1],
                        ue_ip->addr[2], ue_ip->addr[3]);

                poolindex++;
            }
        }
        subnet->pool.size = subnet->pool.avail = poolindex;
    }

    return OGS_OK;
}

ogs_pfcp_ue_ip_t *ogs_pfcp_ue_ip_alloc(
        uint8_t *cause_value, int family, const char *dnn, uint8_t *addr)
{
    ogs_pfcp_subnet_t *subnet = NULL;
    ogs_pfcp_ue_ip_t *ue_ip = NULL;

    uint8_t zero[16];
    size_t maxbytes = 0;

    memset(zero, 0, sizeof zero);
    if (family == AF_INET) {
        maxbytes = 4;
    } else if (family == AF_INET6) {
        maxbytes = 16;
    } else {
        ogs_error("Invalid family[%d]", family);
        ogs_assert_if_reached();
        return NULL;
    }

    if (dnn)
        subnet = ogs_pfcp_find_subnet_by_dnn(family, dnn);
    else
        subnet = ogs_pfcp_find_subnet(family);

    if (subnet == NULL) {
        ogs_error("All IP addresses in all subnets are occupied");
        *cause_value = OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE;
        return NULL;
    }

    /* if assigning a static IP, do so. If not, assign dynamically! */
    if (memcmp(addr, zero, maxbytes) != 0) {
        ue_ip = ogs_calloc(1, sizeof(ogs_pfcp_ue_ip_t));
        if (!ue_ip) {
            ogs_error("All dynamic addresses are occupied");
            *cause_value = OGS_PFCP_CAUSE_ALL_DYNAMIC_ADDRESS_ARE_OCCUPIED;
            return NULL;
        }

        ue_ip->subnet = subnet;
        ue_ip->static_ip = true;
        memcpy(ue_ip->addr, addr, maxbytes);
    } else {
        ogs_pool_alloc(&subnet->pool, &ue_ip);
        if (!ue_ip) {
            ogs_error("No resources available");
            *cause_value = OGS_PFCP_CAUSE_NO_RESOURCES_AVAILABLE;
            return NULL;
        }
    }

    return ue_ip;
}

void ogs_pfcp_ue_ip_free(ogs_pfcp_ue_ip_t *ue_ip)
{
    ogs_pfcp_subnet_t *subnet = NULL;

    ogs_assert(ue_ip);
    subnet = ue_ip->subnet;

    ogs_assert(subnet);

    if (ue_ip->static_ip) {
        ogs_free(ue_ip);
    } else {
        ogs_pool_free(&subnet->pool, ue_ip);
    }
}

ogs_pfcp_dev_t *ogs_pfcp_dev_add(const char *ifname)
{
    ogs_pfcp_dev_t *dev = NULL;

    ogs_assert(ifname);

    ogs_pool_alloc(&ogs_pfcp_dev_pool, &dev);
    ogs_assert(dev);
    memset(dev, 0, sizeof *dev);

    ogs_cpystrn(dev->ifname, ifname, OGS_MAX_IFNAME_LEN-1);

    ogs_list_add(&self.dev_list, dev);

    return dev;
}

void ogs_pfcp_dev_remove(ogs_pfcp_dev_t *dev)
{
    ogs_assert(dev);

    ogs_list_remove(&self.dev_list, dev);
    ogs_pool_free(&ogs_pfcp_dev_pool, dev);
}

void ogs_pfcp_dev_remove_all(void)
{
    ogs_pfcp_dev_t *dev = NULL, *next_dev = NULL;

    ogs_list_for_each_safe(&self.dev_list, next_dev, dev)
        ogs_pfcp_dev_remove(dev);
}

ogs_pfcp_dev_t *ogs_pfcp_dev_find_by_ifname(const char *ifname)
{
    ogs_pfcp_dev_t *dev = NULL;

    ogs_assert(ifname);

    ogs_list_for_each(&ogs_pfcp_self()->dev_list, dev) {
        if (ogs_strcasecmp(dev->ifname, ifname) == 0)
            return dev;
    }

    return OGS_OK;
}

ogs_pfcp_subnet_t *ogs_pfcp_subnet_add(
        const char *ipstr, const char *mask_or_numbits,
        const char *gateway, const char *dnn, const char *ifname)
{
    int rv;
    ogs_pfcp_dev_t *dev = NULL;
    ogs_pfcp_subnet_t *subnet = NULL;

    ogs_assert(ifname);

    dev = ogs_pfcp_dev_find_by_ifname(ifname);
    if (!dev)
        dev = ogs_pfcp_dev_add(ifname);
    ogs_assert(dev);

    ogs_pool_alloc(&ogs_pfcp_subnet_pool, &subnet);
    ogs_assert(subnet);
    memset(subnet, 0, sizeof *subnet);

    subnet->family = AF_UNSPEC;
    subnet->dev = dev;

    if (ipstr && mask_or_numbits) {
        rv = ogs_ipsubnet(&subnet->gw, ipstr, NULL);
        ogs_assert(rv == OGS_OK);

        rv = ogs_ipsubnet(&subnet->sub, ipstr, mask_or_numbits);
        ogs_assert(rv == OGS_OK);

        subnet->family = subnet->gw.family;
        subnet->prefixlen = atoi(mask_or_numbits);

        if (memcmp(subnet->gw.sub, subnet->sub.sub,
                    sizeof(subnet->gw.sub)) != 0) {
            char *subnet_string = NULL;

            if (subnet->family == AF_INET) {
                subnet_string = ogs_ipv4_to_string(subnet->sub.sub[0]);
                ogs_assert(subnet_string);
            } else if (subnet->family == AF_INET6) {
                subnet_string = ogs_ipv6addr_to_string(
                        (uint8_t*)&subnet->sub.sub[0]);
                ogs_assert(subnet_string);
            }

            ogs_warn("Please change the configuration files of "
                    "smf.yaml and upf.yaml as below.");
            ogs_log_print(OGS_LOG_WARN, "\n<OLD Format>\n");
            ogs_log_print(OGS_LOG_WARN, "smf:\n");
            ogs_log_print(OGS_LOG_WARN, "  session:\n");
            ogs_log_print(OGS_LOG_WARN, "    - subnet: %s/%s\n",
                    ipstr, mask_or_numbits);
            ogs_log_print(OGS_LOG_WARN, "\n<NEW Format>\n");
            ogs_log_print(OGS_LOG_WARN, "smf:\n");
            ogs_log_print(OGS_LOG_WARN, "  session:\n");
            ogs_log_print(OGS_LOG_WARN, "    - subnet: %s/%s\n",
                    subnet_string ? subnet_string : "Unknown", mask_or_numbits);
            ogs_log_print(OGS_LOG_WARN, "      gateway: %s\n\n\n", ipstr);

            ogs_free(subnet_string);
        }
    }

    if (gateway) {
        rv = ogs_ipsubnet(&subnet->gw, gateway, NULL);
        ogs_assert(rv == OGS_OK);
    }

    if (dnn)
        ogs_cpystrn(subnet->dnn, dnn, OGS_MAX_DNN_LEN);

    ogs_pool_init(&subnet->pool, ogs_runtime()->pool.sess);

    ogs_list_add(&self.subnet_list, subnet);

    return subnet;
}

void ogs_pfcp_subnet_remove(ogs_pfcp_subnet_t *subnet)
{
    ogs_assert(subnet);

    ogs_list_remove(&self.subnet_list, subnet);

    ogs_pool_final(&subnet->pool);

    ogs_pool_free(&ogs_pfcp_subnet_pool, subnet);
}

void ogs_pfcp_subnet_remove_all(void)
{
    ogs_pfcp_subnet_t *subnet = NULL, *next_subnet = NULL;

    ogs_list_for_each_safe(&self.subnet_list, next_subnet, subnet)
        ogs_pfcp_subnet_remove(subnet);
}

ogs_pfcp_subnet_t *ogs_pfcp_find_subnet(int family)
{
    ogs_pfcp_subnet_t *subnet = NULL;

    ogs_assert(family == AF_INET || family == AF_INET6);

    ogs_list_for_each(&self.subnet_list, subnet) {
        if ((subnet->family == AF_UNSPEC || subnet->family == family) &&
            (strlen(subnet->dnn) == 0) &&
            subnet->pool.avail)
            break;
    }

    return subnet;
}

ogs_pfcp_subnet_t *ogs_pfcp_find_subnet_by_dnn(int family, const char *dnn)
{
    ogs_pfcp_subnet_t *subnet = NULL;

    ogs_assert(dnn);
    ogs_assert(family == AF_INET || family == AF_INET6);

    ogs_list_for_each(&self.subnet_list, subnet) {
        if ((subnet->family == AF_UNSPEC || subnet->family == family) &&
            (strlen(subnet->dnn) == 0 ||
                (strlen(subnet->dnn) && ogs_strcasecmp(subnet->dnn, dnn) == 0)) &&
            subnet->pool.avail)
            break;
    }

    return subnet;
}

void ogs_pfcp_pool_init(ogs_pfcp_sess_t *sess)
{
    ogs_assert(sess);

    sess->obj.type = OGS_PFCP_OBJ_SESS_TYPE;

    ogs_pool_create(&sess->pdr_id_pool, OGS_MAX_NUM_OF_PDR);
    ogs_pool_create(&sess->far_id_pool, OGS_MAX_NUM_OF_FAR);
    ogs_pool_create(&sess->urr_id_pool, OGS_MAX_NUM_OF_URR);
    ogs_pool_create(&sess->qer_id_pool, OGS_MAX_NUM_OF_QER);
    ogs_pool_create(&sess->bar_id_pool, OGS_MAX_NUM_OF_BAR);

    ogs_pool_sequence_id_generate(&sess->pdr_id_pool);
    ogs_pool_sequence_id_generate(&sess->far_id_pool);
    ogs_pool_sequence_id_generate(&sess->urr_id_pool);
    ogs_pool_sequence_id_generate(&sess->qer_id_pool);
    ogs_pool_sequence_id_generate(&sess->bar_id_pool);
}
void ogs_pfcp_pool_final(ogs_pfcp_sess_t *sess)
{
    ogs_assert(sess);

    ogs_pool_destroy(&sess->pdr_id_pool);
    ogs_pool_destroy(&sess->far_id_pool);
    ogs_pool_destroy(&sess->urr_id_pool);
    ogs_pool_destroy(&sess->qer_id_pool);
    ogs_pool_destroy(&sess->bar_id_pool);
}
