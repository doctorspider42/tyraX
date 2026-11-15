/*
# _____        ____   ___
#   |     \/   ____| |___|
#   |     |   |   \  |   |
#-----------------------------------------------------------------------
# Copyright 2022, tyra - https://github.com/h4570/tyra
# Licensed under Apache License 2.0
# Added by TyraX: particle billboard expansion on VU1.
*/

#pragma once

#include "math/vec4.hpp"
#include "renderer/models/color.hpp"

namespace Tyra {

/**
 * Optional bag that switches a StaPipBag to the VU1 billboard program
 * family: `vertices` then carries PARTICLE CENTERS (xyz, w = 1) and each
 * center is expanded into a camera-facing quad (2 triangles, 6 GS
 * vertices) entirely on VU1.
 *
 * Channel reuse:
 *  - the texture bag is MANDATORY and its `coordinates` array carries one
 *    qword of 2x2 basis weights (m00, m01, m10, m11) per particle:
 *    halfAxisR = right*m00 + up*m01, halfAxisU = right*m10 + up*m11.
 *    `texture` may be nullptr - that selects the untextured program.
 *  - the color bag must be multi-color (one RGBA per particle).
 *  - lighting is unsupported; frustum culling must be Simple with
 *    fullClipChecks off (VU1 culls per quad - see the .vclpp).
 *
 * The basis below is the CAMERA right/up in world space, uploaded per
 * mesh (VU1_BILLBOARD_BASIS_ADDR). A second pass through another view
 * (e.g. a portal's virtual camera) can re-render the same bag after
 * swapping this basis - the centers never change.
 */
class StaPipBillboardBag {
 public:
  StaPipBillboardBag() : right(1.0F, 0.0F, 0.0F, 0.0F),
                         up(0.0F, 1.0F, 0.0F, 0.0F),
                         windDir(1.0F, 0.0F, 0.0F, 0.0F),
                         windWave(0.0F, 0.0F, 0.0F, 0.0F),
                         tint(128.0F, 128.0F, 128.0F, 128.0F),
                         fadeCenter(0.0F, 0.0F, 0.0F, 0.0F) {}
  ~StaPipBillboardBag() {}

  Vec4 right;
  Vec4 up;

  /**
   * Added by TyraX: ground cover cards (docs/ground-cover.md). Set, and the
   * bag draws with the GRASS program instead of the particle one:
   *  - `vertices` carries ONE qword per card: (x, ground y, z, level + 0.5),
   *    level 0..255 = the card's thinning threshold (thin = level / 256);
   *    every other card of a package draws mirrored;
   *  - the texture bag must hold the card image (its coordinates are not
   *    read) and the colour bag is not read either - the tint below is;
   *  - `right` is the camera right flattened onto the ground; `up` unused.
   * Fields below are per mesh. Requires
   * StaPipQBufferRenderer::setGrassProgram(true) (StaPipCore forwards it) so
   * the program joins the VU1 program set.
   */
  bool grass = false;
  float grassHalfWidth = 0.25F;  // world units, scaled by |s|
  float grassHeight = 0.4F;      // world units, scaled by |s|
  float windAmp = 0.0F;          // top sway, fraction of the card height
  float windTime = 0.0F;         // gust phase in cycles (any range)
  Vec4 windDir;                  // xz, unit; y/w ignored
  Vec4 windWave;                 // xz: gust wave vector, cycles per unit
  Color tint;                    // 128 = 1.0

  /**
   * Per-card fade and distance LOD, computed on VU1 in LEVEL units from
   * d2 = the squared xz distance between the card and fadeCenter:
   *   T    = min(edge0 - edge1 * d2, lod0 - lod1 * d2)
   *   g    = clamp((T - level) * 4 / 256, 0, 1)
   *   size = g * (comp0 - compK * T) * (size0 - sizeK * (level + 0.5))
   * The edge line is the ragged end of the draw distance, the LOD line thins
   * the cards out with distance; comp grows the survivors, size0/sizeK is
   * the size spread (low levels - the last cards to go - are the largest).
   * A card at g = 0 collapses to a point. The defaults draw every card at
   * full size. Twin: groundcover::Fade in the editor.
   */
  Vec4 fadeCenter;
  float edge0 = 1.0e9F, edge1 = 0.0F;
  float lod0 = 320.0F, lod1 = 0.0F;
  float comp0 = 1.0F, compK = 0.0F;
  float size0 = 1.0F, sizeK = 0.0F;

  /**
   * Inner fade: every size is also multiplied by clamp((d2 - innerA) *
   * innerB, 0, 1), so cards can grow in from an inner radius (a far tier
   * starting where the near one thins, or the ring a near 3D model covers).
   * The defaults never fade.
   *
   * Push-away: a card within sqrt(1 / pushK) of (pushX, pushZ) leans its top
   * sideways along `right` by its lateral offset from the pusher x
   * (1 - d^2 * pushK) x pushAmp - grass parting around a player or a car.
   * pushAmp 0 = no push.
   */
  float innerA = -1.0F, innerB = 1.0F;
  float pushX = 0.0F, pushZ = 0.0F, pushK = 0.0F, pushAmp = 0.0F;
};

}  // namespace Tyra
