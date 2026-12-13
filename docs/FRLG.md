# FireRed / LeafGreen (work in progress)

The FireRed/LeafGreen port builds the [pret/pokefirered](https://github.com/pret/pokefirered)
decompilation (pinned in `upstream.lock`) with this repository's 3DS layer.
In Azahar it plays the intro and title screen, starts a new game (Oak's
speech, naming the player and rival), and reaches the overworld: Red's room,
the house and Pallet Town. The Start menu opens, the game saves, and CONTINUE
loads the save. Nothing past Pallet Town has been tested, and it has not been
tried on hardware. Wireless (and so Union Room, trades and battles over link)
is off: the wireless adapter is not emulated yet, and the game is told there
is none.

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

## Fixes in the decomp patch

Places where FireRed relies on GBA behaviour that the port does not have
(all under `#ifdef PORTABLE` in `0002-platform-layer.patch`):

- Save blocks: FireRed shifts each save block by a random 0–124 bytes into a
  gap array linked after it. The port's linker drops those unreferenced gaps,
  so the blocks stay in place (`load_save.c`). `gPokemonStoragePtr` is set at
  boot, as in Emerald, so the boot-time save load doesn't copy the boxes to
  address 0 (`main.c`).
- The DMA3 queue is serviced while a loop waits on it, and has no VBlank
  budget (`bg.c`, `dma3_manager.c`): the in-frame map load waits on it.
- The naming screen stops its sprite and VBlank callbacks before freeing
  their state (`naming_screen.c`).
- No wireless adapter: `InitRFU` is skipped and `IsWirelessAdapterConnected`
  returns FALSE (`main.c`, `link.c`).
- A map with no object events has a NULL list; the scripts aren't copied
  from it on CONTINUE (`overworld.c`).

The bridge also starts the affine backgrounds at a 1:1 matrix, as the GBA
does at power-on: Oak's speech uses BG2 without setting it.

## Next steps

1. Play further (first battle, Viridian City) in Azahar, and try it on hardware.
2. Bottom-screen UI and widescreen field view.
3. Bring Emerald features over one at a time.
