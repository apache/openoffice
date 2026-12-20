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


PRJ=..$/..$/..

PRJNAME=sal
TARGET=qa_rtl_random

ENABLE_EXCEPTIONS=TRUE

# --- Settings -----------------------------------------------------

.INCLUDE :  settings.mk

.IF "$(ENABLE_UNIT_TESTS)" != "YES"
all:
	@echo unit tests are disabled. Nothing to do.

.ELSE


CFLAGS+= $(LFS_CFLAGS)
CXXFLAGS+= $(LFS_CFLAGS)

# BEGIN ----------------------------------------------------------------
# auto generated Target:job by codegen.pl
APP1OBJS=  \
	$(SLO)$/rtl_random.obj

APP1TARGET= rtl_Random
APP1STDLIBS= $(SALLIB) $(GTESTLIB) $(TESTSHL2LIB)
APP1RPATH = NONE
APP1TEST = enabled

# Deterministic/internal test: links the rtl random.c/sha256.c objects (compiled
# as C) so the private test hook and private SHA-256 are available without
# exporting them; the .cxx test is compiled as C++ and only includes the private
# headers (avoids including .c from C++).
APP2OBJS=  \
	$(SLO)$/rtl_random_stream_deterministic.obj \
	$(OBJ)$/sha256.obj \
	$(OBJ)$/random.obj

APP2TARGET= rtl_Random_Deterministic
APP2STDLIBS= $(SALLIB) $(GTESTLIB) $(TESTSHL2LIB)
APP2RPATH = NONE
APP2TEST = enabled

# Secure random API test (Commit 2): links the rtl secure_random_api.o (private
# injectable seam) and the osl secure_random.o (OS backend via SALLIB); tests
# the real OS backend (Linux getrandom) and injected failure paths. Model on
# APP2.
APP3OBJS=  \
	$(SLO)$/secure_random_api.obj \
	$(OBJ)$/secure_random.obj

APP3TARGET= rtl_SecureRandom

# auto generated Target:job
# END ------------------------------------------------------------------

# --- Targets ------------------------------------------------------

.INCLUDE :  target.mk

.ENDIF # "$(ENABLE_UNIT_TESTS)" != "YES"
