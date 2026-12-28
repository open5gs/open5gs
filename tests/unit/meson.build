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

testunit_unit_sources = files('''
    abts-main.c
    proto-message-test.c
    dbi-subscriber-test.c
    dbi-subscriber-file-test.c
    dbi-equipment-file-test.c
    s1ap-message-test.c
    nas-message-test.c
    gtp-message-test.c
    ngap-message-test.c
    sbi-message-test.c
    sbi-server-test.c
    security-test.c
    nrf-discovery-test.c
    nrf-timer-test.c
    nnrf-subscription-test.c
    crash-test.c
    mme-s13-test.c
    mme-s6a-test.c
    mme-imsi-test.c
    mme-apn-test.c
    mme-attach-test.c
    mme-enb-id-test.c
    amf-eir-test.c
    amf-registration-test.c
    amf-namf-test.c
    amf-gnb-id-test.c
    amf-supi-test.c
    amf-config-update-test.c
    eir-config-test.c
    duration-config-test.c
    pcc-rule-config-test.c
    ipfw-test.c
    pfcp-rule-test.c
'''.split())

testunit_unit_exe = executable('unit',
    sources : testunit_unit_sources,
    c_args : [testunit_core_cc_flags, sbi_cc_flags],
    include_directories : srcinc,
    dependencies : [libs1ap_dep,
                    libgtp_dep,
                    libngap_dep,
                    libnas_eps_dep,
                    libnas_5gs_dep,
                    libsbi_dep,
                    libdbi_dep,
                    libipfw_dep,
                    libpfcp_dep,
                    libnrf_dep,
                    libmme_dep,
                    libamf_dep])

test('unit', testunit_unit_exe, is_parallel : false, suite: 'unit')

# Exercise policy decisions and the real AMF/MME FSMs without peer processes.
test('eir-fsm', testunit_unit_exe,
    args : ['mme-s13-test', 'mme-attach-test',
            'amf-eir-test', 'amf-registration-test', 'eir-config-test'],
    is_parallel : false,
    suite : 'eir')

# AUSF context tests link libausf alone.
testunit_ausf_exe = executable('ausf-unit',
    sources : files('ausf-abts-main.c', 'ausf-context-test.c'),
    c_args : testunit_core_cc_flags,
    include_directories : [srcinc, include_directories('../../src/ausf')],
    dependencies : [libausf_dep])

test('ausf-unit', testunit_ausf_exe, is_parallel : false, suite: 'unit')

# UDM N13 request-boundary tests link libudm alone.
testunit_udm_exe = executable('udm-unit',
    sources : files('udm-abts-main.c', 'udm-auth-test.c'),
    c_args : testunit_core_cc_flags,
    include_directories : [srcinc, include_directories('../../src/udm')],
    dependencies : [libudm_dep])

test('udm-unit', testunit_udm_exe, is_parallel : false, suite: 'unit')

# UPF tests link libupf, whose metrics symbols clash with libamf.
testunit_upf_exe = executable('upf-unit',
    sources : files('upf-abts-main.c', 'upf-context-test.c'),
    c_args : testunit_core_cc_flags,
    include_directories : [srcinc, include_directories('../../src/upf')],
    dependencies : [libpfcp_dep, libupf_dep])

test('upf-unit', testunit_upf_exe, is_parallel : false, suite: 'unit')

# SMF UE identity and session context tests link libsmf alone.
testunit_smf_exe = executable('smf-unit',
    sources : files('smf-abts-main.c',
                    'smf-identity-test.c',
                    'smf-context-test.c'),
    c_args : testunit_core_cc_flags,
    include_directories : [srcinc, include_directories('../../src/smf')],
    dependencies : [libsmf_dep])

test('smf-unit', testunit_smf_exe, is_parallel : false, suite: 'unit')

# These tests call ogs_runtime_initialize(), which initializes the core library
# itself, so they cannot run in the 'unit' executable.
testunit_runtime_exe = executable('runtime-unit',
    sources : files('runtime-abts-main.c',
                    'runtime-init-test.c',
                    'runtime-external-file-test.c'),
    c_args : testunit_core_cc_flags,
    include_directories : srcinc,
    dependencies : [libruntime_dep, libdbi_dep])

test('runtime-unit', testunit_runtime_exe, is_parallel : false, suite: 'unit')
