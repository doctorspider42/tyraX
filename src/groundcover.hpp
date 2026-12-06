#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "project.hpp"

// Ground cover (docs/ground-cover.md): grass-like cards that grow by
// themselves on a painted terrain material. Host side: the built-in tuft
// texture, the per-scene list of covers, and THE card generator the editor
// viewport draws with. The game runs the same generator in generated C++
// (the fill step of updateGroundCover in game_templates.inc) - change one,
// change both.
namespace groundcover {

// The built-in tuft card (used when a cover names no material). Written by
// the build (and by the editor when a cover is switched on) only when bytes
// change.
inline constexpr const char* kBuiltinMtl = "res/materials/vegetation/grass-tuft.mtl";
inline constexpr const char* kBuiltinPng = "res/materials/vegetation/grass-tuft.png";

// World tile edge, metres. Cards are seeded per tile from its integer world
// coordinates, so the same tile always grows the same cards.
inline constexpr float kTileMetres = 2.0f;
// Hard cap of cards per tile and cover (density x tile area is clamped).
inline constexpr int kMaxCardsPerTile = 128;
// The outer fraction of the draw distance in which cards thin out.
inline constexpr float kFadeBand = 0.25f;
// Where the distance LOD starts thinning, as a fraction of the draw distance.
inline constexpr float kLodStart = 0.15f;

// The per-card fade + distance LOD the grass program evaluates on VU1
// (StaPipBillboardBag edge0..sizeK, stapip_billboard_g_vu1.vclpp), in LEVEL
// units (thin * 256). d2 = squared xz distance card - camera:
//   T = min(e0 - e1 d2, l0 - l1 d2)            edge line, LOD line
//   g = clamp((T - level) 4 / 256, 0, 1)        grow-in past the threshold
//   size = g (c0 - ck T) (mA - mB (level + 0.5))  LOD growth, size spread
// The viewport evaluates it on the host; the codegen emits these numbers, so
// the game never recomputes them.
struct Fade {
    float e0 = 1.0e9f, e1 = 0.0f;
    float l0 = 320.0f, l1 = 0.0f;
    float c0 = 1.0f, ck = 0.0f;
    float mA = 1.0f, mB = 0.0f;
};
Fade fadeFor(float rangeUnits, float farDensity, float sizeJitter);
// Highest level still drawn at d2 (cards with level < T show).
inline float fadeLimit(const Fade& f, float d2) {
    return std::min(f.e0 - f.e1 * d2, f.l0 - f.l1 * d2);
}
// Size multiplier of a card at level `level` at d2 (0 = not drawn); the
// size spread is part of it.
inline float fadeScale(const Fade& f, float d2, int level) {
    const float t = fadeLimit(f, d2);
    float g = (t - (float)level) * (4.0f / 256.0f);
    if (g <= 0.0f) return 0.0f;
    if (g > 1.0f) g = 1.0f;
    return g * (f.c0 - f.ck * t) * (f.mA - f.mB * ((float)level + 0.5f));
}
// The tallest card of a fade, `fullHeight` world units tall at size 1: the
// level-0 card at the camera (LOD growth and size spread included).
inline float tallestCard(const Fade& f, float fullHeight) {
    return fullHeight * (f.c0 - f.ck * fadeLimit(f, 0.0f)) * (f.mA - f.mB * 0.5f);
}

// The near cards' fade at the eye: clamp((d2 - a) b, 0, 1) on every card,
// d2 = squared xz distance to the eye (twin: gcEyeInner in the game, which
// re-aims it every frame). Cards thin out between r0 and r1 (world units) so
// the camera never walks through a plane. The ring moves out
// - by `pad`: a card fixed in the world (a built-in clump) can face the eye
//   edge-on, so its near edge is up to its half width closer than its centre;
// - when the tallest card's top stands above the eye (eyeH = eye over the
//   ground under it): full size only once such a top is at most ~27 degrees
//   over the horizon (d >= 2 x over, 0.1 m of slack for slopes, capped at
//   kEyeInnerCapMetres). The start stays at r0, so the cards in between grow
//   with d^2 - short grass at the feet, not a bald ring (a later start left a
//   1.2 m bald circle looking down in 1.6 m grass with a 1 m eye). A card
//   overhead fills the screen from the top, its blades blown up.
inline constexpr float kEyeSlackMetres = 0.1f;
inline constexpr float kEyeInnerCapMetres = 2.0f;
struct Inner {
    float a = -1.0f, b = 1.0f;
};
inline Inner eyeInner(float r0, float r1, float pad, float tallest, float eyeH, float upm) {
    float s = r0, e = r1;
    const float over = tallest - eyeH + kEyeSlackMetres * upm;
    if (over > 0.0f) {
        const float k = std::min(2.0f * over, kEyeInnerCapMetres * upm);
        e = std::max(e, k);
    }
    s += pad, e += pad;
    return {s * s, 1.0f / (e * e - s * s)};
}

// The threshold as the game packs it: 8 bits.
inline int thinLevel(float thin) {
    const int q = (int)(thin * 256.0f);
    return q < 0 ? 0 : q > 255 ? 255 : q;
}

// The .mtl a cover draws with ("" = the built-in tuft).
std::string materialOf(const GroundCover& c);

// One enabled cover of a scene: layer -1 = the base terrain material.
struct Entry {
    int layer = -1;
    GroundCover cover;
};
// Enabled covers in draw order (base first, then the layers bottom-up).
// Empty when the scene has no terrain.
std::vector<Entry> covers(const SceneData& sc);
bool projectUsesBuiltin(const Project& p);

// Cards a tile of `tileUnits` seeds for a cover (density x area, clamped).
int cardsPerTile(const GroundCover& c, float tileUnits, float unitsPerMeter);

// RGBA8 size x size, row 0 at the top: a tuft of tapered, leaning blades with
// a binary alpha cutout (the GS draws it with the alpha test). The two outer
// rows/columns stay transparent so bilinear filtering never wraps a root
// into the top edge.
std::vector<unsigned char> builtinTuft(int size = 64);

// Writes kBuiltinPng + kBuiltinMtl under projectDir (each only when its bytes
// changed). False with *err on a write failure.
bool writeBuiltin(const std::string& projectDir, std::string* err);

// ---- The card generator (twin: groundCoverFillTile in the game) ----------

// Tile seed and the game's LCG (the particles' prand).
uint32_t tileSeed(int tx, int tz, int coverIndex);
inline float prand(uint32_t& s) {
    s = s * 1664525u + 1013904223u;
    return (float)(s >> 8) * (1.0f / 16777216.0f);
}

struct Card {
    float x = 0, y = 0, z = 0;  // card CENTRE (the base is y - halfH)
    float halfW = 0, halfH = 0;  // FULL size (Fade's size spread not applied)
    int level = 0;    // 0..255 thinning threshold (thin * 256); sets the size too
    float shade = 1;  // brightness multiplier 0.8..1
    bool mirror = false;  // odd card slots draw the texture mirrored
};

// Weight 0..1 of cover `layer` at (x, z) - the painted layer stack composited
// the way the terrain draws it (base = what no layer covers).
struct Ground {
    virtual ~Ground() = default;
    virtual float height(float x, float z) const = 0;
    virtual float weight(int layer, float x, float z) const = 0;
};

// The cards of one tile for one cover; rejected candidates are left out.
// `sizeUnits` = metres -> world units (ProjectSettings::unitsPerMeter).
void tileCards(int tx, int tz, int coverIndex, const GroundCover& c, int layer,
               float tileUnits, float unitsPerMeter, const Ground& g,
               std::vector<Card>& out);

// ---- Far cards and the near model -------------------------------------------

// Cards a far-ring tile seeds (farCardDensity x area, clamped).
int farCardsPerTile(const GroundCover& c, float tileUnits, float unitsPerMeter);
// The far ring's cards are seeded from the cover index plus this, so they
// never repeat the near ring's.
inline constexpr int kFarSeed = 64;
// Near-model clumps: one in kClumpEvery of the near cards (the ones with
// level % kClumpEvery == 0) becomes a 3D clump at the card's position. Every
// card: a clump's planes are seen at an angle and cover less than a card
// turned to the camera (one in three left the ground bald).
inline constexpr int kClumpEvery = 1;
// The built-in clump (two world-fixed cards drawn by the grass program)
// stands on one in kFixedClumpEvery near cards (level % 2 == 0).
inline constexpr int kFixedClumpEvery = 2;
// The built-in clump's turn for the near block (bx, bz) of 4x4 tiles: its
// two cards stand at this angle and 90 degrees more (radians, 0..pi/2). The
// game's twin is in renderGroundCover.
inline float clumpAngle(int bx, int bz, int coverIndex) {
    return (float)(tileSeed(bx, bz, coverIndex + 128) & 0xFFFFu) * (1.5707963f / 65536.0f);
}
// Triangle cap of a near model (each clump is written out whole per block).
inline constexpr int kMaxProtoTriangles = 64;

// The near model's triangles: 5 floats per vertex (x, y, z, s, t), y 0..1 =
// one card HEIGHT, x/z in the same unit (the game scales by the card height
// times the card's size). The built-in clump is two crossed planes of the
// card's own texture; an .obj is scaled so its height is 1, based at y = 0.
// `material` = the .mtl the clump draws with. Empty `tris` = unusable (the
// cards stay).
struct NearProto {
    std::vector<float> tris;
    std::string material;
    std::string error;  // why an .obj was refused
};
NearProto nearProto(const Project& p, const GroundCover& c);

// ---- Ground under cover ---------------------------------------------------

// The Kd a terrain surface (layer -1 = the base, `m` its resolved material)
// should be drawn with: its own Kd pulled towards the colour that makes its
// texture's average read as the cover's cards (card Kd x texture mean over
// opaque texels x tint), by GroundCover::groundTint. Kd unchanged when the
// surface has no enabled cover or no material. The ground under grass is one
// colour per terrain pass, so the painted weights blend it for free; the
// codegen emits it into TERRAIN_TINTS / TERRAIN_LAYER_TINTS and the viewport
// draws with the same numbers (docs/ground-cover.md, "Ground under cover").
void groundKd(const Project& p, const SceneData& sc, int layer,
              const project::TerrainMaterial& m, float out[3]);

// Composited weight of `layer` from per-layer raw weights w[0..n-1] (0..1):
// layer = w_l * prod_{k>l}(1 - w_k), base (-1) = prod_k (1 - w_k).
float compositeWeight(int layer, const float* w, int n);

}  // namespace groundcover
