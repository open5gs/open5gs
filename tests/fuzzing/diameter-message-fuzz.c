/*
 * Copyright (C) 2026 by Ashirvad Dwivedi.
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
 * You should have received a copy of the GNU Affero General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

/*
 * Threat model: a raw Diameter message (RFC 6733) received from a Diameter
 * peer.  The harness exercises freeDiameter's wire parser, dictionary
 * resolution and ABNF rule checker with the S6a, Gx, Rx and Cx dictionaries
 * loaded.  It does not start the freeDiameter core, peers or sockets, so a
 * crash here is a parser bug reachable from any Diameter interface.
 */

#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "fuzzing.h"

#include <freeDiameter/extension.h>

/*
 * freeDiameter's own tests include fdcore-internal.h (tests/tests.h:45) to
 * reach fd_dict_base_protocol().  The header has K&R-style declarations that
 * the project's warning set flags, so silence that warning for the include
 * only; the header itself is not modified.
 */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wstrict-prototypes"
#include <fdcore-internal.h>
#pragma GCC diagnostic pop

#include "ogs-diameter-common.h"
#include "ogs-diameter-s6a.h"
#include "ogs-diameter-gx.h"
#include "ogs-diameter-rx.h"
#include "ogs-diameter-cx.h"

#define kMinInputLength 20
#define kMaxInputLength 65535

/*
 * The five dictionary wrappers compile the freeDiameter extension sources
 * into this target.  They are declared here rather than in a header because
 * they exist only for this fuzzer.
 */
int fuzz_dict_nasreq(void);
int fuzz_dict_dcca(void);
int fuzz_dict_dcca_3gpp(void);
int fuzz_dict_rfc5777(void);
int fuzz_dict_mip6a(void);

/* Defined in lib/diameter/common/dict.c; not declared in a public header. */
extern int ogs_dict_common_entry(char *conffile);

static struct fd_config g_conf;
static int diam_initialized;

/*
 * Keep freeDiameter's diagnostics out of the fuzzing log.  This is only a
 * log sink: ASSERT() and abort() still fire, and a fatal log is not turned
 * into an abort.  In particular, the parser's TODO("Improve...") path for a
 * duplicate AVP stays a return value, as it does in the daemon since
 * commit c1a803516.
 */
static void diam_noop_logger(int level, const char *format, va_list ap)
{
    (void)level;
    (void)format;
    (void)ap;
}

static void fini_diameter(void) __attribute__((destructor));
static void fini_diameter(void)
{
    if (!diam_initialized)
        return;
    if (fd_g_config && fd_g_config->cnf_dict)
        fd_dict_fini(&fd_g_config->cnf_dict);
    fd_libproto_fini();
    ogs_log_final();
}

static void init_once(void)
{
    if (initialized)
        return;

    initialize();
    ogs_log_install_domain(&__ogs_diam_domain, "diam", OGS_LOG_NONE);

    memset(&g_conf, 0, sizeof(g_conf));
    fd_g_config = &g_conf;
    fd_g_debug_lvl = FD_LOG_ERROR;
    fd_log_handler_register(diam_noop_logger);

    /*
     * Dictionary-only initialisation.  fd_core_initialize() is not used:
     * it starts three threads and initialises gnutls/TLS, none of which is
     * needed to parse a message.  fd_dict_base_protocol() is the same
     * internal helper freeDiameter's own tests use (tests/tests.h:234).
     */
    ogs_assert(fd_libproto_init() == 0);
    ogs_assert(fd_dict_init(&fd_g_config->cnf_dict) == 0);
    ogs_assert(fd_dict_base_protocol(fd_g_config->cnf_dict) == 0);

    ogs_assert(fuzz_dict_nasreq() == 0);
    ogs_assert(fuzz_dict_dcca() == 0);
    ogs_assert(fuzz_dict_dcca_3gpp() == 0);
    ogs_assert(fuzz_dict_rfc5777() == 0);
    ogs_assert(fuzz_dict_mip6a() == 0);

    ogs_assert(ogs_dict_common_entry(NULL) == 0);
    ogs_assert(ogs_diam_s6a_init() == 0);
    ogs_assert(ogs_diam_gx_init() == 0);
    ogs_assert(ogs_diam_rx_init() == 0);
    ogs_assert(ogs_diam_cx_init() == 0);

    diam_initialized = 1;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    struct msg *msg = NULL;
    struct fd_pei pei;
    uint8_t *buf, *p;
    int ret;

    if (size < kMinInputLength || size > kMaxInputLength)
        return 0;

    init_once();

    buf = malloc(size);
    if (!buf)
        return 0;
    memcpy(buf, data, size);
    p = buf;

    ret = fd_msg_parse_buffer(&p, size, &msg);
    if (ret != 0) {
        /* fd_msg_parse_buffer() only takes ownership on success. */
        free(p);
        return 0;
    }

    memset(&pei, 0, sizeof(pei));
    ret = fd_msg_parse_dict(msg, fd_g_config->cnf_dict, &pei);
    if (ret == 0)
        ret = fd_msg_parse_rules(msg, fd_g_config->cnf_dict, &pei);

    /*
     * fd_msg_parse_rules() may allocate an empty AVP for the error answer.
     * It is not linked into msg, so free it separately.
     */
    if (pei.pei_avp_free && pei.pei_avp)
        fd_msg_free(pei.pei_avp);

    fd_msg_free(msg);
    return 0;
}
