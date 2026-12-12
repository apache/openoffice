# KDE 6 (Qt 6 + KF6) port

Goal: `./configure --enable-kde6` builds Apache OpenOffice with a native
Qt 6/KF6 VCL plugin, file picker and desktop-settings backend. The option
is **off by default**. KDE 4 support is removed only after the KDE 6
plugins pass their gates (last phase).

> License note: Qt and KF6 are LGPL/GPL. The project must review ASF
> third-party license policy before any release ships these binaries.

This file records environment requirements discovered during the port
(plan section 1.2) and the Phase 0 spike results.

## Environment

| Item | Required | Found (2026-12-10) |
|---|---|---|
| OS | Ubuntu 26.04 LTS | Ubuntu 26.04.1 LTS, WSL 2 |
| Compiler | g++ with C++17 | g++ 15.2.0 |
| Qt 6 | `qt6-base-dev` | 6.10.2 (`pkg-config Qt6Core`) |
| KF6 | CoreAddons, ConfigCore, WindowSystem, KIOCore/Widgets/FileWidgets dev | 6.24.0 headers in `/usr/include/KF6`, libs in `/usr/lib/x86_64-linux-gnu` |
| Xvfb | `xvfb` | **missing** — `sudo` requires interactive password in the agent session, so it could not be installed unattended (see below) |
| Valgrind | `valgrind` | **missing** (same reason) |
| Display | Xvfb or WSLg | WSLg `DISPLAY=:0` + `WAYLAND_DISPLAY=wayland-0` available |
| CPU/RAM/disk | — | 8 cores, 15 GiB RAM, ~900 GiB free |

Packages from the plan that still need installing on a clean system
before the Phase 3/5 gates (not installable in the agent session):
`xvfb`, `xauth`, `xdotool`, `valgrind`. Install with:

```bash
sudo apt install --no-install-recommends -y xvfb xauth xdotool valgrind
```

Until then, spikes and smoke tests run on the WSLg display. WSLg cannot
prove behaviour on a real Plasma 6 X11 or Wayland (XWayland) session.

## Deviations from the plan's stated baseline

The port branch `KDE6` is based on `compilers-101` (`731f44a`), not on
`apache/openoffice 7982272`, per project instruction. Consequences
verified in the tree:

* Linux/FreeBSD already compile with `-std=gnu++17`
  (`solenv/inc/unxlng.mk:96`, `solenv/gbuild/platform/linux.mk:92`),
  not `gnu++11` as the plan states. Windows/MSVC remains `-std:c++14`
  for the documented `std::tr1`/`<hash_map>` reasons
  (`solenv/inc/wntmsc14.mk:39-53`); the plan's "do not change global
  compiler standard flags" rule is unaffected.
* The tree was already configured and partially built (9,401 objects,
  solver 1.6 GiB) with `./configure --disable-epm --disable-gtk
  --disable-randr --without-junit --disable-cups ... JAVA_HOME=java-8`
  (full line in `config.status`). Phase 0 continued that configuration
  incrementally instead of a fresh clone/configure/bootstrap.
* `build` must be launched from a module directory (e.g.
  `instsetoo_native`) via `solenv/bin/build.pl`; `build` is a shell
  alias that does not expand under `bash -c`, and `build.pl` locates
  the workspace by walking up for `prj/build.lst`.

## Phase 0 spikes

### S1 — C++17 headers: PASS

A TU including the headers the KDE 4 sources use — `vos/xception.hxx`,
`comphelper/propertysethelper.hxx`, `cppuhelper/{implbase2,weak}.hxx`,
`cppu/unotype.hxx`, UNO `Reference/Sequence/XPropertySet`,
`vcl/settings.hxx`, `sal/types.h`, `rtl/ustring.hxx` — plus Qt6
`QApplication`/`QWidget` in the same TU (`-DQT_NO_KEYWORDS`) compiles
clean as `-std=gnu++17` (exit 0, no diagnostics):

```bash
g++ -std=gnu++17 -fsyntax-only -DLINUX -DUNX -D_GNU_SOURCE -DCPPU_ENV=gcc3 \
  -I solver/510/unxlngx6.pro/inc{,/offuh,/udkapi,/offapi} \
  -I sal/inc -I vos/inc -I comphelper/inc -I cppuhelper/inc -I cppu/inc -I vcl/inc \
  $(pkg-config --cflags Qt6Widgets Qt6Gui Qt6Core) s1_kde6_spike.cxx
```

The empty `throw()` specifications in
`comphelper/inc/comphelper/propertysethelper.hxx:61-67` are valid in
C++17 (deprecated; removed only in C++20). The typed-`throw(...)`
mention in `vos/inc/vos/xception.hxx` is a comment, not code.

### S2 — Xlib + Qt event loop: PASS (two translation units required)

* Single TU including Xlib before Qt6 headers **fails** (Qt6 headers
  reject the Xlib `Status`/`Bool` macros and `CursorShape` collides),
  confirming architecture decision 5: Qt/KF and X11 headers must live
  in separate TUs exchanging plain types.
* Split-TU version — Xlib-only TU exposing `Display*`/window/fd as
  plain values, Qt-only TU with `QT_NO_KEYWORDS` — runs under WSLg:
  `QT_QPA_PLATFORM=xcb` forced for `QApplication` and restored
  afterwards (children do not inherit it), raw Xlib window on its own
  connection, modal `QDialog` over it accepted via timer (exit 0).
* `QSocketNotifier` on the Xlib display fd fires during the modal loop
  once the window selects `StructureNotifyMask|ExposureMask`; it is
  level-triggered and re-fires until the queue is drained, which is
  the behaviour the Phase 2 `Yield` override must implement (drain via
  the existing `SalXLib` loop, under the SolarMutex protocol).

### KF6 probe (Phase 1 design check): PASS

`pkg-config` provides `KF6CoreAddons`, `KF6WindowSystem`,
`KF6GuiAddons` on Ubuntu 26.04, but **not** KConfigCore/KIO*. A
compile+link+run test using `<KConfigCore/KConfig>`,
`<KWindowSystem/KWindowSystem>`, `<KIOFileWidgets/KFileWidget>` works
with `-I/usr/include/KF6` plus every per-component directory
(`/usr/include/KF6/*/` — needed for `kconfigcore_export.h` and
`kconfig_version.h` in the umbrella `KConfig` dir) and
`-lKF6CoreAddons -lKF6ConfigCore -lKF6ConfigGui -lKF6WindowSystem
-lKF6KIOWidgets -lKF6KIOFileWidgets -lKF6KIOCore`. Configure's KF6
test must therefore be a real C++17 compile-and-link test (plan
Phase 1.3), with `KDE6_CFLAGS` built from those include dirs.

## Phase 0 baseline build

The pre-existing solver tree was built before the `gnu++17` flag change
(C++11 objects) and produced ABI-mismatch failures (undefined vague
thunks, stale depfiles, bridgetest load failures). It was deleted
(`solver/510/unxlngx6.pro` plus every module-local `unxlngx6.pro`) and
rebuilt from scratch:

```bash
source LinuxX86-64Env.Set.sh
cd instsetoo_native && build --all -P6 -- -P6
```

Result: **full build succeeds** — 156 modules delivered, no errors.
Installed tree assembled without EPM via
`PKGFORMAT=installed USE_PACKAGER=installed build` in
`instsetoo_native` (the stock `--disable-epm` configuration skips
packaging entirely).

Fixes required for the clean C++17 build (separate commits, not part
of the KDE6 port proper): completing half-done `boost::shared_ptr` →
`std::shared_ptr` migrations (sdext presenter, xmloff RDFa, sd
framework/slidesorter/view clusters, slideshow, svx typedefs),
repairing broken `boost::bind` → lambda conversions (canvas,
slideshow, sd, dbaccess — missing captures, `OUString::equals` static
misuse, parenthesis errors), C++17 removals (`std::unary_compose` in
connectivity, dynamic exception specifications in dbaccess `sbamultiplex`
macro and sc VBA files, `<ext/slist>` include in editeng), toolkit
layout diamond fixes (`queryAdapter` overrides, `ImplInheritanceHelper`
conversions, `VCLXFormattedSpinField`/`servicenames` exports),
`cppuhelper` version-script exports for `OWeakObject`/`OWeakAggObject`
VTTs and virtual thunks, and `OSeekableInputStreamWrapper` acquire/
release/queryInterface overrides for cross-DSO thunk resolution.

### Smoke test: BLOCKED (first-start config dialog)

`soffice.bin --headless --convert-to pdf` and GUI `--writer` both stop
at a modal native `WarningBox` during bootstrap (visible on the WSLg
display; dismissing it is required to exit):

> The application cannot be started. A general error occurred while
> accessing your central configuration.

Diagnosis (gdb catch-throw + core backtraces): `Desktop::Open` →
`LanguageSelection::prepareLanguage()` returns false →
`BE_OFFICECONFIG_BROKEN` → `FatalError` dialog, which blocks forever
without a user to dismiss it. All `getConfigAccess` calls succeed;
with `LANG=en_US.UTF-8 --language en-US` one instrumented run passed
`prepareLanguage` (flush/setLocale/ooLocale commit OK, profile
created), but clean-lib runs fail intermittently — a first-start race
in configmgr layer creation under GCC 15/libstdc++. Note this build
is en-US-only: with the default `LANG=C.UTF-8` language detection
also fails. `xvfb` is not installed (no passwordless sudo), so the
plan's xvfb gate could not be run; WSLg was used instead.

Until this is resolved, Phase 0's gate ("baseline soffice starts") is
**not met** — the build is green, runtime startup is not. The dialog
must be dismissed interactively in a GUI session to proceed further,
or the race investigated in `configmgr`/`langselect` first-start.

## Phase 1: build system

`./configure --enable-kde6` (off by default; errors if combined with
`--enable-kde4`, supported on Linux/FreeBSD only):

* Qt6 probed via `PKG_CHECK_MODULES(QT6, Qt6Core >= 6.5 Qt6Gui Qt6Widgets)`.
* KF6 has no `.pc` files for most components, so headers are located
  under `$KF6INC` (default `/usr/include/KF6`, every component
  subdirectory added to `KDE6_CFLAGS` — required for
  `kconfigcore_export.h`/`kconfig_version.h`) and libraries under
  `$KF6LIB` (default detected via `pkg-config --variable=libdir
  KF6CoreAddons`, falling back to the usual library dirs;
  `KDE6_LIBS` = CoreAddons, ConfigCore, ConfigGui, WindowSystem,
  KIOCore, KIOWidgets, KIOFileWidgets). Verified with a C++17
  compile-and-link test including `KConfigCore/KConfig`,
  `KWindowSystem/KWindowSystem`, `KIOFileWidgets/KFileWidget`.
* `ENABLE_KDE6`, `KDE6_CFLAGS`, `KDE6_LIBS`, `QT6_CFLAGS`, `QT6_LIBS`
  exported via `set_soenv.in`; `solenv/gbuild/gbuild.mk` adds
  `-DENABLE_KDE6`.
* Stub `Library_vclplug_kde6.mk` / `Library_fps_kde6.mk` registered in
  `Module_vcl.mk`, `Module_fpicker.mk`, `Repository.mk`, with
  `-std=gnu++17` per-target flags (already the global default on this
  branch's Linux/FreeBSD).

Gate verified: configure succeeds with `--enable-kde6` (probe passes:
Qt 6.10.2, KF6 headers/libs found, compile+link OK); fails clearly
with `KF6INC=/nonexistent` (missing KF6 dev packages message) and
with both `--enable-kde4 --enable-kde6`; configure without the option
leaves `ENABLE_KDE6` unset and the build unchanged. Both stub
libraries link (`libvclplug_kde6.so`, `fps_kde6.uno.so`). The tree is
left configured *without* `--enable-kde6`; re-run configure with it
to enable the stubs for Phase 2.

## Phase 2: VCL plugin skeleton

New `vcl/unx/kde6/` plugin (separate X connections per architecture
decision 1; Qt/KF and X11 headers in separate translation units per
decision 5, exchanging plain types):

* `main.cxx` — `create_SalInstance` with `VCLPLUG_KDE6_PUBLIC`
  (`vcl/inc/vclpluginapi.h`), Qt major-version check,
  `XInitThreads` handling ported from KDE4.
* `KDE6QtApp.{hxx,cxx}` — the only TU including Qt/KF headers.
  Creates the `QApplication` with `QT_QPA_PLATFORM=xcb` and
  `QT_ENABLE_HIGHDPI_SCALING=0` forced then restored (decisions 2/3),
  `KAboutData::setApplicationData` with the version from the
  bootstrap `ProductKey`, quit-on-last-window-closed disabled.
  KF6 has no `KApplication` and Qt6 has no public
  session-management toggle, so plain `QApplication` is used.
  Also owns the modal pump: `QSocketNotifier` on the VCL display fd
  plus a 1 ms `QTimer`, both invoking a plain callback (no moc,
  functor connects throughout).
* `KDEXLib.{hxx,cxx}` — Xlib side: fake argv with `-display`
  passthrough, `kde6qt::CreateApplication`, then the shared gen
  `SalXLib::Init()` (display/input-method/keyboard extension, no
  duplication of KDE4's setup), modal pump installed on the VCL
  display fd. `Yield` drains Qt events via `kde6qt::ProcessEvents`
  then delegates to the base blocking `SalXLib::Yield`; the modal
  callback re-enters only the base yield (threading/SolarMutex
  contract documented in the file).
* `KDE6Data` (SalData, NWF flags as KDE4), `KDESalInstance`
  (gen `X11SalInstance` — frames/graphics are the gen ones until
  Phase 3).
* Detection/loading: `DESKTOP_KDE6` appended in
  `desktopdetector.cxx` and the `salplug.cxx` copy,
  `is_kde6_desktop` (`KDE_SESSION_VERSION=6`) checked before GNOME,
  `OOO_FORCE_DESKTOP=kde6` accepted, `kde6` first in the KDE
  fallback list in `salplug.cxx`, and `kde6` added to the
  never-unload case. Packaging: `libvclplug_kde6` in
  `file_library_ooo.scp`, `module_hidden_ooo.scp`, and
  `desktop/source/pagein/makefile.mk` (preloc).

Gate: with the tree configured `--enable-kde6`,
`SAL_USE_VCLPLUGIN=kde6 soffice --writer` starts under WSLg
(process alive, `libvclplug_kde6.so` + Qt6 xcb + KF6CoreAddons/
WindowSystem mapped, user profile created); the same happens with
`SAL_USE_VCLPLUGIN` unset and `KDE_SESSION_VERSION=6` (auto-detect).
Not tested (no automation tools available in this environment;
needs interactive verification): typing incl. input method/dead
keys, resize handling, and clean exit-0 via window close (SIGTERM
exits 255 as usual). Qt falls back to `C.UTF-8` here because no
`en_US.UTF-8` locale is generated on this system.

## Phase 3: native widgets

`KDESalGraphics` ports the KDE4 native-control drawing to Qt6
(decision 4: Qt renders, Xlib copies):

* `KDE6WidgetRender.{hxx,cxx}` (Qt TU): plain-data request/result
  ABI (`NativeControlRequest` flattens `ImplControlValue` fields;
  `RenderResult` is a malloc'd tightly-packed premultiplied ARGB32
  buffer). The drawing switch is ported from
  `vcl/unx/kde4/KDESalGraphics.cxx` with same support matrix:
  `QStyleOptionFrameV2/V3` → `QStyleOptionFrame`,
  `kapp->style()` → `QApplication::style()`, and palette/
  fontMetrics/direction/state set explicitly on every option
  (no source widget). `GetNativeControlRegion` ported likewise.
* `KDESalGraphics.{hxx,cxx}` (Xlib TU): builds the plain request,
  renders via the Qt TU, converts to the drawable depth (24bpp BGR
  conversion / 32bpp direct), `XPutImage` into a cached scratch
  pixmap, then `X11SalGraphics::CopyScreenArea` with the KDE4
  frame-border clip logic. No `QPixmap::handle()`, no shared Qt
  display, no event-filter bridge.
* `KDESalFrame` (Xlib TU): KDE4's graphics-holder pool, `Show`
  startup notification; event handling inherited from gen
  `X11SalFrame`. `UpdateSettings` (colors/fonts) is Phase 4, so
  until then frames use the gen settings.
* `KDESalInstance` returns `KDESalFrame` from both `CreateFrame`
  and `CreateChildFrame` (KDE4 only overrode the former).

Gate: vcl module builds clean; `SAL_USE_VCLPLUGIN=kde6` Writer
starts under WSLg with native widget drawing active (no crashes,
no blank window). Not yet verified (no screenshot/automation tools
in this environment): per-control visual states (hover/pressed/
focused/disabled), Breeze light vs dark (needs Phase 4 settings),
and the valgrind/ASan copy-path run (valgrind not installed).
Direction flag is currently always LTR (KDE4 ignored it too).

## Phase 4: colors, fonts, settings

`KDESalFrame::UpdateSettings` ported, split across the TU boundary:

* `KDE6Settings.{hxx,cxx}` (Qt TU): `FetchSettings` fills plain
  data from the live `QApplication` palette/fonts (menu colors/font
  from a real `QMenuBar`), `KSharedConfig::openConfig("kdeglobals")`
  for `WM/titleFont`, `Icons/toolbarFont` and `Icons/Theme`
  (`readEntryUntranslated` → explicit UTF-8, no lossy `toAscii()`),
  cursor flash time, scrollbar extent, high-contrast style check.
  No Plasma 6 `kdeglobals` exists on this system to verify group
  names against; KDE4-era keys are used behind `hasKey()` guards
  with app-font fallbacks (Plasma 6 no longer writes `toolbarFont`).
* `KDESalFrame::UpdateSettings` (Xlib TU): applies the fetched
  colors/fonts via the KDE4 setter sequence. Font conversion stays
  on the Xlib side (`psp::PrintFontManager::matchFont` +
  `PspGraphics::ToFont*`) with new ladders for Qt6 scales:
  weight 100–900 → psp weights, stretch percent with **0 treated
  as normal** (the old `<=` ladder mapped Qt6's 0="any" to
  UltraCondensed). Icon theme `breeze*` maps to AOO's shipped
  `default` style instead of passing the name through blindly.

Gate: with `QT_QPA_PLATFORMTHEME=kde` and a custom dark
`kdeglobals` (Colors:* groups, `DejaVu Sans` UI font,
`Theme=breeze`), `--enable-kde6` Writer starts cleanly (KF6Config
mapped, profile created, no crash). Visual confirmation of the
dark scheme/readability and the font change still needs a human
look (a Writer window with that kdeglobals is left open on the
WSLg display); light-scheme default path is unchanged.

Note: the dark scheme does not persist across launches unless the
launch environment keeps `QT_QPA_PLATFORMTHEME=kde` (and accesses
the palette before any VCL style reset); a plain relaunch falls
back to the light default palette.

## Phase 5: file picker

`fpicker/source/unx/kde6/` — a `QDialog` hosting `KFileWidget`
(public KF6 API) with custom controls via `setCustomWidget`,
parented transiently under the VCL dialog parent window
(`QWindow::fromWinId`), selected files returned via
`QUrl::toEncoded()`. Filters are index-addressed
(`QList<KFileFilter>` from `;`-separated AOO patterns), fixing the
KDE4 defects instead of porting them:

* `setValue` for checkboxes extracts the `sal_Bool` properly
  (was `value.getValue()` pointer → always true);
* `getCurrentFilter` returns the tracked title (no hard-coded
  "ODF Text Document" fallback);
* duplicate-extension filters no longer collide (no pattern-keyed
  hash);
* `getFiles` guards the empty-selection case (was `rawFiles[0]`);
* `cancel()` actually rejects the dialog (queued `reject()`),
  listbox controls (version/template/image-template) are real
  comboboxes with `ADD_ITEMS`/`DELETE_ITEMS`/`SET_SELECT_ITEM`/
  `GET_ITEMS`/`GET_SELECTED_ITEM(_INDEX)` support, and listeners
  are notified (selection/directory/control-state);
* auto-extension checkbox is now also present for the plain and
  password save templates (was commented out in KDE4).

The SolarMutex is held across `exec()` (as in KDE4/generic), and
the Phase 2 modal pump re-enters the base `SalXLib::Yield` under a
recursive `OGuard`, so the document window keeps repainting while
the picker is open. Wiring: `fps_kde6.component`/`.xml`,
`generic/fpicker.cxx` and `cui` options-page service selection by
desktop environment (`kde6` branch), `ENABLE_KDE6` define for cui,
packcomponents entry, and the scp2 `fps_kde6.uno.so` file entry
(+ `ENABLE_KDE6` in `scp2/source/ooo/makefile.mk` SCPDEFS).

Gate: fpicker + cui build clean; installed tree contains
`fps_kde6.uno.so` and a `services.rdb` registering
`KDE6FilePicker`; Writer with the kde6 plugin starts and loads
both libraries. Manual verification still needed for the dialog
flows themselves (open/save/password/export/insert-image with
preview+link, multi-select, overwrite confirmation, cancel,
special-character filenames) — a Writer window with the kde6
plugin and `KDE_SESSION_VERSION=6` is left open on the WSLg
display for this. Known packaging gap: `libvclplug_kde6.so` is
not yet picked up by the scp2 file lists during packaging (the
`fps_kde6.uno.so` entry works); Phase 6 packaging work must fix
the `scp2/util` define propagation so a clean packaged install
contains the plugin library without manual copying.

## Phase 6: desktop settings backend and packaging

* New `shell/source/backends/kde6be/` (dmake, like `kde4be`, with
  `CFLAGSCXX+=-std=gnu++17`): `KDE6Backend` service reading
  ExternalMailer (emaildefaults profile → kdeglobals → `kmail`),
  fixed font (kdeglobals `[General] fixed`, system fixed-font
  fallback), documents path (`QStandardPaths`), and proxy settings
  directly from `kioslaverc` `[Proxy Settings]` via `KConfig`
  (KF6's `KProtocolManager` has no proxy getters anymore): manual
  (per-protocol URLs), environment (`http_proxy` etc.), PAC/WPAD
  report "proxy enabled" without a static host (dynamic resolution
  is unavailable without the old API). Registered in
  `shell/prj/build.lst`/`d.lst`; `desktopbackend.cxx` selects it
  for `KDE6` (guarded by a live `QCoreApplication`, the KF6
  replacement for KDE4's `KApplication` check).
* `kde-open-url.sh` now uses `kde-open` with `xdg-open`/`xdg-email`
  fallbacks (`kfmclient`/`kmailservice` are gone).
* Packaging: `ENABLE_KDE6` added to `scp2/util/makefile.mk` (KDE
  module now also included for `ENABLE_KDE6`),
  `scp2/source/kde/makefile.mk` (+SCPDEFS) and the `kde6be1.uno`
  file/module entries in `file_kde.scp`/`module_kde.scp` (comma
  logic verified for all KDE/KDE4/KDE6 combinations).

Gate: full build + packaging produces an installed tree containing
`libvclplug_kde6.so`, `fps_kde6.uno.so` and `kde6be1.uno.so`, with
`services.rdb` registering both `KDE6FilePicker` and `KDE6Backend`
(the Phase 5 packaging gap for `libvclplug_kde6.so` is closed;
note `services.rdb` regeneration only happens through the
packcomponents/packaging path, not module builds). With a manual
proxy in `~/.config/kioslaverc`, Writer starts with the kde6
plugin and `kde6be1.uno.so` mapped (backend selected and loaded);
whether the values surface in Tools > Options > Internet was not
verified (no UNO bridge available here) — check interactively.

## Phase 7: remove KDE4

Deleted the three KDE4 source trees (`vcl/unx/kde4`,
`fpicker/source/unx/kde4`, `shell/source/backends/kde4be`) and every
`ENABLE_KDE4` / `KDE4_*` / `MOC4` / `kde4be1` / `fps_kde4` /
`vclplug_kde4` / `DESKTOP_KDE4` reference: configure probe block and
platform gates, `set_soenv` exports, `gbuild.mk` define, module/
repository registrations, cui options branch, packcomponents and
scp2 entries (file lists, module lists, SCPDEFS), desktopdetector
(`DESKTOP_KDE4` enum/string, `is_kde4_desktop`, force-override,
detection branch) and salplug (enum copy, fallback list, autodetect
branch). `--enable-kde4` now fails immediately with
"use --enable-kde6 instead". KDE3 support is untouched.

Gate: `git grep -niE 'kde4|moc4'` over tracked files shows only
the intentional error-path strings in `configure.ac`, comments in
the KDE6 sources referencing their KDE4 origins, this file, and
unrelated binary content. Full build passes with `--enable-kde6`;
configure without the option also succeeds and leaves the build
unchanged (spot-checked modules rebuilt without KDE6).

## Remaining verification (post Phase 7)

Build-side work is complete; the following runtime checks still
need a human at the display (no automation tooling installed here,
and `sudo` requires an interactive password):

* Headless convert (`--convert-to pdf`) from a fresh profile did
  not complete in 4/4 attempts (90 s timeouts): first start
  intermittently stops at the central-configuration error dialog
  (see Phase 0 baseline section) which blocks headless runs
  indefinitely. Interactive GUI launches work (dismiss the dialog
  if it appears on first start). Root-causing the first-start
  race in `configmgr`/`langselect` under GCC 15 remains open.
  Verified nevertheless: headless mode loads no Qt libraries
  (gen plugin only, Qt stays out of the headless path).
* Interactive checks in a running Writer:
  typing with input method/dead keys, widget states
  (hover/pressed/focused/disabled), Breeze dark readability
  (launch with `QT_QPA_PLATFORMTHEME=kde`; without it the palette
  falls back to light — the window border is the WM's, not ours),
  file picker flows (open/save/password/export/insert-image with
  preview+link/multi-select/overwrite/cancel/special filenames),
  proxy values in Tools > Options > Internet (backend loads
 proved, values not read back), clean exit via window close.
* `valgrind`/ASan run over the native-widget copy path (valgrind
  not installed), clipboard/DnD to a Qt app, multi-monitor,
  fullscreen slideshow, and real Plasma 6 X11/Wayland (XWayland)
  sessions (WSLg cannot prove these, plan section 4).

## Engineering audit (2026-12-11)

Independent audit of the KDE6 implementation and the underlying
modernization, per the stabilization plan. Findings are classified
as confirmed bugs (fixed, separate commits), risks (documented,
accepted for now), and unverified assumptions.

### Confirmed bugs fixed

* **1.1 XImage format/stride (commit `0a42e0652c`).** The
  depth-24 path packed pixels into 3-byte rows. A readback harness
  against the WSLg X server (widths 1/2/3/7/16/100, depths 24+32)
  shows packed-24 corrupts every pixel from the second column on,
  while 32bpp storage passes all 36 cases. `KDESalGraphics` now
  always hands Xlib 32bpp ARGB data (the server applies the visual
  masks for depth-24 pixmaps). Xvfb was unavailable; only WSLg
  (XWayland, depth-24 default visual) was tested.
* **1.2 KFileWidget acceptance (commit `3e1a40b5b3`).** The button
  box and double-click were wired straight to `QDialog::accept`,
  bypassing `KFileWidget::slotOk()` validation (including
  overwrite confirmation). Now: accepted → `slotOk()`,
  `KFileWidget::accepted` → `QDialog::accept`, double-click →
  `slotOk()`. Cancel still rejects directly (no validation needed).
* **1.3 Pixmap cache key (commit `bfbf968b5f`).** The scratch
  pixmap cache compared only dimensions. It now also keys on
  screen, depth and visual, invalidating on any mismatch.
* **1.4 bitmapdevice aliasing (commit `8d005d24b5`).**
  `getCompatibleBitmap/ClipMask/AlphaMask` returned
  `boost::shared_ptr` with a no-op deleter over a `dynamic_cast`
  of the caller's `std::shared_ptr<BitmapDevice>` — lifetime not
  tied to the source (latent dangle) and type-inconsistent.
  Converted to aliasing constructors
  (`std::shared_ptr<Y>(bmp, ptr)`) with consistent `std::` types
  at all call sites in the file. All uses were synchronous, so no
  live bug was demonstrated; the fix removes the latent risk.

### Risks accepted / documented

* **Event loop (audit Phase 2, commit `fb4c4bbf2f`).** Model:
  single-threaded Qt access on the VCL main thread; SolarMutex
  held across `Yield()` with recursive re-entry from the modal
  pump (guarded `OGuard` in `OnXActivity`);-blocking only in the
  base `SalXLib` select. Measured idle impact of the pump is
  zero (0 voluntary context switches / 0 CPU ticks in 10 s) —
  the Qt timer cannot wake the VCL select, it only fires inside
  running Qt loops. Interval reduced 1 ms → 10 ms anyway.
  Residual risks accepted without redesign: a Qt event flood can
  delay X handling within one `Yield` iteration; deeply nested
  modal loops recurse the pump correspondingly.
* **`RawMemorySharedArray` deferred.** Still
  `boost::shared_array<sal_uInt8>` in the public basebmp header;
  migrating it means auditing every array-deleter call site in
  canvas/vcl (a mechanical `shared_ptr<T>(new T[N])` replacement
  would be UB). Tracked as follow-up, not a silent gap.
* **Dynamic exception specifications removed** (sbamultiplex
  macro, sc VBA classes): strictly widening — unexpected
  exceptions now propagate to UNO boundaries instead of
  terminating; no `noexcept` context depended on the old specs.
* **STLport removal complete for supported platforms.** Remaining
  `stlport` strings are dead/external: hunspell SunPRO flags,
  graphite patch files, a comment in `RepositoryExternal.mk`, and
  the legacy `--without-stlport` shim in `configure.cmd`.
* **Modernization sampling:** no C++17-only constructs
  (`std::optional`, `string_view`, `clamp`, `apply`, `if constexpr`)
  in the shared trunk..compilers-101 diff; Windows remains
  `-std:c++14` untouched, and all KDE6 code lives in `unx/`
  translation units never built on Windows. Lambda captures in
  sampled conversions are synchronous predicates/callbacks only;
  the compiler-visible capture bugs were fixed in the baseline
  commits referenced per phase above.

### Unverified assumptions

* Real Plasma 6 `kdeglobals` group/key names (no sample on this
  system; KDE4-era keys behind `hasKey()` guards).
* Dark scheme persistence needs `QT_QPA_PLATFORMTHEME=kde` in the
  launch environment; plain relaunches fall back to light. The
  window border is the WM's decoration, not VCL's.
* Headless first-start central-configuration dialog race
  (Phase 0 section) — still open; GUI sessions work interactively.
* Runtime matrix (typing/IM/dead keys, picker flows, proxy
  readback in options, clipboard/DnD, multi-monitor, fullscreen,
  real Plasma X11/Wayland): needs interactive verification in a
  real Plasma session (WSLg synthetic-input limits make automated
  typing/click tests here unreliable — synthetic X11 key events do
  not reach VCL edit controls through XWayland in this
  environment, with either plugin; physical input works, as
  confirmed by completing the first-start wizard interactively,
  and the dark scheme renders readable light-on-dark in dialogs).
  `valgrind` unavailable (no sudo).

### Integration recommendation

Not yet ready to propose: the Linux/GCC build + packaging
evidence is complete and the four priority correctness items are
fixed with tests, but the interactive runtime matrix, a FreeBSD
build check, a Windows-configuration build check (shared-code
changes only), and the ASF Qt6/KF6 licensing review (plan Phase
1/5) remain outstanding. `compilers-101` itself now builds clean
(156 modules) after cherry-picking the baseline fixes, so the
modernization series can be reviewed independently of KDE6.
* Packaging: `services.rdb` regeneration happens through the
  packcomponents/packaging path, not module builds; a clean
  full build + packaging was verified to contain all three KDE6
  libraries and both service registrations.

## Real-KDE verification checklist

WSLg cannot prove input, palette, or window-management behavior
of this port. Run in a real Plasma 6 session (X11 preferred;
Wayland+XWayland second) after a build configured with
`--enable-kde6` (see Phase 1 for packages):

```bash
QT_QPA_PLATFORMTHEME=kde SAL_USE_VCLPLUGIN=kde6 soffice --writer
# auto-detect path: unset SAL_USE_VCLPLUGIN inside Plasma
# (KDE_SESSION_VERSION=6 is set by the session)
```

Record pass/fail per item (with environment: Plasma version,
X11/Wayland, session type):

1. Window create/resize/minimize/maximize; exposure repaint
   (click through, occlude/ uncover, resize while document open).
2. Menus, toolbars, dialogs: Breeze-styled controls in light and
   dark schemes; screenshot each CTRL type in normal/hover/
   pressed/focused/disabled states; no black/clipped/garbled
   regions (compare `SAL_USE_VCLPLUGIN=gen`).
3. Typing incl. dead keys (e.g. `´e`, `¨u`) and an input method
   (e.g. IBus/Fcitx5 with a CJK layout): text enters documents
   and dialog fields; composition/preedit renders sanely.
4. Clipboard copy/paste and drag-and-drop to/from a Qt app
   (e.g. Kate/Dolphin).
5. Right-to-left layout (Arabic/Hebrew UI language): mirrored
   toolbars/dialogs, no mirrored-text bugs.
6. Non-ASCII filenames/content through the KDE6 file picker.
7. File picker flows: open existing, save new, save with password
   (password checkbox + prompt), export selection, insert image
   with preview + link checkbox, multi-select, overwrite
   confirmation on existing file, Cancel (dialog closes, no
   file change), invalid selection (OK must not accept:
   e.g. empty filename in save mode, directory in open mode),
   double-click file opens, document window repaints while
   picker is modal.
8. Desktop settings: set a manual proxy in System Settings >
   Network (writes `kioslaverc`), restart, verify it appears in
   Tools > Options > Internet; switch scheme light↔dark and
   UI font, restart, verify AOO follows; check Calc headers/
   menus/tooltips readable in dark.
9. High-DPI: 150–200% display scaling — Qt/VCL metrics agreement
   (no mismatched widget sizes or clipped text).
10. Multi-monitor: drag window across monitors (different DPI
    per screen if available); fullscreen slideshow
    (F5) across the primary screen.
11. Headless must not init Qt: `soffice --headless
    --convert-to pdf test.odt` in an environment without DISPLAY
    completes without Qt libraries loaded (check with
    `grep Qt6 /proc/<pid>/maps` during conversion if desired).
12. `valgrind --tool=memcheck` (or ASan build) over a session
    that opens/closes the picker and paints native controls —
    watch for the XImage/pixmap paths in `KDESalGraphics`.
