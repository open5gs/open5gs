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

#include "ogs-config.h"

int __ogs_config_domain;

static ogs_config_context_t self;

static int initialized = 0;

int ogs_config_init(void)
{
    ogs_assert(initialized == 0);

    memset(&self, 0, sizeof(ogs_config_context_t));
    memset(ogs_global_conf(), 0, sizeof(ogs_global_conf_t));
    memset(ogs_local_conf(), 0, sizeof(ogs_local_conf_t));

    initialized = 1;

    return OGS_OK;
}

void ogs_config_final(void)
{
    ogs_assert(initialized == 1);

    if (self.document)
        ogs_yaml_free_file(self.document);

    initialized = 0;
}

ogs_config_context_t *ogs_config(void)
{
    return &self;
}

static int context_prepare(void)
{
    int rv;

#define USRSCTP_LOCAL_UDP_PORT      9899
    ogs_config()->usrsctp.udp_port = USRSCTP_LOCAL_UDP_PORT;

    rv = ogs_config_global_conf_prepare();
    if (rv != OGS_OK) {
        ogs_error("ogs_config_global_conf_prepare() failed");
        return rv;
    }

    return OGS_OK;
}

static int context_validation(void)
{
    return OGS_OK;
}

static int parse_config_logger_file(ogs_yaml_iter_t *logger_iter,
                                    const char *logger_key)
{
    ogs_yaml_iter_t iter;

    /* Legacy format:
     *   logger:
     *     file: /var/log/open5gs/mme.log */
    if (!strcmp(logger_key, "file") && ogs_yaml_iter_has_value(logger_iter)) {
        ogs_config()->logger.file = ogs_yaml_iter_value(logger_iter);

        ogs_warn("Please change the configuration file as below.");
        ogs_log_print(OGS_LOG_WARN, "\n<OLD Format>\n");
        ogs_log_print(OGS_LOG_WARN, "logger:\n");
        ogs_log_print(OGS_LOG_WARN, "  file: %s\n", ogs_config()->logger.file);
        ogs_log_print(OGS_LOG_WARN, "\n<NEW Format>\n");
        ogs_log_print(OGS_LOG_WARN, "logger:\n");
        ogs_log_print(OGS_LOG_WARN, "  file:\n");
        ogs_log_print(OGS_LOG_WARN, "    path: %s\n",
                ogs_config()->logger.file);
        ogs_log_print(OGS_LOG_WARN, "\n\n\n");
        return OGS_OK;
    }

    /* Current format:
     *   logger:
     *     default:
     *       timestamp: false
     *     file:
     *       path: /var/log/open5gs/mme.log
     *       timestamp: true */
    ogs_yaml_iter_recurse(logger_iter, &iter);
    if (ogs_yaml_iter_require_type(
                &iter, logger_key, YAML_MAPPING_NODE) != OGS_OK) {
        ogs_error("Expected a mapping for logger.%s", logger_key);
        return OGS_ERROR;
    }

    while (ogs_yaml_iter_next(&iter)) {
        const char *key = ogs_yaml_iter_key(&iter);
        if (!key) {
            ogs_error("Invalid key in logger.%s", logger_key);
            return OGS_ERROR;
        }
        if (!strcmp(key, "timestamp")) {
            int enabled = ogs_yaml_iter_bool(&iter);
            ogs_log_ts_e ts;

            if (enabled == OGS_ERROR) {
                ogs_error("Cannot read logger.%s.timestamp", logger_key);
                return OGS_ERROR;
            }
            ts = enabled ? OGS_LOG_TS_ENABLED : OGS_LOG_TS_DISABLED;
            if (!strcmp(logger_key, "default")) {
                ogs_config()->logger_default.timestamp = ts;
            } else if (!strcmp(logger_key, "file")) {
                ogs_config()->logger.timestamp = ts;
            }
        } else if (!strcmp(key, "path")) {
            if (!strcmp(logger_key, "file")) {
                ogs_config()->logger.file = ogs_yaml_iter_value(&iter);
                if (!ogs_config()->logger.file) {
                    ogs_error("Cannot read logger.file.path");
                    return OGS_ERROR;
                }
            }
        }
    }

    return OGS_OK;
}

static int parse_config(void)
{
    int rv;
    yaml_document_t *document = NULL;
    ogs_yaml_iter_t root_iter;

    document = ogs_config()->document;
    ogs_assert(document);

    rv = context_prepare();
    if (rv != OGS_OK) {
        ogs_error("context_prepare() failed");
        return rv;
    }

    ogs_yaml_iter_init(&root_iter, document);
    while (ogs_yaml_iter_next(&root_iter)) {
        const char *root_key = ogs_yaml_iter_key(&root_iter);
        if (!root_key) {
            ogs_error("Invalid top-level configuration key");
            return OGS_ERROR;
        }
        if (!strcmp(root_key, "db_uri")) {
            ogs_config()->db_uri = ogs_yaml_iter_value(&root_iter);
            if (!ogs_config()->db_uri) {
                ogs_error("Cannot read db_uri");
                return OGS_ERROR;
            }
        } else if (!strcmp(root_key, "subscriber_file")) {
            ogs_config()->subscriber_file = ogs_yaml_iter_value(&root_iter);
            /* A key without a value is read as an empty string */
            if (!ogs_config()->subscriber_file ||
                    !ogs_config()->subscriber_file[0]) {
                ogs_error("Cannot read subscriber_file");
                return OGS_ERROR;
            }
        } else if (!strcmp(root_key, "policy_file")) {
            ogs_config()->policy_file = ogs_yaml_iter_value(&root_iter);
            /* A key without a value is read as an empty string */
            if (!ogs_config()->policy_file || !ogs_config()->policy_file[0]) {
                ogs_error("Cannot read policy_file");
                return OGS_ERROR;
            }
        } else if (!strcmp(root_key, "equipment_file")) {
            ogs_config()->equipment_file = ogs_yaml_iter_value(&root_iter);
            /* A key without a value is read as an empty string */
            if (!ogs_config()->equipment_file ||
                    !ogs_config()->equipment_file[0]) {
                ogs_error("Cannot read equipment_file");
                return OGS_ERROR;
            }
        } else if (!strcmp(root_key, "logger")) {
            ogs_yaml_iter_t logger_iter;
            ogs_yaml_iter_recurse(&root_iter, &logger_iter);
            while (ogs_yaml_iter_next(&logger_iter)) {
                const char *logger_key = ogs_yaml_iter_key(&logger_iter);
                if (!logger_key) {
                    ogs_error("Invalid key in logger");
                    return OGS_ERROR;
                }
                if (!strcmp(logger_key, "file") ||
                        !strcmp(logger_key, "default")) {
                    rv = parse_config_logger_file(&logger_iter, logger_key);
                    if (rv != OGS_OK) {
                        ogs_error("Cannot parse logger.%s", logger_key);
                        return rv;
                    }
                } else if (!strcmp(logger_key, "level")) {
                    ogs_config()->logger.level =
                        ogs_yaml_iter_value(&logger_iter);
                    if (!ogs_config()->logger.level) {
                        ogs_error("Cannot read logger.level");
                        return OGS_ERROR;
                    }
                } else if (!strcmp(logger_key, "domain")) {
                    ogs_config()->logger.domain =
                        ogs_yaml_iter_value(&logger_iter);
                    if (!ogs_config()->logger.domain) {
                        ogs_error("Cannot read logger.domain");
                        return OGS_ERROR;
                    }
                }
            }
        } else if (!strcmp(root_key, "global")) {
            rv = ogs_config_parse_global_conf(&root_iter);
            if (rv != OGS_OK) {
                ogs_error("ogs_config_parse_global_conf() failed");
                return rv;
            }
        } else {
            rv = ogs_config_count_nf_conf_sections(root_key);
            if (rv != OGS_OK) {
                ogs_error("ogs_config_count_nf_conf_sections() failed");
                return rv;
            }
        }
    }

    rv = context_validation();
    if (rv != OGS_OK) {
        ogs_error("context_validation() failed");
        return rv;
    }

    return OGS_OK;
}

int ogs_config_read(const char *file)
{
    int rv;
    yaml_document_t *document = NULL;

    self.file = file;

    rv = ogs_yaml_load_file(file, &document);
    if (rv != OGS_OK) {
        ogs_error("ogs_yaml_load_file() failed");
        return rv;
    }
    self.document = document; /* Freed by ogs_config_final() */

    rv = parse_config();
    if (rv != OGS_OK) {
        ogs_error("Cannot parse '%s'", file);
        return rv;
    }

    return OGS_OK;
}
