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

#include "ogs-runtime.h"

int __ogs_runtime_domain;

/* The config and runtime domains were one domain, `app` */
static bool has_app_domain(const char *mask)
{
    const char *delim = " \t\n,:"; /* As in ogs_log_set_mask_level() */
    size_t len;

    if (!mask)
        return false;

    while (*mask) {
        mask += strspn(mask, delim);
        len = strcspn(mask, delim);
        if (len == strlen("app") && !strncmp(mask, "app", len))
            return true;
        mask += len;
    }

    return false;
}

int ogs_runtime_initialize(
        const char *version, const char *default_config,
        const char *const argv[])
{
    int rv, opt;
    ogs_getopt_t options;
    struct {
        char *config_file;
        char *log_file;
        char *log_level;
        char *domain_mask;
        char *config_section_id;
    } optarg;

    ogs_core_initialize();
    ogs_runtime_setup_log();

    ogs_config_init();
    ogs_runtime_context_init();
    ogs_runtime()->version = version;

    /**************************************************************************
     * Stage 1 : Command Line Options
     */
    memset(&optarg, 0, sizeof(optarg));

    ogs_getopt_init(&options, (char**)argv);
    while ((opt = ogs_getopt(&options, "c:l:e:m:k:")) != -1) {
        switch (opt) {
        case 'c':
            optarg.config_file = options.optarg;
            break;
        case 'l':
            optarg.log_file = options.optarg;
            break;
        case 'e':
            optarg.log_level = options.optarg;
            break;
        case 'm':
            optarg.domain_mask = options.optarg;
            break;
        case 'k':
            optarg.config_section_id = options.optarg;
            break;
        case '?':
        default:
            ogs_assert_if_reached();
            return OGS_ERROR;
        }
    }

    /**************************************************************************
     * Stage 2 : Load Configuration File
     */
    rv = ogs_config_read(
            optarg.config_file ? optarg.config_file : default_config);
    if (rv != OGS_OK) {
        ogs_error("ogs_config_read() failed");
        return rv;
    }

    /**************************************************************************
     * Stage 3 : Initialize Default Memory Pool
     */
    ogs_runtime_pool_init();
    ogs_pkbuf_default_create(&ogs_global_conf()->pkbuf_config);

    /**************************************************************************
     * Stage 4 : Setup LOG Module
     */
    if (optarg.log_file)
        ogs_config()->logger.file = optarg.log_file;

    if (ogs_config()->logger.file) {
        if (ogs_log_add_file(ogs_config()->logger.file) == NULL) {
            ogs_fatal("cannot open log file : %s",
                    ogs_config()->logger.file);
            return OGS_ERROR;
        }
    }

    if (optarg.domain_mask)
        ogs_config()->logger.domain = optarg.domain_mask;

    if (optarg.log_level)
        ogs_config()->logger.level = optarg.log_level;

    rv = ogs_log_config_domain(
            ogs_config()->logger.domain, ogs_config()->logger.level);
    if (rv != OGS_OK) {
        ogs_error("ogs_log_config_domain() failed");
        return rv;
    }

    /* Configurations written for the old domain name must keep working */
    if (has_app_domain(ogs_config()->logger.domain)) {
        rv = ogs_log_config_domain(
                "config:runtime", ogs_config()->logger.level);
        if (rv != OGS_OK) {
            ogs_error("ogs_log_config_domain() failed");
            return rv;
        }
    }

    ogs_log_set_timestamp(ogs_config()->logger_default.timestamp,
                          ogs_config()->logger.timestamp);

    /**************************************************************************
     * Stage 5 : Setup Database Module
     */
    if (ogs_env_get("DB_URI"))
        ogs_config()->db_uri = ogs_env_get("DB_URI");

    /**************************************************************************
     * Stage 6 : Setup configuration section ID for running multiple NF from
     * same config file
     */
    if (optarg.config_section_id)
        ogs_config()->section_id = atoi(optarg.config_section_id);

    /**************************************************************************
     * Stage 7 : Print Banner
     */
    if (ogs_runtime()->version) {
        ogs_log_print(OGS_LOG_INFO,
                "Open5GS daemon %s\n\n", ogs_runtime()->version);

        ogs_info("Configuration: '%s'", ogs_config()->file);

        if (ogs_config()->subscriber_file)
            ogs_info("Subscriber File: '%s'", ogs_config()->subscriber_file);
        if (ogs_config()->policy_file)
            ogs_info("Policy File: '%s'", ogs_config()->policy_file);
        if (ogs_config()->equipment_file)
            ogs_info("Equipment File: '%s'", ogs_config()->equipment_file);

        if (ogs_config()->logger.file) {
            ogs_info("File Logging: '%s'", ogs_config()->logger.file);

            if (ogs_config()->logger.level)
                ogs_info("LOG-LEVEL: '%s'", ogs_config()->logger.level);

            if (ogs_config()->logger.domain)
                ogs_info("LOG-DOMAIN: '%s'", ogs_config()->logger.domain);
        }
    }

    /**************************************************************************
     * Stage 8 : Queue, Timer and Poll
     */
    ogs_runtime()->queue = ogs_queue_create(ogs_runtime()->pool.event);
    ogs_assert(ogs_runtime()->queue);
    ogs_runtime()->timer_mgr = ogs_timer_mgr_create(ogs_runtime()->pool.timer);
    ogs_assert(ogs_runtime()->timer_mgr);
    ogs_runtime()->pollset = ogs_pollset_create(ogs_runtime()->pool.socket);
    ogs_assert(ogs_runtime()->pollset);

    return rv;
}

void ogs_runtime_terminate(void)
{
    ogs_runtime_context_final();
    ogs_config_final();

    ogs_pkbuf_default_destroy();

    ogs_core_terminate();
}

void ogs_runtime_setup_log(void)
{
    ogs_log_install_domain(
            &__ogs_config_domain, "config", ogs_core()->log.level);
    ogs_log_install_domain(
            &__ogs_runtime_domain, "runtime", ogs_core()->log.level);
}
