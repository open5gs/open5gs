# Copyright (C) 2019 by Sukchan Lee <acetcom@gmail.com>

# This file is part of Open5GS.

# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU Affero General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.


# Get the lib_fuzzing_engine build option.
lib_fuzzing_engine = get_option('lib_fuzzing_engine')

# All fuzzer sources.
gtp_message_source = files('gtp-message-fuzz.c')
gtpu_header_source = files('gtpu-header-fuzz.c')
nas_message_source = files('nas-message-fuzz.c')
ngap_message_source = files('ngap-message-fuzz.c')
s1ap_message_source = files('s1ap-message-fuzz.c')
pfcp_message_source = files('pfcp-message-fuzz.c')
pfcp_packet_match_source = files('pfcp-packet-match-fuzz.c')
pfcp_pdr_handler_source = files('pfcp-pdr-handler-fuzz.c')
nas_5gs_message_source = files('nas-5gs-message-fuzz.c')
sbi_nf_profile_source = files('sbi-nf-profile-fuzz.c')
sbi_sm_context_source = files('sbi-sm-context-fuzz.c')
ipfw_rule_source = files('ipfw-rule-fuzz.c')
sbi_openapi_model_source = files('sbi-openapi-model-fuzz.c')
sbi_request_source = files('sbi-request-fuzz.c')

# Build all executable
executable(
    'gtp_message_fuzz',
    sources : gtp_message_source,
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libgtp_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'gtpu_header_fuzz',
    sources : gtpu_header_source,
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libgtp_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'nas_message_fuzz',
    sources : nas_message_source,
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libnas_eps_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'ngap_message_fuzz',
    sources : ngap_message_source,
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libngap_dep, libcore_dep],
    link_args: lib_fuzzing_engine
)

executable(
    's1ap_message_fuzz',
    sources : s1ap_message_source,
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libs1ap_dep, libcore_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'pfcp_message_fuzz',
    sources : pfcp_message_source,
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libpfcp_dep, libcore_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'pfcp_session_fuzz',
    sources : files('pfcp-session-fuzz.c'),
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libpfcp_dep, libcore_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'pfcp_packet_match_fuzz',
    sources : pfcp_packet_match_source,
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libpfcp_dep, libcore_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'pfcp_pdr_handler_fuzz',
    sources : pfcp_pdr_handler_source,
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libpfcp_dep, libcore_dep, libapp_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'nas_5gs_message_fuzz',
    sources : nas_5gs_message_source,
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libnas_5gs_dep, libcore_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'sbi_nf_profile_fuzz',
    sources : sbi_nf_profile_source,
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libsbi_dep, libcore_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'sbi_openapi_model_fuzz',
    sources : sbi_openapi_model_source,
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libsbi_dep, libcore_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'sbi_openapi_extra_fuzz',
    sources : files('sbi-openapi-extra-fuzz.c'),
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libsbi_dep, libcore_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'sbi_request_fuzz',
    sources : sbi_request_source,
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libsbi_dep, libcore_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'sbi_sm_context_fuzz',
    sources : sbi_sm_context_source,
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libsbi_dep, libcore_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'nnrf_handler_fuzz',
    sources : files('nnrf-handler-fuzz.c'),
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libsbi_dep, libcore_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'ipfw_rule_fuzz',
    sources : ipfw_rule_source,
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libipfw_dep, libproto_dep, libcore_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'gtp_xact_fuzz',
    sources : files('gtp-xact-fuzz.c'),
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libgtp_dep, libcore_dep],
    link_args: lib_fuzzing_engine
)

executable(
    'crypt_kdf_fuzz',
    sources : files('crypt-kdf-fuzz.c'),
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    dependencies : [libcrypt_dep],
    link_args: lib_fuzzing_engine
)

diameter_message_source = files(
    'diameter-message-fuzz.c',
    'diameter-dict-nasreq.c',
    'diameter-dict-dcca.c',
    'diameter-dict-dcca-3gpp.c',
    'diameter-dict-rfc5777.c',
    'diameter-dict-mip6a.c',
)

executable(
    'diameter_message_fuzz',
    sources : diameter_message_source,
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    include_directories : include_directories(
        '../../subprojects/freeDiameter/libfdcore'),
    dependencies : [
        libdiameter_s6a_dep,
        libdiameter_gx_dep,
        libdiameter_rx_dep,
        libdiameter_cx_dep,
        libdiameter_common_dep,
    ],
    link_args: lib_fuzzing_engine,
)
