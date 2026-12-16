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

PRJNAME=icu
TARGET=so_icu

# --- Settings -----------------------------------------------------

.INCLUDE :	settings.mk

# --- Files --------------------------------------------------------

.INCLUDE :	icuversion.mk

# Since ICU 49 the version is two numbers.  A Windows DLL carries only the
# MAJOR one (icuuc74.dll), a Unix library MAJOR.MINOR (libicuucaoo.so.74.2,
# libicuuc.74.2.dylib).  ICU 58 removed the layout engine (icule/iculx).
TARFILE_NAME=icu4c-$(ICU_MAJOR)_$(ICU_MINOR)-src
TARFILE_MD5=94c0b370f43123ea92b146ebea9c709d
TARFILE_ROOTDIR=icu

# icu-makedata-no-testdata.patch touches only the Windows data makefile.  Its
# ALL target also builds ICU's TEST data, through "py -3 -m
# icutools.databuilder", which would make host Python a build requirement for
# data nothing delivers.  The patch leaves ALL with the core data DLL alone.
PATCH_FILES=icu-makedata-no-testdata.patch

# The libraries find each other next to themselves (@loader_path).
.IF "$(OS)"=="MACOSX"
PATCH_FILES+=icu-darwin.patch
.ENDIF
.IF "$(OS)"=="LINUX" || "$(OS)"=="FREEBSD"
PATCH_FILES+=icu-rpath.patch
.ENDIF

.IF "$(GUI)"=="UNX"

.IF "$(SYSBASE)"!=""
icu_CFLAGS+=-I$(SYSBASE)$/usr$/include
icu_LDFLAGS+= -L../lib  -L../../lib -L../stubdata -L../../stubdata  -L$(SYSBASE)$/usr$/lib
.ENDIF			# "$(SYSBASE)"!=""

icu_CFLAGS+=-O $(ARCH_FLAGS) $(EXTRA_CDEFS)
icu_LDFLAGS+=$(EXTRA_LINKFLAGS)
icu_CXXFLAGS+=-O -std=c++11 $(ARCH_FLAGS) $(EXTRA_CDEFS)

.IF "$(HAVE_LD_HASH_STYLE)"  == "TRUE"
LDFLAGSADD += -Wl,--hash-style=both
.ENDIF

.IF "$(HAVE_LD_BSYMBOLIC_FUNCTIONS)"  == "TRUE"
LDFLAGSADD += -Wl,-Bsymbolic-functions -Wl,--dynamic-list-cpp-new -Wl,--dynamic-list-cpp-typeinfo
.ENDIF

# FreeBSD with gcc from ports needs -Wl,-rpath= to find the matching libstdc++
.IF "$(OS)"=="FREEBSD"
LDFLAGSADD+=$(FBSD_GCC_RPATH)
.ENDIF

CONFIGURE_DIR=source

# A system ICU 74 has the same SONAMEs and symbols, and an ELF loader would let
# it stand in for ours.  The suffix renames both; uconfig.h then carries it.
.IF "$(OS)"!="MACOSX"
icu_LIBSUFFIX=--with-library-suffix=aoo
.ENDIF
CONFIGURE_ACTION=sh -c 'CFLAGS="$(icu_CFLAGS)" CXXFLAGS="$(icu_CXXFLAGS)" LDFLAGS="$(icu_LDFLAGS) $(LDFLAGSADD)" ./configure --disable-samples --disable-tests --disable-extras --enable-shared=yes $(icu_LIBSUFFIX)'
.IF "$(OS)"!="MACOSX"
CONFIGURE_ACTION+=&& cat uconfig.h.prepend common$/unicode$/uconfig.h > uconfig.h.aoo && mv uconfig.h.aoo common$/unicode$/uconfig.h
.ENDIF
CONFIGURE_FLAGS=

BUILD_DIR=$(CONFIGURE_DIR)
BUILD_ACTION=$(AUGMENT_LIBRARY_PATH) $(GNUMAKE) -j$(EXTMAXPROCESS)
.IF "$(OS)"=="MACOSX"
OUT2LIB= \
	$(BUILD_DIR)$/lib$/libicudata.$(ICU_MAJOR).$(ICU_MINOR)$(DLLPOST) \
	$(BUILD_DIR)$/lib$/libicudata.$(ICU_MAJOR)$(DLLPOST) \
	$(BUILD_DIR)$/lib$/libicudata$(DLLPOST) \
	$(BUILD_DIR)$/lib$/libicuuc.$(ICU_MAJOR).$(ICU_MINOR)$(DLLPOST) \
	$(BUILD_DIR)$/lib$/libicuuc.$(ICU_MAJOR)$(DLLPOST) \
	$(BUILD_DIR)$/lib$/libicuuc$(DLLPOST) \
	$(BUILD_DIR)$/lib$/libicui18n.$(ICU_MAJOR).$(ICU_MINOR)$(DLLPOST) \
	$(BUILD_DIR)$/lib$/libicui18n.$(ICU_MAJOR)$(DLLPOST) \
	$(BUILD_DIR)$/lib$/libicui18n$(DLLPOST) \
	$(BUILD_DIR)$/lib$/libicutu.$(ICU_MAJOR).$(ICU_MINOR)$(DLLPOST) \
	$(BUILD_DIR)$/lib$/libicutu.$(ICU_MAJOR)$(DLLPOST) \
	$(BUILD_DIR)$/lib$/libicutu$(DLLPOST)
.ELSE
OUT2LIB= \
	$(BUILD_DIR)$/lib$/libicudataaoo$(DLLPOST).$(ICU_MAJOR).$(ICU_MINOR) \
	$(BUILD_DIR)$/lib$/libicudataaoo$(DLLPOST).$(ICU_MAJOR) \
	$(BUILD_DIR)$/lib$/libicudataaoo$(DLLPOST) \
	$(BUILD_DIR)$/lib$/libicuucaoo$(DLLPOST).$(ICU_MAJOR).$(ICU_MINOR) \
	$(BUILD_DIR)$/lib$/libicuucaoo$(DLLPOST).$(ICU_MAJOR) \
	$(BUILD_DIR)$/lib$/libicuucaoo$(DLLPOST) \
	$(BUILD_DIR)$/lib$/libicui18naoo$(DLLPOST).$(ICU_MAJOR).$(ICU_MINOR) \
	$(BUILD_DIR)$/lib$/libicui18naoo$(DLLPOST).$(ICU_MAJOR) \
	$(BUILD_DIR)$/lib$/libicui18naoo$(DLLPOST) \
	$(BUILD_DIR)$/lib$/libicutuaoo$(DLLPOST).$(ICU_MAJOR).$(ICU_MINOR) \
	$(BUILD_DIR)$/lib$/libicutuaoo$(DLLPOST).$(ICU_MAJOR) \
	$(BUILD_DIR)$/lib$/libicutuaoo$(DLLPOST)
.ENDIF

OUT2BIN= \
	$(BUILD_DIR)$/bin$/genccode \
	$(BUILD_DIR)$/bin$/genbrk \
	$(BUILD_DIR)$/bin$/gencmn

.ENDIF			# "$(GUI)"=="UNX"

.IF "$(GUI)"=="WNT"
# ICU's own Windows build: the allinone solution and its MSBuild projects, the
# way main/python and CoinMP are built.  It replaces the createmak.pl/all.mak
# path, which existed only to turn ICU 4.2's VS2008 .vcproj files into nmake
# makefiles.  MinGW (COM=GCC) is not handled.
#
# Two things ICU's projects already get right and must not be overridden:
#   * native wchar_t (/Zc:wchar_t).  The rest of the tree compiles with
#     /Zc:wchar_t-, but ICU 59+ declares Char16Ptr(uint16_t*) AND
#     Char16Ptr(wchar_t*), which collapse into one redeclaration (C2535) once
#     wchar_t is unsigned short.  It is an ABI flag only where a wchar_t
#     crosses the boundary, and ICU's wchar_t entry points are inline or
#     extern "C".
#   * WINVER/_WIN32_WINNT=0x0601, the Windows 7 SP1 floor this build targets.
#
# makedata builds icudt74.dll from the prebuilt source/data/in/icudt74l.dat in
# the source archive.  It is built in a SECOND MSBuild call, on its own project
# with BuildProjectReferences=false: makedata.vcxproj lists ICU's test programs
# (cintltst, intltest, iotest) as project references, so building it through
# the solution compiles them, and cintltst's ccapitst.c includes <stdalign.h>,
# which Windows SDK 10.0.19041 does not have (C1083).  Nothing of the tests is
# delivered.  The first call builds exactly what the core data needs (pkgdata,
# icupkg, stubdata) plus what this module delivers.
CONFIGURE_DIR=source
CONFIGURE_ACTION=
CONFIGURE_FLAGS=

BUILD_DIR=$(CONFIGURE_DIR)$/allinone

.IF "$(CPUNAME)"=="INTEL"
ICU_MSBUILDPLATFORM=Win32
ICU_OUTBIN=bin
ICU_OUTLIB=lib
.ELIF "$(CPUNAME)"=="X86_64"
ICU_MSBUILDPLATFORM=x64
ICU_OUTBIN=bin64
ICU_OUTLIB=lib64
.ENDIF

ICU_MSBUILDFLAGS=\
	/m \
	/p:Configuration=Release \
	/p:Platform=$(ICU_MSBUILDPLATFORM) \
	/p:PlatformToolset=$(VCTOOLSET) \
	/p:WindowsTargetPlatformVersion=$(WINDOWS_SDK_VERSION)

# Outside the solution MSBuild leaves SolutionDir unset, but common, i18n and io
# import $(SolutionDir)\Windows.CopyUnicodeHeaderFiles.targets, and makedata
# still evaluates them (GetTargetPath) for its project references: MSB4019.
ICU_SOLUTIONDIR=$(shell cygpath -m $(shell @pwd))/$(INPATH)/misc/build/icu/source/allinone/

# Targets are comma separated: a semicolon would end the shell command.
ICU_MSBUILDTARGETS=/t:common,i18n,toolutil,stubdata,genccode,genbrk,gencmn,icupkg,pkgdata

# The data import library is icudt.lib, from ICU's stubdata project; the rest
# of the tree links it as icudata.lib (solenv/inc/libs.mk,
# RepositoryExternal.mk), so it is delivered under that name.
BUILD_ACTION=$(MSBUILD_PATH)$/MSBuild.exe allinone.sln $(ICU_MSBUILDFLAGS) $(ICU_MSBUILDTARGETS) && \
	$(MSBUILD_PATH)$/MSBuild.exe ..$/data$/makedata.vcxproj $(ICU_MSBUILDFLAGS) /p:BuildProjectReferences=false /p:SolutionDir=$(ICU_SOLUTIONDIR) && \
	cp -f ..$/..$/$(ICU_OUTLIB)$/icudt.lib ..$/..$/$(ICU_OUTLIB)$/icudata.lib

OUT2LIB= \
	$(BUILD_DIR)$/..$/..$/$(ICU_OUTLIB)$/icudata.lib \
	$(BUILD_DIR)$/..$/..$/$(ICU_OUTLIB)$/icuin.lib \
	$(BUILD_DIR)$/..$/..$/$(ICU_OUTLIB)$/icuuc.lib \
	$(BUILD_DIR)$/..$/..$/$(ICU_OUTLIB)$/icutu.lib

OUT2BIN= \
	$(BUILD_DIR)$/..$/..$/$(ICU_OUTBIN)$/icudt$(ICU_MAJOR).dll \
	$(BUILD_DIR)$/..$/..$/$(ICU_OUTBIN)$/icuin$(ICU_MAJOR).dll \
	$(BUILD_DIR)$/..$/..$/$(ICU_OUTBIN)$/icuuc$(ICU_MAJOR).dll \
	$(BUILD_DIR)$/..$/..$/$(ICU_OUTBIN)$/icutu$(ICU_MAJOR).dll \
	$(BUILD_DIR)$/..$/..$/$(ICU_OUTBIN)$/genccode.exe \
	$(BUILD_DIR)$/..$/..$/$(ICU_OUTBIN)$/genbrk.exe \
	$(BUILD_DIR)$/..$/..$/$(ICU_OUTBIN)$/gencmn.exe

.ENDIF			# "$(GUI)"=="WNT"

# --- Targets ------------------------------------------------------

.INCLUDE : set_ext.mk
.INCLUDE :	target.mk
.INCLUDE :	tg_ext.mk

# Since you never know what will be in a patch (for example, it may already
# patch at configure level) or in the case of a binary patch, we remove the
# entire package directory if a patch is newer.
# Changes in this makefile could also make a complete build necessary if
# configure is affected.
$(PACKAGE_DIR)$/$(UNTAR_FLAG_FILE) : makefile.mk
