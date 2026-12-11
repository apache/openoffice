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



$(eval $(call gb_Library_Library,vclplug_kde6))

$(eval $(call gb_Library_add_api,vclplug_kde6,\
	udkapi \
	offapi \
))

$(eval $(call gb_Library_set_include,vclplug_kde6,\
	$$(INCLUDE) \
	$(filter -I%,$(QT6_CFLAGS)) \
	$(filter -I%,$(KDE6_CFLAGS)) \
	-I$(SRCDIR)/vcl/inc \
	-I$(SRCDIR)/vcl/inc/pch \
	-I$(SRCDIR)/solenv/inc \
	-I$(OUTDIR)/inc/stl \
	-I$(OUTDIR)/inc \
))

$(eval $(call gb_Library_add_cflags,vclplug_kde6,\
	$(filter-out -I%,$(QT6_CFLAGS)) \
	$(filter-out -I%,$(KDE6_CFLAGS)) \
))

$(eval $(call gb_Library_add_cxxflags,vclplug_kde6,\
	-std=gnu++17 \
))

$(eval $(call gb_Library_add_defs,vclplug_kde6,\
	-DVCLPLUG_KDE6_IMPLEMENTATION \
))

$(eval $(call gb_Library_add_libs,vclplug_kde6,\
	$(QT6_LIBS) \
	$(KDE6_LIBS) \
))

$(eval $(call gb_Library_add_linked_libs,vclplug_kde6,\
	vclplug_gen \
	vcl \
	tl \
	utl \
	sot \
	ucbhelper \
	basegfx \
	comphelper \
	cppuhelper \
	i18nisolang1 \
	i18npaper \
	i18nutil \
	jvmaccess \
	stl \
	cppu \
	sal \
	vos3 \
	X11 \
	Xext \
	SM \
	ICE \
))

$(call gb_Library_use_externals,vclplug_kde6,\
	icule \
	icuuc \
)

$(eval $(call gb_Library_add_exception_objects,vclplug_kde6,\
	vcl/unx/kde6/KDE6Data \
	vcl/unx/kde6/KDE6QtApp \
	vcl/unx/kde6/KDE6Settings \
	vcl/unx/kde6/KDE6WidgetRender \
	vcl/unx/kde6/KDESalFrame \
	vcl/unx/kde6/KDESalGraphics \
	vcl/unx/kde6/KDESalInstance \
	vcl/unx/kde6/KDEXLib \
	vcl/unx/kde6/main \
))

ifeq ($(OS),LINUX)
$(eval $(call gb_Library_add_linked_libs,vclplug_kde6,\
	dl \
	m \
	pthread \
))
endif

# vim: set noet sw=4 ts=4:
