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

libconfig_sources = files('''
    ogs-config.h

    ogs-yaml.h
    conf.h
    context.h

    ogs-yaml.c
    conf.c
    context.c
'''.split())

yaml_dep = dependency('yaml-0.1')

libconfig_inc = include_directories('.')

libconfig = library('ogsconfig',
    sources : libconfig_sources,
    version : libogslib_version,
    c_args : '-DOGS_CONFIG_COMPILATION',
    include_directories : [libconfig_inc, libinc],
    dependencies : [libproto_dep, yaml_dep],
    install : true)

libconfig_dep = declare_dependency(
    link_with : libconfig,
    include_directories : [libconfig_inc, libinc],
    dependencies : [libproto_dep, yaml_dep],
)
