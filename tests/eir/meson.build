# Copyright (C) 2026 by Sukchan Lee <acetcom@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later

testapp_eir_exe = executable('eir',
    sources : files('''
        integration-main.c
        dbi-test.c
        service-test.c
        registration-test.c
        attach-test.c
        epc-guti-test.c
        amf-guti-test.c
    '''.split()),
    c_args : testunit_core_cc_flags,
    dependencies : [libtestapp_dep, libcurl_dep])

integration_tests += [
    ['eir-4g', testapp_eir_exe, ['attach-test'],
        ['eir', 'epc', 'mongodb'], test_app_runtime],
    ['eir-5g', testapp_eir_exe, ['dbi-test', 'service-test', 'registration-test'],
        ['eir', '5gc', 'mongodb'], test_app_runtime],
    ['eir-s13', testapp_eir_exe, ['epc-guti-test'],
        ['eir', 'epc', 'mongodb'], test_app_runtime],
    ['eir-n5g', testapp_eir_exe, ['amf-guti-test'],
        ['eir', '5gc', 'mongodb'], test_app_runtime],
]
