# FireRed / LeafGreen (work in progress)

The FireRed/LeafGreen port builds the [pret/pokefirered](https://github.com/pret/pokefirered)
decompilation (pinned in `upstream.lock`) with this repository's 3DS layer.
In Azahar it plays the intro and title screen, starts a new game (Oak's
speech, naming the player and rival), and reaches the overworld: Red's room,
the house and Pallet Town. The Start menu opens, the game saves, and CONTINUE
loads the save. The bottom screen is a touch panel with the party and the
START menu's entries (below). Nothing past Pallet Town has been tested, and
it has not been tried on hardware. Wireless (and so Union Room, trades and
battles over link) is off: the wireless adapter is not emulated yet, and the
game is told there is none.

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
- The bottom screen is its own, smaller touch panel (`3ds_frlg_bottom.c`,
  below), not Emerald's `3ds_bottom_ui.c`.
- `3ds_port/src/frlg/` holds the FRLG game loop (`3ds_frlg_game.c`), the
  platform bridge (`3ds_frlg_bridge.c`) and stubs for the Emerald-only
  native features (`3ds_frlg_native.c`): voxel world, Pokédex top screen,
  battle HUD, local wireless, day/night lighting.

## Bottom screen

`3ds_port/src/frlg/3ds_frlg_bottom.c` draws a touch panel in place of the
START menu:

- a header with the map's name, the play time and the money;
- the party: each Pokémon's icon, name, level, HP bar and status (a fainted
  one's card is tinted);
- the START menu's entries as buttons: POKéDEX, POKéMON, BAG, the player's
  card, SAVE and OPTION. A tap on the party opens POKéMON.

Before a game is under way (intro, title, new game) it shows a Poké Ball.

A tap on the header (it shows a MAP badge) swaps the panel for the region
map: the game's own map art for the region the player is in (Kanto or one of
the Sevii maps) with the player's icon blinking where the game's own map
would put its cursor (`region_map.c`'s `CtrRegionMap_Locate` and
`CtrRegionMap_Art`). Another tap on the header, the map or CLOSE goes back.

In battle the panel keeps the party and shows the battle menu's four
choices, FIGHT, BAG, POKéMON and RUN, lit while the game is waiting for one.
FIGHT's menu becomes four move buttons coloured by type, with their PP and
the game's cursor ringed, and BACK. A tap moves the game's own cursor and
presses A (or B for BACK) inside `battle_controller_player.c`'s menu
handlers, so the game does everything else as usual; `CtrBattle_Menu` finds
the player's battler waiting in a menu. The first rival battle and the old
man's catching demo run on their own controller
(`battle_controller_oak_old_man.c`), whose action menu takes the same taps.

A button doesn't run its entry itself: it leaves a request that the field
takes where it would open the START menu (`field_control_avatar.c`), so
only when the player is free to, and `start_menu.c`'s `CtrStartMenu_Open`
runs the entry as if it had been chosen from the menu. Coming back from it
returns to the field, not to the menu; the START button still opens the
menu as before. Buttons the menu wouldn't list right now (no Pokédex yet,
SAVE in the Safari Zone) and everything outside the field are greyed out.

It is drawn by the CPU with the game's own fonts (`text.c`'s
`CtrFont_LatinGlyphs`) and icons, and redrawn only when what it shows
changes; `3ds_bottom_screen.c` copies it to the screen.

## HMs without the move

With an HM in the Bag, its field move works without any Pokémon knowing it
(`party_menu.c`'s `CtrFieldHm_User`), so HMs never take up a move slot:

- Cut, Strength, Surf, Rock Smash and Waterfall: facing the tree, boulder or
  water works as if a Pokémon knew the move (`scrcmd.c`'s `checkpartymove`,
  and `field_player_avatar.c`'s Surf check for walking into water).
- Fly and Flash, which are only used from the party menu: they are listed for
  the Pokémon that could learn them, under the moves they know.

The badges are still needed as in the original, and so is the HM itself:
the badge alone would skip the S.S. Anne (Cut) or the Safari Zone (Surf).
The Pokémon shown using the move is the first that could learn it, or else
the first in the party. It is always on: the FireRed build has no options
pages yet.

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
- The region map reads its cursor and its icons' sprites before they exist
  (a place name drawn as it opens, icons hidden before their task makes them);
  those are skipped (`region_map.c`).
- The naming screen, the trainer card and the battle transitions stop their
  blank callbacks before freeing their state (`naming_screen.c`,
  `trainer_card.c`, `battle_transition.c`).
- No wireless adapter: `InitRFU` is skipped and `IsWirelessAdapterConnected`
  returns FALSE (`main.c`, `link.c`).
- A map with no object events has a NULL list; the scripts aren't copied
  from it on CONTINUE (`overworld.c`).

The bridge also starts the affine backgrounds at a 1:1 matrix, as the GBA
does at power-on: Oak's speech uses BG2 without setting it.

## Next steps

1. Play further (Viridian City, the Parcel) in Azahar, and try it on hardware.
   A new game plays in Azahar to the rival battle in Oak's lab and back.
2. Widescreen field view. The stage is the GBA's 240x160 at 1.5x, 360 of the
   top screen's 400 pixels; filling the width at that zoom is ~13 GBA pixels
   a side, already past the field's 256-pixel (32-column) tilemap. The
   Emerald build's field is the real thing: the game laid out at
   `DISPLAY_WIDTH` 400 and shown 1:1 (25x15 metatiles), with a 64-column
   tilemap ring and the camera stopping at a map's edge (`field_camera.c`,
   `fieldmap.c`), map objects spawned for the wider view
   (`event_object_movement.c`, `3ds_field_view.c`), weather and field
   effects covering it, and every menu centred in the wider screen. For
   FireRed that is a stage of its own: port those `0005-port-hooks.patch`
   hunks to pokefirered's (near-identical) field code, switch the field to the
   compositor's overworld path (`CtrGame_IsOverworld`), then centre the menus
   one at a time.
3. Bring Emerald features over one at a time.
