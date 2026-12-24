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

libruntime_sources = files('''
    ogs-runtime.h

    context.h
    init.h

    context.c
    pool.c
    init.c
'''.split())

libruntime_inc = include_directories('.')

libruntime = library('ogsruntime',
    sources : libruntime_sources,
    version : libogslib_version,
    c_args : '-DOGS_RUNTIME_COMPILATION',
    include_directories : [libruntime_inc, libinc],
    dependencies : libconfig_dep,
    install_rpath : libdir,
    install : true)

libruntime_dep = declare_dependency(
    link_with : libruntime,
    include_directories : [libruntime_inc, libinc],
    dependencies : libconfig_dep)
