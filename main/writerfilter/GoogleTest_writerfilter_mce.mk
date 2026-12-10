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

# Parser-level MCE integration tests (Writer DOCX dispatch). The test
# source lives with the other MCE tests in oox/qa/gtest, but the target
# is registered in the writerfilter module: the test links writerfilter
# internals, and writerfilter already depends on oox, so placing it in
# oox_mce would create an oox<->writerfilter module cycle that breaks
# clean per-module builds.

$(eval $(call gb_GoogleTest_GoogleTest,writerfilter_mce))

$(eval $(call gb_GoogleTest_add_exception_objects,writerfilter_mce, \
	oox/qa/gtest/mce_main \
	oox/qa/gtest/mce_writer_parser_test \
))

$(eval $(call gb_GoogleTest_add_linked_libs,writerfilter_mce, \
	writerfilter \
	oox \
	comphelper \
	sax \
	cppu \
	cppuhelper \
	sal \
	stl \
	$(gb_STDLIBS) \
))

$(eval $(call gb_GoogleTest_add_api,writerfilter_mce,\
	udkapi \
	offapi \
))

$(eval $(call gb_GoogleTest_set_include,writerfilter_mce,\
	$$(INCLUDE) \
	-I$(OUTDIR)/inc \
	-I$(SRCDIR)/oox/inc \
	-I$(SRCDIR)/oox/qa/gtest \
	-I$(SRCDIR)/writerfilter/inc \
	-I$(SRCDIR)/writerfilter/source/ooxml \
))

# vim: set noet sw=4 ts=4:
