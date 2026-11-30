# Native PS2 toolchain

TyraX builds games without Docker by default, using a pinned PS2DEV toolchain and
the reviewed VU tools shipped as source with the editor.

Measured once end to end on a six-core Linux desktop, from nothing: the
toolchain install (254 MiB download, extract, build OpenVCL and run its tests,
build vclpp, bin2s and audsrv) takes about **six minutes**, and the first game
build — the whole engine plus the generated sources — about **eight** on top of
it. Both are once. Later builds are the incremental `make` and take seconds.

## What the first build installs

The editor runs `tools/toolchain/setup.sh` lazily. On Linux and macOS it runs
directly; on Windows `setup.ps1` invokes the same script through WSL, so Windows
and Linux use the same Linux binaries. macOS uses the same release's macOS
build of the same toolchain (GCC 15.2, binutils, PS2SDK). The only downloaded
artifact is the official PS2DEV v2.0.0 release archive for the host
(`ps2dev-ubuntu-latest`, `ps2dev-macos-latest` on Apple silicon,
`ps2dev-macos-15-intel` on Intel Macs). Its SHA-256 is pinned and
verified before extraction. It contains GCC, binutils, PS2SDK and the console
utilities that are impractical to bootstrap during every editor installation.

The parts TyraX changes are in this repository and are compiled locally:

- `vendor/openvcl` — TyraX fork snapshot `89efa51e`, based on upstream `a5867c3`;
- `vendor/vclpp` — the MIT-licensed VCL preprocessor at `00e44ecf`;
- `tools/toolchain/bin2s` — the AFL-2.0 PS2SDK utility at `8f397576`;
- `vendor/tyra/audsrv` — the LGPL-2.0 audsrv fork used by the engine.

Setup runs the complete OpenVCL suite before installing it. A content hash of
those source trees forms the toolchain identity, so changing a compiler flag or
vendored source invalidates both the tool install and cached VU/engine objects.

It lands in the editor's own configuration directory, under `toolchain/ps2dev`:
`%LOCALAPPDATA%\tyra-editor\toolchain\ps2dev` on Windows,
`${XDG_CONFIG_HOME:-~/.config}/tyra-editor/toolchain/ps2dev` on Linux and
macOS (deliberately not `~/Library/Application Support`: make and the PS2SDK
makefiles do not survive a space in that path). **That
is where a manual `setup.sh` run puts it too** — one copy, shared, because the
install is ~940 MB and an OpenVCL build, and having the manual command and the
editor disagree simply meant paying for both. Override it with `TYRAX_PS2DEV`
or a positional argument.

Sound conversion has the same contract as the Docker fallback: WAV effects
whose names end in `-loop.wav` are encoded with `adpenc -L`. The native build
also reads the loop byte from an existing ADPCM header, so an incorrectly
encoded but newer output is repaired instead of being accepted as fresh.

## Host prerequisites

Linux needs `build-essential`, CMake, curl, tar and rsync. Windows needs WSL
with a Debian/Ubuntu distribution and the same packages inside it. macOS needs
the Xcode Command Line Tools and a few Homebrew packages - see
[macOS](#macos).

**On Linux you normally install none of this by hand.** `./setup.sh --deps` in
the repository root installs the editor's own build dependencies *and* these,
for apt, dnf, pacman or zypper — one command for both halves, because a machine
that builds the editor and then fails the first game build on a missing `curl`
is the least helpful way to learn about the split. `prepare-host.sh` is the
game half on its own, for a host that wants nothing else.

A normal build only checks these host prerequisites and never changes the
distribution. The dedicated bootstrap installs them through `apt` only after an
explicit `--install`/`-Install` choice:

```bash
bash ./tools/toolchain/prepare-host.sh --install
```

```powershell
.\tools\toolchain\prepare-host.ps1 -Install
```

The Windows installer exposes the same operation as the unchecked **Prepare the
native PS2 toolchain in the default WSL distribution** task. Selecting it may
open a console for the WSL user's `sudo` password; it then provisions the pinned
toolchain too. Updates do not silently inherit the choice. Docker and Docker
Desktop are not required for normal builds.

For a manual install — the same install the first build would do, so afterwards
Build & Run has nothing left to fetch:

```bash
./tools/toolchain/setup.sh
```

```powershell
.\tools\toolchain\setup.ps1 -InstallHostDependencies
```

For CI or a scripted build, `native-build.ps1 -PrepareHost` performs the same
opt-in bootstrap before compiling. Without that switch it remains read-only with
respect to the WSL distribution and prints the command above when a tool is
missing.

### macOS

![The editor running natively on macOS with the showcase example open](img/macos-editor.png)

The same scripts run on macOS with the system's own make (3.81), rsync
(openrsync since 15.4), curl and tar - the engine with every VU1 microprogram
and the games build with them unchanged. What `prepare-host.sh` checks and
`./setup.sh --deps` (Homebrew, no root) installs on top:

- **`gmp`, `mpfr`, `libmpc`, `zstd`**: the macOS PS2DEV archive is not
  self-contained - its gcc and binutils load these from Homebrew's `opt/`
  prefix, and without them the EE compiler dies on its first file with
  `Library not loaded: libmpc.3.dylib`.
- **cmake**, to build OpenVCL.

The compiler for the host-side tools (OpenVCL, vclpp, bin2s, project VU
programs) is the Xcode Command Line Tools' clang (`xcode-select --install`).
The scripts put `/opt/homebrew/bin` and `/usr/local/bin` first on `PATH`
themselves, so an editor started from Finder finds the Homebrew tools too, and
they stay compatible with the system's bash 3.2 and BSD userland.

Measured once on an Apple silicon Mac: past the 235 MiB download, extracting
and building OpenVCL (with its tests), vclpp, bin2s and audsrv takes about a
minute; a first game build including the whole engine **43 seconds**; an
unchanged rebuild under a second.

The `ps2client` release for macOS (used by *Run on PS2*) is an x86_64 binary;
on Apple silicon it runs under Rosetta 2.

**The installed TyraX.app needs none of the above.** `/usr/bin/make`,
`otool` and `install_name_tool` are not tools on a Mac without the Command Line
Tools - they are the same xcode-select stub as `git` and `clang`, which only
offers to install them - and Homebrew cannot be assumed. So the app carries
`tools/macos/` (built by `installer/macos/build-host-tools.sh` for macOS 15,
the PS2DEV archive's own minimum, from pinned upstream sources that ship
beside the binaries):

- `bin/gmake` - GNU make 4.4.1; `native-build.sh` runs it in place of `make`;
- `lib/` - gmp, mpfr, mpc and zstd under the sonames PS2DEV links
  (`libmpc.3` is MPC **1.4**: PS2DEV's gcc asks for compatibility version 8,
  which 1.3.1 does not provide);
- `bin/openvcl`, `vclpp`, `bin2s` - prebuilt from the same trees the app
  ships, with the OpenVCL suite run at packaging time, so no cmake or compiler
  is needed;
- `bin/machorelink` - `tools/toolchain/machorelink.c`.

`setup.sh` then relinks the downloaded compilers - in a checkout too, from
Homebrew's copies, which makes the toolchain immune to a later Homebrew
upgrade: the four libraries are copied into `<toolchain>/lib/tyrax-host`,
`machorelink` rewrites every `/opt/homebrew/opt/...` (Intel:
`/usr/local/opt/...`) reference to `@loader_path/<lib>` in place (always
shorter, so nothing moves), the libraries are hard-linked beside each such
binary, and each is re-signed ad hoc with `codesign` (a real system tool).
**The archive ships hard-linked twins** (`ee/bin/<triple>-as` and
`ee/<triple>/bin/as` are one file): `codesign` rewrites a binary as a new file,
which separates the twins and left the second name with patched bytes and a
dead signature - the kernel killed it on exec (`Killed: 9`). So `machorelink`
lists every name that references the libraries, rewritten or already
rewritten, and each is signed. The relink is part of the base install
(`.ps2dev-base` carries the libraries' and machorelink's hash).

The only thing still compiled on the user's Mac is a project's own VU programs
(`src/vu*/`, host C++): without the Command Line Tools the build stops and
says `xcode-select --install`.

## Docker fallback

The editor resolves the project directory to an absolute native path before it
starts the native helper. This matters for headless commands such as
`--build ./examples/cube`: the helper changes into the project, so forwarding
that relative spelling would append it a second time and fail before compiling.

Choose **Docker fallback** under *Edit > Preferences > Build backend*, or pass
`--docker` after the project path to the headless `--build` command. The fallback
keeps the previous volume-based incremental build and can still select an image
through `TYRAX_IMAGE`. `docker/Dockerfile.fromsource` compiles the same vendored
OpenVCL, vclpp and bin2s trees as the native backend and runs the OpenVCL tests,
so fallback does not mean a second compiler implementation. The inherited
`docker/Dockerfile` remains solely as the Sony-vcl A/B reference.

## C++ standard and compiler flags

The C++ dialect your game compiles in is a project setting: *Project >
Preferences > Build & debug > Advanced > Compiler > C++ standard* picks C++17,
**C++20** (the default) or C++23. The generated `Makefile` passes it as
`-std=gnu++17`, `-std=gnu++20` or `-std=gnu++2b`. These are the GNU dialects,
because the engine and PS2SDK headers use GNU extensions. The same choice goes
into `.vscode/c_cpp_properties.json`, so IntelliSense flags exactly what the
compiler would.

![Project Preferences > Build & debug > Advanced > Compiler: C++23 picked, with extra compiler and linker flags](img/compiler-preferences.png)

| Backend | Compiler | C++20 | C++23 |
|---|---|---|---|
| Native (default) | GCC 15.2 | full | nearly full (`std::expected`, `std::print`, deducing `this`) |
| Docker, `docker/Dockerfile.fromsource` | GCC 15.2 | full | nearly full |
| Docker, default `h4570/tyra` image | GCC 11.3 | nearly full (no `std::format`) | not usable |

Projects saved before format 124 have no `cppStandard` key and build as C++20.
Before that, the Makefile passed no `-std` at all, so games compiled as the
compiler's default `gnu++17`. The engine library (`libtyra`) keeps its own
flags: one build of it is shared by every project of a checkout. Mixing it with
a game in another standard is safe because both use the same `libstdc++`.

*Extra compiler flags* and *Extra linker flags* on the same page are appended
to the game's `CFLAGS` and `LINKFLAGS`, in both profiles. They come **after**
the engine's own `-O3 -Wall`, so `-O2`, `-Wextra` or `-Wno-...` typed there
take effect. They apply to your game's sources only. Do not remove `-G0` from
the engine's flags: without it the link fails on `R_MIPS_GPREL16`
relocations. `-ffast-math` changes floating-point results, which can make
baked data and input replays (`--replay`) disagree with the game.

Anything beyond a flag goes in **`user.mk`** in the project root. The editor
never generates or overwrites it, and the `Makefile` includes it last when it
exists, so it can append to `CFLAGS`, `LINKFLAGS`, `LIB` and `INC`, and add
rules of its own. `$(TYRAX_PROFILE)` is `debug` or `release`:

```make
# user.mk - yours, never regenerated
ifeq ($(TYRAX_PROFILE),release)
CFLAGS += -DMY_SHIPPING_BUILD
endif
LIB += -lmylib
```

Editing `user.mk`, or changing a flag or the standard, recompiles the whole
game on the next build, because every object file depends on `Makefile` and
`user.mk`. The native backend and the Docker fallback both read the same
`Makefile`, so the settings behave the same in both.

## Incremental builds

On Windows, native builds mirror the installed toolchain and generated project
into the WSL distribution's Linux filesystem under `~/.cache/tyrax/native/`.
Engine and project cache names hash their original absolute paths, keeping
different checkouts and projects isolated. The authored Windows project and
public toolchain install remain in their usual locations. A successful build
copies `bin/` back; debugger source paths point to the authored checkout.

This avoids thousands of dependency checks and large-object linker reads across
the Windows/WSL filesystem boundary. The toolchain mirror excludes installation
archives and refreshes only when its identity changes. Project inputs sync before
every build, including deletions, while cached `obj/` and `bin/` survive. Runtime
channels written on Windows are preserved during output sync. The first mirror
costs disk space and a cold engine/game build; later builds reuse it.

Linux projects already on a Linux filesystem build directly. For an A/B on
Windows, set `$env:TYRAX_NATIVE_DIRECT = '1'` before building to use the original
Windows paths; remove the environment variable to restore WSL caching. Rebuild
clears both the WSL intermediates and Windows project outputs. Removing the WSL
cache also starts a cold build, without changing authored sources.

The shared Makefile tracks the actual `bin/<name>.elf` and `bin/libtyra.a`
outputs. A build with unchanged sources and resources neither recompiles nor
relinks them. The game depends on the cached engine archive, so an engine rebuild
from another project also triggers the required relink. The engine is checked
by make on every native build, including retries after a failed compilation.

**The first build after the editor changes version is a full rebuild.** A newer
editor generates different game sources, and an object an incremental build
failed to notice is a fix that "does not work" until Rebuild is pressed. The
editor records its version in `obj/.tyrax-editor` after every successful build
(either backend). When the recorded version differs, or a project has a built
ELF but no record (built before 2.16), the next build logs `The editor changed
since the last build (2.15.0 -> 2.16.0) - doing a full rebuild once.` and runs as
Rebuild. Rebuilding the editor without changing its version does not trigger
this.

Changes to either Makefile invalidate compiled objects (compiler flags and
include paths can change there). The native backend copies the base Makefile
only when its content changes, preserving incremental builds. Resource copying
uses rsync and handles an empty resource directory without warnings. Engine
archives use the shared archive rule instead of overriding the ELF rule.
Embedded IRX data objects carry the EE compiler's CPIC ABI flag, eliminating
`linking abicalls files with non-abicalls files` warnings without changing their
binary payloads. Compiler warnings from generated C++ remain visible.

Toolchain identity hashes source contents and relative file names. Identical
source trees in different checkouts share the installed toolchain; their engine
caches remain separate. Updating from the older absolute-path identity causes
one toolchain rebuild and cache invalidation. Editing the compiler sources or
setup script still intentionally invalidates the install.
Each project's objects carry their own toolchain stamp too, so an already
updated shared engine cannot hide stale game objects in a different project.

Measured on Windows/WSL with a warmed `vehicle-playground` debug build: a
comment edit in one authored script took 50.5 s with the old Makefile on Windows
paths and 12.8 s with the WSL cache. Both compiled exactly one source; the latter
also includes provisioning checks, input sync and output sync. Unchanged cached
native builds took 6.7-7.6 s. The old Makefile's unnecessary link alone took about
70 s in a separate warmed run; the fixed Makefile skipped it in 6.1 s on Windows
paths. These are local iteration measurements, excluding code generation/baking
and cold setup, not clean-build or runtime FPS claims. The resulting game booted
in a private PCSX2 instance; IRX binary payloads stayed identical and script
addr2line locations retained the authored Windows path.

### Compiling scene values once

`inc/scene_data.hpp` declares authored object arrays;
`src/gen/scene_objects.gen.cpp` defines their values once, including empty-scene
placeholders and baked scroller clones, plus object counts, identity hashes and
conservative visibility proxy data.
Ordinary object additions/removals and transform/color edits can now recompile
just that small data source and relink, leaving the large `terrain_game.cpp` and
authored scripts cached. Read access, array sizes, object layout and indices
stay the same. Arrays/counts are `extern const`, so custom code that previously
used their values in constant expressions must switch to runtime reads. Object
and ID arrays have unsized declarations; use `SCENE_OBJECT_COUNTS[scene]` for
lengths instead of `sizeof` or `std::size`. Visibility proxy arrays/counts are
also runtime constants; `OCCLUSION_CULLING` remains a compile-time feature gate.
The new source is automatically refreshed in existing projects, including
projects with user-owned game/script headers.

Scene-count edits, feature changes, changed derived tables, and lighting or
asset bakes may still change headers and compile their consumers. This improves
data iteration across object types, not every possible scene edit or cold setup.


Warmed Windows/WSL debug measurements on `vehicle-playground`: moving Pica by
0.25 units took 90.2/92.2 s with the previous generator (11 compiled sources),
versus 11.4/11.2 s after moving object data out of headers. With counts, identity
and visibility proxies also separated, moving an ordinary physics box took
10.0 s, adding a default static box 10.2 s and removing it 10.5 s. Each compiled
only `scene_objects.gen.cpp` and left all `inc/` headers byte-identical. Before
separating visibility proxies, that same static-box addition still took 91.6 s
and compiled the game source even with culling disabled. Timings include native
setup checks and input/output sync, excluding generation/baking and cold setup.
The resulting game booted in PCSX2; a four-scene orbit fixture with empty scenes,
a custom table reader and enabled culling also linked successfully.

### Parallel game compilation

The previous generated FPP implementation had 30,400 lines in one compilation
unit. GCC 15.2 `-g -O3` probes took 85.6/81.9 s at about one core, with 90-91%
of reported pass time in optimization/code generation and 5% in parsing. More
make jobs could not split that single compiler process. Exploratory `-O2`
probes took 68.5/68.5 s; the default remains `-O3`.

The implementation now has six compilation units:

| File | Responsibility |
|---|---|
| `src/terrain_game.cpp` | Startup, frame loop, camera and exported globals; user-ownable |
| `src/gen/game_scene.gen.cpp` | Scene loading, animation, audio, menus and HUD |
| `src/gen/game_lighting.gen.cpp` | Lights, shadows and text rendering |
| `src/gen/game_collision.gen.cpp` | Collision, visibility and procedural geometry |
| `src/gen/game_vehicles.gen.cpp` | Vehicles, roads and spawned objects |
| `src/gen/game_physics.gen.cpp` | Rigid bodies, scene views, terrain and player rendering |

`inc/game_runtime.gen.hpp` holds shared helpers/types and C++17 inline state.
Named helper namespaces and inline variables keep caches, counters and loading
state unique across units. Generated header tables have shared identities too:
an inline pointer table must not refer to different private arrays in each unit.
Small shared helpers remain available for inlining; calls between member methods
in different source files no longer have the old whole-unit inlining opportunity.
Do not claim a hardware frame-rate improvement from host build timings.

On the warmed Windows/WSL `vehicle-playground` fixture, two active day/night
ambient-key changes took 40.9/45.2 s to build and two Project > Show Memory
toggles took 38.2/39.9 s. Generation/baking took another 4.4-4.9 s and is excluded
from those native timings. Both edits still change headers and compile their
consumers, but the game units now compile in parallel. Object-only iteration
continues to use the separate data unit. Installation, engine rebuilds and
large asset/light bakes are separate costs.

Both FPP `vehicle-playground` and a four-scene orbit fixture (empty scenes,
custom table reader, culling enabled) built with the native backend and booted
in private PCSX2 instances. All 264 historical example game units passed PS2
syntax checks; 1,113 existing header/type table bodies were unchanged apart from
linkage/namespace qualifiers. Ownership checks preserved custom mains and
removed stale shards when returning to a legacy monolith. Linked light-cache
symbols have one instance. After the split, ordinary physics-box move,
static-box addition and removal took 10.5/9.2/9.0 s, with unchanged headers and
only `scene_objects.gen.cpp` compiled. The terrain layer selection scratch array
is initialized explicitly, avoiding GCC's conditional uninitialized warning.

Native make chooses its job count with `getconf _NPROCESSORS_ONLN` on the
execution host. This returned 24 on the measured PC; fewer visible logical CPUs
produce fewer jobs automatically, including CPUs constrained by WSL settings.

The generator's implementation templates live in `src/game_templates.inc`,
included by `templates.cpp`; there is no runtime parser splitting arbitrary
C++. Existing marker-owned monoliths upgrade on refresh. A legacy monolith
whose owner removed the marker remains intact and receives no subsystem sources.
A user-owned modern main keeps the `game_runtime.gen.hpp` include and continues
to receive generated helpers/subsystems. Returning to an owned legacy monolith
removes stale generated subsystem sources to avoid duplicate definitions.
Generated subsystem files and the shared helper header are always editor-owned.

The split also supports the format-v89 painted sky: `game_scene.gen.cpp` owns
texture acquisition and `game_collision.gen.cpp` builds the textured dome.
Refresh generated files after merging template changes; updating only the
user-ownable main cannot update those implementations. Vehicle handbrake logic
continues to live in the generated vehicle implementation header.

Remaining improvements include moving ordinary runtime settings out of headers
while retaining compile-time feature/layout decisions. Precompiled headers target
the small parsing share; compiler forks need their own evidence. See GCC's
[profiling options](https://gcc.gnu.org/onlinedocs/gcc/Developer-Options.html) and
[optimization levels](https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html).

To measure iteration, copy an example outside the tracked project, build it
once to warm the cache, then time a second `--build`. Also test a one-file script
edit, a scene edit, and an engine edit separately: feature and derived-table edits can
invalidate all six game units, which compile in parallel.
Compare repeated alternating runs; exclude installation and cold-cache builds
from incremental timings.

![Native build backend selected in Editor Preferences](img/native-build-backend.png)

### OpenVCL output failure audit

OpenVCL's assembly writer previously returned success without checking buffered
output errors. A valid minimal program compiled to Linux `/dev/full` returned
0 despite the rejected write. The writer now flushes the stream, checks its
state, emits `Could not write output` and returns failure. This covers both
`-o <file>` and stdout redirected by native make. It is a correctness fix,
not a compile-speed claim; optimization/scheduling flags stay unchanged.

The CLI regression failed before the fix and passed afterwards. The complete
OpenVCL suite passed (420 tests, 4,469 assertions). All 32 cached native engine
VU programs emitted byte-identical assembly with the production scheduling flags;
file output and redirected stdout both fail correctly on `/dev/full`. The editor
also built in Windows Release. Installing the updated compiler
changes the toolchain fingerprint, so the next native build refreshes its
compiler/engine cache once before returning to ordinary warmed iteration.

### Coming back from the Docker fallback

The container writes into the project through a bind mount **as root**, and on
Windows WSL stores that ownership in the file's metadata. A later native build
runs as your normal user, so every generated file the container left behind is
undeletable from WSL - `rm` reports *"Permission denied"* for the whole of
`bin/` and `obj/` even though the NTFS ACL grants you full control, and the
build fails on its first clean step:

```
[editor] Toolchain changed - rebuilding engine and game objects...
rm: cannot remove '.../examples/showcase/obj/gen': Permission denied
[editor] Native build failed.
```

`native-build.sh` handles this itself: when a native `rm` cannot remove one of
the generated trees it deletes it through Windows (`cmd.exe /c rd /s /q`), which
ignores the WSL metadata, and `make` recreates the tree as the current user
afterwards. Only `bin/`, `obj/` and the cached engine objects are ever dropped
this way - never sources or resources. To clear it by hand, delete the
project's `bin/` and `obj/` from Windows (Explorer, or `Remove-Item -Recurse
-Force`), not from the WSL shell.

Either clean puts the dropped tree's own `.gitignore` back. `bin/.gitignore`
and `obj/.gitignore` are committed files - they are what keeps those
otherwise-empty directories in git - so wiping the tree used to leave the
checkout showing a deleted tracked file after every toolchain change and every
*Build > Clean*. The file is preserved byte for byte, so a project that
customised it keeps its own version.

## Licences and provenance

Every redistributed source tree carries its upstream licence file. TyraX does
not bundle general-purpose Linux host binaries such as CMake, GCC or `rsync`:
they are dynamically linked to, and maintained by, the selected distribution;
duplicating an entire Linux userland would enlarge the installer substantially
and create a second security-update channel. The PS2-specific binaries are
either downloaded as the pinned official PS2DEV archive or built from the
redistributable sources shipped with TyraX.

The package also includes `THIRD-PARTY-LICENSES.md`, which records the exact
bases and the modification status. The downloaded PS2DEV archive is not
redistributed by TyraX; it comes directly from the official PS2DEV release and
its upstream licences and source links travel inside that distribution. No Sony `vcl` binary
is installed by the native path.
