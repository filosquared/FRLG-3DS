<p align="center"><img src="3ds_port/assets/artwork/frlg/readme_logos.png" alt="FireRed 3DS and LeafGreen 3DS" width="720"></p>

<h1 align="center">FRLG 3DS</h1>

<p align="center">
  <strong>Pokémon FireRed and LeafGreen as native Nintendo 3DS homebrew.</strong><br>
  The game on the top screen, a touch panel on the bottom one.
</p>

<p align="center">
  <a href="#status">Status</a> &nbsp; · &nbsp;
  <a href="#features">Features</a> &nbsp; · &nbsp;
  <a href="#building">Building</a> &nbsp; · &nbsp;
  <a href="#installing">Installing</a> &nbsp; · &nbsp;
  <a href="#documentation">Documentation</a> &nbsp; · &nbsp;
  <a href="#credits-and-licences">Credits and licences</a>
</p>

---

FRLG 3DS runs the [pret/pokefirered](https://github.com/pret/pokefirered)
decompilation directly on the 3DS's ARM11, with no emulator in between. It is
a fork of [Emerald 3DS](https://github.com/ZallaxDev/pokeemerald-3Ds-dualscreen)
by Zallax and its contributors, whose 3DS backend (graphics compositor, audio,
saving, input) it reuses for Kanto.

> **This is an early version.** It plays from the title screen through Oak's
> lab and the first rival battle in the [Azahar](https://azahar-emu.org/)
> emulator. Nothing past that has been tested yet, and it has not been tried
> on real hardware. Expect bugs, and keep backups of your saves.

## Status

| | |
| :--- | :--- |
| **Tested in Azahar** | Intro, title screen, new game (Oak's speech, naming), Pallet Town, Oak's lab, choosing a starter, the first rival battle, wild battles, saving and CONTINUE, the START menu and the screens it opens (party, Bag, trainer card, save, options), the Fly map, Surf. |
| **Not tested yet** | Everything past Oak's lab: Viridian City onwards, gyms, the Sevii Islands, the post-game. Real 3DS hardware. |
| **Not available** | Wireless play (the Union Room: the game is told there is no adapter; trades go over the link cable), languages other than English, the Emerald build's options pages, voxel world, day/night and follower Pokémon. |

## Features

| | |
| :--- | :--- |
| **Native 3DS homebrew** | The decompiled game compiled for the ARM11, with libctru, Citro2D and Citro3D. The field fills the whole top screen at its real size, 25×15 tiles instead of 15×10; other screens are the GBA picture scaled up. |
| **Touch panel in place of the START menu** | The bottom screen shows the place name, play time and money, your party (icon, level, HP and status), and buttons for POKéDEX, MAP, BAG, your trainer card, SAVE and OPTION. Buttons are greyed out when the menu could not be opened. |
| **Link cable over Wi-Fi** | Trade and battle in the Cable Club with a friend playing the original GBA game in VisualBoyAdvance-M on the same Wi-Fi: the touch screen shows the 3DS's address to type into VBA-M. See [docs/FRLG.md](docs/FRLG.md#trading-with-a-friend-on-an-emulator). |
| **Battle entrances** | Trainers open their battles on a Black and White-style VS screen: the two of you on a split screen in the trainer's colours, "VS" slamming down, your names. Legendary Pokémon get a silhouette-and-flash reveal. VS SCREENS in the options turns it off. |
| **Shortcuts and assists** | The field's touch panel has BIKE, ROD, FINDER and REPEL shortcuts. OPTION's ASSIST tab adds instant text, move hints in battle (super effective or not), a sparkle on hidden items, trade evolutions at Lv. 40, 1x/2x/3x fast-forward and SUSPEND (save, quit, and start again right there). A worn-off Repel offers another, and you can run indoors. A picked Pokémon has BOXES (the touch PC boxes, anywhere), RELEARN (free move relearner) and STATS (IVs and EVs); the bag has SORT; the map lists each place's wild Pokémon and which you've caught. |
| **Jukebox** | OPTION's JUKEBOX tab lists the game's songs: tap one to play it in place of the map's. KEEP keeps it playing from map to map (and next time); MAP goes back to the map's own song. Ruby, Sapphire and Emerald's songs (and Emerald's two Gold and Silver remakes) are in the list too, built from the pinned pokeemerald. |
| **Touch party** | Tap a Pokémon to pick it: the top screen shows it at large with its types, HP, stats, nature, ability, held item and moves. Drag a card onto another to swap them, or use SWITCH; SUMMARY and PARTY open the game's own screens on it. The game's own party menu (using an item, switching in battle, a move tutor) shows the same cards: tap one twice to choose it, its SHIFT/SUMMARY/ITEM menu as big buttons. The summary screen gets INFO/SKILLS/MOVES tabs, the party as cards to jump between, and the moves as rows to tap for details or reorder. |
| **Touch PC boxes** | BOXES (on a picked Pokémon) opens the PC where you stand: the box as a grid with your party beside it, the Pokémon picked at large on the top screen. Drag Pokémon between places, into the party and out, or onto an arrow to carry them to another box. The PCs in Pokémon Centers open them too. GAME PC opens the game's own boxes for items, marks and release. |
| **Learning moves** | When a Pokémon has four moves and would learn another, the touch screen shows the new move and the four it knows as coloured pills; the top screen compares the new move with the one you pick (type, power, accuracy, PP and what it does). Tap a move twice, or FORGET, to swap it out, or DON'T LEARN. RELEARN gets a touch list too: the moves to remember in their types' colours, the one picked compared on the top screen with the four known, and the questions answered with YES and NO. |
| **Touch bag** | BAG opens your pockets on the touch screen: items with their icons and counts in a list you drag or flick, and the item at large on the top screen with what it does. USE, GIVE and TOSS go straight to the game's own action for that item; SELECT registers a key item. The game's own bag (START's BAG, battles, giving, selling at shops, the item PC) looks the same: tap an item to choose it, its USE/GIVE/TOSS menu as buttons, and +1/-1/+10/OK/BACK for amounts and questions. A shop's buy list, the TM Case and the Berry Pouch look the same, with prices, TMs as their moves in type colours, and the item at large on the top screen. |
| **Smooth motion** | Touch screens slide and fade in, buttons sink when pressed, dragged party cards follow your finger and glide into place, and HP and money count to their new values. |
| **Typing on the touch screen** | Whenever the game asks for a name, the touch screen shows a keyboard: letters, a case key, digits and symbols, SPACE, DEL and OK. |
| **Dialogue on the touch screen** | When someone talks, the text is shown on the bottom screen instead of the top one. Tap it, or press A or B, to print the whole page at once; tap a printed page to go on. SKIP runs through the whole conversation, stopping at any question. |
| **Touch options** | OPTION shows the game's options as rows you tap, and the port's own: EXP SHARE (everyone who fought gets all the EXP, the rest of the party half), AUTO-RUN, FAST BATTLES and a switch for the wide field. |
| **Catching and naming** | The ball leaves a glowing trail, flashes on each shake and bursts into stars; then "Gotcha!" and the Pokémon fill the top screen. While you type a name, the top screen shows who you are naming with the name in big letters. |
| **Touch Pokédex** | POKéDEX shows the Pokémon you have seen as a list you drag or flick, with a Poké Ball for those caught, and a page for each with its category, types, height, weight, entry and cry. The top screen becomes the Pokédex, with the Pokémon in its window. |
| **Interactive region map** | MAP (or the place name at the top) shows the map of Kanto, or of the Sevii Islands, with your position and the towns you have been to. Tap or drag across it to see the name of any town, route or cave; HERE goes back to you, and the region button switches between the maps you have. |
| **Battle buttons** | In battle the touch screen shows FIGHT, BAG, POKéMON and RUN, laid out as in Black 2 and White 2, then your moves, coloured by type with their PP. The battle's text is shown there too, so the top screen keeps only the battle. |
| **HMs without teaching them** | With an HM in your Bag and its badge, you can use its field move without a Pokémon knowing it. Cut, Strength, Surf, Rock Smash and Waterfall work when you face the tree, boulder or water. Fly and Flash appear in the party menu for the Pokémon that could learn them. |
| **Both games** | FireRed and LeafGreen are built from the same tree. |

## No download: you build it yourself

This project distributes **no game content**: no ROM, no build, no data. The
build compiles the decompilation's own graphics, music and text into the
`.3dsx`, so a built game contains Nintendo's content and is not something we
publish. You build it on your own machine from the sources below, for your
own use.

## Building

You need:

- devkitPro with devkitARM, libctru, citro2d, citro3d and 3dstools
  (`pacman -S --needed libctru citro2d citro3d 3dstools`);
- a native C/C++ compiler and `libpng` development files, for the
  decompilation's own tools;
- Python 3.11+ with Pillow, and git.

Then, from the repository:

```sh
python3 tools/bootstrap.py --game firered --make --python python3
```

`tools/bootstrap.py` clones pret/pokefirered at the commit pinned in
[`upstream.lock`](upstream.lock), applies
[`patches/pokefirered/`](patches/pokefirered), places the 3DS backend beside
it in `build/upstream-firered`, and builds
`build/upstream-firered/3ds_port/firered3ds.3dsx`. Use `--game leafgreen` for
`leafgreen3ds.3dsx`. To rebuild after a change:

```sh
make -C build/upstream-firered/3ds_port -f frlg.mk -j4
```

More detail is in the [FireRed/LeafGreen guide](docs/FRLG.md) and the
[development guide](docs/DEVELOPMENT.md).

## Installing

**On a 3DS** with custom firmware and the Homebrew Launcher:

1. Copy `firered3ds.3dsx` (or `leafgreen3ds.3dsx`) to `SD:/3ds/`.
2. For sound, the console needs its DSP firmware at `SD:/3ds/dspfirm.cdc`
   (made once with the *DSP1* homebrew; see the
   [installation guide](docs/INSTALLATION.md#sound)).
3. Start it from the Homebrew Launcher.

**In Azahar:** *File → Load File* and choose the `.3dsx`.

Saves are written to `SD:/3ds/emerald3ds/firered.sav` (or `leafgreen.sav`):
the folder name comes from the Emerald build and is kept for now.

## Controls

A, B, START, SELECT, L, R and the D-pad (or the Circle Pad) play the game as
on a GBA; Y works as SELECT too. The touch screen adds the panel described in
[Features](#features), and START still opens the game's own menu.
L+R+START+SELECT is the soft reset.

## Repository layout

| Path | What it is |
| :--- | :--- |
| [`patches/pokefirered/`](patches/pokefirered) | This port's changes to pokefirered: portable audio, the platform layer, and the game-side hooks for the touch panel, battle buttons, region map and HMs. |
| [`3ds_port/frlg.mk`](3ds_port/frlg.mk) | The FireRed/LeafGreen build. |
| [`3ds_port/src/frlg/`](3ds_port/src/frlg) | The game loop, platform bridge and touch panel for Kanto. |
| [`3ds_port/`](3ds_port) | The 3DS backend shared with Emerald 3DS. |
| [`tools/`](tools) | `bootstrap.py` and the build tools. |
| `patches/pokeemerald/`, `builder/` | The Emerald build, inherited from Emerald 3DS and still buildable (`python3 tools/bootstrap.py --make`). |

## Documentation

| Guide | What's inside |
| :--- | :--- |
| [FireRed / LeafGreen](docs/FRLG.md) | How the port works, what it changes in the game, how it was tested, and what comes next. |
| [Development](docs/DEVELOPMENT.md) | Requirements and the development loop (written for the Emerald build; the FireRed build uses `frlg.mk` in the same way). |
| [Architecture](docs/ARCHITECTURE.md) | How the decompilation and the 3DS backend fit together. |
| [Changelog](CHANGELOG.md) | Changes across versions. |
| [Contributing](CONTRIBUTING.md) | How to contribute. |

The other guides in [`docs/`](docs) (languages, voxel world, day/night,
releasing) describe the Emerald build this project grew from.

## Credits and licences

- **Emerald 3DS** by Zallax and the Emerald 3DS contributors
  ([ZallaxDev/pokeemerald-3Ds-dualscreen](https://github.com/ZallaxDev/pokeemerald-3Ds-dualscreen)):
  the 3DS backend, tools and build this port is built on. Their work, and this
  fork's changes to it, are under
  [CC BY-NC-SA 4.0](LICENSE-PORT.md): you may share and adapt them with
  credit, not for profit, and under the same licence.
- **pret/pokefirered** and **pret/pokeemerald**, the decompilations, keep
  their own terms and are fetched at build time, never copied here.
- Third-party components and their licences: [NOTICE.md](NOTICE.md) and
  [docs/PROVENANCE.md](docs/PROVENANCE.md).
- AI-assisted tooling was used during development:
  [AI_DISCLOSURE.md](AI_DISCLOSURE.md).

FRLG 3DS is an unofficial fan project, not affiliated with or endorsed by
Nintendo, Game Freak, Creatures, The Pokémon Company or the Emerald 3DS
project. Pokémon, Pokémon FireRed and Pokémon LeafGreen are trademarks of
their respective owners.
