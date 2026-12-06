# Disc images and the title ID

*Project > Export PS2 ISO* writes a bootable disc image next to the project
(`<name>.iso`). It is the shipping form of a TyraX game: a real console has no
`host:` filesystem, so the ELF the editor builds into `bin/` can only be reached
by a development tool (PCSX2's host fs, or ps2link over the network). A disc
image is the same game with nothing external holding it up — it boots in PCSX2
from *System > Start File*, burns to DVD-R, and runs from a USB drive through
Open PS2 Loader.

Nothing about it is exotic, and one myth is worth killing first: **retail PS2
games boot an ELF too.** A commercial disc carries a `SYSTEM.CNF` reading

```
BOOT2 = cdrom0:\SLUS_213.45;1
VER = 1.00
```

and the file `SLUS_213.45` is a plain PS2 ELF — just named after the game's
product code instead of carrying an `.elf` extension. So the difference between a
TyraX build and a retail release was never the executable format. It was the
wrapper (this page) and, before that, the fact that the assets came from a
developer's PC rather than from the disc.

## What the export actually does

Three things, in this order:

1. **Generates `SYSTEM.CNF`** — `BOOT2` pointing at the boot file, `VER = 1.00`,
   CRLF line endings like a retail disc. It is never written into the project or
   to any temp file: it is built in memory and embedded, as is `TYRAFS.MAP`, so
   two exports (or an export and a Disc Layout preview) can run at once.
2. **Orders the files by load group** so the drive does not seek between reads:
   `SYSTEM.CNF` + the boot ELF first, then anything pinned in `iso-layout.txt`,
   then the startup assets (HUD, the built-in sprites, every sound effect —
   whatever `init()` opens), then each scene's assets in scene order, then the
   music, then the rest. *Project > Disc Layout...* shows the resulting LBA map
   and lets you drag rows to pin an order of your own.
3. **Lays the files out for the console's CD driver** - see the next section.
   This is why a disc does not carry `bin/`'s folders as they are.
4. **Writes the ISO9660 image** with an in-tree writer (`src/iso9660.cpp`)
   rather than shelling out to mkisofs - the whole point of rolling our own is
   that file extents land in exactly the order the planner chose. The writer
   also refuses an image the console could not read, instead of writing one
   that a PC mounts fine and a PS2 does not.

## How files are stored on the disc

Every file on a PS2 disc, retail or ours, is opened through `cdvdman`, the CD
driver in the console's BIOS (it serves `cdrom0:`). It is not a general ISO9660
reader, and three of its limits matter:

- it reads **one 2048-byte sector of a directory**, into a table of at most
  **64 entries** - a file whose record sits past that sector does not exist as
  far as the console is concerned;
- it reads one sector of the path table, so **at most 128 directories**;
- it copies each name into a **16-byte field**, so `FILE.EXT;1` must stay
  within 15 characters.

Retail games never notice because they pack their assets into a few archives.
A TyraX `bin/` folder easily holds a hundred files (the Showcase's `aster/`
has 140), so writing the tree as it is meant that only the first ~35 files of
each folder, alphabetically, could be opened from the disc - the game booted
and then came up without most of its models and textures. PCSX2 shows this as
`open fail` lines in its IOP log; the PC that wrote the image sees nothing
wrong.

So the export does not copy `bin/`'s tree. Each file is stored under a short
generated name in a small bucket directory - `_00/F0000.BIN`, `_00/F0001.BIN`,
..., 40 files to a directory - and `TYRAFS.MAP`, right behind the boot ELF,
lists `<bin/ path><TAB><disc path>` for every one. Buckets fill in layout order,
so files that load together also share a directory sector (the one sector
`cdvdman` caches). The export log prints both names:

```
LBA   2170   781 B  startup   _00/F0000.BIN  <- hud/use.png
```

The game needs no change for any of this. The engine
(`vendor/tyra/engine/src/file/disc_map.cpp`) reads the map during engine start-up,
before the audio threads exist, and translates paths at libcglue's `open`/`stat` - the layer every
`fopen`, `ifstream` and `stat` on the EE goes through - so game code, scripts and
libraries keep using `bin/` names (`FileUtils::fromCwd("aster/glow.mtl")`), and
so do paths built by hand next to an opened file. A `cdrom0:` path that is not in
the map still gets the ISO9660 spelling: upper case, `\` separators, `;1`.
If the map cannot be read the game prints `TyraX disc map: cannot read ...` on
the EE console (on success: `TyraX disc map: <n> files`).

![The Showcase booted from its exported ISO in PCSX2, every model and texture read from the disc](img/disc-image-showcase-iso.png)

The limits this leaves: 48 buckets of 40, so **at most 1920 files** besides the
boot ELF. Past that the export stops with an error.

## The title ID

*Project Preferences > Build & debug > Title ID* is the game's product code, shaped
like a retail one: four letters, three digits, two digits (`TYRA_141.83`). The
field is tolerant — case and separators are filled in, so `tyra14183` becomes
`TYRA_141.83` — and anything that is not four letters followed by five digits is
rejected rather than half-accepted. A fresh project is given one derived from its
stable project id. That is five digits, so two projects *can* draw the same one
(about 1 % odds by 45 projects) - give a project you release an id you have
checked. **Suggest** appears while the field is empty and fills in the derived
id; to replace a set id, clear the field first (replacing it moves the save
folder).

![Project Preferences > Build & debug: the Title ID field with its preview and the console-prefix warning](img/disc-image-title-id.png)

Three things read it:

- **The boot file's name on the disc.** With a title ID the ELF lands on the
  image as `TYRA_141.83` and `SYSTEM.CNF` points `BOOT2` there — exactly the
  retail arrangement. Without one it keeps the ELF's own name squeezed into 8.3
  (`my-long-game.elf` -> `MY_LONG_.ELF`, the BIOS loads it through the same
  16-byte name field), which boots fine and looks like homebrew.
- **The memory card save folder.** `SAVE_MC_DIR` in the generated
  `inc/save_system.gen.hpp` becomes `/BATYRA-14183`, the derivation retail uses:
  `B`, a region letter, the flattened id (`BASLUS-21345`). The region letter
  follows a Sony prefix - `E` for `SLES`/`SCES`, `I` for `SLPS`/`SLPM`/`SCPS`/`SCAJ`,
  `K` for `SLKA`/`SCKA` - and is `A` for everything else, `TYRA_` included.
- **Open PS2 Loader and PCSX2**, which key per-game configuration, per-game
  memory cards and cover art on the ID.

### Why the default prefix is not SLUS

`SLUS`, `SLES`, `SCUS`, `SCES`, `SLPS`, `SLPM` and friends are Sony publisher
codes, assigned per commercial release. Typing one in makes this project
*indistinguishable from that game* to every tool that keys on the ID: OPL and
PCSX2 will hand it that game's per-title settings, and it will share that game's
memory card folder. The editor warns when you use one. `TYRA_` is the default
because no console release carries it.

### Changing it moves the save folder

The save folder is derived from the ID, so changing the ID orphans saves already
written to a memory card under the old one — the game will not see them. This is
also the argument for setting the ID *early* and then leaving it alone: it is the
**stable** half of a project's identity. Renaming the project does not touch it,
whereas the pre-title-ID `TYRA-<NAME>` folder followed the project name and moved
whenever the project was renamed.

A project saved before title IDs existed has none, and keeps both legacy
behaviors (the ELF's own boot name, the `TYRA-<NAME>` save folder) until one is
assigned — so an existing game's saves are never moved behind its author's back.

## Verifying an image

The export has a headless twin, which is what makes the disc path checkable from
a script (it needs `bin/<name>.elf`, so build first):

```bash
tyrax-editor --export-iso <projectDir>
```

It logs the boot file, the save folder and the full LBA layout (disc name and
the `bin/` file it carries), then the image size. To check the bytes rather than
the log, the directory records sit below the first data sector and
`TYRAFS.MAP` is a plain text file:

```python
data = open('mygame.iso', 'rb').read()
print(b'TYRA_141.83;1' in data[:64 * 2048])   # the boot file's directory record
print(b'TYRAFS.MAP;1' in data[:64 * 2048])    # the disc map
```

Then boot the image in PCSX2 (*System > Start File*) and read `emulog.txt`:
`ELF ... is executing` says the BIOS found the boot file, and with *Logging >
IOP Console* on, every file open is listed - an `open fail` for anything but
the optional devkit files (`LIVE*.BIN`, `LAUNCH.SCENE`, `REPLAY.*`,
`PS2LINK.RUN`, `HARDWARE-TRACE.CFG`) is an asset the disc lost. Booting the ISO
rather than the ELF is the only way to exercise the `cdrom0:` path at all - a
`host:` boot reads `bin/` straight from the PC.

## Not done yet

One retail convention the export still does not reproduce, cosmetic on an
emulator and visible on hardware:

- **A UDF/ISO9660 bridge filesystem.** Retail PS2 DVDs carry both. A
  CD-sized ISO9660 image boots on hardware as-is; images past CD size have not
  been verified on a real console from this writer.
