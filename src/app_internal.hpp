// Private helpers shared by app.cpp and the App:: subsystem TUs split out of
// it (props_ui.cpp, flowgraph_ui.cpp, hud_ui.cpp, cutscene_ui.cpp,
// mateditor_ui.cpp, devkit_ui.cpp - see the source map in the tyra-editor-dev
// skill). NOT an interface: App's own members are declared in app.hpp and the
// split TUs define them there, exactly like assetbrowser.cpp and
// save_assets.cpp already do.
//
// Everything here was a file-scope `static` in app.cpp that more than one of
// those TUs calls, so it needed one home instead of a copy per file. That is
// the ONLY reason for something to be in here - a helper used by a single TU
// belongs in that TU, and this header is compiled seven times, so keep it
// small and keep its includes cheap.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

#include <imgui.h>

#include "widgets.hpp"

#include "platform.hpp"

// ---------------------------------------------------------------------------
// Native pickers, one kind per thing the editor imports. The dialogs
// themselves live in platform.cpp (comdlg32/IFileOpenDialog on Windows,
// zenity/kdialog elsewhere) - here we only name the filters.
// ---------------------------------------------------------------------------
enum class PickKind { Folder, Solution, ObjModel, Mtl, Png, Wav, Ttf, Executable, CamTake };

inline std::string pickPath(PickKind kind) {
    // Every filter list ends with All files, so a user whose asset carries an
    // unusual extension is never locked out of importing it.
    static const platform::FileFilter kAll{"All files (*)", {"*"}};
    switch (kind) {
        case PickKind::Solution:
            return platform::pickFile("Open Tyra project",
                                      {{"Tyra project (*.tyra)", {"*.tyra"}}, kAll});
        case PickKind::ObjModel:
            return platform::pickFile(
                "Import 3D model (.glb/.fbx = animated)",
                {{"3D model (*.obj, *.glb, *.fbx)", {"*.obj", "*.glb", "*.fbx"}},
                 {"Wavefront model (*.obj)", {"*.obj"}},
                 {"Animated glTF binary (*.glb)", {"*.glb"}},
                 {"Animated FBX (*.fbx)", {"*.fbx"}},
                 kAll});
        case PickKind::Mtl:
            return platform::pickFile("Import material library",
                                      {{"Material library (*.mtl)", {"*.mtl"}}, kAll});
        case PickKind::Png:
            return platform::pickFile("Import PNG image",
                                      {{"PNG image (*.png)", {"*.png"}}, kAll});
        case PickKind::Wav:
            return platform::pickFile("Import WAV (16-bit 22kHz recommended)",
                                      {{"WAV audio (*.wav)", {"*.wav"}}, kAll});
        case PickKind::Ttf:
            return platform::pickFile(
                "Import menu font",
                {{"TrueType font (*.ttf, *.otf)", {"*.ttf", "*.otf"}}, kAll});
        case PickKind::Executable: {
            // An executable has no extension outside Windows, so the "only
            // executables" filter would hide every candidate there.
            const std::string pat = std::string("*") + platform::exeSuffix();
            return platform::pickFile("Select PCSX2 executable",
                                      {{"Executable (" + pat + ")", {pat}}, kAll});
        }
        case PickKind::CamTake:
            return platform::pickFile(
                "Import camera take (phone AR recording)",
                {{"Camera take (*.hfcs, *.csv)", {"*.hfcs", "*.csv"}},
                 {"CamTrackAR composite shot (*.hfcs)", {"*.hfcs"}},
                 {"Camera take CSV (*.csv)", {"*.csv"}},
                 kAll});
        case PickKind::Folder:
            break;
    }
    return platform::pickFolder("Select folder");
}

inline std::string pickFolder() { return pickPath(PickKind::Folder); }
inline std::string pickSolutionFile() { return pickPath(PickKind::Solution); }
inline std::string pickModelFile() { return pickPath(PickKind::ObjModel); }
inline std::string pickMtlFile() { return pickPath(PickKind::Mtl); }
inline std::string pickPngFile() { return pickPath(PickKind::Png); }
inline std::string pickWavFile() { return pickPath(PickKind::Wav); }
inline std::string pickTtfFile() { return pickPath(PickKind::Ttf); }
inline std::string pickExeFile() { return pickPath(PickKind::Executable); }

// Asset filenames flow into shell command lines (e.g. the adpenc wav->adpcm
// loop in runner.cpp), Makefiles and ISO9660 paths - none of which reliably
// tolerate spaces or shell-special characters. Fold anything outside
// [A-Za-z0-9._-] to '_' at import time so the file we copy into res/ and the
// relative path we store always match and stay pipeline-safe.
inline std::string sanitizeAssetName(const std::string& fileName) {
    std::string out = fileName;
    for (char& c : out) {
        const bool safe = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                          (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
        if (!safe) c = '_';
    }
    return out;
}

// Meters per file unit for the unit presets the model-size dialogs offer
// (the import window and Model size).
inline constexpr float kUnitPresetMeters[3] = {1.0f, 0.01f, 0.0254f};
// Which preset a stored size matches (3 = none of them, "Custom").
inline int unitPresetIndex(float meters) {
    for (int i = 0; i < 3; ++i)
        if (std::fabs(meters - kUnitPresetMeters[i]) < 1e-6f) return i;
    return 3;
}

// Size of a file in bytes, or 0 when it is absent/unreadable (a deleted or
// not-yet-written log reads as 0 - which is exactly the "shrank" signal the
// game-error catcher wants).
inline size_t fileSizeOr0(const std::string& path) {
    std::error_code ec;
    const auto n = std::filesystem::file_size(path, ec);
    return ec ? 0 : (size_t)n;
}

// Reads at most maxBytes from the end of a text file (emulog.txt can grow
// across long sessions). Returns "" when the file is absent or unreadable.
inline std::string readTextFileTail(const std::string& path, size_t maxBytes) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return "";
    const std::streamoff size = in.tellg();
    if (size <= 0) return "";
    const size_t want = (size_t)size < maxBytes ? (size_t)size : maxBytes;
    in.seekg(size - (std::streamoff)want, std::ios::beg);
    std::string data(want, '\0');
    in.read(data.data(), (std::streamsize)want);
    data.resize((size_t)in.gcount());
    // Drop a partial first line when we started mid-file.
    if ((size_t)size > maxBytes) {
        const size_t nl = data.find('\n');
        if (nl != std::string::npos) data.erase(0, nl + 1);
    }
    return data;
}

// ImGui's own std::string bridge (imgui_stdlib.cpp from upstream misc/ is
// not in the build): the widget writes into the string's own buffer and asks
// for a bigger one through this callback, so the field has no length limit.
inline int growString(ImGuiInputTextCallbackData* d) {
    if (d->EventFlag != ImGuiInputTextFlags_CallbackResize) return 0;
    auto* s = static_cast<std::string*>(d->UserData);
    s->resize((size_t)d->BufTextLen);
    d->Buf = s->data();
    return 0;
}

// A PROSE field: one row high while the text is one row, taller as it wraps or
// gains newlines, up to a cap it starts scrolling at. For the few things in
// this editor written in sentences - the World Facts descriptions, and the
// note a Comment object carries.
//
// Two things a single-line helper gets wrong for a paragraph. Its buffer is a
// fixed size, and prose written by hand or by an example's build script runs
// several times that, so opening the field would silently truncate one - hence
// the resize callback. And prose WRAPS, which a single-line field answers by
// scrolling sideways, one word visible at a time.
//
// The wrap width is measured a shade narrow on purpose. ImGui wraps against
// the inner width of the child window the widget builds, which depends on
// whether a scrollbar is up; guessing narrow costs at most one spare row, and
// guessing wide would leave the last row clipped below the box.
inline void inputTextProse(const char* id, std::string& value, bool* changed,
                           int maxRows = 12) {
    const ImGuiStyle& st = ImGui::GetStyle();
    const float rowH = ImGui::GetTextLineHeight();
    const float wrap = std::max(
        ImGui::GetFontSize() * 2.0f,
        ImGui::CalcItemWidth() - st.FramePadding.x * 2.0f - st.ScrollbarSize -
            2.0f);
    float textH = value.empty()
                      ? rowH
                      : ImGui::CalcTextSize(value.c_str(), nullptr, false, wrap).y;
    // A trailing newline draws no glyphs, so the measurement misses the row the
    // caret is sitting on - the one case where the box would otherwise grow
    // only after the NEXT character is typed.
    if (!value.empty() && value.back() == '\n') textH += rowH;
    int rows = (int)(textH / rowH + 0.5f);
    if (rows < 1) rows = 1;
    if (rows > maxRows) rows = maxRows;

    const ImVec2 size(0.0f, rows * rowH + st.FramePadding.y * 2.0f);
    const bool edited = ImGui::InputTextMultiline(
        id, value.data(), value.capacity() + 1, size,
        ImGuiInputTextFlags_WordWrap | ImGuiInputTextFlags_CallbackResize,
        growString, &value);
    (void)edited;
    if (ImGui::IsItemDeactivatedAfterEdit() && changed) *changed = true;
}

// Compact help marker: a dimmed "(?)" on the same line as the preceding widget
// that reveals its explanation on hover, instead of unrolling a multi-paragraph
// description inline. Keeps the dense Preferences dialogs from running several
// screens tall - the same idiom the Layers list already uses.
// Inside the Properties panel's label-left rows the help goes on the row's
// caption instead (ui::RowHelp: dotted underline + hover), so a field can fill
// the row without a marker being pushed off its end.
inline void prefHelp(const char* tip) {
    if (ui::RowHelp(tip)) return;
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tip);
}

// prefHelp's idea applied to a WRAPPED sentence: the short version on screen,
// the long one on hover. It cannot use prefHelp itself, because that marker is
// placed with SameLine - and after a wrapped block SameLine lands beside the
// FIRST line, or off the right edge entirely when the last line happens to fill
// the width. A narrow docked panel does both, and a "(?)" nobody can see is the
// same thing as no explanation at all. So the marker flows INSIDE the text,
// where wrapping can never strand it, and the whole sentence is the hover
// target rather than one 12-pixel glyph.
inline void textWrappedHelp(const char* text, const char* tip) {
    std::string s(text);
    s += "  (?)";
    ImGui::TextWrapped("%s", s.c_str());
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tip);
}

// Player speeds are STORED as movement per 1/50 s - the generated game's step
// unit - which is a miserable thing to type. Both places that edit them (the
// project defaults and a Player object) show units per SECOND, with the
// metric equivalent in the field's own text. `ups` is the project's world
// scale (docs/world-scale.md). The drag is LOGARITHMIC over 0.01..500
// units/s: it moves by a fraction of the value, the same feel at 0.5 and 50.
//
// Every speed row is one plain inspector field of the SAME width - nothing
// trails it (a trailing button once narrowed the Run row and got clipped out
// of sight). `suffix` rides in the field text when it fits; on a narrow panel
// the metres go first, then the suffix - the number never does.
inline void speedFieldFormat(char* fmt, size_t n, float perSec, float ups, const char* suffix) {
    const float metres = perSec / (ups > 0.0001f ? ups : 1.0f);
    const float fieldW = ImGui::GetContentRegionAvail().x * 0.66f -
                         ImGui::GetStyle().FramePadding.x * 2.0f;
    char probe[128];
    auto fits = [&](const char* f) {
        snprintf(probe, sizeof probe, f, perSec);
        return ImGui::CalcTextSize(probe).x <= fieldW;
    };
    // The suffix ("(auto)") outlives the metres: it says what the number IS.
    if (suffix && *suffix) {
        snprintf(fmt, n, "%%.2f units/s  \xC2\xB7  %.2f m/s  %s", metres, suffix);
        if (fits(fmt)) return;
        snprintf(fmt, n, "%%.2f units/s  %s", suffix);
        if (fits(fmt)) return;
    }
    snprintf(fmt, n, "%%.2f units/s  \xC2\xB7  %.2f m/s", metres);
    if (fits(fmt)) return;
    snprintf(fmt, n, "%%.2f units/s");
}

inline bool walkSpeedDrag(const char* label, float& stored, float ups,
                          bool* committed = nullptr) {
    float perSec = stored * 50.0f;
    char fmt[96];
    speedFieldFormat(fmt, sizeof fmt, perSec, ups, nullptr);
    const bool changed =
        ui::DragFloat(label, &perSec, 0.05f, 0.01f, 500.0f, fmt, ImGuiSliderFlags_Logarithmic);
    if (changed) stored = perSec / 50.0f;
    if (committed) *committed |= ImGui::IsItemDeactivatedAfterEdit();
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("A person walks ~1.4 m/s; most games run the player at 4-6 m/s.\n"
                          "Ctrl+click types a value.");
    return changed;
}

// A speed tier that may be UNSET (docs/player-speeds.md): `stored` 0 means
// "auto", and what auto resolves to is `inherited` (the caller resolves it
// through project::playerRunSpeed / playerSprintSpeed, the functions codegen
// bakes with), so the field always shows the speed that really ships. Editing
// makes the tier explicit; right-click puts it back to auto. `note` names the
// source, e.g. "same as walk".
inline bool speedTierDrag(const char* label, float& stored, float inherited,
                          float ups, const char* note, bool* committed) {
    const bool autoValue = stored <= 0.0f;
    float perSec = (autoValue ? inherited : stored) * 50.0f;
    char fmt[96];
    speedFieldFormat(fmt, sizeof fmt, perSec, ups, autoValue ? "(auto)" : nullptr);
    const bool changed = ui::DragFloat(label, &perSec, 0.05f, 0.01f, 500.0f, fmt,
                                       ImGuiSliderFlags_Logarithmic);
    if (changed) stored = perSec / 50.0f;  // editing makes the tier explicit
    if (committed) *committed |= ImGui::IsItemDeactivatedAfterEdit();
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip(autoValue ? "Auto: %s." : "Set by hand. Right-click: back to auto (%s).",
                          note);
    if (!autoValue && ImGui::BeginPopupContextItem()) {
        if (ImGui::MenuItem("Back to auto")) {
            stored = 0.0f;
            if (committed) *committed = true;
        }
        ImGui::EndPopup();
    }
    return changed;
}

// PS2 SPU2 has 2 MB of sample RAM; audsrv places the first sample at 0x5010
// and reverb work areas come off the top. The game keeps the shared sounds
// plus the running scene's own in it (templates::soundResidency) - a sample
// that does not fit fails to load and plays nothing. adpenc packs 28 samples
// into 16 bytes, so ADPCM is ~2/7 of the 16-bit PCM data; that lets us
// estimate the SPU2 footprint from the WAV file size and warn before a build
// silently drops it.
inline constexpr uintmax_t kSpu2SampleBudgetBytes = 2u * 1024 * 1024 - 0x5010;
inline uintmax_t estimateAdpcmBytes(uintmax_t wavFileBytes) {
    return wavFileBytes * 2 / 7;
}
