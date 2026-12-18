# FireRed / LeafGreen

The FireRed/LeafGreen port builds the
[pret/pokefirered](https://github.com/pret/pokefirered) decompilation, pinned
in [`upstream.lock`](../upstream.lock), with this repository's 3DS backend.
This guide covers how it is built, what it changes in the game, how it was
tested, and what comes next. For players, the [README](../README.md) is the
place to start.

## Building

```sh
python3 tools/bootstrap.py --game firered --make --python python3
```

`--game leafgreen` builds LeafGreen from the same tree (`GAME_VERSION=LEAFGREEN`).
`tools/bootstrap.py`:

1. clones pret/pokefirered at the pinned commit into `build/upstream-firered`;
2. applies `patches/pokefirered/0001-portable-audio.patch` and
   `0002-platform-layer.patch`;
3. places `3ds_port/` and `tools/` inside the tree;
4. with `--make`, builds the decompilation's tools and
   `build/upstream-firered/3ds_port/firered3ds.3dsx` (or `leafgreen3ds.3dsx`).

After that, `make -C build/upstream-firered/3ds_port -f frlg.mk -j4` rebuilds.
A change to `frlg.mk` rebuilds everything.

Requirements are those of the [development guide](DEVELOPMENT.md): devkitARM
with libctru, citro2d, citro3d and 3dstools; a host C compiler and libpng for
the decompilation's tools; Python 3.11+ with Pillow; git. Only English is
supported for now (`bootstrap.py` refuses the language options with
`--game firered`).

### Working on the decompilation

Changes to the game are made in `build/upstream-firered` and kept in
`patches/pokefirered/`, as full-index diffs against the pinned commit:
`0001-portable-audio.patch` holds the sound files, `0002-platform-layer.patch`
everything else. To regenerate `0002`, stage the tree (`git add -u`), take
`git diff --cached --full-index <commit>` without the `0001` files, and keep
the patch's three header lines. Check it on a clean checkout of the pinned
commit with `git apply` (0001) and `git apply --check` (0002).

### Running

On a 3DS, copy the `.3dsx` to `SD:/3ds/` and start it from the Homebrew
Launcher; sound needs `SD:/3ds/dspfirm.cdc`. In
[Azahar](https://azahar-emu.org/), load the `.3dsx` directly. Saves go to
`SD:/3ds/emerald3ds/firered.sav` (`leafgreen.sav`), and the port's log to
`SD:/3ds/emerald3ds/port.log`.

## How it is put together

- **`patches/pokefirered/`**: the portable audio and platform layer, ported
  from the Emerald build's patches, and the game-side hooks for the features
  below. None of the Emerald build's gameplay patches are applied.
- **`3ds_port/frlg.mk`** replaces `3ds_port/Makefile`. `INCBIN` expands to
  the real data, which goes into the `.gamedata` bundle in the `.3dsx`'s romfs
  with the rest of the game's read-only data, so no asset hooks or data pack
  are needed.
- **`3ds_port/src/frlg/`**: the game loop (`3ds_frlg_game.c`), the platform
  bridge (`3ds_frlg_bridge.c`), the touch panel (`3ds_frlg_bottom.c`), the
  touch Pokédex (`3ds_frlg_dex.inc`, `3ds_frlg_dex_top.c`), the options page
  (`3ds_frlg_options.inc`), the top screen's cards (`3ds_frlg_card.inc`),
  the party (`3ds_frlg_party.inc`), the touch bag (`3ds_frlg_bag.inc`)
  and stand-ins for
  the Emerald build's native features that FireRed does not have yet
  (`3ds_frlg_native.c`): voxel world, battle HUD, local wireless, day/night
  lighting.
- **The screen**: the game keeps its GBA 240×160 layout, and every frame is
  shown as one stage, scaled 1.5× on the top screen. Only the picture is
  composed (`CtrVideo_SetStageZoomed`): the margins the Emerald build draws
  round a centred stage are never shown here, and drawing them was most of
  an Old 3DS frame.
- **The loop**: `AgbMain` keeps its own loop, and `VBlankIntrWait` ends the
  frame (`CtrGame_WaitFrame`). The GBA's registers, VRAM, OAM and palette are
  arrays the compositor reads.

## The wide field

The field is shown 1:1 across the whole 400×240 top screen: the GBA's
240×160 picture in the middle, with 80 more pixels of map on either side and
40 above and below (25×15 metatiles instead of 15×10). Menus, the text boxes
and the start menu stay where the game puts them, in the GBA picture's
rectangle in the middle.

- `field_camera.c` keeps a 64-column tilemap ring (layers 1–3 are 512 pixels
  wide on the 3DS, `overworld.c`): a step redraws the column or row coming
  into the wider view, columns `x-6` and `x+21` and rows `y` and `y+14`
  around the camera.
- `fieldmap.c` (`CtrFieldmap_DrawnMetatileAt`) draws what lies past the
  game's own 7-metatile margin from the connected map itself, so the next
  town or route is there at the screen's edge.
- `event_object_movement.c` spawns people and objects for the wider view,
  those in the GBA screen first; when all 16 slots are taken, the one
  farthest away outside the GBA screen makes room. They are kept, and their
  sprites drawn, 80 pixels further to either side and 40 further up and
  down.
- `sprite.c` anchors each sprite's OAM entries to its real position, so a
  sprite past the bottom or the right of the GBA screen is not drawn back at
  its top or left; unused OAM entries are hidden rather than parked at the
  screen's corner.
- The compositor (`CtrVideo_SetStageWide`) draws layers 1–3 across the view
  and layer 0, the text boxes, as the GBA picture. FireRed keeps window 0 on
  over the whole screen in the field; that counts as no window.
- `3ds_frlg_game.c` asks for it only for the plain field (`WideField`): any
  other window (Flash, the battle transitions, the quest log's bars), a
  scanline effect or weather other than sun and shade, and every screen
  that is not the field, are the GBA picture magnified as before.
- WIDE FIELD on the touch OPTIONS page turns it off, for the GBA picture
  magnified everywhere (`CtrOption_WideField`; settings.txt keeps
  `zoom_field=1`).

## The touch panel

`3ds_frlg_bottom.c` draws the bottom screen in place of the START menu. It is
drawn by the CPU with the game's own fonts (`text.c`'s `CtrFont_LatinGlyphs`)
and icons, redrawn only when what it shows changes, and copied to the screen
by `3ds_bottom_screen.c`. Before a game is under way (intro, title, new game)
it shows a Poké Ball.

### In the field

- A header with the place name, the play time and the money.
- The party: each Pokémon's icon, name, level, HP bar and status (a fainted
  Pokémon's card is tinted). A tap picks one (see below).
- The item shortcuts (`3ds_frlg_shortcuts.inc`): BIKE, ROD (the best rod in
  the Bag), FINDER (the Itemfinder) and REPEL (the strongest Repel, with how
  many are left), a tap each, as SELECT is for the one registered item. The
  field uses the item where it would open the START menu
  (`CtrStartMenu_Open` -> `item_menu.c`'s `CtrField_UseItem`, as
  `UseRegisteredKeyItemOnField` does); a Repel says so in the field's own
  message box (`item_use.c`). Items the Bag hasn't got are greyed out.
- The START menu's entries as buttons: POKéDEX, POKéMON, BAG, the player's
  card, SAVE and OPTION.

A button doesn't run its entry itself. It leaves a request that the field
takes where it would open the START menu (`field_control_avatar.c`), so only
when the player is free to move, and `start_menu.c`'s `CtrStartMenu_Open`
runs the entry as if it had been chosen from the menu. Coming back from it
returns to the field rather than to the menu. Buttons the menu wouldn't list
right now (no Pokédex yet, SAVE in the Safari Zone), and all of them while a
script runs, are greyed out. START still opens the game's own menu.

### The party

A tap on a Pokémon's card picks it (`3ds_frlg_party.inc`): the card turns
gold, the START buttons give way to SUMMARY, SWITCH, PARTY, PREV, NEXT and
DONE, and the top screen shows the Pokémon at large on a card in its type's
colour: its picture (shiny if it is), name, level, gender and EXP to the next
level, and on the right its types, nature, HP, stats, moves with their PP
(each in its type's colour), ability and held item.

- **Changing the order**: drag a card onto another (the one it would land on
  turns green) and the two swap places; or SWITCH, then tap the other card.
  The pick follows the Pokémon moved. The swap is of the party's own
  entries, as the party menu's SWITCH does.
- **SUMMARY**, or a second tap on the picked card, opens the game's summary
  screen on it; **PARTY** opens the party menu with its cursor on it (items,
  moves used in the field). Both come back to the field with the Pokémon
  still picked. `start_menu.c` takes them as direct entries
  (`CtrStartMenu_Open` with `0x10` or `0x20` and the slot).
- **The extras**: while a Pokémon is picked, the shortcut row gives way to
  three buttons (`3ds_frlg_shortcuts.inc`):
  - **BOXES** opens the touch PC boxes where you stand
    (`3ds_frlg_box.inc`): the box as a grid of its 30 places with its name
    between two arrows, the party beside it, and MOVE, STATS, GAME PC and
    CLOSE under them. The top screen shows the Pokémon picked as the
    party's card does (the box's name in its corner), or the box itself
    for an empty place. Drag a Pokémon onto another place to move it (the
    two swap when it is taken), across to the party and back, or hold it
    on an arrow to carry it to the next box; a second tap on a place, MOVE
    or A takes it up and the next place tapped puts it down. The game's
    rules hold: the party keeps one Pokémon that can fight, one holding
    MAIL stays out of the boxes, PP are restored going in and HP coming
    out. The +Control Pad moves the pick, L and R change boxes, B puts
    back or closes. **GAME PC** opens the game's own boxes (items, marks,
    release, wallpaper and names) on the same box (`0x50`:
    `pokemon_storage_system_menu.c`'s `CtrPokeStorage_OpenFromField`,
    whose exit goes back to the field), and the touch boxes come back
    once it closes. Bill's PC in a Pokémon Center opens them too: WITHDRAW,
    DEPOSIT and MOVE POKéMON open the touch boxes over its menu (the pick
    on the party for DEPOSIT; `pokemon_storage_system_menu.c`'s
    `STATE_CTR_TOUCH_BOXES` waits on `CtrBox_OpenFromPc` and
    `CtrBox_PcState`). CLOSE goes back to the menu; GAME PC there goes into
    the game's boxes for the option chosen. MOVE ITEMS is the game's own.
  - **RELEARN** opens the move relearner for the Pokémon picked (`0x60`
    and the slot: `learn_move.c`'s `CtrMoveRelearner_OpenFromField`), free,
    when it has moves to remember; it says how many. The relearner loads
    its own text palette here, which the GBA left over from the field's
    message box: without it its list and messages were blank, Two Island's
    relearner included.
  - **STATS** turns the top card's stats into the Pokémon's IVs, then its
    EVs, then back; a perfect IV (31) or EVs at their cap (252) are gold.
- **Buttons**: while a Pokémon is picked the game gets no buttons; the
  +Control Pad moves the pick, A opens the summary, SELECT switches and B or
  START is done.

### The bag

BAG opens a touch bag in place of the game's (`3ds_frlg_bag.inc`): the
pockets as tabs along the top (ITEMS, KEY ITEMS, POKé BALLS; the TM Case
and the Berry Pouch are key items, as in the game), the pocket's items in a
list with their icons (decoded from the game's own) and how many, dragged or
flicked like the Pokédex's, and the buttons down the side. The top screen
shows the item at large, with how many, its description and whether it is
on SELECT.

- **USE, GIVE, TOSS** are the game's own: `start_menu.c` opens the bag
  (`0x30`), `item_menu.c`'s `CtrBagMenu_Prepare` puts its cursor on the item
  and chooses that entry of the item's menu as if by hand, so every item
  works as it would (a Potion asks which Pokémon, TOSS how many and whether
  you are sure). Leaving that bag comes back to the touch bag.
- **SELECT** (in KEY ITEMS) registers the item for the SELECT button, or
  unsets it, here.
- **SORT** puts the pocket in alphabetical order, or, when it already is,
  in the items' own order (their numbers). The slots move whole, so the
  quantities stay as the save keeps them, and the pick stays on its item.
- **Buttons**: while it is open the game gets none; up and down move the
  pick, left and right (or L and R) change pockets, A uses, SELECT registers
  and B or START closes.

### The game's own bag

Wherever the game opens its own bag (START's BAG, a battle, giving an
item from the party or the PC boxes, selling at a shop, storing at the
item PC) the touch panel shows it as the touch bag looks
(`3ds_frlg_gamebag.inc`): the pockets as tabs, the pocket's items in a list
to drag and tap, and buttons down the side; the top screen shows the item
picked at large, and at a shop what it sells for. A tap picks an item and
a second tap (or CHOOSE, GIVE, SELL or STORE, as the bag was opened for)
chooses it; CLOSE closes the bag. The item's menu (USE, GIVE, TOSS,
REGISTER...) becomes the side buttons. Anything else the bag asks (how
many, YES/NO, a message) gets +1, -1, +10, OK and BACK, which press the
game's Up, Down, Right, A and B (`CtrBottom_ExtraKeys`). Each choice goes
to `item_menu.c` as if made by hand (`CtrGameBag_Get`, `CtrGameBag_Send`:
the game's list moves to the item, a pocket is switched one step at a time),
so what follows is the game's own. While the list or the menu waits the
game's buttons are held: the +Control Pad moves the pick (left and right,
or L and R, change pockets), A chooses and B closes or cancels.

### The game's own party menu

Wherever the game opens its own party menu (using or giving an item, a TM
or an evolution stone, switching in battle, a move tutor, choosing Pokémon
for a link battle) the touch panel shows the party as the field's cards
(`3ds_frlg_gameparty.inc`) under the game's question, and the top screen
shows the Pokémon picked at large. A tap picks a card and a second tap
chooses it; CANCEL closes the menu, and CONFIRM appears when several are
chosen. "Do what with this POKéMON?" (SHIFT, SUMMARY, ITEM, the field
moves...) becomes a row of buttons. Anything else (a message, YES/NO) gets
UP, DOWN, OK and BACK, which press the game's keys. Each choice goes to
`party_menu.c` as if made by hand (`CtrPartyMenu_Get`, `CtrPartyMenu_Send`),
so what follows is the game's own. While a Pokémon or an entry is being
chosen the game's buttons are held: the +Control Pad moves the pick, A
chooses, B cancels and START confirms.

### The summary screen

While the game's summary screen is up (SUMMARY from the party, the game's
party menu or the PC boxes) the top screen stays the game's own and the
touch panel works it (`3ds_frlg_summary.inc`): INFO, SKILLS and MOVES as
tabs; on INFO and SKILLS the party as small cards to go straight to a
Pokémon; on MOVES the four moves as rows in their types' colours, a tap
opening that move's details, where SWAP picks it up and a tap on another
puts it there. PREV, NEXT and CLOSE (BACK on the details) sit along the
bottom. The panel works by pressing the game's own keys one at a time while
the screen takes them (`CtrSummary_Get` reports the page, the Pokémon and the
cursor), so the game's buttons keep working alongside.

### The shop, the TM Case and the Berry Pouch

A shop's buy list, the TM Case and the Berry Pouch look like the touch bag
(`3ds_frlg_itemlist.inc`): the bottom lists what is sold or kept, each row
with its icon, name and price or how many there are (a TM or HM as its move,
its number and its type), dragged or flicked to scroll; the top shows the
item picked at large (a shop's price, how many are in the bag and how many
the money buys; a TM's type, power, accuracy and PP). A tap picks a row and
the game's cursor goes there too; a second tap, or BUY or SELECT, chooses
it; CLOSE closes. A TM's or berry's menu (USE, GIVE, TOSS, EXIT) becomes the
side buttons; anything else the game asks (how many, YES/NO, a message) gets
+1, -1, +10, OK and BACK. The picks go to the game's own list and menu code
(`list_menu.c`: `CtrList_Send`, taken in `ListMenu_ProcessInput`; `menu.c`:
`CtrMenu_Send`, taken by the menus' input functions), as if made with the
+Control Pad and A, so what follows is the game's own; `CtrShop_GetList`,
`CtrTmCase_GetList` and `CtrBerryPouch_GetList` report what each screen
lists and what it waits for. Nothing is held, so the game's buttons work as
ever and the list follows its cursor.

### Learning a move

When a Pokémon with four moves would learn another (a level, a TM or HM,
the move relearner, an evolution), or the Move Deleter asks which to
forget, the game opens its summary screen on the moves; over it the touch
panel shows its own screen (`3ds_frlg_learn.inc`). The bottom has the new
move across the top, the four moves as pills in their types' colours with
their PP (an HM marked), and DON'T LEARN (CANCEL for the Move Deleter) and
FORGET. The top shows the Pokémon beside the new move and the one picked:
type, power, accuracy, PP and what each does. Tap a move to pick it and
again (or FORGET) to forget it; the +Control Pad, A and B work too. An HM
can't be picked to forget, as in the game. The choice goes back to the
summary screen as if made there with A (`pokemon_summary_screen.c`:
`CtrLearn_Get`, and `CtrLearn_TakePick` in its select-move handler), so
what follows is the game's own.

### The move relearner

The move relearner (RELEARN on a picked Pokémon, or the Move Maniac) keeps
its own screen on the top, but over it the touch panel has its own
(`3ds_frlg_relearn.inc`). While the list waits the bottom shows the moves
the Pokémon can remember as rows in their types' colours, with type,
power and PP, dragged or flicked to scroll, and CANCEL and TEACH; the top
shows the Pokémon, the move picked (type, power, accuracy, PP and what it
does) and the four it knows now. Tap a move to pick it and again (or
TEACH) to teach it; Up and Down, L and R (a page), A and B work too. The
choice goes back to `learn_move.c` as if made in its list with A
(`CtrRelearn_Get`, `CtrRelearn_TakePick`; the game's list moves to it, so
the top shows the move asked about). The relearner's questions stay on
the bottom screen: the list dimmed, its text box over it, and NO and YES
(taken by its YES/NO handler); its messages get NEXT. With four moves
already, the move-learning screen above follows to pick one to forget.

### Motion

The touch screen moves the way a page with CSS transitions would
(`3ds_frlg_motion.inc`), all at 60 frames a second with an ease-out curve:

- **Screens**: a new screen (the Pokédex and its pages, the bag, the
  options, the map, a message, the battle's moves) is mixed in over the old
  one for 14 frames. Going deeper it slides in 20 pixels from the right and
  the old one drifts left; going back the other way; between screens of the
  same depth, or into and out of battle, it only cross-fades. Picking a
  party card fades the buttons only, so the cards stay sharp.
- **Buttons** sink, shed their shadow and darken over a few frames while
  held, and come back up more slowly when let go.
- **Cards**: a picked, swap or target card's colour fades in and out. A
  card you drag follows your finger (kept over the cards); let go on another
  and the two glide to their new places; anywhere else and it glides back.
- **Numbers**: each card's HP bar and numbers count to a new value (a
  different Pokémon in the slot, or a new maximum, shows at once), and so
  does the money in the header.

- **No tearing**: the touch screen has a single buffer, which the LCD reads
  while it is written. A frame's drawing is only noted (`Present`) and
  copied at the start of the next `CtrBottom_Frame`, right after the
  display's refresh began, so the copy outruns the scan instead of crossing
  it half way (which showed one side of a sliding screen a frame late).

### No help screen

The game's help screen (L or R in the HELP button mode) is gone:
`help_system_util.c`'s `RunHelpSystemCallback` never opens it.

### Dialogue

While someone or something is talking in the field (a person, a sign, Oak),
or Oak is speaking before a new game, the message takes the touch screen, in a white rounded box after Black 2
and White 2's, with a SKIP button below it. The text comes from the game's
own window 0 (the standard text box), which is wider than the screen at
these sizes, so its pixels are cut into words (runs of ink less than six
blank columns apart; a space is six) and laid out again on a GBA-sized
page, keeping the game's line breaks where they fit. The page is drawn at
2x, pixels whole, or at 1.5x with each screen pixel averaging the GBA
pixels it covers when it doesn't fit at 2x. The text's two colours (the
two commonest inks, the text the one further from the box's colour) are
drawn dark grey with a light shadow; other inks keep their colour.
Letters appear as they print and the arrow ends the page. The box counts as
open while BG0's tilemap holds the window's first tile, which
`PutWindowTilemap` puts there and `ClearWindowTilemap` replaces with the
clear tile.

SKIP runs the rest of the conversation: each page is printed at once and A
is pressed on every other frame, until the message closes or another window
(YES/NO, a list) asks something. A is only pressed while a script holds the
field, so a finished conversation can't start again. Oak's speech before a
new game (`oak_speech.c`'s `CtrOakSpeech_Running`) closes the box between
messages, so there SKIP runs on until a question or the end of the speech.

The top screen doesn't show it: `bg.c`'s `CopyBgTilemapBufferToVram` sends
VRAM a copy of BG0's tilemap with the box and its frame cleared
(`CtrMessage_OnlyOnBottom`, `CtrMessage_MaskTilemap`); the game's own tilemap
keeps them. YES/NO boxes, lists and the money box are separate windows and
stay on the top screen. The "Previously on your quest" replay and battles
keep their text on the top screen.

Text can be skipped at any time. A or B while a page prints (wherever the
game lets them speed it up, battles included) prints the rest of the page at
once, and so does a tap anywhere else on the touch screen (`text_printer.c`'s
`CtrText_SkipPage`); the page then waits for A as usual. A tap on a printed
page presses A, unless another window (YES/NO, a list) is open, where A would
choose something. A tap that started while the message was up, or within
half a second of it closing, doesn't reach the panel, so tapping through a
conversation doesn't open the party.

### Typing

Whenever the game asks for a name (the player's, the rival's, a nickname, a
PC box), the touch screen shows a keyboard: QWERTY letters with a case key,
a page of digits and symbols (the characters the game's own keyboard has),
SPACE, DEL and OK, and the name so far above them with its empty slots. Its
D-pad keyboard still works. Once the name is full the character keys grey
out.

The top screen shows a card in place of the game's naming screen
(`3ds_frlg_card.inc`): who is being named large on the left on a lit disc -
the Pokémon, the player (Red or Leaf) or the rival, a crate for a PC box -
and on the right the question ("PIDGEY's nickname?"), the name in big
letters as it is typed, a slot for each letter it can have with the next
one lit, and the count. The card is drawn by the CPU with the panel's fonts
and shapes into a 400×240 canvas of its own, only when the name changes,
and shown by `3ds_dex_top.c`'s `CtrTopCard_Show` through the Pokédex
device's path in the compositor. `naming_screen.c`'s `CtrNaming_Subject`
says who is named.

The keys go through `naming_screen.c`'s `CtrNaming_Key`, which
`HandleKeyboardEvent` reads before the game's own input: a character is added
with the game's `BufferCharacter`, DEL is its `DeleteTextCharacter`, and OK
moves to `STATE_PRESSED_OK` as the game's OK button does. `CtrNaming_Get`
gives the panel the title, the name and its length while the naming screen
runs.

### The Pokédex

POKéDEX opens a touch Pokédex in place of the game's own
(`3ds_frlg_dex.inc`, included by `3ds_frlg_bottom.c`):

- **The list**: every number up to the last Pokémon seen, each with its
  icon, number, name and a Poké Ball if caught; numbers not seen yet are
  dark rows. Drag it, or flick it and it runs on; tap a row to pick it, tap
  it again (or INFO) for its page. ALL/OWNED lists only those caught, and
  KANTO/NATIONAL switches once the National Pokédex is had. The header
  counts those seen and owned.
- **A page**: the number and name, the category, the types, height and
  weight as the English game gives them, and the entry. One seen but not
  caught keeps those hidden. PREV/NEXT (or a swipe across the card) go to
  the previous or next Pokémon seen, playing its cry; CRY plays it again.
- **The top screen** shows the Emerald build's Pokédex device
  (`3ds_dex_top.c`) in place of the field, with the Pokémon picked in its
  window over the battle terrain where it is met (`3ds_frlg_dex_top.c`,
  `CtrVideo_SetDexTopAlone`; the terrain from `battle_bg.c`,
  `CtrBattleBg_Terrain`). While the list moves, the window keeps what it
  shows.
- **Buttons**: while it is open the game is given none
  (`CtrBottom_HoldsKeys`, in `Platform_GetKeyInput`), so the player stays
  put; Up and Down move the pick, Left/Right and L/R a page, A opens a page,
  B goes back and closes. After it closes, the game gets no buttons until
  all are let go.
- **Smoothness**: each row is drawn once and kept (the twelve last used); a
  frame of scrolling copies them into place and sends only the list.

### Options

OPTION opens a touch options page in place of the game's own menu
(`3ds_frlg_options.inc`), with four tabs:

- **GAME**: the game's own options, kept in the save as its menu keeps
  them: TEXT SPEED, BATTLE SCENE, BATTLE STYLE, SOUND and BUTTONS.
- **EXTRAS**, the port's own, kept on the SD card in settings.txt:
  - **EXP SHARE** (`exp_share`): as in the later games, every Pokémon that
    fought gets the whole EXP and the rest of the party (Eggs excepted)
    half, without the Exp. Share item (`battle_script_commands.c`,
    `Cmd_getexp`).
  - **AUTO-RUN** (`run`): running without B once the Running Shoes are had;
    B held walks (`field_player_avatar.c`).
  - **FAST BATTLES** (`fast_battle`): FAST, the HP and EXP bars move three
    steps a frame (`battle_interface.c`, `MoveBattleBar`) and the battle
    script's pauses are half as long (`Cmd_pause`); MAX, eight steps and a
    quarter. The animations keep their speed and every frame is shown.
  - **WIDE FIELD** (`zoom_field`): see the wide field above.
  - **VS SCREENS** (`vs_screens`): see the battle entrances below.
- **ASSIST**, helps of the port's own, in settings.txt too:
  - **INSTANT TEXT** (`instant_text`): every page of text prints at once,
    as a tap on it would (`text_printer.c`); it still waits for A.
  - **MOVE HINTS** (`move_hints`, on to start with): in a single battle,
    the move buttons say SUPER EFFECTIVE, NOT VERY EFFECTIVE or NO EFFECT
    against the foe's types, from the game's own type chart (attacks only;
    abilities such as Levitate aren't guessed).
  - **HIDDEN ITEMS** (`hidden_items`): a small sparkle every second or so on
    each hidden item still on the screen (`itemfinder.c`,
    `CtrHiddenItems_Sparkle`, the field effect berry trees use).
  - **TRADE EVOS** (`trade_evos`): a Pokémon that evolves by trade evolves
    at Lv. 40 instead (`pokemon.c`), holding the item where one is needed,
    which is used up as a trade would (`evolution_scene.c`).
  - **FAST-FORWARD**: the game's speed, 1x, 2x or 3x (the fast-forward of
    `3ds_platform.c`, which ZR and ZL step on a New 3DS too).
  - **SUSPEND**: SAVE AND QUIT saves the game as the START menu's SAVE does
    (`start_menu.c`, `0x70`) and quits. The next start skips the intro and
    the title screen and continues the game (`intro.c`, `main_menu.c`;
    `resume` in settings.txt, cleared as it is used).
- **JUKEBOX** (`3ds_frlg_jukebox.inc`): the game's songs in a list you
  drag or flick, the one playing in green. A tap on a song (or A) plays it
  now in place of the map's. **KEEP** (or X) keeps it from map to map, on
  the bike and surfing too, and next time the game starts (`jukebox` in
  settings.txt): `GetLocationMusic`, `Overworld_PlaySpecialMapMusic`,
  `Overworld_ChangeMusicTo` and `Overworld_MusicCanOverrideMapMusic`
  (`overworld.c`) give it in place of the map's song, the bike's and the
  surf's. **MAP** (or Y) turns KEEP off and goes back to the map's own song.
  Battles, fanfares and the story's own songs still play over it, as they
  would over a map's song. Without KEEP, the next map plays its own.

  After FireRed's 67 songs come 89 from other games, tagged by game:
  Ruby, Sapphire and Emerald's towns, routes, battles and Battle Frontier
  (R/S/E), and the two Gold and Silver songs Emerald remade, Route 38 and
  Pewter City (G/S/C). They are pokeemerald's own: `tools/bootstrap.py`
  fetches `sound/` and its two converters from the pinned pokeemerald into
  `build/pokeemerald-sound` (a sparse fetch, about 16 MB), and
  `3ds_port/scripts/gen_extra_songs.py` converts them with Emerald's
  `mid2agb` and `wav2agb`, with Emerald's instruments under `ext_` names,
  into the FireRed tree: `sound/ext_sound.inc` (in `data/sound_data.s`),
  `sound/ext_song_table.inc` (in `sound/song_table.inc`, from song 347 on)
  and `include/3ds_extra_songs.h` (the jukebox's list). Nothing of it is in
  this repository. `--no-extra-songs`, or no network for the fetch, leaves
  them out and the jukebox lists FireRed's songs only.

Each row is a label and its choices side by side; a tap on a choice picks
it, a tap on the label steps to the next. The D-pad moves the pick and
changes it, A steps it, L and R switch the tab, B and START close it; in
the jukebox the D-pad moves through the songs (left and right five at a
time). Like
the Pokédex, it holds the game's buttons while open.

### The region map

The MAP button (in POKéMON's place: the party cards open the party) or a tap
on the header swaps the panel for the region map: the game's own art for the
map the player is on (Kanto, or one of the Sevii Islands maps), with the
player's icon blinking where the game's own map would put its cursor
(`region_map.c`'s `CtrRegionMap_Locate` and `CtrRegionMap_Art`). Each town
has a dot, green once visited and grey before. A tap or a drag on the map
picks the cell under the finger: its place is lit up on the map and named
under it, with a tag (YOU ARE HERE, VISITED, NOT VISITED or ROUTE) and the
cave or building on it, if any. `CtrRegionMap_Cells` gives the place, the
cave and their types for every cell, as the game's own map works them out
(hidden places stay hidden); `CtrRegionMap_Regions` says how many maps the
player has, which the region button cycles through. HERE goes back to the
player, CLOSE or the header closes the map.

While a place with wild Pokémon is picked, the top screen lists them
(`3ds_frlg_route.inc`), from the game's own tables (`gWildMonHeaders`, for
every map in the place and the cave on its cell): a row for the grass,
surfing, each rod and smashed rocks, and in each the Pokémon, commonest
first, with how often they come (the game's slot rates, averaged over the
place's maps) and their levels. A Poké Ball marks one caught; one not yet
seen is a shadow. The header counts how many of them are caught.

Only what changes is drawn again: each button, card, the header, the map and
its caption owns a rectangle no other part draws into, so a press, a pick on
the map or an icon's next frame redraws that part over the backdrop and sends
only it (`RedrawParts`). A full redraw is left for a change of screen.

### In battle

The panel is laid out like Black 2 and White 2's battle screen, on a dark
backdrop with no header: the battle text at the top, a big red FIGHT button
under it, and BAG (yellow), RUN (blue, smaller) and POKéMON (green) along the
bottom, lit while the game waits for a choice and dimmed otherwise. FIGHT turns
them into four glossy move buttons in their type's colour, with a type tag
and the PP, and a CANCEL bar. The game's cursor is ringed in both, so the
D-pad works as well as taps.

The top screen shows only the battle. The game keeps its text box layout
(`gBattle_BG0_Y` stays 0 instead of scrolling to the action or move layout),
with "What will … do?" printed in it at once (`gCtrBattleInstantText`), and
that box is shown at the top of the touch screen, above the actions: BG0's box rows are masked from the top screen's copy of the tilemap
as in the field (`CtrMessage_MaskTilemap`), and the box's page is laid out
as in the field, in the same white box, two lines at 2x. The tutorials' own box (`B_WIN_OAK_OLD_MAN`) is shown instead
while it is up. A tap on the text finishes the page, then goes on, but not
while a menu or YES/NO waits. The art under the box was never meant to be
seen: the player's Pokémon, its trainer and its platform stop at the box's
top edge, and the terrains leave the rows under it empty. So the top screen
shows the battle down to that edge only (`CtrVideo_SetStageBottom`, 112
rows), as wide as the screen, between two bands: the opponents above and
yours below, in place of the healthboxes, which are hidden from the top
screen (`gCtrHideHealthboxes`, in `sprite.c`'s OAM build). Each band shows
the Pokémon's name, gender and level, its types, its status, a caught
mark for wild Pokémon already caught, and its HP bar: yours with the HP in
numbers and the EXP under it, the opponent's in percent. The values are
the healthbox's own as it drains (`CtrBattle_Info` in
`battle_interface.c`, kept by `MoveBattleBar`), drawn on the panel's
canvas (`UpdateBands`) and shown by `CtrVideo_SetStageBands`. Without the
bands (if their texture can't be had) the battle sits at the screen's
bottom with a sky shaded above it.

A tap moves the game's own cursor and presses A (or B, for CANCEL) inside the
menu handlers of `battle_controller_player.c`, so the game does everything
else as usual. `CtrBattle_Menu` finds the player's battler that is waiting in
a menu. The first rival battle and the old man's catching demo run on their
own controller (`battle_controller_oak_old_man.c`), whose action menu takes
the same taps.

## Battle entrances

As in Black and White, a trainer battle opens on a VS screen on the top
screen (`3ds_frlg_entrance.inc`). The screen splits on a slant: the
trainer's side in their colour (a Gym Leader's or an Elite Four member's
type, the Champion's gold, the rival's blue, Team Rocket's red, teal for
everyone else) and yours in navy, with light streaking across each side the
other way. You and the trainer slide in from the edges at 3x, "VS" slams
onto the split with a flash and a bang, and the names slide in: yours, and
the trainer's class and name (the rival's is the one you gave). It folds
into the split and the battle opens. A legendary Pokémon gets a reveal
instead: its silhouette over turning red rays in the dark, then a flash, and
it is there in colour with its name.

- **Timing**: the field's own flash plays first, then the card; the game's
  transition runs under it, and `IsBattleTransitionDone`
  (`battle_transition.c`) waits for the card to fold away
  (`CtrEntrance_Holding`), so the battle starts as it ends. Gym Leaders,
  the Elite Four, the Champion, the rival and Giovanni hold for about two
  seconds, other trainers for about one and a half; FAST BATTLES takes
  0.4 s off. A or B moves it on once the names are in.
- **VS SCREENS** in OPTION's EXTRAS turns it off (`vs_screens=0` in
  settings.txt).
- Not for link battles, the Trainer Tower or e-Reader trainers (their
  trainers aren't in the game's table), nor wild battles other than
  legendaries.
- The card is drawn again each frame into the top card's 400x240 canvas;
  the legendary's rays use an angle map worked out once.

## The catch

The ball's throw, shakes and click are the game's own, with more show
(`battle_anim_special.c`):

- **The throw** leaves a trail of the ball's own particles along its arc,
  one every other frame, drifting and blinking out.
- **Each shake** flashes the ball white and fades it back.
- **The click** bursts twelve stars out from the ball, over the game's own
  three.
- **"Gotcha!"**: with the fanfare (`CtrCatch_Caught`), the top screen shows
  a card in place of the battle: the Pokémon at 2x (its shiny colours if
  shiny) on a lit disc, rays of light behind it, "Gotcha!" above and "…
  was caught!" below. It drops in from above with a little bounce and
  stars twinkle over it (`CTR_CARD_CELEBRATE`). It stays at least two and
  a half seconds, then until A, B or a tap moves the message on, so the
  Pokédex page and the nickname question come up as usual.

## Field helps

Always on, beside the shortcuts and the ASSIST tab:

- **Another Repel**: when a Repel wears off and the Bag has one, the game
  asks "Use another REPEL?" (`data/scripts/repel.inc`, with
  `CtrShouldOfferAnotherRepel` and `CtrUseAnotherRepel` in `item_use.c`):
  the kind last used, or the strongest left.
- **Running indoors**: a map's header no longer forbids running
  (`bike.c`'s `IsRunningDisallowed`); the tiles that forbid it still do.

## HMs without the move

With an HM in the Bag, its field move works without any Pokémon knowing it
(`party_menu.c`'s `CtrFieldHm_User`), so HMs never take up a move slot:

- **Cut, Strength, Surf, Rock Smash and Waterfall**: facing the tree, boulder
  or water works as if a Pokémon knew the move (`scrcmd.c`'s
  `checkpartymove`, and `field_player_avatar.c`'s Surf check for walking into
  water).
- **Fly and Flash**, which are only used from the party menu, are listed for
  the Pokémon that could learn them, below the moves they know.

The badges are still needed as in the original, and so is the HM itself: the
badge alone would skip the S.S. Anne (Cut) or the Safari Zone (Surf). The
Pokémon shown using the move is the first that could learn it, or else the
first in the party. It is always on (the Emerald build has the same feature
as an option).

## Trading with a friend on an emulator

The Cable Club works with a friend playing the original GBA game in
[VisualBoyAdvance-M](https://visualboyadvance-m.org/) 2.2 on a computer on
the same Wi-Fi. The 3DS stands in for one GBA and the link cable runs over
the network, in VBA-M's own link protocol (TCP port 5738). The 3DS is
always the first GBA of the cable (player 1); the computer is the second.

1. On the computer, in VBA-M, before talking to anyone: Options → Link →
   Type → **Cable**, and turn off Emulation → **Pause when inactive**, so
   the game keeps running while VBA-M's window isn't in front.
2. Both of you go to a Pokémon Center's 2F and talk to the Cable Club's
   right receptionist (the Direct Corner), and choose TRADE CENTER, or
   COLOSSEUM for a battle. As soon as the 3DS's game opens the link, the
   touch screen shows a **CABLE** chip: amber WAITING with the 3DS's address (for example
   192.168.1.42), green LINKED when the computer joins, red NO WI-FI if the
   3DS has no network.
3. In VBA-M: Options → Link → **Start Network Link...**, choose **Client**,
   2 players, and type the address the chip shows (port 5738).
4. Your friend talks to the same receptionist and both of you answer the
   questions; the link is made and you go in together.

Expect the link to run slower than the game does alone: every transfer is a
round trip over Wi-Fi, nine a frame. A busy network, or VBA-M pausing,
gives a communication error and the game takes both of you back to the
counter, as a pulled cable would. The 3DS stops listening 30 seconds after
the game closes the link.

Notes:

- **Only the original game in VBA-M** links; another 3DS running this port
  doesn't (one of the two has to be the second GBA), nor emulators with a
  network link of their own.
- **The link save** writes a whole flash sector a byte at a time while the
  other GBA waits on each frame. The port gathers a frame's small writes
  into one file write (`Port_FlushFlash`, `3ds_compat.c`), and while linked
  writes the save file on a thread of its own (`CtrFs_WriteLater`,
  `3ds_fs.c`), so the frame doesn't stall on the SD card.
- **How it works** (`3ds_frlg_cable.c`, `3ds_frlg_cable_net.c`): the GBA's
  serial registers are memory the port reads after each frame. A frame's
  first transfer is sent before the game runs it (or already at the end of
  the last one), and its answer and the other eight are taken when the
  frame is done, telling VBA-M how many GBA cycles passed so its game keeps
  time with this one. The serial and timer 3 interrupts are called as the
  GBA would. VBA-M waits only about 50 ms for the next transfer before it
  runs on alone, so a long frame (a map loading) is the weak spot.
- Tested in Azahar against VBA-M 2.2.3: a trade from linking up to both
  games saving, and the traded Pokémon in the party after a restart. Not
  tried on a real 3DS yet.

## Artwork and the HOME Menu

FireRed 3DS and LeafGreen 3DS have their own logo, icon and banner, drawn
as pixel art by `3ds_port/scripts/gen_frlg_artwork.py` into
`3ds_port/assets/artwork/frlg` (no game graphics: a capsule ball wrapped in
flames or leaves, and the name in outlined block letters):

- `icon_<game>.png` (48x48): the Homebrew Launcher's icon (`frlg.mk` builds
  the SMDH from it) and the HOME Menu's.
- `banner_<game>.png` (256x128): the HOME Menu banner.
- `logo_<game>.png` and `readme_logos.png` (the README's).

A HOME Menu entry is the forwarder CIA (`3ds_port/forwarder`), as for
Emerald 3DS: `make -C 3ds_port/forwarder GAME=firered` (or `leafgreen`)
builds `dist/FireRed3DS-Forwarder.cia`, its own title (`0xF3D52`,
LeafGreen `0xF3D53`) that starts `sdmc:/3ds/firered3ds.3dsx` (where 3dslink
puts it) through Luma3DS. It needs makerom and bannertool; install the CIA
with FBI. Updating the game then only replaces the 3DSX.

## Fixes for the port

Places where FireRed relies on GBA behaviour that the port does not have, all
under `#ifdef PORTABLE` in `0002-platform-layer.patch`. Several are reads or
writes through a NULL or freed pointer: on a GBA those land in the BIOS and do
no harm, on the 3DS they fault.

- **Save blocks**: FireRed shifts each save block by a random 0–124 bytes into
  a gap array linked after it. The port's linker drops those unreferenced
  gaps, so the blocks stay in place (`load_save.c`). `gPokemonStoragePtr` is
  set at boot, as in Emerald, so the boot-time save load doesn't copy the
  boxes to address 0 (`main.c`).
- **DMA**: the DMA3 queue is serviced while a loop waits on it and has no
  VBlank budget (`bg.c`, `dma3_manager.c`); the in-frame map load waits on it.
- **Callbacks after a free**: the naming screen, the trainer card and the
  battle transitions stop their blank callbacks before freeing their state
  (`naming_screen.c`, `trainer_card.c`, `battle_transition.c`).
- **The summary screen** destroys its markings sprite before making one, and
  its VBlank callback runs a frame after its state is freed: a NULL sprite is
  skipped (`sprite.c`'s `DestroySpriteAndFreeResources`) and so is the
  callback's page flip (`pokemon_summary_screen.c`).
- **The region map** reads its cursor and its icons' sprites before they
  exist: a place name drawn as it opens, icons hidden before their task makes
  them. Those are skipped (`region_map.c`).
- **No wireless adapter** (the cable works, see above): `InitRFU` is skipped and
  `IsWirelessAdapterConnected` returns FALSE (`main.c`, `link.c`). Every
  Pokémon Center's 1F looks for wireless players when it loads
  (`CableClub_OnResume` → `InitUnionRoom`), which read the adapter's NULL
  status and crashed; the port stubs it out as revision 1 does
  (`union_room.c`).
- **A map with no object events** has a NULL list; the scripts aren't copied
  from it on CONTINUE (`overworld.c`).
- **pokeemerald's `UBFIX` fixes**, where pokefirered has the same code
  without them (`UBFIX` is on in a modern build): leaving the party menu in
  battle sent the party order from a NULL pointer, which crashed the game
  (`battle_controllers.c`); also Hyper Beam's orb animation past its table's
  end, the box icons of empty slots in MOVE ITEMS, the sprite sort's
  `gSpriteOrder[-1]`, NULL sprite templates, a map with no connections, the
  double-battle target cursor, a battle palette blend's default case and the
  wireless status screen's `GROUPTYPE_NONE`.
- **Squash and stretch animations**: the GBA compiler padded each affine
  animation command to 8 bytes and a modern one packs it into 6, but
  `RunAffineAnimFromTaskData` stepped 8 bytes per command; it now steps by
  element (`battle_anim_mons.c`). Defense Curl and the other moves that
  deform a Pokémon read garbage and stalled the battle.
- **Affine backgrounds** start at a 1:1 matrix, as the GBA does at power-on
  (`3ds_frlg_bridge.c`): Oak's speech uses BG2 without setting it.

## Testing

Everything above was played in Azahar, with the emulator's log checked for
memory faults (`unmapped` accesses and exceptions):

- a new game from the title screen: Oak's speech and naming, Red's room, the
  house, Pallet Town, Oak stopping the player at Route 1, his lab, choosing
  Bulbasaur, and the rival battle, won with the buttons and lost with taps
  only, both returning to the lab;
- CONTINUE from a save, saving with the SAVE button;
- each panel button and the party cards, the region map in Pallet Town;
- a wild battle (started from the debugger) won with taps only;
- HMs: FLY and FLASH listed for Pokémon that don't know them, Fly from the
  party menu (refused indoors, the Fly map, cancelling, flying), Surf on
  Pallet Town's pond with a Pidgey, no user for an HM not in the Bag.

Azahar's GDB stub (`-g <port>`) is how parties, items and badges were set up
and how faults were traced: `arm-none-eabi-gdb` on `firered3ds.elf`, a
breakpoint in the field (for example `CtrBottom_TakeStartMenuRequest`), then
`call ScriptGiveMon(...)`, `call AddBagItem(...)`, `call FlagSet(...)`.

## Next steps

1. **Play further**: Viridian City and the Parcel, the first gyms, then the
   rest of Kanto and the Sevii Islands. Try it on real hardware.
2. **Wide field everywhere**: Flash caves, weather and the field's own
   windows (the fly and teleport effects, the quest log) still show the GBA
   picture magnified; each could be laid out for the 400-pixel view as the
   Emerald build does.
3. **Options pages**, so that features such as HMs without the move can be
   switched off, then the Emerald build's other features one at a time.
4. **Own save folder**: saves still go to the Emerald build's
   `SD:/3ds/emerald3ds/`.
