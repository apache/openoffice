###############################################################
#
#  Licensed to the Apache Software Foundation (ASF) under one
#  or more contributor license agreements.  See the NOTICE file
#  distributed with this work for additional information
#  regarding copyright ownership.  The ASF licenses this file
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
###############################################################


$(eval $(call gb_GoogleTest_GoogleTest,oox_mce))

$(eval $(call gb_GoogleTest_add_exception_objects,oox_mce, \
	oox/qa/gtest/mce_main \
	oox/qa/gtest/mce_recording_delegate \
	oox/qa/gtest/mce_processor_test \
	oox/qa/gtest/mce_alternatecontext_test \
	oox/qa/gtest/mce_calc_impress_parser_test \
))

$(eval $(call gb_GoogleTest_add_linked_libs,oox_mce,\
	oox \
	comphelper \
	sax \
	cppu \
	cppuhelper \
	sal \
	stl \
    $(gb_STDLIBS) \
))

$(eval $(call gb_GoogleTest_add_api,oox_mce,\
	udkapi \
	offapi \
))

$(eval $(call gb_GoogleTest_set_include,oox_mce,\
	$$(INCLUDE) \
	-I$(SRCDIR)/oox/inc \
	-I$(SRCDIR)/oox/qa/gtest \
	-I$(SRCDIR)/oox/source/core \
	-I$(SRCDIR)/oox/source/drawingml \
	-I$(SRCDIR)/oox/source/helper \
	-I$(SRCDIR)/oox/source/ppt \
	-I$(SRCDIR)/oox/source/vml \
	-I$(SRCDIR)/oox/source/xls \
))