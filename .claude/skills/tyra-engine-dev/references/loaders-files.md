# Loaders and file access (host:, cdrom0:)

Read when: you touch `loaders/` (`LeanObjLoader`, `TmdlLoader`, `TanmLoader`, `TsklLoader`, `png_loader`), `file/` (`FileUtils::fromCwd`), any asset path builder, or diagnose "Failed to load"/missing assets. Docs: docs/model-pipeline.md, docs/texture-atlasing.md, docs/ambient-occlusion.md, docs/emissive-materials.md.

## Loader contract: soft-fail
- New asset loaders: `TYRA_SOFT_ERROR` (debug/debug.hpp; logs the same delimited block the editor surfaces, no halt) + safe fallback; never `TYRA_ASSERT` on a missing file.
- `png_loader.cpp`: missing/empty texture → 8x8 magenta `makePlaceholderTexture`. `audio_song.cpp`: missing WAV → `load()` returns early, `play()` no-ops.
- Already non-fatal: `LeanObjLoader`/`TanmLoader`/`TsklLoader` return null (`nullptr` / empty `unique_ptr`) on a bad file (callers null-check); `AudioAdpcm::load` returns `nullptr`, `tryPlay` guards.
- Legacy `md2_loader` / TinyObjLoader `obj_loader` still assert — generated games don't use them.
- Placeholders/skips can silently shrink a scene's workload — see performance.md before benchmarking.

## `LeanObjLoader` (OBJ+MTL, host:/cdrom0:-safe) — now only the fallback path
Parsing semantics mirror the editor's `src/objparser.cpp` — **keep the two in sync**. Parses:
- `refl` sphere-map statement for reflective materials incl. TyraX `-rounded` (centroid-radial env normals for flat surfaces).
- `Ke` = emission floor of emissive materials (`# tyra-glow*` hint lines are editor-only; baked tables carry what the game needs).
- `# tyra-uvrect u0 v0 du dv` (written by the texture-atlas bake into baked .mtl): vertex UVs multiplied through it at load; `LeanMtlMaterial::uvRect` exposes it for the game's primitive builders.
- Sidecar `<model>.aov` (baked AO: "TXAO" + u32 count + one visibility byte per obj `v`) → per-vertex `vertexAo` bytes the game folds into its shade bake.

## `TmdlLoader` (`loaders/3d/tmdl_loader/`) — what generated games actually load
Binary static models (docs/model-pipeline.md). Reads the whole file sequentially and memcpys each part, because the stored layout IS `LeanObjMaterial::vertices`; triangulation, flat normals, material assignment, atlas UV rects, texture paths and LOD tiers were resolved by the editor's `templates::bakeStaticModels`. Layout lives in the editor's `src/tmdl.hpp` — **keep the two in sync**. Returns the same `LeanObjMesh` (one geometry path) with differences callers must know:
- texture names are already **cwd-relative** — do NOT prepend a directory;
- `LeanObjMaterial::lods` may carry decimated tiers (never from `.obj`);
- v3: `LeanObjMesh::shadowVertices`, a positions-only shadow proxy the flashlight's volumes extrude when the real mesh is over budget.
- 9216-vertex model: 286 ms → 39 ms load.
- Strip runs inside `.tmdl`: static-pipeline.md (`meshstrip::kRun`).

## Files over PS2 host fs / disc
- `fseek`/`ftell` are unreliable over `host:` — read into memory and parse there (the WAV parser walks RIFF chunks in memory).
- `cdrom0:` differs from `host:`: ISO9660 uses `\`, upper-case, `;1` suffix; `FileUtils::fromCwd` and the extension helpers convert. **Test asset-loading changes on BOTH boot paths** (host: via Build & Run; cdrom0: via Export PS2 ISO).
- **`getcwd()` may or may not end with a separator.** `fromCwd` was `cwd + file`, correct only for `host:/dir/bin/`; a current ps2sdk omits the slash → `.../binlivepad.bin` → PCSX2 "IopHLE: Denying access to path outside of ELF directory" (reads like the emulator sandbox, not a missing character), and the game opens NOTHING, its own log included. `fromCwd` inserts the separator itself and leaves a trailing `:` alone (`host:` + `file` is valid). Any new path builder owes the same care.
- `TYRA_LOG` never opens `cdrom0:LOG.TXT` for write (guard in `debug.cpp`; it wedged ISO boots).
- `isoexport` walks all of `bin/` — host-only caches must be skipped (build-and-toolchain.md, `RESDIR_SKIP`).
- **The BIOS CD driver (`cdvdman`) sees ONE sector of a directory** (64-entry table), one sector of the path table (128 dirs) and 16-byte names. A disc carrying `bin/`'s tree as-is booted and then lost every file past the first ~35 of a folder (PCSX2 IOP log: `open fail`). So the disc stores files as `_NN\FNNNN.BIN` (40 per bucket) + `TYRAFS.MAP`, and `src/file/disc_map.cpp` translates `cdrom0:` paths at **libcglue's `_libcglue_fdman_path_ops` open/stat** - ps2sdk's own `_libcglue_fdman_path_ops_t` from `ps2sdkapi.h` (detected by the fdman-era `LIBCGLUE_SUPPORT_NAMCO_SYSTEM_2x6` macro; never a hand-copied layout). An SDK without it falls back to `fromCwd` translating its own result, which is fine for LeanObjLoader (it derives siblings from bin/ names) but not tinyobj (`mtl_search_path` comes from the translated path) - printed once at load. Hooking the ops instead of `fromCwd` is deliberate: callers derive sibling paths from what `fromCwd` returned, so that must stay a `bin/` name. **The map is read on the main thread before any other thread exists** - by the first `cdrom0:` open (the early `PS2LINK.RUN` probe, before the IOP reboot) or at the latest by `FileUtils::prepareDiscMap()` in `Engine::initAll` after `irx.loadAll`, which also re-hooks over fileXio's table - there is no lock, so a lazy load from another thread would see a half-built map. The editor builds SYSTEM.CNF and the map in memory (`iso9660::FileEntry::inMemory`); never reintroduce a fixed temp-file name (raced parallel exports and Disc Layout's plan(), and was a /tmp symlink target). Host harness for `split`/`lookup`: `#include "disc_map.cpp"` with a stub `syslimits.h` (`#define NAME_MAX 256`) and a `FileUtils::getCwd` stub. docs/disc-image.md.

## Textures
Power-of-two sizes; PNG 32/24bpp or palettised 8/4bpp (palettised fastest on PS2). Residency: textures-vram.md.
