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

PRJNAME=so_python
TARGET=so_python

# --- Settings -----------------------------------------------------

.INCLUDE :	settings.mk
.INCLUDE :      pyversion_dmake.mk

.IF "$(SYSTEM_PYTHON)" == "YES"
all:
	@echo "An already available installation of python should exist on your system."
	@echo "Therefore the version provided here does not need to be built in addition."
.ENDIF


# --- Files --------------------------------------------------------


TARFILE_NAME=Python-$(PYVERSION)
TARFILE_MD5=57f84cbd92d478ceff55217d88a07ded
PATCH_FILES=\
	python-md5.patch \
	python-solver-before-std.patch \
	python-$(PYVERSION)-sysbase.patch \
	python-$(PYVERSION)-nohardlink.patch
.IF "$(OS)"=="MACOSX"
# Drops setup.py's /usr/local search paths and disables the modules that
# would link host or SDK libraries (readline, curses, sqlite3, bz2, lzma, ...).
PATCH_FILES+=python-$(PYVERSION)-selfcontained.patch
.ENDIF
# python-freebsd.patch: all hunks obsolete in Python 3.11 (upstream fixes).
# python-ssl.patch: dropped. Python 3.11's setup.py finds the bundled OpenSSL
#   through the compiler include/lib search paths instead of the old hard-coded
#   source edit; see python_CFLAGS/python_LDFLAGS in the UNX branch below.

# Windows 7 SP1, the office's floor, where upstream Python 3.9+ wants
# Windows 8: PC/pyconfig.h's Py_WINVER/Py_NTDDI lowered to Windows 7, and
# pythoncore no longer imports pathcch.lib (its API set does not exist on
# Windows 7, so python311.dll would not even load there) -- PC/pathcch_win7.c
# calls the real PathCch* functions where KernelBase exports them and falls
# back to their documented behaviour on Windows 7.  _freeze_module keeps
# pathcch.lib: it only runs on the build machine.
.IF "$(GUI)"=="WNT"
PATCH_FILES += python-$(PYVERSION)-win7.patch
.ENDIF

# Windows build deferred — Python 3 requires modern MSVC (VS2008/msvs9 not supported).
# The msvs9 patch files below are retained for reference but are NOT applied until
# the Windows toolchain is modernised. See python3 migration notes.
#.IF "$(GUI)"=="WNT"
#.IF "$(CPUNAME)"=="INTEL"
#PATCH_FILES += python-$(PYVERSION)-msvs9.patch
#.ELIF "$(CPUNAME)"=="X86_64"
#PATCH_FILES += \
#	python-$(PYVERSION)-msvs9-win64.patch \
#	python-$(PYVERSION)-msvs9-win64-target.patch \
#	python-$(PYVERSION)-msvs9-subsystem.patch \
#	python-$(PYVERSION)-msvs9-dir.patch \
#	python-$(PYVERSION)-msvs9-no-host-python.patch \
#	python-$(PYVERSION)-msvs9-python-path.patch
#.ENDIF
#.ENDIF

CONFIGURE_DIR=

.IF "$(GUI)"=="UNX"
BUILD_DIR=
MYCWD=$(shell @pwd)/$(INPATH)/misc/build

# CPython's own vendored expat (Modules/expat/expat.h) renames every public
# symbol via pyexpatns.h so it can't clash with any expat also loaded into the
# process. The solver's external include dir below also carries AOO's own
# flat expat.h (main/expat delivers it to inc/external/expat.h for other
# modules), which has no such renaming. Since -I dirs are searched in the
# order given, put Python's own Modules/expat ahead of the solver dir so
# "expat.h" resolves to CPython's copy — otherwise pyexpat.c/_elementtree.c
# compile against the un-renamed declarations while linking against the
# renamed symbols in libexpat.a, leaving XML_SetCommentHandler (and friends)
# undefined at import time.
python_CFLAGS+=-I$(MYCWD)$/$(TARFILE_NAME)$/Modules$/expat

.IF "$(OS)"=="MACOSX"
# Self-contained build: configure and setup.py must see only the bundled zlib
# and OpenSSL, never a copy that happens to be installed on the build machine
# (pkg-config, /usr/local, /opt/local, the SDK). The bundled libraries are
# delivered as external/zlib/zlib.h, external/openssl/ and libzlib.a, libssl.a,
# libcrypto.a, so give configure a private prefix where they have the names it
# looks for. OpenSSL is linked statically into _ssl and _hashlib; the shared
# libraries carry a packaging-time install name that cannot be loaded here, and
# lib-dynload could not find them next to the office libraries anyway.
PY_SHIM=$(MYCWD)$/py-shim
python_prep=mkdir -p $(PY_SHIM)/include $(PY_SHIM)/lib &&
python_CFLAGS+=-I$(PY_SHIM)/include
python_LDFLAGS+=-L$(PY_SHIM)/lib
python_env=PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR=/dev/null
# Use the copies of expat and libmpdec that come with CPython. _ctypes still
# links the OS libffi; the OS copy is always present.
python_conf=--without-system-expat --without-system-libmpdec --without-system-ffi
# The macOS 27 SDK declares pipe2() and dup3() as available from macOS 27.0.
# Python 3.11's configure only checks that they link, so with an older
# deployment target they are weak-imported, resolve to NULL on earlier
# systems, and os.pipe(), os.dup2() and subprocess crash. Python has no
# runtime fallback for them, so never use them.
python_conf+=ac_cv_func_pipe2=no ac_cv_func_dup3=no
.IF "$(SYSTEM_ZLIB)"!="YES"
python_prep+=ln -sf $(SOLARINCDIR)/external/zlib/zlib.h $(PY_SHIM)/include/zlib.h && ln -sf $(SOLARINCDIR)/external/zlib/zconf.h $(PY_SHIM)/include/zconf.h && ln -sf $(SOLARLIBDIR)/libzlib.a $(PY_SHIM)/lib/libz.a &&
# Given directly because configure's fallback probe looks for gzread, which the
# bundled zlib does not contain; the zlib module itself does not use it.
python_conf+=ZLIB_CFLAGS="-I$(PY_SHIM)/include" ZLIB_LIBS="-L$(PY_SHIM)/lib -lz"
.ENDIF
.IF "$(SYSTEM_OPENSSL)"!="YES"
python_prep+=ln -sfn $(SOLARINCDIR)/external/openssl $(PY_SHIM)/include/openssl && ln -sf $(SOLARLIBDIR)/libssl.a $(PY_SHIM)/lib/libssl.a && ln -sf $(SOLARLIBDIR)/libcrypto.a $(PY_SHIM)/lib/libcrypto.a &&
python_conf+=--with-openssl=$(PY_SHIM)
.ENDIF
.ELSE
# Point Python's setup.py at the bundled OpenSSL delivered to the solver.
# (Replaces the old python-ssl.patch: Python 3.11 discovers _ssl/_hashlib via
# the C compiler include/lib search paths, so feeding the solver's external
# include dir and lib dir through CFLAGS/LDFLAGS is sufficient. Headers live
# in $(SOLARINCDIR)/external/openssl/, so the search dir is .../external so
# that setup.py's "openssl/ssl.h" probe resolves.)
python_CFLAGS+=-I$(SOLARINCDIR)$/external
python_LDFLAGS+=-L$(SOLARLIBDIR)
.ENDIF

# CLFLAGS get overwritten in Makefile.pre.in
.IF "$(SYSBASE)"!=""
CC+:=-I$(SYSBASE)$/usr$/include
python_LDFLAGS+=-L$(SYSBASE)/usr/lib
.IF "$(COMNAME)"=="sunpro5"
CC+:=$(C_RESTRICTIONFLAGS)
.ENDIF			# "$(COMNAME)"=="sunpro5"
.ENDIF			# "$(SYSBASE)"!=""

.IF "$(OS)$(CPU)"=="SOLARISU"
CC+:=$(ARCH_FLAGS)
python_LDFLAGS+=$(ARCH_FLAGS)
.ENDIF

CONFIGURE_ACTION=$(python_prep) $(AUGMENT_LIBRARY_PATH) $(python_env) ./configure --prefix=$(MYCWD)/python-inst --enable-shared $(python_conf) CFLAGS="$(python_CFLAGS)" LDFLAGS="$(python_LDFLAGS)"
.IF "$(OS)$(CPU)" == "SOLARISI"
CONFIGURE_ACTION += --disable-ipv6
.ENDIF
BUILD_ACTION=$(ENV_BUILD) $(GNUMAKE) -j$(EXTMAXPROCESS) && $(GNUMAKE) install && chmod -R ug+w $(MYCWD)/python-inst && chmod g+w Include

.IF "$(OS)"=="MACOSX"
# CPython records its temporary installation prefix in the interpreter's load
# command and the dylib ID. Both files are packaged together in program/.
BUILD_ACTION+= && install_name_tool -id @loader_path/libpython3.11.dylib $(MYCWD)/python-inst/lib/libpython3.11.dylib
BUILD_ACTION+= && install_name_tool -change $(MYCWD)/python-inst/lib/libpython3.11.dylib @executable_path/libpython3.11.dylib $(MYCWD)/python-inst/bin/python3.11
# install_name_tool -change succeeds silently when the old name does not match.
BUILD_ACTION+= && $(SOLARENV)$/bin$/macosx-check-load-commands.sh $(MYCWD)/python-inst/bin/python3.11 $(MYCWD)/python-inst/lib/libpython3.11.dylib
.ENDIF

.ELSE
# ----------------------------------
# WINDOWS
# ----------------------------------
.IF "$(COM)"=="GCC"
#PATCH_FILES=python-$(PYVERSION)-mingw.patch
BUILD_DIR=
MYCWD=$(shell cygpath -m $(shell @pwd))/$(INPATH)/misc/build
python_CFLAGS=-mno-cygwin -mthreads
python_LDFLAGS=-mno-cygwin -mthreads
.IF "$(MINGW_SHARED_GCCLIB)"=="YES"
python_LDFLAGS+=-shared-libgcc
.ENDIF
python_LDFLAGS+=-shared-libgcc -Wl,--enable-runtime-pseudo-reloc-v2
CONFIGURE_ACTION=./configure --prefix=$(MYCWD)/python-inst --enable-shared CC="$(CC:s/guw.exe //)" CXX="$(CXX:s/guw.exe //)" MACHDEP=MINGW32 LN="cp -p" CFLAGS="$(python_CFLAGS)" LDFLAGS="$(python_LDFLAGS)"
BUILD_ACTION=$(ENV_BUILD) make && make install
.ELSE
#PYTHONPATH:=..$/Lib
#.EXPORT : PYTHONPATH

#.IF "$(CCNUMVER)" <= "001400000000"
#EXFLAGS="/GX /YX"
#.ELSE
#.IF "$(WINDOWS_VISTA_PSDK)"!=""
#EXFLAGS="/EHa /Zc:wchar_t- /D "_CRT_SECURE_NO_DEPRECATE""
#ADDITIONALLIBS=ws2_32.lib
#.ELSE  #"$(WINDOWS_VISTA_PSDK)"!=""
#EXFLAGS="/EHa /Zc:wchar_t- /D "_CRT_SECURE_NO_DEPRECATE""
#.ENDIF #"$(WINDOWS_VISTA_PSDK)"!=""
#.ENDIF

# The deferral above comes due here.  VS2008 cannot build Python 3.11 at all --
# that is why trunk left this commented out -- but the UCRT generation can,
# through PCbuild and MSBuild.  Same move CoinMP made on this branch, for the
# same reason: vcbuild.exe does not exist any more.  VC9 keeps the deferral,
# because for VC9 it is still true.
.IF "$(COMEX)"=="14"

# pcbuild.proj, not pcbuild.sln: the solution builds every project
# unconditionally, while the .proj is what understands the switches below.
BUILD_DIR=PCbuild

# The projects are named one by one rather than letting pcbuild.proj pick them,
# because its selection is all-or-nothing in the wrong place.  Switching its
# IncludeExternals off drops _bz2, _lzma and _sqlite3 -- which we do want
# dropped, their sources are downloaded by get_externals.bat and an offline
# build cannot run it -- but the SAME property also decides whether pythoncore
# gets zlib, and pythoncore without zlib does not compile:  binascii.c is
# handed USE_ZLIB_CRC32 unconditionally and then cannot find zlib.h.  CPython
# says as much itself, in a _WarnAboutZlib target reading "Not including zlib
# is not a supported configuration."
#
# So: build from the solution, name the targets, and give pythoncore the zlib
# this tree already has.  Everything below needs no external source at all.
# Built one project at a time, and NOT through pcbuild.sln, because the
# solution carries dependencies that have nothing to do with compilation
# order: python.vcxproj declares one on _ctypes purely so that a developer
# building 'python' in the IDE gets a usable interpreter.  Going through the
# solution therefore drags in libffi, which we do not have and do not want.
# A .vcxproj built directly honours its own ProjectReferences and ignores the
# solution's editorial ones.
#
# _freeze_module is named EXPLICITLY, and first.  Relying on pythoncore's
# reference to pull it in happens to work for Win32 and does not for x64: the
# x64 build ran without _freeze_module ever being invoked, left
# Python/frozen_modules holding nothing but its README, and then died a long
# way from the cause --
#     getpath.c(22): fatal error C1083: cannot open include file
#                    '../Python/frozen_modules/getpath.h'
# Naming it costs one project and does not depend on which references MSBuild
# decides to honour.
PYTHON_PROJECTS=_freeze_module pythoncore python pythonw _socket select unicodedata pyexpat _elementtree _multiprocessing _overlapped _asyncio _queue _uuid _zoneinfo winsound _decimal _msi

# main/zlib's unpacked source, in the form MSBuild wants.  Globbed rather than
# spelled out so a zlib version bump does not silently miss it -- pythoncore
# compiles these sources into itself, so it needs the .c files and not just the
# headers we deliver to solver.
PYTHON_ZLIB_DIR=$(shell cygpath -m `ls -d $(PRJ)$/..$/zlib$/$(INPATH)$/misc$/build$/zlib-*$/ | head -1`)

# PlatformToolset and WindowsTargetPlatformVersion are passed for the reason
# CoinMP passes them: the projects default to a newer toolset than is installed.
PYTHON_MSBUILDFLAGS=\
	/p:Configuration=Release \
	/p:PlatformToolset=$(VCTOOLSET) \
	/p:WindowsTargetPlatformVersion=$(WINDOWS_SDK_VERSION) \
	/p:zlibDir=$(PYTHON_ZLIB_DIR) \
	/p:IncludeExternals=true \
	/p:IncludeSSL=false \
	/p:IncludeCTypes=false \
	/p:IncludeTkinter=false \
	/p:IncludeTests=false

.IF "$(CPUNAME)"=="INTEL"
PYTHON_MSBUILDPLATFORM=Win32
.ELIF "$(CPUNAME)"=="X86_64"
PYTHON_MSBUILDPLATFORM=x64
.ENDIF

BUILD_ACTION=for p in $(PYTHON_PROJECTS) ; do $(MSBUILD_PATH)$/MSBuild.exe $$p.vcxproj /p:Platform=$(PYTHON_MSBUILDPLATFORM) $(PYTHON_MSBUILDFLAGS) || exit 1 ; done

.ENDIF			# "$(COMEX)"=="14"
.ENDIF
.ENDIF

PYVERSIONFILE_DMAKE=$(MISC)$/pyversion_dmake.mk
PYVERSIONFILE=$(MISC)$/pyversion.mk

# --- Targets ------------------------------------------------------


.INCLUDE : set_ext.mk
.INCLUDE : target.mk
.INCLUDE : tg_ext.mk

.IF "$(L10N_framework)"==""
.IF "$(GUI)" != "UNX"
.IF "$(COM)"!="GCC"
PYCONFIG:=$(MISC)$/build$/pyconfig.h
$(MISC)$/build$/$(TARFILE_NAME)$/PC$/pyconfig.h : $(PACKAGE_DIR)$/$(CONFIGURE_FLAG_FILE)

$(PACKAGE_DIR)$/$(BUILD_FLAG_FILE) : $(PYCONFIG)

$(PYCONFIG) : $(MISC)$/build$/$(TARFILE_NAME)$/PC$/pyconfig.h
	-rm -f $@
	cat $(MISC)$/build$/$(TARFILE_NAME)$/PC$/pyconfig.h > $@
.ENDIF
.ENDIF

ALLTAR : $(PYVERSIONFILE_DMAKE) $(PYVERSIONFILE)
.ENDIF          # "$(L10N_framework)"==""


$(PYVERSIONFILE_DMAKE) : pyversion_dmake.mk $(PACKAGE_DIR)$/$(PREDELIVER_FLAG_FILE)
	-rm -f $@
	cat $? > $@

$(PYVERSIONFILE) : pyversion.mk $(PACKAGE_DIR)$/$(PREDELIVER_FLAG_FILE)
	-rm -f $@
	cat $? > $@
