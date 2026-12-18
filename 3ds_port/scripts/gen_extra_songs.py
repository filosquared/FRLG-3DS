#!/usr/bin/env python3
"""Bring songs from Ruby, Sapphire and Emerald into the FireRed build.

The jukebox (3ds_frlg_jukebox.inc) plays any song in gSongTable. FireRed and
Emerald share the music engine (MP2K) and its data formats, so a song of the
pinned pokeemerald can be converted and linked into the FireRed build as it is,
together with Emerald's instruments: its voice groups, key-split tables,
programmable waves and samples. Every one of their symbols is renamed with
an "ext_" prefix so that nothing clashes with FireRed's own of the same name.

Nothing here is distributed: it reads the user's own pokeemerald checkout and
writes into the FireRed build tree, as the decomp builds themselves do.

Writes, in the pokefirered tree:
  sound/ext_sound.inc          Emerald's voice groups, key splits, waves and
                               samples (included by data/sound_data.s)
  sound/ext_song_table.inc     the songs' gSongTable entries, after FireRed's
                               (included by sound/song_table.inc)
  sound/songs/ext_mus_*.s      the songs, from Emerald's MIDI files
  sound/ext/...                the samples, converted from Emerald's WAVs
  include/3ds_extra_songs.h    the jukebox's list: song number and title

With no pokeemerald sound (--emerald missing or empty), the three includes
are written empty and the jukebox lists FireRed's songs only.
"""

from __future__ import annotations

import argparse
import re
import shutil
import subprocess
from pathlib import Path

# The songs, in the jukebox's order: Emerald's MIDI name, title, game.
# "RSE": Ruby, Sapphire and Emerald; "GSC": Gold, Silver and Crystal (as
# Emerald remade them).
SONGS = [
    ("mus_gsc_route38", "Route 38", "GSC"),
    ("mus_gsc_pewter", "Pewter City", "GSC"),
    ("mus_title", "Title screen", "RSE"),
    ("mus_intro", "Opening", "RSE"),
    ("mus_littleroot", "Littleroot Town", "RSE"),
    ("mus_birch_lab", "Birch's Lab", "RSE"),
    ("mus_route101", "Route 101", "RSE"),
    ("mus_oldale", "Oldale Town", "RSE"),
    ("mus_petalburg", "Petalburg City", "RSE"),
    ("mus_route104", "Route 104", "RSE"),
    ("mus_petalburg_woods", "Petalburg Woods", "RSE"),
    ("mus_rustboro", "Rustboro City", "RSE"),
    ("mus_poke_center", "Pokemon Center", "RSE"),
    ("mus_poke_mart", "Poke Mart", "RSE"),
    ("mus_gym", "Pokemon Gym", "RSE"),
    ("mus_dewford", "Dewford Town", "RSE"),
    ("mus_sailing", "Sailing", "RSE"),
    ("mus_slateport", "Slateport City", "RSE"),
    ("mus_oceanic_museum", "Oceanic Museum", "RSE"),
    ("mus_route110", "Route 110", "RSE"),
    ("mus_cycling", "Cycling", "RSE"),
    ("mus_verdanturf", "Verdanturf Town", "RSE"),
    ("mus_route111", "Route 111", "RSE"),
    ("mus_cable_car", "Cable Car", "RSE"),
    ("mus_mt_chimney", "Mt. Chimney", "RSE"),
    ("mus_route113", "Route 113", "RSE"),
    ("mus_fallarbor", "Fallarbor Town", "RSE"),
    ("mus_contest_lobby", "Contest Hall", "RSE"),
    ("mus_contest", "Contest", "RSE"),
    ("mus_trick_house", "Trick House", "RSE"),
    ("mus_route119", "Route 119", "RSE"),
    ("mus_fortree", "Fortree City", "RSE"),
    ("mus_route120", "Route 120", "RSE"),
    ("mus_safari_zone", "Safari Zone", "RSE"),
    ("mus_lilycove", "Lilycove City", "RSE"),
    ("mus_lilycove_museum", "Lilycove Museum", "RSE"),
    ("mus_route122", "Route 122", "RSE"),
    ("mus_mt_pyre_exterior", "Mt. Pyre summit", "RSE"),
    ("mus_mt_pyre", "Mt. Pyre", "RSE"),
    ("mus_aqua_magma_hideout", "Team hideout", "RSE"),
    ("mus_abandoned_ship", "Abandoned Ship", "RSE"),
    ("mus_surf", "Surfing", "RSE"),
    ("mus_underwater", "Underwater", "RSE"),
    ("mus_sootopolis", "Sootopolis City", "RSE"),
    ("mus_cave_of_origin", "Cave of Origin", "RSE"),
    ("mus_abnormal_weather", "Abnormal weather", "RSE"),
    ("mus_weather_groudon", "Drought", "RSE"),
    ("mus_awaken_legend", "Legend awakens", "RSE"),
    ("mus_rayquaza_appears", "Rayquaza appears", "RSE"),
    ("mus_sealed_chamber", "Sealed Chamber", "RSE"),
    ("mus_ever_grande", "Ever Grande City", "RSE"),
    ("mus_victory_road", "Victory Road", "RSE"),
    ("mus_hall_of_fame", "Hall of Fame", "RSE"),
    ("mus_game_corner", "Game Corner", "RSE"),
    ("mus_b_frontier", "Battle Frontier", "RSE"),
    ("mus_b_tower", "Battle Tower", "RSE"),
    ("mus_b_factory", "Battle Factory", "RSE"),
    ("mus_b_dome", "Battle Dome", "RSE"),
    ("mus_b_palace", "Battle Palace", "RSE"),
    ("mus_b_arena", "Battle Arena", "RSE"),
    ("mus_b_pike", "Battle Pike", "RSE"),
    ("mus_b_pyramid", "Battle Pyramid", "RSE"),
    ("mus_encounter_may", "May appears", "RSE"),
    ("mus_encounter_brendan", "Brendan appears", "RSE"),
    ("mus_encounter_aqua", "Team Aqua appears", "RSE"),
    ("mus_encounter_magma", "Team Magma appears", "RSE"),
    ("mus_encounter_cool", "Trainer: cool", "RSE"),
    ("mus_encounter_twins", "Trainer: twins", "RSE"),
    ("mus_encounter_swimmer", "Trainer: swimmer", "RSE"),
    ("mus_encounter_elite_four", "Elite Four appears", "RSE"),
    ("mus_vs_wild", "Battle: wild", "RSE"),
    ("mus_vs_trainer", "Battle: trainer", "RSE"),
    ("mus_vs_rival", "Battle: rival", "RSE"),
    ("mus_vs_gym_leader", "Battle: Gym Leader", "RSE"),
    ("mus_vs_aqua_magma", "Battle: Aqua/Magma", "RSE"),
    ("mus_vs_aqua_magma_leader", "Battle: Archie/Maxie", "RSE"),
    ("mus_vs_elite_four", "Battle: Elite Four", "RSE"),
    ("mus_vs_champion", "Battle: Champion", "RSE"),
    ("mus_vs_regi", "Battle: Regis", "RSE"),
    ("mus_vs_kyogre_groudon", "Battle: Kyogre/Groudon", "RSE"),
    ("mus_vs_rayquaza", "Battle: Rayquaza", "RSE"),
    ("mus_vs_mew", "Battle: Mew", "RSE"),
    ("mus_vs_frontier_brain", "Battle: Frontier Brain", "RSE"),
    ("mus_victory_wild", "Victory: wild", "RSE"),
    ("mus_victory_trainer", "Victory: trainer", "RSE"),
    ("mus_victory_gym_leader", "Victory: Gym Leader", "RSE"),
    ("mus_victory_aqua_magma", "Victory: Aqua/Magma", "RSE"),
    ("mus_victory_league", "Victory: League", "RSE"),
    ("mus_credits", "Credits", "RSE"),
]
GAMES = {"FRLG": 0, "RSE": 1, "GSC": 2}

# FireRed's last song is MUS_TEACHY_TV_MENU; the new ones follow it.
FIRST_SONG = 347

RENAME = re.compile(r"\b(voicegroup_|keysplit_|DirectSoundWaveData_|ProgrammableWaveData_)")

MACROS = """\
@ Emerald's voice group and key split macros (asm/macros/m4a.inc), renamed.
	.macro ext_voice_group label:req, starting_note
	.align 2
	.ifb \\starting_note
		.global ext_voicegroup_\\label
		ext_voicegroup_\\label:
	.else
		.set ext_voicegroup_\\label, . - \\starting_note * 0xC
	.endif
	.endm

	.macro ext_keysplit label:req, starting_note
	.ifb \\starting_note
		.global ext_keysplit_\\label
		ext_keysplit_\\label:
		.set _ext_last_note, 0
	.else
		.set ext_keysplit_\\label, . - \\starting_note
		.set _ext_last_note, \\starting_note
	.endif
	.endm

	.macro ext_split index:req, ending_note:req
	.rept \\ending_note - _ext_last_note
	  .byte \\index
	.endr
	.set _ext_last_note, \\ending_note
	.endm

"""


def renamed(text: str) -> str:
    """Emerald's assembly with its sound symbols renamed and FireRed's macro names."""
    text = RENAME.sub(lambda m: "ext_" + m.group(1), text)
    text = re.sub(r"^(\s*)voice_group\b", r"\1ext_voice_group", text, flags=re.M)
    text = re.sub(r"^(\s*)keysplit\b", r"\1ext_keysplit", text, flags=re.M)
    text = re.sub(r"^(\s*)split\b", r"\1ext_split", text, flags=re.M)
    # Emerald's name for the reversed sample voice (type 16)
    return re.sub(r"\bvoice_directsound_alt\b", "voice_directsound_reverse", text)


def write_if_changed(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or path.read_text(encoding="utf-8") != text:
        path.write_text(text, encoding="utf-8")


def write_header(tree: Path, songs: list[tuple[str, str, str]]) -> None:
    lines = [
        "/* Made by 3ds_port/scripts/gen_extra_songs.py: the songs from other games",
        " * linked into the FireRed build, for the jukebox. */",
        "#define EXTRA_SONG_COUNT %d" % len(songs),
        "#define EXTRA_GAME_FRLG 0",
        "#define EXTRA_GAME_RSE 1",
        "#define EXTRA_GAME_GSC 2",
        "static const struct { u16 song; u8 game; const char *title; } sExtraSongs[] = {",
    ]
    for i, (_, title, game) in enumerate(songs):
        lines.append('    {%d, %d, "%s"},' % (FIRST_SONG + i, GAMES[game], title))
    if not songs:
        lines.append('    {0, 0, ""},')
    lines.append("};")
    write_if_changed(tree / "include" / "3ds_extra_songs.h", "\n".join(lines) + "\n")


def empty(tree: Path) -> None:
    write_if_changed(tree / "sound" / "ext_sound.inc", "@ No songs from other games: no pokeemerald sound.\n")
    write_if_changed(tree / "sound" / "ext_song_table.inc", "@ No songs from other games.\n")
    for old in (tree / "sound" / "songs").glob("ext_mus_*.s"):
        old.unlink()
    write_header(tree, [])


def midi_options(emerald: Path) -> dict[str, str]:
    options = {}
    for line in (emerald / "sound/songs/midi/midi.cfg").read_text(encoding="utf-8").splitlines():
        if ":" in line:
            name, rest = line.split(":", 1)
            options[name.strip()[:-4]] = rest.strip()
    return options


def run(cmd: list) -> None:
    subprocess.run([str(c) for c in cmd], check=True)


def tool(emerald: Path, name: str) -> Path:
    """One of pokeemerald's tools, built if it is not yet."""
    path = emerald / "tools" / name / name
    if not path.exists():
        run(["make", "-C", path.parent])
    return path


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--tree", type=Path, required=True, help="the pokefirered build tree")
    ap.add_argument("--emerald", type=Path, help="a pokeemerald checkout (its sound/, tools/mid2agb/ and tools/wav2agb/ at least)")
    ap.add_argument("--if-missing", action="store_true",
                    help="only write the empty includes, and only where they are missing")
    args = ap.parse_args()
    tree = args.tree.resolve()

    if args.if_missing:
        if not (tree / "sound/ext_sound.inc").exists() or not (tree / "include/3ds_extra_songs.h").exists():
            empty(tree)
        return 0
    emerald = args.emerald.resolve() if args.emerald else None
    if emerald is None or not (emerald / "sound/songs/midi/midi.cfg").exists():
        print("gen_extra_songs: no pokeemerald sound; FireRed's songs only")
        empty(tree)
        return 0

    # Emerald's own converters: FireRed's mid2agb takes no named voice group
    # (-G_littleroot) and its wav2agb writes a sample's length differently.
    mid2agb = tool(emerald, "mid2agb")
    wav2agb = tool(emerald, "wav2agb")
    out = tree / "sound" / "ext"
    snd = emerald / "sound"
    parts = [MACROS]

    # Voice groups, in Emerald's order (some are placed relative to the last).
    for line in (snd / "voice_groups.inc").read_text(encoding="utf-8").splitlines():
        m = re.match(r'\s*\.include\s+"(sound/voicegroups/[^"]+)"', line)
        if m:
            parts.append("@ %s\n" % m.group(1))
            parts.append(renamed((emerald / m.group(1)).read_text(encoding="utf-8")) + "\n")
    parts.append(renamed((snd / "keysplit_tables.inc").read_text(encoding="utf-8")) + "\n")

    # Programmable waves: copied as they are.
    waves = renamed((snd / "programmable_wave_data.inc").read_text(encoding="utf-8"))
    for name in re.findall(r'"sound/programmable_wave_samples/([^"]+)"', waves):
        dst = out / "programmable_wave_samples" / name
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(snd / "programmable_wave_samples" / name, dst)
    parts.append(waves.replace('"sound/programmable_wave_samples/', '"sound/ext/programmable_wave_samples/') + "\n")

    # Samples: the instruments', not the cries; converted as Emerald's
    # audio_rules.mk converts them (uncompressed).
    samples = (snd / "direct_sound_data.inc").read_text(encoding="utf-8")
    blocks = re.split(r"\n(?=\s*\.align)", samples)
    kept = []
    for block in blocks:
        m = re.search(r'\.incbin\s+"sound/(direct_sound_samples/[^"]+)\.bin"', block)
        if m is None or "/cries/" in m.group(1):
            continue
        src = snd / (m.group(1) + ".wav")
        dst = out / (m.group(1) + ".bin")
        if not dst.exists() or dst.stat().st_mtime < src.stat().st_mtime:
            dst.parent.mkdir(parents=True, exist_ok=True)
            run([wav2agb, "-b", src, dst])
        kept.append(renamed(block).replace('"sound/direct_sound_samples/', '"sound/ext/direct_sound_samples/'))
    parts.append("\n".join(kept) + "\n")
    write_if_changed(tree / "sound" / "ext_sound.inc", "".join(parts))

    # The songs, and their entries in gSongTable.
    options = midi_options(emerald)
    table = ["@ Songs from other games (3ds_port/scripts/gen_extra_songs.py), from %d on." % FIRST_SONG]
    made = []
    for name, title, game in SONGS:
        mid = snd / "songs/midi" / (name + ".mid")
        if not mid.exists() or name not in options:
            print("gen_extra_songs: %s missing, left out" % name)
            continue
        dst = tree / "sound/songs" / ("ext_" + name + ".s")
        tmp = dst.with_suffix(".tmp.s")
        run([mid2agb, mid, tmp] + options[name].split())
        text = tmp.read_text(encoding="utf-8")
        tmp.unlink()
        # mid2agb names the labels after the file it writes; the temporary
        # name becomes the real one, and the voice group Emerald's renamed one.
        text = text.replace(tmp.stem, dst.stem)
        text = RENAME.sub(lambda m: "ext_" + m.group(1), text)
        write_if_changed(dst, text)
        table.append("\tsong ext_%s, 0, 0" % name)
        made.append((name, title, game))
    keep = {"ext_%s.s" % n for n, _, _ in made}
    for old in (tree / "sound/songs").glob("ext_mus_*.s"):
        if old.name not in keep:
            old.unlink()
    write_if_changed(tree / "sound" / "ext_song_table.inc", "\n".join(table) + "\n")
    write_header(tree, made)
    print("gen_extra_songs: %d songs from other games" % len(made))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
