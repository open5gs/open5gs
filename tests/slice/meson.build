# Copyright (C) 2019,2020 by Sukchan Lee <acetcom@gmail.com>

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

test5gc_slice_sources = files('''
    abts-main.c
    same-dnn-test.c
    different-dnn-test.c
    paging-test.c
    identity-test.c
    holding-test.c
'''.split())

test5gc_slice_exe = executable('slice',
    sources : test5gc_slice_sources,
    c_args : testunit_core_cc_flags,
    dependencies : libtest5gc_dep)

integration_tests += [
    ['slice', test5gc_slice_exe, [],
        ['slice', '5gc'], test_5gc_runtime],
]
