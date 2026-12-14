# Notices

FRLG 3DS is a fork of Emerald 3DS
(https://github.com/ZallaxDev/pokeemerald-3Ds-dualscreen, by Zallax and the
Emerald 3DS contributors). It combines that project's port code, this fork's
changes to it, the pret decompilations and a few third-party components. Each
keeps its own terms; `LICENSE-PORT.md` (CC BY-NC-SA 4.0) covers only the
original Emerald 3DS work and this fork's changes.

## Upstream decompilations

- **pret/pokefirered** — https://github.com/pret/pokefirered, pinned in
  `upstream.lock`. Fetched by `tools/bootstrap.py --game firered|leafgreen`,
  never vendored here. The repository does not state a licence; FRLG 3DS does
  not relicense it. The files in `patches/pokefirered/` carry the port's
  changes and, as patch context, lines of the upstream files they modify.
- **pret/pokeemerald** — https://github.com/pret/pokeemerald, pinned in
  `upstream.lock`. Fetched by `tools/bootstrap.py`, never vendored here. The
  repository does not state a licence; Emerald 3DS does not relicense it. The
  files in `patches/pokeemerald/` carry the port's changes and, as patch
  context, lines of the upstream files they modify.

## Code derived from third parties

- **pokeemerald-multiplatform** (gradenGnostic/pokeemerald-multiplatform,
  commit db1cab3d2dc9f0e0a9f4a3d67983e5acf30a9a46), MIT. The voxel overworld
  in `3ds_port/src/voxel/` reuses the logic of its SDL2/OpenGL voxel renderer
  (map instances, metatile classification, atlas composition, follow camera).
  Full text and scope: `3ds_port/src/voxel/NOTICE.md`.
- **devkitARM `3dsx.ld`**, Mozilla Public License 2.0.
  `3ds_port/emerald3ds.ld.in` is a modified copy and stays under the MPL 2.0
  (https://mozilla.org/MPL/2.0/).

## Libraries used by the build

- **libctru, citro2d, citro3d** (devkitPro), zlib licence — linked into the 3DSX.
- **devkitARM / GCC / newlib** — toolchain and C library.

## Bundled with the Windows builder

- **Python** (PSF License Agreement) and its standard library, **Tcl/Tk**
  (BSD-style) and **Pillow** (MIT-CMU / HPND), packaged by **PyInstaller**
  (GPL 2.0 with the bootloader exception).

## Game content

Pokémon FireRed, LeafGreen and Emerald's code, data, graphics, audio and text
are © Nintendo, Game Freak and Creatures. The FireRed/LeafGreen build compiles
the decompilation's assets into the `.3dsx` on the machine that builds it;
no such build is distributed by this project.

For the Emerald build: Pokémon Emerald's code, data, graphics, audio and text
are © Nintendo, Game Freak and Creatures. None of it is included in this repository or in the
releases; the builder produces the data pack on the player's computer from
their own ROM.

**HeartGold and SoulSilver's follower sprites and messages**, fetched by the
builder on the player's computer, never included in this repository or the
releases: the overworld sprites from pret/pokeheartgold
(https://github.com/pret/pokeheartgold, commit
`3291d88a7e3e264b503024ead80f4d8b55b835cd`), the messages in the ROM's
language from Poké Corpus by abcboy101 (https://github.com/abcboy101/poke-corpus,
commit `5d1da078d70dea5c9feaaba7575626eab4f10a08`). The builder downloads both
from forks that keep those commits (https://github.com/ZallaxDev/pokeheartgold,
https://github.com/ZallaxDev/poke-corpus), each file checked against
the SHA-256 listed in `builder/emerald3ds_builder/followers_sources.py` and
converted for the console. They are Nintendo, Game Freak and Creatures' work;
not relicensed.
