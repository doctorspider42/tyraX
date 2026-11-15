/*
# _____        ____   ___
#   |     \/   ____| |___|
#   |     |   |   \  |   |
#-----------------------------------------------------------------------
# Copyright 2022, tyra - https://github.com/h4570/tyra
# Licensed under Apache License 2.0
# Sandro Sobczyński <sandro.sobczynski@gmail.com>
# Modified by TyraX: the stamp record and the stamp pass (TYRA_STAPIP_STAMP_PASS).
*/

#pragma once

#include <dma.h>
#include "renderer/core/paths/path1/vif1_queue.hpp"
#include <packet2_utils.h>
#include <memory>
#include <vector>
#include "debug/debug.hpp"
#include "math/m4x4.hpp"
#include "renderer/renderer_settings.hpp"
#include "renderer/models/color.hpp"
#include "./stapip_qbuffer.hpp"
#include "./stapip_program_type.hpp"
#include "./stapip_program_name.hpp"
#include "./stapip_programs_repository.hpp"
#include "./stapip_clipper.hpp"
#include "./stapip_telemetry.hpp"
#include "renderer/core/paths/path1/path1.hpp"
#include "renderer/core/renderer_core.hpp"
#include "renderer/core/texture/renderer_core_texture_buffers.hpp"
#include "./stapip_vif_hash.hpp"
#include "renderer/core/3d/bbox/core_bbox.hpp"  // Modified by TyraX: fog facts
#include "renderer/core/draw_epochs.hpp"  // Modified by TyraX: stamp pass

/**
 * Modified by TyraX: retained static geometry COMMAND data
 * (docs/retained-static-commands.md). Compile it out to get exactly the
 * pre-1.96 packet construction back - that is the A/B control arm.
 */
#ifndef TYRA_STAPIP_RETAINED_COMMANDS
#define TYRA_STAPIP_RETAINED_COMMANDS 1
#endif

/**
 * Modified by TyraX: the BAKED VIF STREAM spike
 * (docs/baked-vif-stream.md). A wholly visible static bag's whole per-frame
 * VIF1 command stream - unpack headers, the scale/count quadword, the prim
 * GIFtag, the vertex payload INLINE, and the MSCAL/MSCNT that kicks each
 * package - is emitted once into EE-private storage and replayed with a single
 * DMA REF tag per contiguous run of packages.
 *
 * ON since the content-version contract landed. It was parked at 0 for one
 * reason and one only: the cache key could not see a caller re-writing a
 * bag's array in place, so a re-shade replayed stale lighting
 * (docs/baked-vif-stream.md, "THE BLOCKER"). `contentVersion` closes that -
 * and it closes it STRUCTURALLY, with the generated game's BagArray type, not
 * with a rule somebody has to remember at 280 write sites
 * (docs/bag-content-version.md). Measured on the physical PS2 at -1.287 ms of
 * garage-day `work`, with garage night's judder removed; it costs the
 * duplicated vertex payload (docs/baked-vif-stream.md, "The memory"), which
 * the arena budget below caps. 0 is the control arm.
 */
#ifndef TYRA_STAPIP_BAKED_STREAM
#define TYRA_STAPIP_BAKED_STREAM 1
#endif

// Modified by TyraX: bag stamps (docs/stapip-stamps.md). A wholly visible,
// baked, unlit world-space bag remembers the exact uniform head + REF bytes
// its last ordinary submission produced; later frames re-emit them with the
// live MVP/fog/TEX0 patched in, skipping the generic per-bag frontend. Any
// dependency mismatch falls back to the ordinary path. Runtime opt-in.
#ifndef TYRA_STAPIP_STAMP
#define TYRA_STAPIP_STAMP 1
#endif
// Rejection-reason counters printed every 4000 attempts (diagnostic only).
#ifndef TYRA_STAPIP_STAMP_DIAG
#define TYRA_STAPIP_STAMP_DIAG 0
#endif
// Modified by TyraX: the stamp record and the stamp pass
// (docs/dod-submission.md, "Phase 3, first slice"). A stamp keeps the
// answers its replay derives from renderer state plus the input epochs
// (renderer/core/draw_epochs.hpp) they came from; the frame recorder's
// flush sends its list through one tight loop over those records
// (stampPass). 0 is the kill switch: tryStamp and renderNow as before.
#ifndef TYRA_STAPIP_STAMP_PASS
#define TYRA_STAPIP_STAMP_PASS 1
#endif
// Modified by TyraX: verify the stamp record and pass. Nothing is sent from
// a record: every draw is predicted dry, sent down the full path and
// compared (words, cached answers, epoch and revision contracts, list
// order, in-pass culls); logs STAMPVERIFY (stapip_stamp_verify.hpp).
#ifndef TYRA_STAPIP_STAMP_VERIFY
#define TYRA_STAPIP_STAMP_VERIFY 0
#endif
#if TYRA_STAPIP_STAMP_VERIFY && !(TYRA_STAPIP_STAMP && TYRA_STAPIP_STAMP_PASS)
#error "TYRA_STAPIP_STAMP_VERIFY needs TYRA_STAPIP_STAMP and TYRA_STAPIP_STAMP_PASS"
#endif
// Modified by TyraX: the REPEAT entry (docs/record-renderer.md, "Terrain
// draws without a stamp"). A bag that wants REPEAT, drawn while another bag
// left CLAMP in force (the terrain's ground-shadow pass does after every
// shaded chunk), gets the general path's wrap block in its head: FLUSHE,
// [REPEAT CLAMP_1 write], ... Its stamp is captured WITHOUT that block, and
// the stamp and crossing passes put the identical block back at the same
// place whenever the wrap in force is not REPEAT, instead of sending the
// draw down the general path. 0 is the kill switch: such a bag is not
// stamped (2.13 behaviour).
#ifndef TYRA_STAPIP_REPEAT_ENTRY
#define TYRA_STAPIP_REPEAT_ENTRY 1
#endif
// 1: every capture that removes the block also proves the removal - the
// block equals the shared REPEAT block (DMA tag PAD bits masked) and the
// stripped head with the block put back equals the captured head word for
// word - and REPEATVERIFY lines count captures, bugs and replays.
#ifndef TYRA_STAPIP_REPEAT_ENTRY_VERIFY
#define TYRA_STAPIP_REPEAT_ENTRY_VERIFY 0
#endif
// Modified by TyraX: the capture record (docs/record-renderer.md, "Draws
// that stay on the general path"). A stamp captured by the general path's
// whole replay gets its record from that same draw - every camera, texture
// and light answer the general path just resolved - instead of an empty one.
// Before, only a successful full tryStamp filled a record, so a bag whose
// tryStamp is always refused (a REPEAT bag under the ground-shadow pass's
// CLAMP) was captured again every frame and never reached the stamp pass.
// 0 is the kill switch: the record stays empty until a full tryStamp.
#ifndef TYRA_STAPIP_CAPTURE_RECORD
#define TYRA_STAPIP_CAPTURE_RECORD 1
#endif
// Modified by TyraX: the crossing pass (docs/dod-submission.md, "Phase 3,
// second slice: the crossing pass"; stapip_crossing.hpp). A crossing bag
// keeps a record of its package boxes and entries in its stamp slot; the
// flush classifies every recorded crossing bag's packages in one pre-pass
// and the stamp pass emits them from the record in list order. 0 is the
// kill switch: crossing bags go down renderNow as in 2.12. Needs the stamp
// pass; inert while TYRA_STAPIP_STAMP_VERIFY is on (the pass is dry there).
#ifndef TYRA_STAPIP_CROSSING_PASS
#define TYRA_STAPIP_CROSSING_PASS 1
#endif
// Modified by TyraX: verify the crossing pass. Nothing is sent from a
// crossing record: every crossing draw is predicted dry, sent down the
// general path and compared (classification, pre-pass verdicts, head and
// runs word for word as the DMAC walks them, lengths, list order,
// exactly-once); logs CROSSVERIFY (stapip_crossing.hpp).
#ifndef TYRA_STAPIP_CROSSING_VERIFY
#define TYRA_STAPIP_CROSSING_VERIFY 0
#endif
#if TYRA_STAPIP_CROSSING_PASS && TYRA_STAPIP_STAMP && TYRA_STAPIP_STAMP_PASS && \
    !TYRA_STAPIP_STAMP_VERIFY
#define TYRA_STAPIP_CROSSING_ON 1
#else
#define TYRA_STAPIP_CROSSING_ON 0
#endif
#if TYRA_STAPIP_CROSSING_VERIFY && !TYRA_STAPIP_CROSSING_ON
#error "TYRA_STAPIP_CROSSING_VERIFY needs TYRA_STAPIP_CROSSING_PASS and the stamp pass (and not TYRA_STAPIP_STAMP_VERIFY)"
#endif

// Modified by TyraX: reuse immutable geometry on partial visibility too.
// Combined physical qualification: docs/tyrax2-full-throttle.md.
#ifndef TYRA_STAPIP_PARTIAL_BAKED
#define TYRA_STAPIP_PARTIAL_BAKED 1
#endif
#ifndef TYRA_STAPIP_PARTIAL_BAKED_VERIFY
#define TYRA_STAPIP_PARTIAL_BAKED_VERIFY 0
#endif
// Modified by TyraX: the partial replay classifies straight into its routes
// and clip masks (StaPipBagPackager::classifyRoutes) instead of filling a
// package record per package it only reads three fields of
// (docs/stapip-bag-cost.md). VERIFY also runs create() and logs every
// route or mask that differs - diagnostic, never a timing arm.
#ifndef TYRA_STAPIP_LEAN_CLASSIFY
#define TYRA_STAPIP_LEAN_CLASSIFY 1
#endif
#ifndef TYRA_STAPIP_LEAN_CLASSIFY_VERIFY
#define TYRA_STAPIP_LEAN_CLASSIFY_VERIFY 0
#endif
#ifndef TYRA_STAPIP_EXPANSION_CACHE
#define TYRA_STAPIP_EXPANSION_CACHE 1
#endif
#ifndef TYRA_STAPIP_EXPANSION_VERIFY
#define TYRA_STAPIP_EXPANSION_VERIFY 0
#endif
#ifndef TYRA_STAPIP_PREPARED_STATIC
#define TYRA_STAPIP_PREPARED_STATIC 0
#endif

// The periodic STAPIPBAKE / STAPIPQW readout. Same reasoning as the
// STAPIPRET one below: a host: write inside a sampling window is noise with a
// period, so it is opt-in even though it only prints COUNTS. Build both arms
// with -DTYRA_STAPIP_BAKED_REPORT=1 to read the per-frame DMA quadword count.
// Modified by TyraX: THE TWO ADVERSARIAL MODES
// (docs/baked-stream-acceptance-gate.md). Neither ships; both exist because
// benchmark-district.py's traffic is PARKED, and a parked fixture flatters any
// change that skips work when an input did not change - every car is still,
// every frame, for ever, so a skip test that would never fire in a real
// district scores 100% (docs/wheel-rebake-skip.md is the worked example).
// Legs 1 and 2 of the gate would both pass a renderer whose invalidation is
// broken in a way this fixture never opens.
//
// VERIFY does not replay at all. It runs the ordinary writers, rebuilds the
// bag's blocks, and compares them byte for byte against what the cache is
// holding - so it answers "would the cache have served something the ordinary
// path would not have produced?". It needs NO control arm, which is what lets
// it run under --keep-routes with the traffic MOVING: the one fixture where a
// missing invalidation can actually fire. (A --keep-routes A/B is impossible;
// the two arms run at different speeds and never share a frame.)
#ifndef TYRA_STAPIP_BAKED_VERIFY
#define TYRA_STAPIP_BAKED_VERIFY 0
#endif
// SAMPLED VERIFY: the same comparison, priced so it can run in an ordinary
// devkit build instead of only in a dedicated ELF.
//
// The exhaustive arm above rebuilds EVERY block every frame and replays NONE
// of them, so it deletes the whole saving by construction - it is a
// correctness ELF, like TYRA_STAPIP_VIFHASH, and never a timing one. That is
// fine for an acceptance run and useless as a routine check, and the failure
// mode it guards is invisible (stale colours, only while something moves, no
// crash and no counter).
//
// This verifies ONE entry per frame, round-robin, and replays everything else.
// On the Motor District's garage-day frame that is one block of ~360, about
// 1/360 of the arm's cost, and a missing invalidation on any bag is found
// within a few seconds of play rather than only when somebody thinks to build
// the special ELF.
//
// DEFAULT 0, AND THE GATE IS THE DEVKIT ONE. `#ifndef NDEBUG` is NOT that gate
// in this engine - a game build never defines NDEBUG, which is how a census
// once shipped live at ~1 ms a frame (docs/ps2-perf-measurement-traps.md). The
// generated game defines this from the project's devkit profile, so a release
// ELF carries none of it and `--audit-release` stays clean.
#ifndef TYRA_STAPIP_BAKED_SAMPLE_VERIFY
#define TYRA_STAPIP_BAKED_SAMPLE_VERIFY 0
#endif
#if TYRA_STAPIP_BAKED_VERIFY && TYRA_STAPIP_BAKED_SAMPLE_VERIFY
#error "TYRA_STAPIP_BAKED_VERIFY and TYRA_STAPIP_BAKED_SAMPLE_VERIFY are two arms of one check; enable exactly one."
#endif
/** Either arm compiles the comparison in. */
/** Modified by TyraX: the patch-rebake gate (StaPipBagPatch). 1 = after every
 * patch rebake, bake the WHOLE bag again with the ordinary writers and compare
 * it with the patched arena word for word; PATCHVERIFY logs the running
 * totals and every mismatch. A mismatch means a promise the owner made was
 * wrong (a vertex changed outside its dirty map) or the copy is - either way
 * the patched block would be replayed. Diagnostic only: it costs the whole
 * rebuild the patch exists to avoid. */
/** Modified by TyraX: payload refresh (StaPipBakedEntry::runs). 0 sends a
 * payload change down the whole re-bake again - the A/B control. */
#ifndef TYRA_STAPIP_PAYLOAD_REFRESH
#define TYRA_STAPIP_PAYLOAD_REFRESH 1
#endif

#ifndef TYRA_STAPIP_PATCH_VERIFY
#define TYRA_STAPIP_PATCH_VERIFY 0
#endif

#define TYRA_STAPIP_BAKED_ANY_VERIFY \
  (TYRA_STAPIP_BAKED_VERIFY || TYRA_STAPIP_BAKED_SAMPLE_VERIFY)
// POISON overwrites an evicted arena with a recognisable pattern IMMEDIATELY,
// instead of letting the two-frame graveyard hide it. Anything still naming it
// then corrupts the picture loudly on the next capture rather than silently on
// some future content - it converts the latent DMA-lifetime defect, the Probe B
// class, into one leg 2 can see. Pair it with TYRA_STAPIP_BAKED_BUDGET_QW far
// below the arena's real size, so eviction and the graveyard actually cycle and
// the poison has something to catch.
#ifndef TYRA_STAPIP_BAKED_POISON
#define TYRA_STAPIP_BAKED_POISON 0
#endif
#ifndef TYRA_STAPIP_BAKED_BUDGET_QW
#define TYRA_STAPIP_BAKED_BUDGET_QW 262144
#endif

#ifndef TYRA_STAPIP_BAKED_REPORT
#define TYRA_STAPIP_BAKED_REPORT 0
#endif

// The periodic STAPIPRET readout. Separate from the feature and OFF by default:
// it is a timed host: write, and a timed host: write inside a measurement
// window is noise with a period. Build with -DTYRA_STAPIP_RETAINED_REPORT=1.
#ifndef TYRA_STAPIP_RETAINED_REPORT
#define TYRA_STAPIP_RETAINED_REPORT 0
#endif

namespace Tyra {

#if TYRA_STAPIP_RETAINED_COMMANDS

/**
 * Modified by TyraX: one bag's retained VU1 command data.
 *
 * A wholly visible static bag hands VU1 the same DMA/VIF command block every
 * frame: a CNT tag carrying the scale quadword and the prim GIFtag, then one
 * DMA REF tag per vertex stream. None of it depends on the camera - the MVP,
 * the picked light and the visibility classification are the per-frame half
 * and stay per-frame. So the block is CAPTURED the first time it is built, out
 * of the packet the ordinary builders just wrote it into, and replayed with a
 * memcpy afterwards. Capturing rather than re-deriving is what makes the
 * replay byte-identical by construction, for every program variant including
 * a game-supplied one.
 *
 * Two properties make this safe, and any edit must keep both:
 *
 * - **The block is COPIED into the packet, never referenced by DMA.** Its REF
 *   tags name the bag's own vertex arrays exactly as before, so this adds no
 *   new DMA-lifetime exposure at all: the retained storage is EE-private and
 *   the packet is as self-contained as it was. (The slot pool's lifetime rule
 *   is untouched - a copied qbuffer never gets a retained block.)
 * - **The key is every input the block encodes.** Stream pointers, vertex
 *   count, package size, the bag's `bboxVersion`, the resolved VU1 program,
 *   the prim state and the single-colour/strip flags. Anything that moves
 *   rebuilds; a bag whose array was freed and reallocated elsewhere fails the
 *   pointer compare, which is the case a version stamp alone would miss.
 */
struct StaPipRetainedEntry {
  // The key. Compared as a whole; a mismatch discards the blocks.
  const void* vertices;
  const void* sts;
  const void* colors;
  const void* normals;
  const void* program;
  u32 count;
  u32 maxVertCount;
  u32 bboxVersion;
  u32 primKey;
  u32 depthScaleBits;
  u8 singleColor;
  u8 stripped;

  /** Packages = ceil(count / maxVertCount). */
  u16 packages;
  /** Qwords per package block. 0 until the first capture. */
  u16 blockQw;
  /** packages * kMaxBlockQw quadwords; each package's block at its own slot. */
  std::unique_ptr<qword_t[]> data;
  /** One byte per package: has that block been captured yet? (Modified by
   * TyraX: the block's emit-state flag is rewritten on every replay - see the
   * replay site in addBuffersDataToPacket.) */
  std::unique_ptr<u8[]> ready;

  int framesLeftToDestroy;
  int nextInBucket;
};

/**
 * Modified by TyraX: the bag -> retained-block cache. Shaped like
 * StapipBagBBoxesCacher on purpose - a 256-bucket index over vector indices
 * (relocation-safe), a per-entry unused-frame countdown, and a compaction that
 * rebuilds the index. What is different is the hard BYTE cap: a scene with
 * more visible static geometry than the cap simply keeps rebuilding the bags
 * that did not fit, which is slower and always correct.
 */
class StaPipRetainedCommands {
 public:
  /** At most this many qwords in one package block; a program that needs more
   * is never retained. It is 3 for the scale/GIFtag group plus one DMA REF per
   * vertex stream, so the fattest BUILT-IN class is 6 (position + ST + one of
   * colours/normals) and this leaves one stream of headroom. Raising it costs
   * capacity for every entry, not just the fat ones - a slot is reserved
   * before the first capture measures the block. */
  static const u16 kMaxBlockQw = 7;
  /** ~128 KB of EE RAM, i.e. about 1170 VU1 packages - more than the Motor
   * District garage submits in a frame. The cap is a hard budget, not a hint:
   * when it binds, the least recently used entries are dropped to make room
   * (bounded per frame, see kMaxEvictionsPerFrame). */
  static const u32 kMaxQwords = 8192;
  /** Same 5-second retention the bbox cacher uses. */
  static const int kLifetimeFrames = 50 * 5;
  /** How many entries one frame may drop to make room. Without a bound, a
   * scene whose working set genuinely exceeds the cap would evict and
   * re-capture the same bags every frame - strictly worse than simply not
   * retaining them. With it, such a scene settles on the subset that fits. */
  static const int kMaxEvictionsPerFrame = 8;

  StaPipRetainedCommands();

  void onFrameEnd();
  void clear();

  /**
   * The entry for this bag, or nullptr when it cannot be retained (the cap is
   * reached, or the bag has more packages than one entry may hold). A key
   * mismatch invalidates in place rather than allocating a second entry.
   */
  StaPipRetainedEntry* acquire(const StaPipRetainedEntry& key);

  u32 getBytes() const { return usedQwords * 16; }
  u32 takeHits() { const u32 v = hits; hits = 0; return v; }
  u32 takeBuilds() { const u32 v = builds; builds = 0; return v; }
  void countHit() { ++hits; }
  void countBuild() { ++builds; }

 private:
  static const u32 kBucketCount = 256;

  u32 getBucket(const void* vertices, u32 maxVertCount) const;
  void rebuildIndex();
  /** Drop least-recently-used entries until `wanted` quadwords fit. Never
   * takes an entry this frame has already touched, and never more than
   * kMaxEvictionsPerFrame in one frame. */
  bool evictFor(u32 wanted);
  static bool keyMatches(const StaPipRetainedEntry& a,
                         const StaPipRetainedEntry& b);

  std::vector<StaPipRetainedEntry> storage;
  int indexBuckets[kBucketCount];
  u32 usedQwords = 0;
  u32 hits = 0, builds = 0;
  int evictionsThisFrame = 0;
};

#endif  // TYRA_STAPIP_RETAINED_COMMANDS

#if TYRA_STAPIP_BAKED_STREAM

/**
 * Modified by TyraX: one bag's BAKED VIF1 command stream
 * (docs/baked-vif-stream.md).
 *
 * The retained-command cache above replays the bag's finished DMA CHAIN with a
 * memcpy: six quadwords of tags per package, whose REF tags still name the
 * bag's arrays. This goes one step further and replays the whole thing with ONE
 * DMA REF tag, which means the payload the REF names may contain no DMA tags at
 * all - the DMAC does not interpret tags inside referenced data, it feeds every
 * word of it to VIF1 as a VIFcode. So the baked block is a PURE VIFCODE STREAM:
 * STCYCL + UNPACK followed inline by the data that unpack transfers, repeated,
 * then the FLUSH + MSCAL/MSCNT that kicks the microprogram.
 *
 * It is TRANSCODED out of the chain the ordinary writers just produced, not
 * re-derived from a second description of the packet format. Each tag becomes
 * one header quadword carrying the tag's own two VIFcodes verbatim (padded in
 * FRONT with two VIF NOPs, so the unpack data stays quadword aligned and the
 * VIFcodes keep their order), followed by the quadwords that tag transferred -
 * from the packet for a CNT tag, from the named address for a REF tag. Anything
 * that is not CNT or REF refuses the bake. That keeps the property the retained
 * cache has: a future edit to a program's writer cannot be silently missed here.
 *
 * Two consequences of inlining the payload, both load bearing:
 *
 * - **It COSTS the payload.** A 75-vertex textured package with per-vertex
 *   colours bakes to 231 quadwords - 3 696 bytes - against 96 bytes of retained
 *   chain, because the three vertex streams are now stored twice. The budget
 *   below is a hard cap for exactly that reason.
 * - **The block is referenced by DMA, so it is NOT EE-private.** Unlike the
 *   retained blocks it must stay alive and unchanged until VIF1 has consumed
 *   the packet that names it. A block is written once, when it is built, and
 *   only read afterwards, so the one lifetime rule is that eviction may not
 *   free a block an in-flight packet still names - which is why eviction runs
 *   at frame end, after the pipeline's own flush.
 */
struct StaPipBakedEntry {
#if TYRA_STAPIP_PREPARED_STATIC
  bool scenePinned = false;
#endif
  // The key. Identical to the retained one plus the program's VU1 destination
  // address, because the baked block carries the MSCAL that names it.
  const void* vertices;
  const void* sts;
  const void* colors;
  const void* normals;
  const void* program;
  u32 count;
  u32 maxVertCount;
  u32 bboxVersion;
  /**
   * Modified by TyraX: THE FIX FOR THE DEFECT THAT PARKED THIS FEATURE, and
   * the reason it is a separate field rather than a wider reading of
   * `bboxVersion`.
   *
   * `bboxVersion` is a statement about the bounding BOX, i.e. about positions,
   * and `StapipBagBBoxesCacher` is its consumer - so a caller that re-shades
   * per-vertex COLOURS in place changed what this block must contain without
   * touching anything the key could see. The adversarial verify arm caught
   * exactly that, 1 438 times on the Motor District, every one of them in the
   * colour-only program class with the first differing quadword landing on the
   * first colour quadword.
   *
   * This folds the four per-stream stamps the bags now carry (see
   * `StaPipBag::contentVersion`) into one word. A stream whose owner does not
   * opt in contributes nothing, which is what keeps the legacy
   * `StaticPipeline` path and any un-migrated caller behaving exactly as
   * before. The retained cache deliberately does NOT carry this - it stores
   * the chain, whose `REF`s still name the caller's arrays, so re-written
   * contents are followed at DMA time and folding this in would rebuild its
   * blocks for nothing.
   */
  u32 contentVersion;
  u32 primKey;
  u32 depthScaleBits;
  u32 programAddr;
  u8 singleColor;
  u8 stripped;

  /** Packages = ceil(count / maxVertCount). */
  u16 packages;
  /** How many blocks have been baked. They must arrive 0, 1, 2, ... - the
   * direct route submits every package of the bag in order, and anything else
   * resets the entry rather than leaving a hole in the arena. */
  u16 built;
  u8 complete;
  /** Modified by TyraX: churn damping (StaPipBakedStreams::kChurnGapFrames).
   * The frame this entry last had to be rebuilt because its payload moved;
   * while `churning` it is not baked at all, and `seen*` / `settled` watch
   * for the payload to stop moving. */
  u32 lastRebuildFrame = 0;
  /** Modified by TyraX: changes whenever this entry's arena is rebuilt, so a
   * stamp can tell its REF target moved without a global invalidation. */
  u32 serial = 0;
  u32 seenBBoxVersion = 0;
  u32 seenContentVersion = 0;
  u8 churning = 0;
  u8 settled = 0;
  /** Modified by TyraX: payload refreshes in a row, each within
   * kChurnGapFrames of the last (StaPipBakedStreams::kRefreshStreak). */
  u8 moveStreak = 0;

  /** Quadword offset and length of each package's block inside `data`. */
  std::unique_ptr<u32[]> offsets;
  std::unique_ptr<u16[]> sizes;
  /** The arena: the bag's package blocks laid out contiguously IN PACKAGE
   * ORDER, which is what lets ONE REF tag cover a run of consecutive packages.
   * `raw` owns the allocation and `arena` is the 16-byte-aligned pointer the
   * REF names - a DMA tag's address field drops its low four bits, so a
   * misaligned arena would be silently transferred from somewhere else. */
  std::unique_ptr<u8[]> raw;
  qword_t* arena;
  u32 arenaQw;

  /** Modified by TyraX: patch rebake (StaPipBagPatch). Set by `acquire` when
   * a patch was accepted: the old arena and its layout, kept alive until
   * `patchBakedBag` has copied the clean blocks out of it and handed it to
   * the graveyard. Never survives the `beginBakedBag` call that set it. */
  u8 patching = 0;
  /** Modified by TyraX: payload refresh. Every per-vertex stream reaches a
   * baked block as a REF payload - a verbatim copy of the bag's array - and
   * everything else in the block (headers, GIFtag, kick) follows from the key
   * alone. `runs` records where each payload sits, by stream (0 positions,
   * 1 colours, 2 STs, 3 normals). When the payload moved but nothing
   * structural did, the entry is rebuilt by ONE pass over the old arena: the
   * non-payload words copied, every payload run copied fresh from the bag's
   * arrays - the same bytes a whole re-bake would write, without the writers
   * or the transcode. ALL streams are re-copied whatever stamp moved, because
   * not every writer of an array stamps it (the env-normal normalisation
   * does not), and a re-bake would have picked those writes up too. Valid
   * only when the runs of every present stream cover exactly `count`
   * vertices and no REF payload was left unaccounted for. */
  u32 streamStamps[4] = {0, 0, 0, 0};
  struct PayloadRun {
    u32 package, at, vertex, qwc;  // `at`: quadwords from the block start
    u32 stream;
  };
  std::vector<PayloadRun> runs;
  u32 runQw[4] = {0, 0, 0, 0};
  u32 unknownRefs = 0;
  u8 runsValid = 0;
  /** Set by a colour refresh, for TYRA_STAPIP_PATCH_VERIFY. */
  u8 refreshed = 0;
  std::unique_ptr<u8[]> patchRaw;
  qword_t* patchArena = nullptr;
  u32 patchQw = 0;
  std::vector<u32> patchOffsets;
  std::vector<u16> patchSizes;

  int framesLeftToDestroy;
  int nextInBucket;
};

/** Modified by TyraX: the bag -> baked-stream cache. Same shape as
 * StaPipRetainedCommands - 256-bucket index over vector indices, per-entry
 * unused-frame countdown, bounded LRU eviction against a hard byte budget -
 * with one difference that matters: the budget here is megabytes, not
 * kilobytes, because every entry carries a copy of its bag's vertex payload. */
class StaPipBakedStreams {
 public:
#if TYRA_STAPIP_PREPARED_STATIC
  void releaseScenePins() {
    for (auto& entry : storage) entry->scenePinned = false;
  }
#endif
  /** The budget, in quadwords. 262 144 qw = 4 MB of EE RAM. The Motor
   * District garage's cull-routed working set alone is about 2.9 MB at
   * 3 696 bytes a package, so this is a real bound and it is meant to be read
   * against the measured usage, not assumed generous. */
  static const u32 kMaxQwords = TYRA_STAPIP_BAKED_BUDGET_QW;
  /** Refuse a single block larger than this - a runaway package size would
   * otherwise evict the whole cache for one bag. */
  static const u32 kMaxBlockQw = 1024;
  static const int kLifetimeFrames = 50 * 5;
  static const int kMaxEvictionsPerFrame = 8;
  /**
   * Modified by TyraX: a bag whose payload has to be rebuilt on two frames
   * within kChurnGapFrames stops being baked and takes the retained route
   * instead, whose REF chain reads its arrays fresh at DMA time, until the
   * payload has held still for kSettleFrames - then it bakes once and replays
   * as before. Baking inlines the payload, so a bag rewritten every frame paid
   * the whole build PLUS the copy every frame and never replayed once: the
   * vehicle paint pass while the camera orbits the car, 0.85 -> 5.0 ms of EE
   * on a physical PS2. A stable bag never enters this state.
   */
  static const u32 kChurnGapFrames = 2;
  /**
   * Modified by TyraX: the refresh streak. A payload refresh (one copy of
   * the arena) is far cheaper than the retained route for a big bag, so a
   * SHORT burst of moves is refreshed every time and only a longer one
   * churns: a car crash moves a body 2-3 times in consecutive frames (the
   * dent, the broken lamps, the re-shaded paint), and sending those to the
   * retained route cost 4-6 ms a frame for five frames on a physical PS2,
   * against 1-3.5 ms of copies (docs/baked-vif-stream.md, "Refresh
   * streak"). A bag rewritten every frame still churns from its
   * (kRefreshStreak + 1)-th rapid move on, as before.
   */
  static const u32 kRefreshStreak = 3;
  static const u32 kSettleFrames = 3;
  u32 takeChurnSkips() { const u32 v = churnSkips; churnSkips = 0; return v; }
  /** Modified by TyraX: bumped by clear(), when every entry goes at once. */
  u32 eraseGeneration() const { return eraseGen; }
  /** Modified by TyraX: entries destroyed since the last take - stamps
   * holding one of these raw pointers must be dropped before any read. A
   * log overflow is reported as "everything" (eraseGen bump). */
  void noteDestroyed(const StaPipBakedEntry* e) {
    if (destroyedCount < kDestroyedLog) destroyedLog[destroyedCount++] = e;
    else ++eraseGen;
  }
  u32 destroyedPending() const { return destroyedCount; }
  const StaPipBakedEntry* destroyedAt(u32 i) const { return destroyedLog[i]; }
  void clearDestroyed() { destroyedCount = 0; }

  StaPipBakedStreams();
  ~StaPipBakedStreams();

  void onFrameEnd();
  void clear();

  StaPipBakedEntry* acquire(const StaPipBakedEntry& key,
                            const StaPipBagPatch* patch = nullptr);
  /** Charge the budget for a finished arena. False means it does not fit even
   * after eviction, and the caller abandons the bake for now. */
  bool reserve(u32 qwords);
  /** Modified by TyraX: `retire` for an arena already detached from its
   * entry (the old arena of a patch rebake). */
  void retireArena(std::unique_ptr<u8[]> raw, qword_t* arena, u32 qw);
  /** Modified by TyraX: patch rebakes taken / packages they re-baked /
   * packages they copied, since the last take. */
  u32 patches = 0, patchBuilt = 0, patchCopied = 0;
  /** Modified by TyraX: payload refreshes since the last take. */
  u32 colourRefreshes = 0;

  u32 getBytes() const { return usedQwords * 16; }
  u32 takeHits() { const u32 v = hits; hits = 0; return v; }
  u32 takeBuilds() { const u32 v = builds; builds = 0; return v; }
  void countHit() { ++hits; }
  void countBuild() { ++builds; }

  /**
   * Modified by TyraX: WHY a bag rebuilt. A cache that never converges is a
   * third of a route paying for nothing, and "it churns" is not actionable -
   * the field that moved is. `acquire` tallies one reason per invalidation and
   * records the LOUDEST bag (the one whose key moved carrying the most
   * packages) so the readout can name a mesh by its vertex count rather than
   * by a heap address. Read and cleared together, and compiled out with the
   * feature like everything else here.
   */
  enum MissReason {
    MissNewEntry = 0,   // no entry for this (array, package size) at all
    MissBBoxVersion,    // the caller claims the buffer's POSITIONS changed
    MissContentVersion,  // a stream's CONTENTS were rewritten in place
    MissPrimState,      // same array, different prim/GIFtag - a second pass
    MissStreams,        // an ST/colour/normal stream pointer moved
    MissProgram,        // a different VU1 program, or a different address
    MissCountOrSize,    // the mesh resized, or its package size was re-pinned
    MissIncomplete,     // every package arrived but the bag never completed
    MissReasonCount
  };
  const u32* getMisses() const { return misses; }
  void clearMisses() {
    for (u32 i = 0; i < MissReasonCount; ++i) misses[i] = 0;
    loudCount = loudPackages = 0;
    loudReason = MissReasonCount;
  }
  void countMiss(MissReason reason) { ++misses[reason]; }
  /** The biggest invalidated bag of the window: its vertex count, its package
   * count and which field moved. */
  void noteLoud(MissReason reason, u32 count, u32 packages) {
    if (packages <= loudPackages) return;
    loudReason = reason;
    loudCount = count;
    loudPackages = packages;
  }
  u32 getLoudCount() const { return loudCount; }
  u32 getLoudPackages() const { return loudPackages; }
  u32 getLoudReason() const { return loudReason; }
#if TYRA_STAPIP_BAKED_ANY_VERIFY
  /** Blocks compared, and blocks that did NOT match. A single mismatch is a
   * failure of the whole arm: it means the cache would have replayed something
   * the ordinary writers no longer produce. */
  u32 verifyChecked = 0, verifyFailed = 0;
#endif
#if TYRA_STAPIP_BAKED_SAMPLE_VERIFY
  /** The round-robin cursor of the sampled arm, and the entry it selected for
   * THIS frame. `verifyTarget` is what `replayBakedBag` refuses to replay, so
   * exactly one bag a frame takes the ordinary route and gets compared while
   * every other bag is replayed at full speed. Advanced once per frame, at the
   * same place the frame's other per-frame bookkeeping happens, so the cursor
   * cannot race the submission order within a frame. */
  u32 verifyCursor = 0;
  const StaPipBakedEntry* verifyTarget = nullptr;
  /** Choose this frame's victim. Called once a frame; walks the storage so
   * every resident entry is checked in turn. Defined out of line because it
   * reads `storage`, which is declared below. */
  void pickVerifyTarget();
  const StaPipBakedEntry* getVerifyTarget() const { return verifyTarget; }
#endif

  /**
   * Is this entry being VERIFIED this frame - rebuilt by the ordinary writers
   * and compared against the arena - rather than replayed from it?
   *
   * This is the ONE predicate the two arms differ in, and every site that used
   * to test the macro now tests this instead. The exhaustive arm answers yes
   * for every entry, which is why it deletes the whole saving; the sampled arm
   * answers yes for one entry a frame, which is why it can ship. With neither
   * arm compiled in it is a compile-time false and every branch behind it
   * folds away, so a release build carries none of it.
   */
  bool verifying(const StaPipBakedEntry* e) const {
#if TYRA_STAPIP_BAKED_VERIFY
    return e != nullptr;
#elif TYRA_STAPIP_BAKED_SAMPLE_VERIFY
    return e != nullptr && e == verifyTarget;
#else
    (void)e;
    return false;
#endif
  }

 private:
  static const u32 kBucketCount = 256;

  u32 getBucket(const void* vertices, u32 maxVertCount) const;
  void rebuildIndex();
  bool evictFor(u32 wanted);
  /** Give an entry's arena back to the budget and its memory to the graveyard
   * - never straight to free(). See the definition. */
  void retire(StaPipBakedEntry& item);
  static bool keyMatches(const StaPipBakedEntry& a, const StaPipBakedEntry& b);

  /** Entries are owned by POINTER, not by value: `acquire` may evict while a
   * caller is holding the entry it just got, and a vector of values would move
   * that entry out from under it. */
  std::vector<std::unique_ptr<StaPipBakedEntry>> storage;
  /** Arenas freed two frames from now. A baked block is named by a DMA REF, so
   * it may not be freed while the last submitted packet can still reach it. */
  struct RetiredArena {
    std::unique_ptr<u8[]> raw;
    void* arena;
  };
  std::vector<RetiredArena> graveyard[2];
  u8 graveyardWrite = 0;
  int indexBuckets[kBucketCount];
  u32 usedQwords = 0;
  u32 hits = 0, builds = 0;
  u32 frameNow = 1;
  u32 churnSkips = 0;
  u32 eraseGen = 1;  // Modified by TyraX: see eraseGeneration()
  static const u32 kDestroyedLog = 64;
  const StaPipBakedEntry* destroyedLog[kDestroyedLog] = {};
  u32 destroyedCount = 0;
  u32 serialNext = 0;  // Modified by TyraX: StaPipBakedEntry::serial
  int evictionsThisFrame = 0;
  u32 misses[MissReasonCount] = {0};
  u32 loudCount = 0, loudPackages = 0, loudReason = MissReasonCount;
};

#endif  // TYRA_STAPIP_BAKED_STREAM

class StaPipQBufferRenderer {
 public:
  StaPipQBufferRenderer();
  ~StaPipQBufferRenderer();

  void init(RendererCore* t_core, prim_t* prim, lod_t* lod);

  void reinitVU1();

  void setClipperMVP(M4x4* mvp) { clipper.setMVP(mvp); }

  // Modified by TyraX: StaPipCore knows whether this bag can enter a VU1
  // clip program. Consume once; direct callers keep the conservative default.
  void setBagMayClip(bool mayClip) { bagMayClip = mayClip; }

  StaPipQBuffer* getBuffer();

  // Modified by TyraX: non-const - also pushes the per-mesh
  // object-space spot light to the EE clipper.
  void sendObjectData(StaPipBag* bag, M4x4* mvp,
                      RendererCoreTextureBuffers* texBuffers);

  /**
   * Modified by TyraX: the texture wrap (GS CLAMP_1) the next bag draws with.
   * StaPipCore sets it for every bag before sendObjectData, which writes the
   * register INTO THE CHAIN when it differs from the wrap in force: FLUSH (VU1
   * done, PATH1 idle), then DIRECT A+D CLAMP_1, ahead of the bag's uniforms.
   * That replaces a sync.align3D() + PATH3 write per switch - the EE waiting
   * for the whole 3D frame so far, 0.4 ms a switch on a physical PS2 (1.28 ms
   * in Motor District's garage night). The GS wrap cache
   * (RendererCoreGS::currentTextureWrap) is updated when the packet carrying
   * the write is SUBMITTED, so a packet thrown away unsent takes its write
   * with it and the cache never claims a wrap the GS will not get.
   */
  void setBagWrap(const texwrap_t* wrap) { bagWrap = wrap; }

  // Modified by TyraX: the dynamic light this bag renders with (picked per
  // bag by StaPipCore::render from the flashlight + scene lights). Null =
  // fall back to the global flashlight state.
  // Modified by TyraX: bounds are borrowed only through sendObjectData, never
  // retained by DMA. Unknown bounds preserve the original lit path.
  void setBagLight(const RendererCoreSpotLight* light,
                   const CoreBBox* bounds = nullptr) {
    bagLight = light;
    bagLightBounds = bounds;
  }

  void setMaxVertCount(const u32& count);

  void setInfo(PipelineInfoBag* bag);

  /** TyraX addition: null keeps the hot path free of counter/timer reads. */
  void setTelemetry(StaPipTelemetry* value) { telemetry = value; }

  /** Fast render with culling */
  void cull(StaPipQBuffer* buffer);

  /** Slower render with clipping */
  void clip(StaPipQBuffer* buffer);

  /**
   * Modified by TyraX: route clip-classified packages to the VU1 clip
   * program family instead of the EE clipper + as_is programs. Swaps the
   * uploaded program set (micro memory can't hold cull + as_is + clip at
   * once), so call it right after setRenderer() / between frames only.
   */
  void setVU1Clipping(const bool& enabled);

  /** Modified by TyraX: the X/Y band the NEXT sendObjectData uploads with
   * its clip planes - VU1_CLIP_XY_BAND_TIGHT when true, the wide guard band
   * when false. StaPipCore sets it per bag from StaPipInfoBag::tightClipBand,
   * right before sendObjectData, so the planes VU1 cuts against are the ones
   * the bag was classified against. */
  void setClipBandTight(bool tight) { clipTight = tight; }

  /** TyraX addition: which MATERIAL CLASSES keep a resident VU1 program
   * (docs/vu-framework.md). VU1 micro memory holds ~2042 instruction slots and
   * the full set of ten sits right under that ceiling, so a project that never
   * draws a lit mesh is paying ~380 instructions for programs it cannot reach.
   * Dropping a class frees that room for a program the user wrote.
   *
   * One bit per class; Color is always kept, because it is what everything else
   * falls back to. Never calling this keeps every class, i.e. exactly the
   * behaviour before it existed. */
  enum StaPipProgramClass {
    StaPipClassColor = 1 << 0,
    StaPipClassDirLights = 1 << 1,
    StaPipClassTextureDirLights = 1 << 2,
    StaPipClassTextureColor = 1 << 3,
    StaPipClassTextureEnv = 1 << 4,
    StaPipClassAll = 0x1F,
  };
  void setResidentClasses(const u32& mask);
  const u32& getResidentClasses() const { return residentClasses; }

  /** TyraX addition: the ground cover program (StaPipBillboardBag::grass,
   * docs/ground-cover.md) joins the billboard family in the program set -
   * resident when the whole set fits, swapped on demand with the billboards
   * otherwise. Off by default: a game without ground cover keeps every word
   * of micro memory. Call once at boot (a rebuild + upload, like
   * setResidentClasses). */
  void setGrassProgram(const bool& enabled);
  bool getGrassProgram() const { return grassProgram; }

  /** TyraX addition: install a game-supplied microprogram over a built-in slot
   * and make it resident (docs/vu-framework.md). Rebuilds the program cache and
   * re-uploads it, so it is safe to call after init - and it must be, because a
   * game only learns about its own programs once its scene is up. */
  void setProgramOverride(const StaPipProgramName& name,
                          StaPipVU1Program* program);
  /** TyraX addition: several overrides, ONE rebuild. Swapping a whole look at
   * run time touches every material class, and doing that through the single
   * setter above would drain the pipeline and re-upload the program cache once
   * PER CLASS. A null entry restores the engine's own program for that slot.
   *
   * Microcode is a u32 range in EE memory and createProgramsCache assigns the
   * micro-memory addresses when it builds the packet, so alternative programs
   * cost EE RAM and nothing in VU1 micro memory - only the active set is ever
   * uploaded. That is what makes swapping a look affordable at all. */
  void setProgramOverrides(const StaPipProgramName* names,
                           StaPipVU1Program* const* programs, u32 count);
  const bool& isVU1ClippingEnabled() const { return vu1Clipping; }

  /** Paint eligibility, NOT a request to silently discard paint at draw time.
   * Query before preparing the EE/VU representation. Rejected requests assert
   * at submission (skip the draw under NDEBUG) rather than rendering stale
   * EE colours. The caller owns correct fallback materialization. */
  bool supportsPaintVu(const StaPipBag* bag) const {
#if TYRA_VU1_EXP_PAINT
    return vu1Clipping && !repository.hasAnyOverride() &&
        (residentClasses & StaPipClassTextureEnv) != 0 &&
        bag && bag->texture && bag->texture->texture &&
        bag->texture->coordinates && bag->texture->coordinatesAreNormals &&
        bag->texture->textureFunction == 3 && bag->color && bag->color->many &&
        !bag->color->single && !bag->lighting && !bag->billboard &&
        bag->info && bag->info->transformationType == TyraMVP;
#else
    (void)bag;
    return false;
#endif
  }

  /** TyraX addition: the two quadwords a project's own microprogram reads
   * (docs/vu-authoring.md) - four numbers the game sets per mesh, and the
   * clock. They land at VU1_CUSTOM_PARAMS_ADDR / VU1_CUSTOM_TIME_ADDR, which
   * are inside the DIRECTIONAL-LIGHTS colour block, so they are uploaded only
   * for a bag with no lighting: a lit bag needs those addresses for its light
   * colours and would be corrupted by them.
   *
   * Off by default. A project with no custom program must not pay two extra
   * unpacked quadwords per mesh for a feature it does not use, so codegen turns
   * this on once at startup and never otherwise. */
  void setVuCustomEnabled(const bool& enabled) {
    if (vuCustomEnabled != enabled) DrawEpochs::globalsChanged();  // Modified by TyraX
    vuCustomEnabled = enabled;
  }
  void setVuParams(const float& x, const float& y, const float& z,
                   const float& w) {
    vuParams[0] = x, vuParams[1] = y, vuParams[2] = z, vuParams[3] = w;
  }
  /** Seconds, plus its sine and cosine - computed here so a program that only
   * needs the whole mesh to pulse can skip its own 17-instruction series.
   * WRAP the value: the microprogram's range reduction folds through a 2^23
   * add and loses precision long before a float would. */
  void setVuTime(const float& seconds);

  /**
   * Modified by TyraX: particle billboards. setProgramsCache appends the two
   * billboard programs to the resident set whenever they fit under the
   * draw-finish helper (the normal case since clip TD shares the TC image),
   * and then this is a no-op. Only when they do not fit - a project's own
   * oversized programs, say - do they live in their own small packet and get
   * swapped in when a billboard bag renders (two VIF1 drains plus a ~15 KB
   * MPG upload each way), the main set lazily restored by the next
   * non-billboard bag. StaPipTelemetry::programSetSwaps counts those swaps.
   */
  void ensureProgramSet(const bool& billboard);
  /** Modified by TyraX: true when the billboard programs sit in the resident
   * set and ensureProgramSet never swaps. */
  bool areBillboardsResident() const { return billboardsResident; }
  /** Modified by TyraX: whether `bag` needs the swapped (on-demand) program
   * packet: any billboard while the family is not resident, or an untextured
   * billboard while only the colour program is on demand. */
  bool needsSwappedSet(const StaPipBag* bag) const {
    if (bag->billboard == nullptr) return false;
    if (!billboardsResident) return true;
    return colorOnDemand && !bag->billboard->grass &&
           (bag->texture == nullptr || bag->texture->texture == nullptr);
  }

  void flushBuffers();

  /**
   * Modified by TyraX: opt one known-owned sequence into bounded submission
   * batching. The caller guarantees that every direct vertex, texture-coordinate,
   * colour and normal stream remains alive and unchanged through the next VIF1
   * synchronization after
   * endSubmissionBatch(); end submits asynchronously and is not a fence.
   * Texture and copy/clip paths force an internal flush.
   */
  void beginSubmissionBatch();
  void endSubmissionBatch();
  void onFrameEnd();
  bool isSubmissionBatchOpen() const { return submissionBatchScope; }
  /**
   * Modified by TyraX: what the NEXT bag's fog decision needs - GS fog off
   * for it, and its object-space box. sendObjectData decides whether the fog
   * coefficient is the constant 255 everywhere (fog off, or the whole box
   * nearer than the fog start) for a bag cull_tc's fog-free loop can take,
   * and sends fog scale 0 and offset 255 then. Every program turns that into
   * F = 255 and cull_tc reads it as "skip the fog arithmetic": 12 cycles of
   * its 73-cycle loop, bit-identical output.
   */
  void setFogFacts(const bool& fogOff, const CoreBBox* box) {
    fogOffForBag = fogOff;
    fogBox = box;
  }
  void setSubmissionBatchCandidate(const bool& candidate,
                                   const bool& textured = false);

#if TYRA_STAPIP_STAMP
  /** Modified by TyraX: bag stamps (docs/stapip-stamps.md). Off by default. */
  void setStampEnabled(bool on) { stampEnabled = on; }
  /** Modified by TyraX: does this bag hold a stamp right now? A cheap probe
   * of the packed keys - the stamp may still be refused when it is replayed. */
  bool hasStamp(const StaPipBag* bag) const;
  /** Modified by TyraX: start the cache lines the bag's stamp hit will read
   * (StaPipCore's deferred run prefetches the next bag while one replays). */
  void prefetchStamp(const StaPipBag* bag) const;
  /** Modified by TyraX: a stamp joins the open submission batch whatever
   * its bag's size (docs/stapip-stamps.md, "Batching"). false restores the
   * old rule (only bags under the ordinary size cap) for an A/B. */
  void setStampBatchAnySize(bool on) {
    if (stampBatchAnySize != on) DrawEpochs::globalsChanged();  // Modified by TyraX
    stampBatchAnySize = on;
  }
  bool isStampEnabled() const { return stampEnabled; }
  /** Modified by TyraX: the capture record (TYRA_STAPIP_CAPTURE_RECORD) -
   * the T / L / C answers of the whole replay that just captured `bag`'s
   * stamp. A no-op when this draw captured nothing. */
  void captureRecord(StaPipBag* bag, texbuffer_t* tb,
                     const RendererCoreSpotLight* light, bool receive,
                     const texwrap_t* wanted);
  int lastCaptureSlot = -1;  // the slot captureStamp filled for this draw
#if TYRA_STAPIP_STAMP_PASS
  /** Modified by TyraX: the stamp pass (docs/dod-submission.md, "Phase 3,
   * first slice"). PassDraw mirrors StaPipCore::DeferredBag (asserted
   * there): the recorded list is handed over as it is. */
  struct PassDraw {
    StaPipBag* bag;
    u8 reception;  // StaPipLightReception: 0 FromInfo, 1 Suppress
    u8 op;         // 0 a draw, 1 batch begin, 2 batch end
    u8 rec;        // Modified by TyraX: record-list verdict (render's recordVis)
  };
  struct PassContext {
    const M4x4* viewProj = nullptr;
    const Plane* planes = nullptr;   // the view frustum (6)
    const Plane* gbLoose = nullptr;  // StaPipCore::stampClipPlanes (8)
    const Plane* gbTight = nullptr;  // StaPipCore::stampClipPlanesTight (8)
    bool guardBandBags = false;      // TYRA_STAPIP_GUARD_BAND_BAGS
    // The general path for a draw the pass cannot take (list index).
    void (*general)(void* core, u32 listIndex) = nullptr;
    void* core = nullptr;
    const RendererCoreSpotLight* noSpot = nullptr;
    u32 begun = 0;  // the once-a-flush setup ran (verify calls per draw)
    void* cross = nullptr;  // Modified by TyraX: CrossPass::Flush (crossing pass)
  };
  /** The whole recorded list (dry: one draw, verify only), in order. */
  template <bool dry>
  u32 stampPass(const PassDraw* list, u32 n, PassContext& c, u32 at, u32 planAt);
  /** The run state after a general-path draw. */
  void stampPassAfterGeneral();
  /** n frame-plan positions for one flush (reset each frame). */
  u32 reserveStampPlan(u32 n);
#endif
  /** Modified by TyraX: find a stamp through the slot the bag remembers
   * (StaPipBag::stampSlot) before probing the hash. false = hash only. */
  void setStampSlotHint(bool on) { stampSlotHint = on; }
  /** Modified by TyraX: crossing bags replayed as runs since the last call
   * (diagnostics, reset on read). */
  void takeReplayStats(u32* runs) {
    *runs = partialRunHits;
    partialRunHits = 0;
  }
  /** Arm a capture for the bag about to go through sendObjectData + whole
   * baked replay. `lo`/`hi` are its world-space box (identity model). */
  void armStampCapture(StaPipBag* bag, const Vec4& lo, const Vec4& hi,
                       bool batchSized);
  void disarmStampCapture() { stampArmed = false; }
  /** Re-emit a valid stamp for `bag`; false = take the ordinary path. */
  bool tryStamp(StaPipBag* bag, const M4x4& viewProj, const Plane* planes,
                const Plane* guardBandPlanes, bool dynamicLightReceive,
                const RendererCoreSpotLight* noSpot);
  u32 takeStampHits() { const u32 v = stampHits; stampHits = 0; return v; }
  u32 takeStampCaptures() { const u32 v = stampCaptures; stampCaptures = 0; return v; }
#endif

  void clearLastProgramName();

  /**
   * Modified by TyraX: open the retained-command scope for one bag, right
   * before its packages are submitted (so after setInfo - the prim state is
   * part of the key). Returns true when this bag's cull-routed packages may
   * carry a retain index; false means every package is built the old way.
   *
   * Only the CULL route is ever retained: a clip buffer's count word carries a
   * plane mask that changes with the camera, and a copied or strip-expanded
   * buffer points into the double-buffered slot pool, whose address is not a
   * property of the bag.
   */
  bool beginRetainedBag(StaPipBag* bag, const u32& packageSize);
  void endRetainedBag();

  /** TyraX diagnostics: how many package command blocks were replayed from
   * retained storage against how many were built, and how much EE RAM the
   * cache holds. Reading the two counters clears them. */
  u32 takeRetainedHits();
  u32 takeRetainedBuilds();
  u32 getRetainedBytes() const;

  /**
   * Modified by TyraX: the BAKED VIF STREAM spike
   * (docs/baked-vif-stream.md). Opened by StaPipCore for the DIRECT,
   * wholly-visible cull route by default - the branch whose packages are a fixed
   * slice of the bag and whose MSCAL/MSCNT sequence is therefore a bake-time
   * fact (render() calls clearLastProgramName() per bag, so package 0 always
   * gets MSCAL and the rest always get MSCNT).
   *
   * Returns true when this bag's packages may carry a bake index. Everything
   * else - the clip route, copied/strip-expanded buffers,
   * billboards and any game-supplied program override - falls through to the
   * path it took before, unchanged.
   * Experimental partial=true prebuilds fixed slices and replays only their
   * geometry bodies, regenerating the header and program kick per buffer.
   * TYRA_STAPIP_PARTIAL_BAKED can disable this route for comparison.
   */
  bool beginBakedBag(StaPipBag* bag, const u32& packageSize,
                     bool partial = false);
  /** Modified by TyraX: StaPipCore::prebakeBag's half - the bake with no
   * draw. */
  bool prebakeBag(StaPipBag* bag, u32 packageSize);
  /** Modified by TyraX: the packet buffers exist only between
   * allocateOnUse and deallocateOnUse. A bake ahead of the frame can run
   * before the game first selects this pipeline (its first frame), and
   * setMaxVertCount then wrote through no buffers: a TLB exception on the
   * console at boot. */
  bool isAllocated() const { return buffers != nullptr; }
#if TYRA_STAPIP_PREPARED_STATIC
  bool prepareStaticGeometry(StaPipBag* bag, u32 packageSize, u32 clipSize);
  void releasePreparedGeometry() { baked.releaseScenePins(); }
#endif
  // Experimental immutable strip expansion; shares baked budget and leases.
  bool fillCachedStrip(StaPipQBuffer* buffer, const StaPipBagPackage& package,
                       u32 firstTriangle, u32 triangleCount);
  /** Modified by TyraX: a frustum-crossing package goes to the clip program
   * whole (docs/vu1-clipping.md, "A whole package, streamed"), and its REFs
   * would name the bag's own, mutable arrays - which the frame recorder copies
   * every frame. This points the buffer at a verbatim copy of the package in an
   * immutable span instead, made once per (arrays, versions) and shared with
   * the strip-expansion entries' budget and leases. False = not cached; the
   * caller fills the buffer by pointer as before. */
  bool fillCachedPackage(StaPipQBuffer* buffer, const StaPipBagPackage& package);
  /**
   * Modified by TyraX: replay a COMPLETE baked bag with ONE DMA REF tag,
   * bypassing the qbuffer ring entirely.
   *
   * THIS IS THE CHANGE THE SPIKE COULD NOT MAKE. The spike still walked the
   * ring - getBuffer, fillByPointer, cull, the 16-group flush bookkeeping and
   * the per-buffer loop in addBuffersDataToPacket - and only replaced the
   * bytes each buffer wrote. It had to: a run of packages under one REF cannot
   * cross a packet flush boundary, so a longer run means a moved flush cadence,
   * and the acceptance gate every earlier round used PINS the flush cadence.
   * With docs/baked-stream-acceptance-gate.md that constraint is gone, and the
   * whole ring can go with it: the arena already holds every package of the bag
   * contiguously, in package order, kick included, so the EE's entire per-
   * package contribution for such a bag is ONE TAG.
   *
   * Preconditions the caller owes, all of which hold at the point render()
   * calls this:
   *
   * - the qbuffer ring is EMPTY. render() ends every bag with flushBuffers(),
   *   which writes any pending buffers into the packet and resets both indices,
   *   so nothing of a previous bag is waiting to be emitted. Appending a REF
   *   while buffers were pending would put this bag's geometry BEFORE theirs.
   * - the bag's uniforms are already in the packet (sendObjectData ran).
   * - the entry is complete, i.e. every package was baked.
   *
   * False means not eligible and the caller runs the ordinary loop.
   */
  bool replayWholeBakedBag();
  void endBakedBag();
  /**
   * Modified by TyraX: instancing (StaPipCore::renderInstances,
   * docs/procedural-generation.md "Instanced"). replayWholeBakedBag records
   * the arena it REF'd; appendBakedInstance draws that SAME arena again under
   * another MVP - FLUSHE (the previous copy's program may still run), the
   * matrix inline, one REF: seven quadwords and no per-package work. Every
   * other uniform is still in VU1 memory from the copy that went through the
   * ordinary path, which is why the caller may only append right after it,
   * with no other bag in between. finishInstances sends what is pending.
   */
  void forgetWholeReplay() {
    wholeArena = nullptr;
    wholeArenaQw = 0;
  }
  bool hasWholeReplay() const { return wholeArena != nullptr; }
  const void* wholeReplayArena(u32* qw) const {
    *qw = wholeArenaQw;
    return wholeArena;
  }
  void restoreWholeReplay(const void* arena, u32 qw) {
    wholeArena = arena;
    wholeArenaQw = qw;
  }
  void appendBakedInstance(const M4x4& mvp, bool textured);
  void finishInstances();
  /**
   * Modified by TyraX (R5, StaPipCore::setPartialReplay): a frustum-crossing
   * bag replayed from immutable blocks instead of the qbuffer loop. Besides
   * its cull blocks (beginBakedBag(.., partial)) the bag gets a second baked
   * entry: every package formatted for the streamed VU1 clip program with all
   * six planes - camera independent, so baked once. beginPartialReplay builds
   * or finds it (call after beginBakedBag succeeded for the same bag; false =
   * not eligible). Then emitPartialRuns(routes, n): per package 0 skip,
   * 1 cull block, 2 clip block, consecutive same-route packages one REF.
   * emitPartialRuns returns false, emitting nothing, when the runs would not
   * fit the bag's packet reservation (the caller takes the ordinary loop).
   * clipMasks (per package, optional): clip blocks then carry the package's
   * own plane mask in a regenerated header instead of the baked six planes.
   */
  bool beginPartialReplay(StaPipBag* bag, u32 packageSize);
  bool emitPartialRuns(const u8* routes, u32 count,
                       const u8* clipMasks = nullptr);
  u32 takeBakedHits();
  u32 takeBakedBuilds();
  u32 getBakedBytes() const;
  /** TyraX diagnostics: why bags rebuilt - see StaPipBakedStreams::MissReason.
   * Returns MissReasonCount counters, or null when the feature is compiled
   * out; clearBakedMisses() resets them and the loudest-bag record. */
  const u32* getBakedMisses() const;
  u32 getBakedLoudCount() const;
  u32 getBakedLoudPackages() const;
  u32 getBakedLoudReason() const;
  void clearBakedMisses();
  /** TYRA_STAPIP_BAKED_VERIFY: blocks compared, and blocks that did not match.
   * Zero when the arm is compiled out. */
  u32 getVerifyChecked() const;
  u32 getVerifyFailed() const;

  /** TyraX diagnostics: DMA quadwords the pipeline handed to VIF1 this frame,
   * summed over every submitted packet - the CHAIN, not the payload the REF
   * tags name. This is the number the baked stream is trying to move, so it is
   * compiled into BOTH arms and is always zero when telemetry is off. Reading
   * it clears it. */
  u32 takeChainQwords() { const u32 v = chainQwords; chainQwords = 0; return v; }

  StaPipVU1Program* getCullProgramByBag(const StaPipBag* bag);
  bool hasProgramOverrides() const { return repository.hasAnyOverride(); }

  StaPipVU1Program* getCullProgramByParams(const bool& isLightingEnabled,
                                           const bool& isTextureEnabled);

  const u16& getBufferSize() { return bufferSize; }

  void allocateOnUse();
  void deallocateOnUse();

 private:
  prim_t* prim;
  lod_t* lod;

  bool is1stDBufferFlushTime();
  bool is2ndDBufferFlushTime();

  void sendStaticData() const;
  void setProgramsCache();
  void uploadPrograms();
  void setDoubleBuffer();
  u16 getQBufferIndex(StaPipQBuffer* buffer);
  u16 packetSize;

#if TYRA_STAPIP_PROBE_UNCACHED_CHAIN
  /**
   * Probe B only (stapip_probes.hpp): any buffer committed into the packet
   * currently being built had its streams written into the qbuffer copy pool,
   * so this send must keep the whole-data-cache write-back. Set in
   * addBuffersDataToPacket, consumed and cleared in sendPacket.
   */
  bool probePacketUsesPool;
#endif

  static const u16 buffersCount;

  StaPipVU1Program* getProgramByName(const StaPipProgramName& name);
  void addBuffersDataToPacket(const u32& from, const u32& to,
                              const bool& finalize = true);
  // Modified by TyraX: the per-mesh VU1 clipping uniform chain, lifted out of
  // sendObjectData so the retained-command path can capture and replay it.
  void addClipChain(packet2_t* objectDataPacket) const;
  void sendPacket();
  void flushPendingPacket();
  static void textureMutationBarrier(void* context);
  void beforeTextureMutation();
  StaPipVU1Program* getAsIsProgramByBag(const StaPipBag* bag);
  // Modified by TyraX: VU1 clipping.
  StaPipVU1Program* getClipProgramByBag(const StaPipBag* bag);
  StaPipVU1Program* getCullProgramByType(const StaPipProgramType& programType);
  StaPipProgramType getDrawProgramTypeByBag(const StaPipBag* bag) const;
  StaPipProgramType getDrawProgramTypeByParams(
      const bool& isLightingEnabled, const bool& isTextureEnabled) const;
  packet2_t* programsPacket;
  // Modified by TyraX: on-demand billboard program set (see
  // ensureProgramSet). Only built when the two billboard programs do NOT fit
  // beside the resident set - billboardsResident says which case this is.
  packet2_t* billboardProgramsPacket;
  bool billboardSetActive = false;
  bool billboardsResident = false;
  /** Modified by TyraX: the colour billboard program lives in the on-demand
   * packet while the texture and grass programs are resident. */
  bool colorOnDemand = false;

  packet2_t** packets;
  /** Modified by TyraX: how many packet buffers rotate. 2 is the stock
   * ping-pong; with TYRA_VIF1_QUEUE it is Vif1Queue::kDepth, and
   * packetSequence records which queued chain last used each buffer so that
   * buffer is only rewritten once VIF1 has finished reading it. The optional
   * frame arena stores zero after copying the packet and transient REFs:
   * immutable engine-owned spans are fenced by their owner. The work buffer
   * then has no DMA reader, while the snapshot retains its real sequence. */
  static constexpr u8 kPacketCount = TYRA_VIF1_QUEUE ? Vif1Queue::kDepth : 2;
  u32 packetSequence[kPacketCount] = {};
  /** Modified by TyraX (R3, TYRA_VIF1_OWNED_PACKETS): each packet's own
   * buffer. While a frame is recorded, startPacket points the packet at a
   * reservation in the frame bank instead (Vif1Queue::reservePacket), so it is
   * written once, where the DMA reads it; sendPacket then hands it over with
   * submitOwned. The own buffer is the fallback and what packet2_free gets. */
  qword_t* packetOrigin[kPacketCount] = {};
  void startPacket(packet2_t* packet);
  StaPipVU1Program** dBufferPrograms;
  // Modified by TyraX: null while the static pipeline is not in use
  // (allocateOnUse / deallocateOnUse) - see isAllocated().
  StaPipQBuffer** buffers = nullptr;
  packet2_t* staticDataPacket;
  // Modified by TyraX: uniforms already occupy the current geometry packet;
  // append the first buffer flush instead of resetting that packet.
  bool objectDataPending = false;
  // Modified by TyraX: see setBagWrap().
  const texwrap_t* bagWrap = nullptr;  // wanted by the bag being prepared
  texwrap_t packetWrap = {};           // written by the unsent packet
  bool packetWrapSet = false;
  bool submissionBatchScope = false;
  bool fogOffForBag = false;  // Modified by TyraX: see setFogFacts
  const CoreBBox* fogBox = nullptr;
  bool submissionBatchCandidate = false;
  u8 submissionBatchBags = 0;
  // Modified by TyraX: the arena the last whole-bag replay REF'd (instancing).
  const void* wholeArena = nullptr;
  u32 wholeArenaQw = 0;
  bool submissionPacketHasTexture = false;
  bool submissionTextureReadersOutstanding = false;

  RendererCore* rendererCore;

  StaPipProgramName lastProgramName;
  Path1* path1;
  StaPipClipper clipper;
  StaPipProgramsRepository repository;
  /** TyraX addition: see setResidentClasses. */
  u32 residentClasses = StaPipClassAll;
  /** TyraX addition: see setGrassProgram. */
  bool grassProgram = false;
  /** TyraX addition: see setVuCustomEnabled. */
  bool vuCustomEnabled = false;
  float vuParams[4] = {0.0F, 0.0F, 0.0F, 0.0F};
  float vuTime[4] = {0.0F, 0.0F, 1.0F, 1.0F};
  /** TyraX addition: the requested program's class is not resident - walk down
   * to one that is, rather than MSCAL-ing to an address nothing was uploaded
   * to. A dropped class then draws in a simpler style instead of tearing the
   * screen, which is the right failure for something the editor is supposed to
   * have proven unnecessary in the first place. */
  StaPipProgramName residentFallback(const StaPipProgramName& name) const;
  /** TyraX addition: a project override replaces one of the six lit programs
   * (experiment (b) then keeps the unfolded light upload). */
  bool litProgramOverridden() const;

  u16 bufferSize, nextBufferIndex, currentBufferIndex;
  // Modified by TyraX: VU1 buffer capacity, used by clip() to drain the
  // clipper output in buffer-sized chunks.
  u32 maxVertCount = 0;
  u8 context;
  // Modified by TyraX: VU1 clipping mode + the clip-space constants the
  // clip programs consume (see VU1_CLIP_CONSTS_ADDR / VU1_CLIP_PLANES_ADDR).
  bool vu1Clipping = false;
  bool clipTight = false;  // Modified by TyraX: see setClipBandTight
  float clipNearZ = 0.0F, clipFarZ = 0.0F;
  // Modified by TyraX: per-bag dynamic light (see setBagLight).
  const RendererCoreSpotLight* bagLight = nullptr;
  const CoreBBox* bagLightBounds = nullptr;  // Modified by TyraX: local bounds
  // Modified by TyraX: one-shot VU1 clip-block upload decision.
  bool bagMayClip = true;
  // Modified by TyraX: opt-in routing/VU1 back-pressure telemetry.
  StaPipTelemetry* telemetry = nullptr;
#if TYRA_STAPIP_PACKET_PROFILE
  /** Producer owning the packet being assembled. Zero means either unknown or
   * a packet that intentionally spans more than one producer scope. */
  u8 packetTelemetryProducer = StaPipProducerMixed;
#endif

#if TYRA_STAPIP_RETAINED_COMMANDS
  // Modified by TyraX: retained command data (see StaPipRetainedCommands).
  StaPipRetainedCommands retained;
  /** The bag currently being submitted, or nullptr. Every buffer in a flush
   * belongs to one bag - flushBuffers resets the slot indices per bag - so one
   * pointer is enough to resolve a buffer's retainIndex. */
  StaPipRetainedEntry* retainedCurrent = nullptr;

  /**
   * The VU1 clip constants and the six clip planes, captured once. They are
   * uploaded per mesh and are the same fifteen quadwords every time: their
   * only inputs are the renderer's near/far and the guard-band constant. 52
   * float stores per bag became a memcpy, and the block is thrown away
   * whenever those inputs could have moved (init, setVU1Clipping).
   */
  // Modified by TyraX: TWO captures, indexed by clipTight - the wide guard
  // band and the tight one (StaPipInfoBag::tightClipBand) differ in the four
  // X/Y planes and in nothing else.
  qword_t clipBlock[2][16] __attribute__((aligned(16)));
  u16 clipBlockQw[2] = {0, 0};
  // Modified by TyraX: the same block as a plain VIF stream (its CNT tags'
  // DMA halves turned into VIF NOPs), so every bag REFs this one copy instead
  // of copying fifteen quadwords into its packet. Rebuilt with clipBlock;
  // rewritten only after a VIF1 drain, because in-flight chains REF it.
  qword_t clipBlockVif[2][16] __attribute__((aligned(64)));
  u16 clipBlockVifQw[2] = {0, 0};
#endif

  /** See takeChainQwords(). Accumulated in sendPacket, reset on read. */
  u32 chainQwords = 0;

#if TYRA_STAPIP_VIFHASH
 public:
  /** The acceptance gate, leg 1 - docs/baked-stream-acceptance-gate.md. Folded
   * in sendPacket() (every chain, before the send) and in
   * beforeTextureMutation() (every texture change, in sequence), read and
   * printed by StaPipCore::onFrameEnd. */
  StaPipVifHash vifHash;

 private:
#endif

#if TYRA_STAPIP_BAKED_STREAM
  // Modified by TyraX: baked VIF streams (see StaPipBakedStreams).
  StaPipBakedStreams baked;
  /** The bag currently being submitted through the direct route, or nullptr.
   * Mirrors retainedCurrent, and for the same reason: every buffer in a flush
   * belongs to one bag. */
  StaPipBakedEntry* bakedCurrent = nullptr;
#if TYRA_STAPIP_STAMP
  // Modified by TyraX: bag stamps (docs/stapip-stamps.md).
  static const u32 kStampMaxQw = 24;
  static const u32 kStampSlots = 512;
  // Modified by TyraX: laid out in the order a hit reads it - the scalar
  // facts, the boxes and matrix, the info copy, then the head it copies - so
  // the lines a hit touches are contiguous and prefetchStamp can start them.
  struct StampEntry {
    const StaPipBag* bag = nullptr;
    const Vec4* vertices = nullptr;
    const void* texture = nullptr;
    const void* info = nullptr;
    const M4x4* modelPtr = nullptr;
    const void* colorSingle = nullptr;
    const void* sts = nullptr;     // stream pointers the baked key holds
    const void* colors = nullptr;
    u8 stripped = 0;
    StaPipBakedEntry* entry = nullptr;
    const qword_t* arena = nullptr;
    u32 count = 0, bboxVersion = 0, contentStamp = 0, eraseGen = 0;
    u32 depthScaleBits = 0, residentClasses = 0, primKey = 0, singleRgba = 0;
    u32 frame = 0, serial = 0;
    u16 qw = 0, mvpAt = 0, optAt = 0, tex0At = 0, spotAt = 0;
    u8 fogEligible = 0, hasTex0 = 0, spotActive = 0, batchSized = 0, fogOff = 0;
    u8 wrapBlock = 0;
    u16 singleAt = 0;
    // Modified by TyraX: the env (matcap) camera basis unpack, re-written
    // from the live envRight/envUp on every replay (0 = not an env bag).
    u16 envAt = 0;
    texwrap_t wrap = {};
    StaPipProgramName program = StaPipUndefinedProgram;
    alignas(16) Vec4 lo, hi;     // object-space main box
    alignas(16) Vec4 wlo, whi;   // world AABB of it (visibility, conservative)
    // The light pick's inputs, derived from `model` with the world box: the
    // world sphere of the main box and the model's inverse (the spot goes to
    // object space through it). Static for a static bag, so not per frame.
    alignas(16) Vec4 worldCenter;
    float worldRadius = 0.0F;
    float inv[9] = {}, invT[3] = {};
    alignas(16) M4x4 model;
    // The info bag feeds TEST/ALPHA/TEX1/fog/prim words of the head; scripts
    // (star twinkle, the probe's AllPass sky) change it in place.
    alignas(16) u8 infoBytes[sizeof(StaPipInfoBag)];
    qword_t bytes[kStampMaxQw];
  };
  StampEntry* stamps = nullptr;
  // Modified by TyraX: the probe keys (and baked entries) of `stamps`, packed.
  // A StampEntry is ~700 bytes, so probing the table itself touched one cache
  // line per probe; 512 keys are 2 KB and a probe run is one or two lines.
  const StaPipBag** stampKeys = nullptr;
  const StaPipBakedEntry** stampBakedOf = nullptr;
  bool stampEnabled = false;
  bool stampBatchAnySize = true;
  bool stampArmed = false;   // a capture is wanted for the current bag
  bool stampOk = false;      // sendObjectData emitted only stampable blocks
  StaPipBag* stampBag = nullptr;
  bool stampBatchSized = false;
  Vec4 stampLo, stampHi;
  qword_t* stampHead = nullptr;
  u16 stampMvpAt = 0, stampOptAt = 0, stampTex0At = 0, stampSpotAt = 0;
  u8 stampFogEligible = 0, stampHasTex0 = 0, stampSpotActive = 0, stampFogOff = 0;
  u8 stampWrapBlock = 0;
  u16 stampSingleAt = 0;
  u16 stampEnvAt = 0;
  // Modified by TyraX: the REPEAT entry block sendObjectData wrote into the
  // head being captured (TYRA_STAPIP_REPEAT_ENTRY): where, how long (0 = none).
  u16 stampEntryAt = 0, stampEntryQw = 0;
  u32 repeatEntryCaptures = 0, repeatEntryBad = 0, repeatEntrySent = 0;
  // Strip the entry block out of a captured head: false = refuse the capture.
  bool stripRepeatEntry(const qword_t* src, u32 qw, qword_t* dst);
  void repeatEntryTick();
  texwrap_t stampWrap = {};
  u32 stampHits = 0, stampCaptures = 0;
  bool stampSlotHint = false;
  u32 partialRunHits = 0;
  StampEntry* findStamp(const StaPipBag* bag, bool create);
  int stampSlot(const StaPipBag* bag) const;
  u32 stampPrimKey(const StaPipBag* bag) const;
  static void stampWorldBox(StampEntry& s);
  void sweepStamps();
  u32 stampTableGen = 0;
  void captureStamp();
#if TYRA_STAPIP_STAMP_PASS
  // Modified by TyraX: the stamp record, the revision answers and the
  // frame plan (defined in stapip_qbuffer_renderer.cpp), allocated with
  // the stamp table: one line per slot each, the plan per list position.
  struct StampRecord;
  struct StampRevision;
  struct StampPlan;
  static const u32 kStampPlan = 1024;
  StampRecord* stampRecs = nullptr;
  StampRevision* stampRevs = nullptr;
  StampPlan* stampPlan = nullptr;
  u32 stampPlanPos = 0, stampPlanFrame = 0xFFFFFFFFu;
  void allocateStampRecords();
  template <bool dry>
  int replayRecord(StampEntry* s, StaPipBag* bag, const M4x4& viewProj,
                   const Plane* planes, const Plane* guardBandPlanes,
                   bool dynamicLightReceive, const RendererCoreSpotLight* noSpot,
                   bool moved);
  void commitRecord(StampEntry* s, const qword_t* dst, bool needC, bool needT,
                    bool needL, bool moved, const texwrap_t* wanted,
                    texbuffer_t* tb, const RendererCoreSpotLight* light,
                    bool spotOn, bool cand, u32 clutAddr, u32 clutPsm,
                    u32 clutLoad, u8 func, bool dynamicLightReceive);
  void afterFullStamp(StampEntry* s, StaPipBag* bag, const qword_t* dst,
                      const texwrap_t* wanted, const RendererCoreSpotLight* light,
                      bool spotOn, bool cand, texbuffer_t* tb,
                      bool dynamicLightReceive);
  int stampPassProbe(const StaPipBag* bag) const;
  void stampPassBegin(PassContext& c, bool dry);
  void stampPassMove(int slot, const M4x4* m);
  bool stampPassTexPick(int slot, const Texture* tex, const texwrap_t** wanted,
                        bool* cand);
  texbuffer_t* stampPassTexUse(const Texture* tex, u8 func, u32* ca, u32* cp,
                               u32* cl, bool dry);
  void stampPassTex0(qword_t* q, texbuffer_t* tb, u8 func, u32 ca, u32 cp, u32 cl);
#if TYRA_STAPIP_CROSSING_ON
  // Modified by TyraX: the crossing pass - a crossing draw emitted from its
  // per-slot record (stapip_crossing.hpp).
  void crossSweepAll();
  void crossSweepDestroyed(u32 n);
  bool crossWant(const PassContext& c, u32 li, const StaPipBag* bag,
                 const M4x4* modelLive, int slot);
  int crossEmit(PassContext& c, u32 li, int slot, StaPipBag* bag, bool qok,
                bool needT, bool needL, bool moved, const Texture* tex, u8 func,
                texbuffer_t* tb, u32 clutAddr, u32 clutPsm, u32 clutLoad,
                const RendererCoreSpotLight* light, bool spotOn, const float* sp,
                const texwrap_t* wanted, bool cand, bool receive);
#if TYRA_STAPIP_CROSSING_VERIFY
  void crossRunsDry(packet2_t* packet, const u8* routes, u32 count,
                    const u8* clipMasks, StaPipBakedEntry* cull,
                    StaPipBakedEntry* clip);
  void crossVerifyCompare(const packet2_t* packet);
#endif
 public:
  /** The general path's crossing head, before emitPartialRuns. */
  void crossSnap();
  /** A crossing-only stamp slot for a crossing bag with no stamp. */
  void crossSynth(StaPipBag* bag, const Vec4& lo, const Vec4& hi, texbuffer_t* tb,
                  const RendererCoreSpotLight* light, bool receive,
                  const texwrap_t* wanted, bool batchSized);
  int crossSlotFor(const StaPipBag* bag, u32 pp) const;
  int crossCaptureSlot(const StaPipBag* bag, u32 size, u32 n);
  bool hasStamps() const { return stamps != nullptr; }
  void sweepStampsNow() {
    if (stamps != nullptr) sweepStamps();
  }
 private:
#endif
#endif
#endif
  bool bakedPartial = false;
  StaPipBakedEntry* bakedClip = nullptr;  // R5: the bag's whole-clip blocks
  void finishPartialReplay();
  packet2_t* partialBakePacket = nullptr;
  bool preparePartialBakedBag(StaPipBag* bag, u32 packageSize);
  /** Modified by TyraX: finish a patch rebake `acquire` accepted - re-bake the
   * packages holding a dirty vertex, copy the rest from the old arena. False
   * leaves the entry empty for the ordinary rebuild. */
  bool patchBakedBag(StaPipBag* bag, u32 packageSize);
  std::vector<u8> patchFromScratch;
#if TYRA_STAPIP_PATCH_VERIFY
  /** Bake the whole bag again with the ordinary writers and compare it with
   * `entry`'s arena; logs PATCHVERIFY. */
  void verifyAgainstWriters(StaPipBag* bag, u32 size, StaPipBakedEntry* entry,
                            const char* what, u32 rebuilt);
#endif
#if TYRA_STAPIP_PREPARED_STATIC
  bool preparingStatic = false;
#endif
  bool replayPartialBakedBuffer(packet2_t* packet, StaPipQBuffer* buffer,
                                 StaPipVU1Program* program, bool emitState);

  /** Transcode a finished DMA chain fragment of the current packet into a
   * pure VIFcode stream and append it to bakeScratch as package `index` of
   * `entry`. False means the fragment carried a tag this cannot express; the
   * bake is then abandoned and the bag keeps building its packets. */
  bool bakeBlock(packet2_t* packet, u32 fromQw, u32 toQw,
                 StaPipBakedEntry* entry, u32 index);

  /** The bag being baked, built package by package and handed to the entry as
   * one aligned arena by endBakedBag(). Lives only inside one render() call. */
  std::vector<qword_t> bakeScratch;
#endif
};

}  // namespace Tyra
