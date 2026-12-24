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

testapp_attach_sources = files('''
    abts-main.c
    s1setup-test.c
    simple-test.c
    guti-test.c
    auth-test.c
    idle-test.c
    emm-status-test.c
    reset-test.c
    ue-context-test.c
    issues-test.c
    crash-test.c
    identity-test.c
'''.split())

testapp_attach_exe = executable('attach',
    sources : testapp_attach_sources,
    c_args : testunit_core_cc_flags,
    dependencies : libtestepc_dep)

integration_tests += [
    ['attach', testapp_attach_exe, [],
        ['attach', 'epc'], test_epc_runtime],
    ['attach-mongodb', testapp_attach_exe,
        ['-c', join_paths(build_configs_dir, 'attach-mongodb.yaml'),
            'auth-test'],
        ['attach', 'epc', 'mongodb'], test_epc_runtime],
]
