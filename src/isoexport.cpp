#include "isoexport.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>

#include "iso9660.hpp"
#include "menubake.hpp"
#include "templates.hpp"  // bakedModelPath - bin/ holds artifacts, not sources

namespace fs = std::filesystem;

namespace isoexport {

// "res/hud/x.png" (project path) -> "hud/x.png" (bin/ path, next to the ELF)
static std::string binPathOf(std::string p) {
    if (p.rfind("res/", 0) == 0) p = p.substr(4);
    return p;
}

// "res/sfx/shot.wav" -> "sfx/shot.adpcm" (the build pipeline converts these)
static std::string adpcmPathOf(const std::string& p) {
    std::string b = binPathOf(p);
    size_t dot = b.find_last_of('.');
    if (dot != std::string::npos) b = b.substr(0, dot);
    return b + ".adpcm";
}

static std::string upper(std::string s) {
    for (char& c : s)
        if (c != '/') c = (char)std::toupper((unsigned char)c);
    return s;
}

struct OrderedFile {
    std::string rel, group;
    bool pinned = false;
    // On-disc name when it must differ from upper(rel): the ELF lands under the
    // project's title id ("SLUS_213.45"), the way a retail disc names its boot
    // file, while bin/ keeps the ELF's own name for every host: path.
    std::string isoName;
};

// Scans bin/ and orders everything by load group; iso-layout.txt pins move
// to the front (behind the ELF) but keep their group label for display.
static std::string orderFiles(const Project& p, std::vector<OrderedFile>& out,
                              bool* manualOrder, const LogFn& log) {
    const fs::path bin = fs::path(p.dir) / "bin";
    std::error_code ec;
    if (!fs::exists(fs::path(p.elfPath()), ec))
        return "ELF not found: " + p.elfPath() + " - build the project first.";

    std::set<std::string> remaining;  // bin-relative, '/'-separated
    for (const auto& e : fs::recursive_directory_iterator(bin, ec)) {
        if (!e.is_regular_file(ec)) continue;
        std::string rel = fs::relative(e.path(), bin, ec).generic_string();
        if (rel.empty() || fs::path(rel).filename().string().front() == '.') continue;
        if (fs::path(rel).extension() == ".iso") continue;
        // runtime artifacts of previous host runs - never ship them
        if (rel == "log.txt" || rel == "ps2link.run" || rel == "launch.scene") continue;
        // Devkit runtime files + the unstripped symbol copy: work artifacts of
        // a debug session, never disc content (docs/devkit.md).
        if (rel == "livedbg.bin" || rel == "livedbg.cmd" ||
            rel == "livelink.bin" || rel == "livelink.sig" ||
            rel == "livelogic.bin" || rel == "crash.txt")
            continue;
        // Host bake caches that a build no longer copies into bin/ (the
        // Makefile skips them), but an older bin/ still carries: the GI solve
        // and the baked shadow decals. Nothing on the console reads either -
        // what ships is the PIXELS they produce, in aomap/, aoatlas/ and
        // shadowatlas/ - and a GI cache is megabytes of disc for nothing.
        if (rel.rfind("gi/", 0) == 0 || rel.rfind("shadow/", 0) == 0) continue;
        if (rel.size() > 4 && rel.compare(rel.size() - 4, 4, ".sym") == 0)
            continue;
        remaining.insert(rel);
    }
    if (remaining.empty()) return "bin/ is empty - build the project first.";

    // Automatic order: group rules over the full file set.
    std::vector<OrderedFile> autoOrder;
    auto take = [&](const std::string& rel, const std::string& group) {
        auto it = remaining.find(rel);
        if (it == remaining.end()) return;
        autoOrder.push_back({rel, group, false});
        remaining.erase(it);
    };

    take(p.elfName(), "boot");
    // The ELF exists (checked above) but the bin/ scan did not yield it - a
    // name that leaves bin/ ("../x") or starts with a dot. Everything below
    // indexes autoOrder.front() as the boot file, so stop here.
    if (autoOrder.empty())
        return "the ELF '" + p.elfName() + "' is not a file inside bin/ - "
               "check the project name.";
    autoOrder.front().isoName = project::discBootFileName(p);
    for (const HudImage& h : p.hud) take(binPathOf(h.imagePath), "startup");
    for (const HudBar& b : p.hudBars) {
        if (!b.fillImage.imagePath.empty())
            take(binPathOf(b.fillImage.imagePath), "startup");
        if (!b.frameImage.imagePath.empty())
            take(binPathOf(b.frameImage.imagePath), "startup");
    }
    take("hud/use.png", "startup");
    take("hud/loading.png", "startup");
    take("hud/loading-white.png", "startup");
    // Loading screens draw during every scene load (including boot), so their
    // assets sit with the startup group. Text sprites use the same
    // screen-index mangle as the save-time bake ("ls-<i>-<name>").
    for (size_t si = 0; si < p.loadingScreens.size(); ++si) {
        const LoadingScreenDef& ls = p.loadingScreens[si];
        for (const HudImage& h : ls.images) take(binPathOf(h.imagePath), "startup");
        for (const LoadingBar& b : ls.bars)
            if (!b.segImage.imagePath.empty())
                take(binPathOf(b.segImage.imagePath), "startup");
        for (const HudText& t : ls.texts)
            take("hud/" + menubake::textFileName("ls-" + std::to_string(si) + "-" + t.name),
                 "startup");
        for (const LoadingAnim& a : ls.anims)
            for (const HudImage& f : a.frames) take(binPathOf(f.imagePath), "startup");
        if (ls.waitForButton)
            take("hud/" + menubake::textFileName("ls-" + std::to_string(si) + "-continue"),
                 "startup");
    }
    // Boot splash images (shown before the first scene) belong to startup too.
    for (const SplashScreen& s : p.splashScreens)
        if (!s.image.imagePath.empty()) take(binPathOf(s.image.imagePath), "startup");
    for (const std::string& s : p.sounds) take(adpcmPathOf(s), "startup");
    for (const SceneData& s : p.scenes) {
        const std::string group = "scene:" + s.name;
        // The terrain material is compiled away (its Kd + texture index are
        // baked); only its map_Kd texture reaches the disc - group that.
        const std::string terrainTex =
            project::resolveTerrainMaterial(p, project::resolvedSettings(p, s).terrainMaterial)
                .texture;
        if (!terrainTex.empty()) take(binPathOf(terrainTex), group);
        for (const SceneObject& o : s.objects) {
            if (!o.materialPath.empty()) take(binPathOf(o.materialPath), group);
            // Models ship as build artifacts - a static .obj as its baked
            // .tmdl, an animated .glb as its .tskl - so the scene group has to
            // claim the artifact name. The source name is still tried: a
            // project whose bake was skipped keeps working (and it costs
            // nothing when the file is not in bin/).
            if (!o.modelPath.empty()) {
                take(binPathOf(templates::bakedModelPath(o.modelPath,
                                                         o.materialPath)),
                     group);
                take(binPathOf(o.modelPath), group);
            }
        }
    }
    for (const std::string& m : p.music) take(binPathOf(m), "music");
    for (const auto& rel : std::set<std::string>(remaining)) take(rel, "other");

    // Manual pins: <project>/iso-layout.txt, one bin-relative path per line.
    std::set<std::string> pinned;
    std::vector<std::string> pinOrder;
    {
        std::ifstream layout(fs::path(p.dir) / "iso-layout.txt");
        std::string line;
        while (std::getline(layout, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            size_t b = line.find_first_not_of(" \t");
            if (b == std::string::npos || line[b] == '#') continue;
            line = line.substr(b, line.find_last_not_of(" \t") - b + 1);
            std::replace(line.begin(), line.end(), '\\', '/');
            if (line == p.elfName()) continue;  // always first anyway
            bool inBin = false;
            for (const auto& f : autoOrder) inBin |= (f.rel == line);
            if (!inBin) {
                if (log) log("[editor] iso-layout.txt: '" + line + "' is not in bin/ - skipped.");
                continue;
            }
            if (pinned.insert(line).second) pinOrder.push_back(line);
        }
    }
    if (manualOrder) *manualOrder = !pinOrder.empty();

    out.clear();
    out.push_back(autoOrder.front());  // the ELF
    for (const auto& rel : pinOrder)
        for (const auto& f : autoOrder)
            if (f.rel == rel) out.push_back({f.rel, f.group, true, f.isoName});
    for (size_t i = 1; i < autoOrder.size(); ++i)
        if (!pinned.count(autoOrder[i].rel)) out.push_back(autoOrder[i]);
    return "";
}

// SYSTEM.CNF, generated in memory; \r\n like retail discs. bootName is the
// ELF's name ON THE DISC - the project's title id ("SLUS_213.45"), or the ELF
// name squeezed into 8.3 for a project without one.
static std::string systemCnfText(const std::string& bootName) {
    return "BOOT2 = cdrom0:\\" + bootName + ";1\r\nVER = 1.00\r\n";
}

// The .iso's file name from the project name, which comes from a project file
// and may hold anything: only the name's own characters survive, so a
// "../../x" project cannot write outside its folder.
static std::string isoFileName(const std::string& name) {
    std::string out;
    for (char c : name)
        out += (c == '/' || c == '\\' || c == ':' || (unsigned char)c < 0x20) ? '_' : c;
    if (out.find_first_not_of(". ") == std::string::npos) out = "game";
    return out + ".iso";
}

// THE PS2'S CD DRIVER IS NOT A GENERAL ISO9660 READER, and a disc that a PC
// mounts happily can still be unreadable on the console. cdvdman - the IOP
// module in every BIOS, the one retail games and our game both open files
// through (ps2sdk's iop/cdvd/cdvdman is a faithful reimplementation) - looks a
// file up by reading exactly ONE 2048-byte sector of its directory into a
// 64-entry table (CD_cachefile), reads exactly one sector of the path table
// into a 128-entry table (CD_newmedia), and copies names into a 16-byte
// field. A directory whose records spill past its first sector simply does
// not contain the rest as far as the console is concerned: bin/'s asset
// folders hold well over a hundred files each, so every file sorting after
// the first ~35 failed to open ("open fail" in PCSX2's IOP log) and the game
// came up without most of its models, textures and materials.
//
// So the disc does not carry bin/'s tree. Every file lands in a bucket
// directory under a short generated 8.3 name ("_03/F0123.BIN"), at most
// kBucketFiles per bucket so each directory fits in one sector, and
// TYRAFS.MAP (beside the boot ELF) records "logical path -> disc path". The
// engine reads the map on its first cdrom0: open and translates every path
// at libcglue's open/stat (vendor/tyra/engine/src/file/disc_map.cpp), so game
// code - and tinyobj's mtl lookups next to an .obj - keep using bin/ names.
// Buckets are filled in LAYOUT order, so files loaded together also share a
// directory sector, which is the one sector cdvdman caches.
static constexpr int kBucketFiles = 40;  // 68 + 40 * 44 B = 1828 B < 2048
static constexpr int kMaxBuckets = 48;   // root: ~3 files + 48 dir records < 2048
static constexpr const char* kMapName = "TYRAFS.MAP";

// The map's key for a bin-relative path: how the engine normalises a cdrom0:
// path before looking it up (upper case, '\' separators, no ";1").
static std::string mapKey(const std::string& rel) {
    std::string k = upper(rel);
    std::replace(k.begin(), k.end(), '/', '\\');
    return k;
}

// Shared by plan() and build(): ordered files -> iso9660 entries + the map.
// owners[i] is the OrderedFile behind entries[i] (nullptr for SYSTEM.CNF and
// the map, which the editor generates - in memory, never as a temp file).
static std::string makeEntries(const Project& p, const std::vector<OrderedFile>& ordered,
                               std::vector<iso9660::FileEntry>* entries,
                               std::vector<const OrderedFile*>* owners) {
    const fs::path bin = fs::path(p.dir) / "bin";
    const int dataFiles = (int)ordered.size() - 1;  // everything but the ELF
    if (dataFiles > kBucketFiles * kMaxBuckets)
        return "too many files for a PS2 disc: " + std::to_string(dataFiles) +
               " (the console's CD driver can address at most " +
               std::to_string(kBucketFiles * kMaxBuckets) + ")";
    std::set<std::string> keys;
    std::string map =
        "# TyraX disc map: one <bin/ path> TAB <disc path> line per file, read at\n"
        "# engine boot (docs/disc-image.md). Lines without a tab are comments.\n";
    iso9660::FileEntry cnf;
    cnf.isoPath = "SYSTEM.CNF";
    cnf.inMemory = true;
    cnf.data = systemCnfText(project::discBootFileName(p));
    entries->push_back(std::move(cnf));
    owners->push_back(nullptr);
    size_t mapEntry = 0;
    for (size_t i = 0; i < ordered.size(); ++i) {
        const OrderedFile& f = ordered[i];
        std::string isoPath;
        if (i == 0) {
            isoPath = f.isoName.empty() ? upper(f.rel) : f.isoName;  // the boot ELF
        } else {
            const int n = (int)i - 1;
            char buf[32];
            std::snprintf(buf, sizeof(buf), "_%02d/F%04d.BIN", n / kBucketFiles, n);
            isoPath = buf;
            // The map is one "key<TAB>value" line per file: a tab or a line
            // break in a name would split its line and silently drop it.
            if (f.rel.find_first_of("\t\r\n") != std::string::npos)
                return "file name with a tab or line break cannot go on a disc: " + f.rel;
            const std::string key = mapKey(f.rel);
            if (!keys.insert(key).second)
                return "name collision after upper-casing: " + f.rel;
            std::string disc = isoPath;
            std::replace(disc.begin(), disc.end(), '/', '\\');
            map += key + "\t" + disc + "\n";
        }
        entries->push_back({bin / f.rel, isoPath});
        owners->push_back(&f);
        if (i == 0) {  // the map sits right behind the ELF: it is read first
            iso9660::FileEntry m;
            m.isoPath = kMapName;
            m.inMemory = true;
            mapEntry = entries->size();
            entries->push_back(std::move(m));
            owners->push_back(nullptr);
        }
    }
    if (mapEntry) (*entries)[mapEntry].data = std::move(map);
    return "";
}

std::string plan(const Project& p, Plan* out, const LogFn& log) {
    std::vector<OrderedFile> ordered;
    std::string err = orderFiles(p, ordered, &out->manualOrder, log);
    if (!err.empty()) return err;

    std::vector<iso9660::FileEntry> entries;
    std::vector<const OrderedFile*> owners;
    err = makeEntries(p, ordered, &entries, &owners);
    if (err.empty()) {
        iso9660::PlannedImage img;
        err = iso9660::plan(entries, &img);
        if (err.empty()) {
            out->items.clear();
            out->dataStartLba = img.dataStartLba;
            out->totalSectors = img.totalSectors;
            for (size_t i = 0; i < img.files.size(); ++i) {
                const auto& f = img.files[i];
                PlanItem item;
                item.isoPath = f.isoPath;
                item.lba = f.lba;
                item.size = f.size;
                item.sectors = (f.size + 2047) / 2048;
                if (!owners[i]) {
                    item.group = "boot";
                } else {
                    item.relPath = owners[i]->rel;
                    item.group = owners[i]->group;
                    item.pinned = owners[i]->pinned;
                }
                out->items.push_back(item);
            }
        }
    }
    return err;
}

std::string build(const Project& p, const LogFn& log) {
    std::vector<OrderedFile> ordered;
    bool manual = false;
    std::string err = orderFiles(p, ordered, &manual, log);
    if (!err.empty()) return err;
    if (manual) log("[editor] Applied pinned order from iso-layout.txt.");

    std::vector<iso9660::FileEntry> entries;
    std::vector<const OrderedFile*> owners;
    std::map<std::string, const OrderedFile*> byIso;
    err = makeEntries(p, ordered, &entries, &owners);

    fs::path iso;
    std::vector<iso9660::PlacedFile> placed;
    if (err.empty()) {
        std::string volume = upper(p.name).substr(0, 32);
        for (char& c : volume)
            if (std::string("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_").find(c) ==
                std::string::npos)
                c = '_';
        for (size_t i = 0; i < entries.size(); ++i) byIso[entries[i].isoPath] = owners[i];
        iso = fs::path(p.dir) / isoFileName(p.name);
        err = iso9660::write(iso, volume, entries, &placed);
    }
    std::error_code ec;
    if (!err.empty()) return err;

    log("[editor] Disc layout (LBA order = physical order):");
    for (const auto& f : placed) {
        const OrderedFile* of = byIso.count(f.isoPath) ? byIso[f.isoPath] : nullptr;
        std::string group = of ? of->group : "boot";
        if (of && of->pinned) group += "*";
        // The disc name, then the bin/ file it carries (the map's two columns).
        std::string name = f.isoPath;
        if (of && upper(of->rel) != f.isoPath) name += "  <- " + of->rel;
        char line[512];
        snprintf(line, sizeof(line), "[editor]   LBA %6u  %9u B  %-12s %s", f.lba, f.size,
                 group.c_str(), name.c_str());
        log(line);
    }
    log("[editor] Boot file: " + project::discBootFileName(p) +
        " (SYSTEM.CNF BOOT2)" +
        (p.settings.titleId.empty()
             ? " - no title id set, so the ELF's own name; Project "
               "Preferences > Build & debug assigns one."
             : ", saves in mc0:" + project::saveGameDirName(p)));
    char sum[256];
    snprintf(sum, sizeof(sum), "[editor] ISO written: %s (%.1f MB, %zu files)",
             iso.string().c_str(), (double)fs::file_size(iso, ec) / (1024.0 * 1024.0),
             placed.size());
    log(sum);
    log("[editor] Boot it in PCSX2 (System > Start File) or burn to DVD-R. Tip: "
        "Project > Disc Layout... reorders files on the disc.");
    return "";
}

std::string saveManualOrder(const Project& p, const std::vector<std::string>& relPaths) {
    const fs::path file = fs::path(p.dir) / "iso-layout.txt";
    std::error_code ec;
    if (relPaths.empty()) {
        fs::remove(file, ec);
        return "";
    }
    std::ofstream f(file, std::ios::trunc);
    if (!f) return "cannot write " + file.string();
    f << "# Disc order for Export PS2 ISO (bin-relative paths, top = lowest LBA).\n"
         "# Managed by the editor's Disc Layout window; delete this file to\n"
         "# return to the automatic group order.\n";
    for (const auto& rel : relPaths) f << rel << "\n";
    if (!f) return "cannot write " + file.string();
    return "";
}

}  // namespace isoexport
