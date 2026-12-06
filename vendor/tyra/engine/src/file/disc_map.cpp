/*
# _____        ____   ___
#   |     \/   ____| |___|
#   |     |   |   \  |   |
#-----------------------------------------------------------------------
# Copyright 2022, tyra - https://github.com/h4570/tyra
# Licensed under Apache License 2.0
*/

// The disc map: how a game booted from an exported ISO finds bin/ files that
// are not stored under their bin/ names.
//
// The console's CD driver (cdvdman, in every BIOS) reads ONE sector of a
// directory and keeps names in a 16-byte field, so the editor's ISO export
// cannot put bin/'s tree on the disc as it is - an asset folder with a
// hundred files would be invisible past its first sector. It stores every
// file as "_NN\FNNNN.BIN" instead and writes TYRAFS.MAP at the disc root,
// one "<BIN PATH>\t<DISC PATH>" line per file (src/isoexport.cpp in the
// editor). Lines without a tab are comments.
//
// Translation happens at libcglue's path ops - the layer every fopen(),
// ifstream and stat() on the EE goes through - so it covers code that builds
// cdrom0: paths on its own (tinyobj opening an .mtl beside its .obj) and not
// only FileUtils::fromCwd. A cdrom0: path that is not in the map (or a disc
// without a map) still gets the ISO9660 spelling: upper case, '\' and ";1".
//
// LOADING happens on the main thread before any other thread exists: the
// first cdrom0: open reads it (in practice the engine's early PS2LINK.RUN
// probe, before the IOP reboot - PCSX2 log, 2026-12-06), and at the latest
// Engine::initAll's prepareDiscMap() does, right after the IOP modules are up
// (it also re-installs the hook over the table fileXio brought). So the audio
// and streaming threads never see a half-built map, and there is no lock. A
// map that cannot be read is retried a few times and then reported on the EE
// console ("TyraX disc map: ..."); it is never silently empty.
//
// THE HOOK uses ps2sdk's own _libcglue_fdman_path_ops_t from ps2sdkapi.h
// (no hand-copied layout: a field ps2sdk adds or moves is a compile error
// here, not a jump through garbage). An SDK whose ps2sdkapi.h predates fdman
// gets no hook; fromCwd then translates its own result, which covers every
// generated game (LeanObjLoader derives sibling paths from bin/ names) but
// not tinyobj's .mtl lookup - that combination is reported once at load.

#include <sys/stat.h>
#include <sys/types.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#if __has_include(<ps2sdkapi.h>)
#include <ps2sdkapi.h>
#endif

#include "file/file_utils.hpp"

// The fdman-era ps2sdkapi.h (PS2DEV v2.0.0 and later) is recognised by a
// macro it introduced alongside the path ops; an older header that merely
// shares the file name defines none of this.
#if defined(LIBCGLUE_SUPPORT_NAMCO_SYSTEM_2x6)
#define TYRA_DISC_MAP_HOOK 1
#else
#define TYRA_DISC_MAP_HOOK 0
#endif

namespace Tyra {
namespace {

constexpr const char* kMapKey = "TYRAFS.MAP";
constexpr int kLoadAttempts = 3;

bool g_loaded = false;      // the map was read, or given up on
bool g_hookActive = false;  // libcglue's path ops route through us
// The map, two allocations however many files: every key and value lives in
// one NUL-separated blob, and g_entries holds (keyOffset, valueOffset) pairs
// sorted by key for a binary search. An unordered_map of std::string was two
// heap blocks per file (most keys outgrow the SSO), ~200 KB of fragmented
// heap for a full disc on a 32 MB machine.
std::string g_blob;
std::vector<std::pair<uint32_t, uint32_t>> g_entries;

bool isCdrom(const char* p) { return std::strncmp(p, "cdrom", 5) == 0; }

// "cdrom0:\aster/./x/../glow.mtl;1" -> prefix "cdrom0:", key
// "ASTER\GLOW.MTL": upper case, '\' separators, no version, and "." / ".."
// segments resolved the way the editor's map keys are written (bin-relative,
// never with either).
void split(const char* path, std::string& prefix, std::string& key) {
  const char* colon = std::strchr(path, ':');
  const char* rest = colon ? colon + 1 : path;
  prefix.assign(path, rest - path);
  key.clear();
  std::string seg;
  auto flush = [&]() {
    if (seg.empty() || seg == ".") {
    } else if (seg == "..") {
      const size_t cut = key.find_last_of('\\');
      key.resize(cut == std::string::npos ? 0 : cut);
    } else {
      if (!key.empty()) key += '\\';
      key += seg;
    }
    seg.clear();
  };
  for (; *rest && *rest != ';'; rest++) {
    const char c = *rest;
    if (c == '/' || c == '\\')
      flush();
    else
      seg += (char)std::toupper((unsigned char)c);
  }
  flush();
}

const char* lookup(const std::string& key) {
  const char* blob = g_blob.c_str();
  auto it = std::lower_bound(
      g_entries.begin(), g_entries.end(), key,
      [blob](const std::pair<uint32_t, uint32_t>& e, const std::string& k) {
        return std::strcmp(blob + e.first, k.c_str()) < 0;
      });
  if (it == g_entries.end() || key != blob + it->first) return nullptr;
  return blob + it->second;
}

bool readMap() {
  // Opened by its own disc name; translate() passes this one key through
  // without loading, so the hook cannot recurse into here.
  FILE* f = std::fopen("cdrom0:\\TYRAFS.MAP;1", "rb");
  if (!f) return false;
  g_blob.clear();
  g_entries.clear();
  if (std::fseek(f, 0, SEEK_END) == 0) {
    const long size = std::ftell(f);
    if (size > 0) {
      g_blob.reserve((size_t)size + 1);
      g_entries.reserve((size_t)size / 24);
    }
    std::fseek(f, 0, SEEK_SET);
  }
  char line[512];
  bool skipping = false;  // inside an over-long line
  while (std::fgets(line, sizeof(line), f)) {
    const size_t len = std::strlen(line);
    const bool newline = len > 0 && line[len - 1] == '\n';
    if (skipping) {  // the tail of an over-long line
      skipping = !newline;
      continue;
    }
    if (!newline && !std::feof(f)) {  // a final line without '\n' is whole
      std::printf("TyraX disc map: skipped a line over %d bytes\n",
                  (int)sizeof(line) - 1);
      skipping = true;
      continue;
    }
    char* tab = std::strchr(line, '\t');
    if (!tab) continue;  // comments carry no tab
    *tab = '\0';
    char* value = tab + 1;
    value[std::strcspn(value, "\r\n")] = '\0';
    if (!*line || !*value) continue;
    const uint32_t k = (uint32_t)g_blob.size();
    g_blob.append(line).push_back('\0');
    const uint32_t v = (uint32_t)g_blob.size();
    g_blob.append(value).push_back('\0');
    g_entries.emplace_back(k, v);
  }
  std::fclose(f);
  const char* blob = g_blob.c_str();
  std::sort(g_entries.begin(), g_entries.end(),
            [blob](const std::pair<uint32_t, uint32_t>& a,
                   const std::pair<uint32_t, uint32_t>& b) {
              return std::strcmp(blob + a.first, blob + b.first) < 0;
            });
  return true;
}

void loadMap() {
  if (g_loaded) return;
  bool ok = false;
  for (int i = 0; i < kLoadAttempts && !ok; ++i) ok = readMap();
  g_loaded = true;
  if (!ok) {
    // An ISO exported before the map existed (or a hand-made disc) keeps the
    // bin/ tree and needs none. On a disc that HAS one, this line is the only
    // trace of why every asset fails to open.
    std::printf(
        "TyraX disc map: cannot read cdrom0:\\TYRAFS.MAP;1 - paths keep their "
        "bin/ names (fine for a disc exported before the map existed)\n");
    return;
  }
  std::printf("TyraX disc map: %d files%s\n", (int)g_entries.size(),
              g_hookActive ? "" : " (no libcglue path hook in this ps2sdk: "
                                  "tinyobj .mtl lookups will not resolve)");
}

// true = `out` holds the path to open instead of `in`
bool translate(const char* in, std::string& out) {
  if (!in || !isCdrom(in)) return false;
  std::string prefix, key;
  split(in, prefix, key);
  if (key.empty()) return false;
  if (key != kMapKey) {
    loadMap();
    if (const char* disc = lookup(key)) key = disc;
  }
  out = prefix + "\\" + key + ";1";
  return true;
}

#if TYRA_DISC_MAP_HOOK
_libcglue_fdman_path_ops_t g_orig;
_libcglue_fdman_path_ops_t g_hooked;

int hookedOpen(_libcglue_fdman_fd_info_t* info, const char* path, int flags,
               mode_t mode) {
  std::string t;
  if (translate(path, t)) return g_orig.open(info, t.c_str(), flags, mode);
  return g_orig.open(info, path, flags, mode);
}

int hookedStat(const char* path, struct stat* buf) {
  std::string t;
  if (translate(path, t)) return g_orig.stat(t.c_str(), buf);
  return g_orig.stat(path, buf);
}
#endif

}  // namespace

bool FileUtils::installDiscMap() {
#if TYRA_DISC_MAP_HOOK
  _libcglue_fdman_path_ops_t* cur = _libcglue_fdman_path_ops;
  if (cur == nullptr || cur->open == nullptr) return false;
  if (cur == &g_hooked) return true;
  // First install, or someone (fileXioInit) replaced the table since. A
  // table whose open is already ours is a copy of g_hooked - wrapping it
  // again would make hookedOpen call itself.
  if (cur->open == hookedOpen) {
    _libcglue_fdman_path_ops = &g_hooked;
    return g_hookActive = true;
  }
  g_orig = *cur;
  g_hooked = *cur;
  g_hooked.open = hookedOpen;
  if (g_orig.stat) g_hooked.stat = hookedStat;
  _libcglue_fdman_path_ops = &g_hooked;
  return g_hookActive = true;
#else
  return false;
#endif
}

void FileUtils::prepareDiscMap() {
  if (getCwd().rfind("cdrom", 0) != 0) return;  // host:, mass:, ps2link
  installDiscMap();
  loadMap();
}

std::string FileUtils::discPath(const std::string& path) {
  std::string t;
  return translate(path.c_str(), t) ? t : path;
}

}  // namespace Tyra
