#**************************************************************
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
#**************************************************************

PRJ=.

PRJNAME=harfbuzz
TARGET=so_harfbuzz

# --- Settings -----------------------------------------------------

.INCLUDE :	settings.mk

.IF "$(GUIBASE)" != "unx"
all:
	@echo "HarfBuzz is only used on X11 platforms.  Nothing to do."
.ENDIF

# --- Files --------------------------------------------------------

TARFILE_NAME=harfbuzz-15.2.0
TARFILE_MD5=d1db673e83e8b7e31f87e743b5eaa3eb

# Hidden, because the GTK plug-in loads the system's HarfBuzz into the same process.
HB_CXXFLAGS=-std=c++11 -O2 -fPIC -fvisibility=hidden -fno-exceptions -fno-rtti -fno-threadsafe-statics

# Not libharfbuzz.a: -lharfbuzz from GTK's flags must not find it in the solver.
BUILD_DIR=src
BUILD_ACTION=$(CXX) $(ARCH_FLAGS) $(EXTRA_CDEFS) $(HB_CXXFLAGS) -c harfbuzz.cc -o harfbuzz.o && \
	$(LIBMGR) -rc libooharfbuzz.a harfbuzz.o

OUT2LIB=src$/libooharfbuzz.a

# --- Targets ------------------------------------------------------

.INCLUDE : set_ext.mk
.INCLUDE : target.mk
.INCLUDE : tg_ext.mk
