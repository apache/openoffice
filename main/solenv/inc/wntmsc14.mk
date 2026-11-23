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

# mk file for $(COMEX) == 14 -- the UCRT compiler generation, i.e. VS2015
# (cl 19.00) and every toolset since.
#
# This is included at the END of wntmsci11.mk (x86) and wntmscx.mk (x64), so
# it holds ONLY what differs from VC9 and nothing the two generations share.
# Two things follow from that shape and both are deliberate:
#
#   * a VC9 build is byte-identical.  Nothing here is reached at COMEX 12 --
#     there is no condition inside this file, because the file itself is the
#     condition.
#
#   * the two architectures cannot drift.  Every line below is either
#     architecture-neutral or branches on $(CPU) in one place, rather than
#     being written out twice.

# --- C++ dialect ---------------------------------------------------------

# C++17, because ICU 78 requires it -- not only to build ICU, but in EVERY
# translation unit that includes one of its C++ headers: unicode/char16ptr.h
# defines an inline variable template over std::u16string_view behind no
# feature guard (C7525 below C++17).  Confining the flag to ICU's consumers is
# not workable; they are a large share of the office.
#
# The three reasons this used to say C++14, and where each went:
#
#   * the empty exception specification.  At C++17 noexcept is part of a
#     function's type, so SAL_THROW(()) -- throw() -- turned typedefs such as
#     cppuhelper's fptr_getCppuType into noexcept function pointers that plain
#     functions no longer convert to (C2440, ~3000 sites).  sal/types.h now
#     expands SAL_THROW to nothing once __cplusplus >= 201703L.  Non-empty
#     dynamic specifications only warn (C5040, disabled below).
#   * <hash_map> and <hash_set>: _SILENCE_STDEXT_HASH_DEPRECATION_WARNINGS,
#     below, as at C++14.
#   * std::tr1: the stlport shims only name it on their pre-C++11 branch, which
#     -Zc:__cplusplus keeps them off.  The same tree compiles at C++17 in the
#     Bazel build.
#
# C++17 also REMOVES std::auto_ptr, unary_function, binary_function, ptr_fun,
# mem_fun, bind1st, bind2nd and random_shuffle -- about 2000 uses here.  MSVC
# ships _HAS_AUTO_PTR_ETC to keep them for code being moved forward; replacing
# them is a refactor of its own.
#
# And C++17 ADDS std::byte.  Code that says "using namespace std;" before
# including <windows.h> then sees two "byte"s, std::byte and the SDK's
# rpcndr.h typedef, and every SDK use of it is ambiguous (C2872; first hit:
# l10ntools/source/helpmerge.cxx).  _HAS_STD_BYTE=0 is MSVC's switch for
# exactly this: it drops std::byte and __cpp_lib_byte.  Nothing here uses
# std::byte -- the source is C++03 -- and boost guards its uses on
# __cpp_lib_byte (container_hash, core/span, core/type_name).
CFLAGSCXX+=-std:c++17
CDEFS+=-D_HAS_AUTO_PTR_ETC=1
CDEFS+=-D_HAS_STD_BYTE=0

# ICU's consumers.  This tree compiles with -Zc:wchar_t-, which makes wchar_t
# unsigned short; ICU 59+ declares Char16Ptr(uint16_t*) and Char16Ptr(wchar_t*),
# and those two collapse into one redeclaration (C2535).  U_SIZEOF_WCHAR_T=1 is
# ICU's own knob (platform.h honours a predefined value) and withdraws the
# wchar_t overload set; a sal_Unicode* binds to the uint16_t ones.  Inert in
# code that does not include ICU.  Do NOT use UCHAR_TYPE=wchar_t instead: it
# redefines UChar in the consumer only and breaks the link against ICU.
CDEFS+=-DU_SIZEOF_WCHAR_T=1

# Report the real __cplusplus.  Without this MSVC reports 199711L whatever
# /std: says, and the shims in main/stlport/systemstl branch on
# __cplusplus >= 201103L to decide whether <hash_map> can forward to
# <unordered_map>.  Left off, they take the pre-C++11 branch and reach for
# boost/tr1 instead.
CFLAGSCXX+=-Zc:__cplusplus

# --- the CRT -------------------------------------------------------------

# The two halves of the old snprintf shim are NOT symmetric, which is easy to
# get wrong in either direction:
#
#   * snprintf -- the UCRT declares a real, conforming one.  Defining the name
#     away would be a redefinition with different linkage that it refuses to
#     compile (C1189), so the shim is dropped.
#     sal/inc/systools/win32/snprintf.h drops its own declarations on the same
#     condition, and so does uwinapi's implementation of them.
#   * snwprintf -- the UCRT declares no such thing.  The wide C99 name has
#     never existed in any MSVC CRT; only _snwprintf does.  So this half stays,
#     and the bare calls in svx's sendreportw32.cxx and framework's
#     spinfieldtoolbarcontroller.cxx keep compiling.
CDEFS+=-Dsnwprintf=_snwprintf

# stdext::hash_map and stdext::hash_set are deprecated to the point of a hard
# #error.  The tree reaches them through the stlport shims in a great many
# places; these are the stdext containers, not std::unordered_map, so
# replacing them is a refactor and not a build fix.
CDEFS+=-D_SILENCE_STDEXT_HASH_DEPRECATION_WARNINGS

# The CRT split in three when the UCRT arrived: a startup/import library, the
# compiler runtime, and the C library proper.  Normally cl emits /DEFAULTLIB
# directives naming all three -- but this build links with -NODEFAULTLIB, so
# anything not named here is not linked.  The first of the three is already in
# LIBCMT from the base file; these are the other two.
#
# They MUST follow the same static/dynamic choice the base file made, or the
# link mixes the two models: a module setting DYNAMIC_CRT= (sal's kill is the
# one that does) gets libcmt.lib and then fails on __except_handler4, which
# lives in libvcruntime.lib and not in the import library of the same name.
# Named as well as appended, because appending only reaches a module that lets
# LIBCMT alone.  embedserv's in-process server REPLACES it outright -- it wants
# the static CRT whatever the rest of the build is doing -- and an append made
# before that assignment is simply lost.  Such a module names the matching
# variable instead, which is empty on VC9 and so changes nothing there.
LIBCRTEXTRA_DYNAMIC=vcruntime.lib ucrt.lib
LIBCRTEXTRA_STATIC=libvcruntime.lib libucrt.lib

.IF "$(DYNAMIC_CRT)"!=""
LIBCMT+=$(LIBCRTEXTRA_DYNAMIC)
.ELSE
LIBCMT+=$(LIBCRTEXTRA_STATIC)
.ENDIF

# --- what the modern toolchain removed -----------------------------------

# -Yd (write debug info into every object that uses the precompiled header)
# was removed after VC9.  -Z7 alone already does what this build wants, which
# is debug information inside the object rather than in a separate .pdb that
# every compile would have to serialise on.
CFLAGSENABLESYMBOLS=-Z7

# ATL and MFC are deliberately NOT set here.  configure already computes
# ATL_INCLUDE / ATL_LIB / ATL_LIB_X64 / MFC_INCLUDE / MFC_LIB, honours
# --with-atl-include-dir and friends, and then VALIDATES the result by looking
# for atlbase.h and atls.lib -- and it exports them, which is why the base
# file assigns them with *= (only if unset) rather than plainly.  Assigning
# them here would override both configure's checked value and the user's
# explicit flag with a guess.
#
# The guess would often be wrong, too: the "C++ ATL" component is a separate
# Visual Studio install option, so a BuildTools installation frequently has no
# atlmfc directory under the toolset at all.  Builds that need ATL point at
# whichever copy they have -- commonly the WinDDK one -- through the configure
# options, and that keeps working here unchanged.

# --- warnings ------------------------------------------------------------

# The base warning list was written against VC9 and is kept as it is; these
# are the ones a modern cl adds in volume, and each is a report about old
# code rather than about a defect this build introduced:
#
#   C4996 -- "was declared deprecated".  The tree calls the POSIX and
#            non-secure CRT names throughout.  _CRT_SECURE_NO_DEPRECATE and
#            _CRT_NONSTDC_NO_DEPRECATE, already set in the base file, silence
#            most but not all of them.
#   C4577 -- "noexcept used with no exception handling mode specified".  This
#            build compiles with -EHa, which does specify one; the warning
#            fires anyway on the empty specifications the tree is still full
#            of.
#   C5040 -- an exception specification on a function pointer type is
#            non-standard.  Same population, same reason.
CFLAGSWARNCXX+=-wd4996 -wd4577 -wd5040
CFLAGSWARNCC+=-wd4996
CFLAGSWALLCC=$(CFLAGSWARNCC)
CFLAGSWALLCXX=$(CFLAGSWARNCXX)

# --- subsystem version ---------------------------------------------------

# /SUBSYSTEM:WINDOWS takes an optional version and the base files pass it
# without one, so the value is whatever the linker happens to default to.  That
# default is NOT stable across toolsets: VC9 emitted a 5.x subsystem, every
# toolset from VS2015 on emits 6.00.  The same makefile line therefore silently
# changed what these binaries claim about themselves, and that is not cosmetic
# -- Windows reads the subsystem version to pick which drag-and-drop
# implementation a process gets.
#
# At 6.00 a drop target is resolved through the brokered path in ole32
# (CDragOperation::GetDropTarget -> PrivDragDrop -> SDDInfo::SDDInfo ->
# UnmarshalFromEndpointProperty).  Every drop into this office dies there with
# E_INVALIDARG before any of our own code runs: RegisterDragDrop succeeds and
# the frame carries both the OleDropTargetInterface and OleEndPointID window
# properties, yet IDropTarget::DragEnter is never called and the pointer stays
# "unavailable" -- which is the whole of the "cannot drag anything into the
# office" report.  Below 6.00 the classic path is used and drops work.
#
# Measured, not inferred: patching these four bytes and nothing else in one
# soffice.exe flips it.  At 6.00 PrivDragDrop returns 0x80070057 and the cursor
# is IDC_NO; at 5.02 it returns S_OK and the drop is offered and accepted.
#
# So pin it, per architecture, to the lowest version its linker accepts -- the
# same neighbourhood the office shipped in for its whole VC9 life.  Note this
# restores the classic path rather than making our drop targets work with the
# brokered one; why they are rejected there is a separate, still unexplained
# incompatibility.  The version only matters on the executable, since that is
# what the loader reads for the process, but both flags are set so the pair
# cannot drift apart.
.IF "$(CPU)" == "X"
LINKFLAGSAPPGUI=/SUBSYSTEM:WINDOWS,5.02
LINKFLAGSSHLGUI=/SUBSYSTEM:WINDOWS,5.02 /DLL
.ELSE
LINKFLAGSAPPGUI=/SUBSYSTEM:WINDOWS,5.01
LINKFLAGSSHLGUI=/SUBSYSTEM:WINDOWS,5.01 /DLL
.ENDIF
