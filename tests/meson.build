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

testinc = include_directories('.')
integration_tests = []

subdir('core')
subdir('crypt')
subdir('sctp')
subdir('unit')
subdir('af')
subdir('common')
subdir('app')
subdir('eir')
subdir('mongodb')
subdir('registration')
subdir('vonr')
subdir('slice')
subdir('attach')
subdir('volte')
subdir('csfb')
subdir('310014')
subdir('handover')
subdir('non3gpp')
subdir('transfer')

foreach integration_test : integration_tests
    if meson.version().version_compare('>=0.46.0')
        test(integration_test[0], integration_test[1],
            args : integration_test[2],
            suite : integration_test[3],
            depends : integration_test[4],
            is_parallel : false)
    else
        test(integration_test[0], integration_test[1],
            args : integration_test[2],
            suite : integration_test[3],
            is_parallel : false)
    endif
endforeach
