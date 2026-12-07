# Copyright (C) 2026 by Evgenii Grigorev <tothe8c@gmail.com>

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

# DNS-based SGW/PGW selection: needs an MME built with c-ares
if libcares_dep.found()

testapp_dns_sources = files('''
    abts-main.c
    dns-server.c
    dns-test.c
'''.split())

testapp_dns_exe = executable('dns',
    sources : testapp_dns_sources,
    c_args : testunit_core_cc_flags,
    dependencies : libtestepc_dep)

integration_tests += [
    ['dns', testapp_dns_exe, [],
        ['dns', 'epc'], test_epc_runtime],
]

endif
