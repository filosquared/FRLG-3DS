# FireRed / LeafGreen (work in progress)

The FireRed/LeafGreen port builds the [pret/pokefirered](https://github.com/pret/pokefirered)
decompilation (pinned in `upstream.lock`) with this repository's 3DS layer.
It is at the first-boot stage: the game links into a `.3dsx` and its script,
song and data bundles pass their checks. It has not been run on hardware or
in an emulator yet.

## Build

```bash
python3 tools/bootstrap.py --game firered --make --python python3
```

Use `--game leafgreen` for LeafGreen. The tree goes to `build/upstream-firered`
and the result is `build/upstream-firered/3ds_port/firered3ds.3dsx`
(or `leafgreen3ds.3dsx`). Saves are written to
`sdmc:/3ds/emerald3ds/firered.sav` / `leafgreen.sav`.

## How it differs from the Emerald build

- `patches/pokefirered/`: the portable audio and platform layer, ported from
  the Emerald patches 0003/0004. No Emerald gameplay patches are applied.
- `3ds_port/frlg.mk` replaces `3ds_port/Makefile`. `__INTELLISENSE__` is not
  defined, so `INCBIN` expands to the real data, which goes into the
  `.gamedata` bundle like the rest of the game's read-only data. No asset
  hooks are needed.
- The game keeps its GBA 240×160 screen. Every frame is shown as a stage,
  scaled up on the top screen.
- `3ds_port/src/frlg/` holds the FRLG game loop (`3ds_frlg_game.c`), the
  platform bridge (`3ds_frlg_bridge.c`) and stubs for the Emerald-only
  native features (`3ds_frlg_native.c`): voxel world, Pokédex top screen,
  battle HUD, local wireless, day/night lighting.

## Next steps

1. Boot test in Azahar and on hardware; fix whatever the first frames show.
2. Bottom-screen UI and widescreen field view.
3. Bring Emerald features over one at a time.
