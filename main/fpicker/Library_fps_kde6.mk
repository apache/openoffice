#**************************************************************
#
#  Licensed to the Apache Software Foundation (ASF) under one
#  or more contributor license agreements.  The ASF licenses this file
#  to you under the Apache License, Version 2.0 (the
#  "License"); you may not use this file except in compliance
#  with the License.  You may obtain a copy of the License at
#
#    http://www.apache.org/licenses/LICENSE-2.0
#
#  Unless required by applicable law or agreed to in writing,
#  software distributed under the License is distributed on an
#  "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
#  KIND, either express or implied.  See the License for the
#  specific language governing permissions and limitations
#  under the License.
#
#**************************************************************



$(eval $(call gb_Library_Library,fps_kde6))

$(eval $(call gb_Library_set_componentfile,fps_kde6,fpicker/source/unx/kde6/fps_kde6))

$(eval $(call gb_Library_set_include,fps_kde6,\
	$$(INCLUDE) \
	$(filter -I%,$(QT6_CFLAGS)) \
	$(filter -I%,$(KDE6_CFLAGS)) \
	-I$(SRCDIR)/fpicker/inc/pch \
))

$(eval $(call gb_Library_add_cflags,fps_kde6,\
	$(filter-out -I%,$(QT6_CFLAGS)) \
	$(filter-out -I%,$(KDE6_CFLAGS)) \
))

$(eval $(call gb_Library_add_cxxflags,fps_kde6,\
	-std=gnu++17 \
))

$(eval $(call gb_Library_add_api,fps_kde6,\
	offapi \
	udkapi \
))

$(eval $(call gb_Library_add_linked_libs,fps_kde6,\
	cppu \
	cppuhelper \
	sal \
	tl \
	vcl \
	$(gb_STDLIBS) \
))

$(eval $(call gb_Library_add_libs,fps_kde6,\
	$(QT6_LIBS) \
	$(KDE6_LIBS) \
))

$(eval $(call gb_Library_add_exception_objects,fps_kde6,\
	fpicker/source/unx/kde6/KDE6FilePicker \
	fpicker/source/unx/kde6/KDE6FPEntry \
	fpicker/source/unx/kde6/KDE6FileDialog \
))

# vim: set noet sw=4 ts=4:
