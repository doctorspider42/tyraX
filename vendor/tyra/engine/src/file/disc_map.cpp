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
// editor).
//
// Translation happens at libcglue's path ops - the layer every fopen(),
// ifstream and stat() on the EE goes through - so it covers code that builds
// cdrom0: paths on its own (tinyobj opening an .mtl beside its .obj) and not
// only FileUtils::fromCwd. A cdrom0: path that is not in the map (or a disc
// without a map) still gets the ISO9660 spelling: upper case, '\' and ";1".
//
// The hook is installed lazily from fromCwd and re-installed when something
// (fileXio's init) swaps the ops table afterwards. The symbol is WEAK: an
// older ps2sdk without libcglue's fdman has no such table, and there
// fromCwd translates its own result instead.

#include <sys/stat.h>
#include <sys/types.h>

#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>

#include "file/file_utils.hpp"

namespace {

// Layout mirror of ps2sdk's _libcglue_fdman_path_ops_t (ps2sdkapi.h). The
// header is deliberately not included: older SDKs declare different things
// under that name, and only the first and sixth slots are touched here.
struct PathOps {
  int (*open)(void* info, const char* path, int flags, mode_t mode);
  void* remove;
  void* rename;
  void* mkdir;
  void* rmdir;
  int (*stat)(const char* path, struct stat* buf);
  void* readlink;
  void* symlink;
};

}  // namespace

extern "C" {
extern PathOps* _libcglue_fdman_path_ops __attribute__((weak));
}

namespace Tyra {
namespace {

PathOps g_orig;
PathOps g_hooked;
bool g_loaded = false;
bool g_loading = false;
std::unordered_map<std::string, std::string>* g_map = nullptr;

bool isCdrom(const char* p) { return std::strncmp(p, "cdrom", 5) == 0; }

// "cdrom0:\aster/glow.mtl;1" -> prefix "cdrom0:", key "ASTER\GLOW.MTL"
void split(const char* path, std::string& prefix, std::string& key) {
  const char* colon = std::strchr(path, ':');
  const char* rest = colon ? colon + 1 : path;
  prefix.assign(path, rest - path);
  while (*rest == '\\' || *rest == '/') rest++;
  key.clear();
  for (; *rest && *rest != ';'; rest++) {
    const char c = *rest;
    key += c == '/' ? '\\' : (char)std::toupper((unsigned char)c);
  }
}

void loadMap() {
  if (g_loaded || g_loading) return;
  g_loading = true;
  g_map = new std::unordered_map<std::string, std::string>();
  // Opened by its own disc name - it is not in itself, so the hook (if any)
  // passes this through untouched.
  FILE* f = std::fopen("cdrom0:\\TYRAFS.MAP;1", "rb");
  if (f) {
    char line[512];
    while (std::fgets(line, sizeof(line), f)) {
      if (line[0] == '#') continue;
      char* tab = std::strchr(line, '\t');
      if (!tab) continue;
      *tab = '\0';
      char* end = tab + 1 + std::strcspn(tab + 1, "\r\n");
      *end = '\0';
      (*g_map)[line] = tab + 1;
    }
    std::fclose(f);
  }
  g_loading = false;
  g_loaded = true;
}

// true = `out` holds the path to open instead of `in`
bool translate(const char* in, std::string& out) {
  if (!in || !isCdrom(in)) return false;
  loadMap();
  std::string prefix, key;
  split(in, prefix, key);
  if (key.empty()) return false;
  if (g_map) {
    auto it = g_map->find(key);
    if (it != g_map->end()) key = it->second;
  }
  out = prefix + "\\" + key + ";1";
  return true;
}

int hookedOpen(void* info, const char* path, int flags, mode_t mode) {
  std::string t;
  if (!g_loading && translate(path, t))
    return g_orig.open(info, t.c_str(), flags, mode);
  return g_orig.open(info, path, flags, mode);
}

int hookedStat(const char* path, struct stat* buf) {
  std::string t;
  if (!g_loading && translate(path, t)) return g_orig.stat(t.c_str(), buf);
  return g_orig.stat(path, buf);
}

}  // namespace

bool FileUtils::installDiscMap() {
  if (&_libcglue_fdman_path_ops == nullptr) return false;  // pre-fdman SDK
  PathOps* cur = _libcglue_fdman_path_ops;
  if (cur == nullptr || cur->open == nullptr) return false;
  if (cur == &g_hooked) return true;
  // First install, or someone (fileXioInit) replaced the table since.
  g_orig = *cur;
  g_hooked = *cur;
  g_hooked.open = hookedOpen;
  if (g_orig.stat) g_hooked.stat = hookedStat;
  _libcglue_fdman_path_ops = &g_hooked;
  return true;
}

std::string FileUtils::discPath(const std::string& path) {
  std::string t;
  return translate(path.c_str(), t) ? t : path;
}

}  // namespace Tyra
