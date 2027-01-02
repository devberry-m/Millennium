# Technical notes

How the port was tested, how it is put together and what to know before changing it.
For what it does for the player, see the [player guide](FEATURES.md).

- [What has been checked](#what-has-been-checked)
- [How it is compiled](#how-it-is-compiled)
- [The three versions of the ROM](#the-three-versions-of-the-rom)
- [Hooks](#hooks)
- [The game's code, asked on a copy](#the-games-code-asked-on-a-copy)
- [What the player knows about demons](#what-the-player-knows-about-demons)
- [The challenge modes](#the-challenge-modes)
- [The text](#the-text)
- [Quests](#quests)
- [The demo sandbox](#the-demo-sandbox)
- [Achievements](#achievements)
- [Settings and presets](#settings-and-presets)
- [Layout](#layout)
- [Android](#android)
- [Packages](#packages)

## What has been checked

Linux and Android (Galaxy Tab A9+) have been playtested directly, alongside the automated
checks below:

- **Against the stock game.** Automated runs replay identical inputs in both the
  unmodified ROM (via the framework interpreter) and Millennium, asserting that game RAM
  (party, inventory, Macca, position, story flags, dialogue and explored tiles) passes
  through the exact same states in the same order.
  - Seven fixed routes covering walking, menus, combat, negotiation, shops, party order
    and fusion, run both with all extras off and with all display-only extras on: 100%
    match.
  - 192 randomized 90-input sessions from 30 locations plus 24 randomized 150-input
    overworld sessions with display-only extras enabled. All matched except one overworld
    run where 2 of 334 states differed by one step (also reproducible with all extras off,
    caused by a timing boundary between compiled code and the interpreter).
- **The three versions of the ROM.** The fixed routes and the checks of settings, bug fixes,
  challenge modes and Japanese text pass with the first release, Rev 1 and Rev 2, each compared
  with its own stock ROM, compiled and in the interpreter-only build. So do 192 randomized
  sessions each with Rev 1 and Rev 2, but for three in which L or R turned the Status page, which
  only the Modern UI does, and all three endings. Every
  spell and skill does the same in all three with Bug fixes on, apart from the message of
  Dekaja, who counts as fallen after Recarmdra and one stray byte that the original writes too.
  Save files were carried from each version into each other one.
- **The endings.** All three endings were run from their final post-boss dialogue through
  the credits back to the title screen (~8,000 unique frames each), matching the stock
  game within 4 single-frame transition differences.
- **Memory safety.** 200 scripted runs, 112 randomized gameplay sessions and 99 randomized
  UI sessions (database, maps and settings) under ASan/UBSan found zero issues in
  Millennium's code.
- **Settings.** Every setting was toggled programmatically to confirm it changes what it
  should and leaves everything else alone.
- **Damage forecast.** Cross-checked against 84 actual combat rounds.
- **Fusion.** All five fusion modes (demon, sword and mixed) were verified to produce the
  exact previewed result. All 2.7 million 3-demon combinations were also queried at a
  fixed story state with zero hangs or invalid demon IDs.
- **Quests.** A script stepped through story flags along all three routes and confirmed an
  active objective was always available.
- **Overworld auto-walk.** All 11 reachable test routes arrived at their destination,
  verified against an independent pathfinder.
- **Built-in English.** `tools/check_translation.py` verifies all 7,401 lines fit their
  text boxes. Across 134 randomized sessions (827 dialogue pauses), English appeared every
  time.
- **Events and enemies.** All 504 event scripts were triggered in the Modern UI and the Classic UI with
  randomized story states (402 unique messages, all rendered in English), and all 308
  enemies and bosses were fought for two rounds in the Modern UI with screenshots inspected.
- **Fan scripts.** `tools/check_patch.py` extracts 5,083 of 5,093 messages and 1,155 of
  1,162 names from Aeon Genesis (zero box overflows); A Friendly Irin changes 305 names
  and 93 message pieces and adds 2 names. Both matched stock RAM across all seven fixed
  routes.
- **Challenge modes.** Scripted runs exercise combat, saving, negotiation, shops, party
  wipes, save/load cycles and simulated write failures across all challenge settings.
  Neutral sliders and Normal difficulty match stock RAM. The randomizer was tested across
  2,000 seeds to verify progression safety. Boss tuning was validated via simulated
  battles in the game's own code.
- **Japanese in the Modern UI.** All 317 messages across the scripted routes were read back
  from the rendered box and matched the ROM text identically.
- **Interpreter-only build** (used on Android) passes the same verification suite.
- **Achievements, Discord status and save files.** RetroAchievements, RecompLauncher's 61
  achievements (with a near miss beside every condition) and the local Discord status were
  verified against stand-ins across Linux, Windows in Wine and Android in the emulator.
  `src/patches/save_file.c` was tested with locked, cut-short and missing save files.
- **Speech.** Verified across nine screen types by inspecting the generated speech output.

Still needing direct testing: a complete start-to-finish playthrough, screen-reader speech
by ear, more than a short session on Windows, macOS and dual-screen Android handhelds. On
real hardware, the Android app has been playtested on a Galaxy Tab A9+ (Android 16): touch
controls, menus, saving, a fight with seven enemies and steady 60 fps. On Windows 10 with a
Core i5-6600K, the setup package built the game, and one frame took about 10 ms of
processor time.

About half of the instructions that do real work run as compiled C. The framework's
interpreter runs the rest: hardware access, interrupts, task switches, the small
programs that the game writes to its memory and the pictures of attacks in battle,
whose jump tables lie between the code.

## How it is compiled

`recomp/generate.toml` runs two of this project's tools around the recompiler:

- `tools/find_routines.py` follows the code in your ROM from its entry points and lists
  every routine, the register widths it is called and returns with and the targets of
  its jump tables. The list goes to `src/gen.cfg/` and is not committed.
- `tools/fix_stack_guard.py` corrects a stack limit in the generated C that would leave
  everything the main loop calls to the interpreter.

`cmake/patch_framework.cmake` builds corrected copies of a few framework files and leaves
the framework as it is. If a file no longer has the text to correct, configuring stops.

The game runs cooperative tasks, each with its own stack. A task waits for the next
frame by calling `$00:82E9` or `$00:82DE`, which store where to go on and switch stacks.
A C function cannot return through that, so `src/patches/tasks.c` unwinds to the
interpreter, which does the real switch. When the task's turn comes again, the same file
enters its routines in compiled code. A new hook that can reach such a wait has to
respect this.

Where the main task waits also tells what is on the screen: walking inside is
`$02:80EA`, outdoors `$01:AF17`, a list `$00:CD9A`. `src/patches/game_state.c` has the
others.

## The three versions of the ROM

Atlus corrected faults in Rev 1 and Rev 2. Where that made a routine longer, everything behind
it in the same 32 KiB bank moved along, so most addresses differ between the versions. What is in
RAM and in save files is the same.

- **Millennium names every place by its address in the first release**, in the C code as well as in
  `recomp/bank*.cfg`. `recomp/releases.inc` lists from where on something moved and by how much. It
  holds addresses only.
- `src/rom/release.c` translates while the game runs. `MilRom(address)` reads the ROM at a place of
  the first release and `MilRelease_At` gives its address in the ROM that is loaded;
  `MilRelease_First` goes the other way. A pointer that was read from the ROM is already right
  for it: use `RomPtr` for those.
- `tools/releases.py` does the same for the tools. `tools/find_routines.py` translates the
  hand-written `recomp/bank*.cfg` before the recompiler sees them, and `built_from_v2.c` tells the
  finished program which version it was built from.
- `src/rom/accept.c` decides which ROMs run: a build with compiled code takes its own version only,
  the setup program and the Android app all three.
- A fault that a later version already mended names that version in `src/patches/bugfixes.c`, and is
  left alone there.
- Messages have the numbers of the first release. Rev 1 and Rev 2 split one of them, `21D1`, into
  three.
- A save state remembers its version, since it holds addresses of code.

`tests/test_releases.py` compares the list with the ROMs, as far as they are in
`~/.cache/millennium/`: every instruction of the first release and every event script has to be found where the list says.

## Hooks

The settings that change the game do so through `mod_hook` lines in `recomp/bank*.cfg`,
answered by the files in `src/patches/`. Generate the code again after changing those
lines. A hook may run twice in a row when the interpreter and compiled code hand over to
each other at its address, so it has to give the same result the second time. With a
setting off, its hooks are not armed.

What only shows something reads the game's memory and never writes to it.

## The game's code, asked on a copy

Fusion, the damage forecast and the hints for answers do not repeat the game's rules in C.
They run the game's own code on a copy of its memory:

- `src/game/ask.c` calls a routine and reads the answer, such as what two demons make.
- `src/game/machine.c` is a processor with memory of its own and without picture and
  sound, which runs on another thread. `foresight.c` lets it play a scene on ahead, once
  for every way of answering, and `forecast.c` lets it carry out an attack many times.

The game itself is not touched, and its dice stay as they are.

## What the player knows about demons

The game counts how many of each demon the party has beaten, but only once the party has
Devil Analyze, and it never notes which ones were in the party. So
`src/patches/demon_memory.c` keeps a record of its own from the start: one bit for each
demon, set when it is beaten or joins. The record lies in the first 256 bytes of a save
file, of which the game uses only a few and which its checksum leaves out. Save states
carry the same bits at their end.

A demon is known if either of the two says so. That way a save file from the original game
brings along the demons that the game itself has counted.

## The challenge modes

- `src/game/difficulty.c` has every figure of the difficulties and of the level cap, and
  `src/patches/difficulty.c` the hooks: the damage of a blow, what enemies choose, whom they
  strike and the order of a round.
- An enemy that chooses with care (`enemy_mind.c`) tries its moves on a copy of the fight
  (`trial.c`), and the better ones are likelier. The dice of the real fight are not used up,
  so a saved state goes on as before.
- `src/patches/run.c` keeps what a playthrough has to remember: the seed, a Nuzlocke run, the
  areas it has used and the demons it has lost. It lies in the head of the save file that
  the game leaves empty, and in save states.
- A loss is in the save files before the message about it, so closing the program does not
  bring a demon back. If they cannot be written, the game says so and tries again. With
  Autosave, the state for the next start is made anew once they are.
- A save state also holds the save files of its time, and loading one replaces them before
  the game's own part of the state is read. `run.c` copies those of a run first and puts them
  back. Only automatic resume and a launcher restart can continue an active run from a state.
- `src/game_rtl.c` keeps the Terminal's partial write private between frames until the
  last-file markers are complete. A rollback includes the partial bytes so run-ahead
  can replay those frames. Ordinary snapshots skip them. When the program closes after
  "Yes", the game runs on until the file is complete.
- `src/patches/save_file.c` reads and writes `save.srm` instead of the framework, which took a
  file that could not be read for an empty one, wrote over it when the program ended and made
  the backup a copy of the save at every end. Now a file that is locked, cut short or missing is
  never written over. Nothing is written as long as nothing was saved, and each file is replaced
  in one step.
- The records in a save file are read while the file screen is still up, some frames before
  the game goes on. `MilGameState_IsNone` tells that moment from the title, where they are
  cleared.
- `src/patches/randomizer.c` changes the tables of the ROM in memory. The file on the disk stays
  as it is, and switching the setting off brings the original tables back. Loot levels
  use the stock encounters before story events. The demon shuffle includes only demons
  with a positive chance in a zone before or after its event.

## The text

The Japanese stays in the ROM: `translations/en` holds only keys and English. The game
runs and types as it always does, and the English is drawn over the finished picture.
`src/ui/script.c` and `text_layer.c` find the text by comparing the tiles on the screen
with the script in the ROM. [translations/README.md](../translations/README.md) explains
how to change a line. `python3 tools/check_translation.py` reports missing lines and lines
that do not fit their box.

Story messages pause for a second on command `$7C` (`$03:DA73`), and demon talks pause
for 16 frames after a dot on command `$68` (`$2A:C574`). `TypedEnglish` in
`src/ui/script.c` lines those pauses up with punctuation stops in the English and avoids
cutting inside a word while faster messages are on. On *Fastest*, `mod_operand` cuts both
waits to one frame.

### Japanese in the Modern UI

The original writes its letters into tiles one after another, so a tile says nothing about
what it shows. The names in lists come from fixed tiles, and `src/ui/cells.h` gives each a
place in the private part of Unicode. For messages, `src/ui/script.c` finds the text in the
ROM and hands on its characters in the same way. `src/remaster/paint.c` draws both with
the game's own letters, so the ROM's font never has to be in a file of ours.
`src/remaster/names.c` picks the name in the language of the game. Speech always uses the
English one.

### The wide Classic UI

`src/remaster/classic.c` cuts the original picture into its parts, by the layers they are on
and by their fixed places, and sets them out anew in the size of the window: scene, moon,
money, commands, party and boxes. Pages that fill the original screen stay whole.

### Translation patches

`src/script/patch_file.c` applies a fan translation's patch to a copy of the ROM in memory,
and `patch_text.c` reads the English from it. The messages have the same numbers there,
but other waits for a button, so it lays the two texts side by side and deals the English
out to the pieces of the Japanese. `pages.c` divides what is too long, and `src/ui/box.c`
turns the pages; the game does not see the button that did it.
`python3 tools/check_patch.py PATCH` counts what was found, and prints no text. With
`--on-top PATCH2` it does so for A Friendly Irin's patch.

The Modern UI takes the picture apart. `src/gfx/layers.c` keeps the backgrounds and
sprites of every line by themselves, `src/remaster/page.c` reads windows, lists, buttons
and the cursor from the tiles, and the other files in `src/remaster/` draw them anew.

## Quests

`translations/en/journal.txt` lists them, with conditions made of the game's story flags,
items, places and beaten demons. Its first lines explain the format, and
`src/game/journal.c` reads it. The conditions come from the event scripts in the ROM.
A program has set the conditions one after another in the order of the story, on all three
ways, and in shuffled orders, and never found the list without a goal.

## The demo sandbox

`src/game/sandbox_save.c` is one save file, 4 KB of which most is zero. A script made it by
playing: it went through the beginning of the story, and the game itself worked out the
figures and wrote the file at a Terminal. The script chose level, demons, gear and money.
A save file holds what a player has and has done, and no part of the ROM.

`src/ui/sandbox.c` puts the player's save aside, moves the save folder to `saves/sandbox`,
restarts the console and goes through the title to the file without showing it. It uses the
Experimental preset with normal rules, and keeps the language, the controls and the
accessibility settings. While it is on, no settings are written. The rewind history is
cleared on the way in and out, so that it never leads from one save to the other.

## Achievements

`src/ui/achievements.c` is the only part that talks to the Recomp Achievements library in
`libs/recomp-achievements`. The library reads the console's memory once a frame and looks
after both kinds: RecompLauncher's, over the channel named in `RL_SESSION`, and those of
RetroAchievements, in casual mode.

- Addresses up to `$01FFFF` are the console's memory, those from `$020000` the battery save.
  RetroAchievements knows the game by the hash of the ROM. It is made from the stock copy in
  `src/script/patch_file.c`, which random items and demons do not touch. Each version of the
  ROM has its own.
- `Obstacle()` decides whether RetroAchievements count. It compares every option in the groups
  Challenge and Rules with its value in the Original preset, so a new option there is covered
  without another line.
- A loaded state clears what the rules have counted so far. The library is told whether the
  player loaded it, which makes RecompLauncher's unlocks Casual, or Millennium, to go on where
  the player left off.
- Most achievements in RecompLauncher's list are rules about the game's memory. `src/ui/deeds.c`
  tells the launcher by name of those that no rule can express, such as a fusion, a place walked
  in full or how many kinds of demons are in the Compendium. What a loaded save has already is
  sent as earned earlier.
- `src/patches/run.c` notes in the save whether a playthrough was on Hard or Merciless, or
  random, from its start. The note is made before the story begins and is gone once the setting
  is turned down.
- `src/ui/presence.c` writes the line about where the player is. `src/ui/discord.c` can show
  it as a status on Discord, through the socket or pipe that the Discord app opens on the
  same computer. The number of Millennium's application at Discord is
  `MILLENNIUM_DISCORD_APPLICATION` in `CMakeLists.txt`. If you leave it empty the setting is
  not shown.
- The library's own code sends the requests on Windows (WinHTTP) and Linux (libcurl, loaded
  after signing in). On Android `GameActivity.ask` does.
- On Linux and macOS the token is written with access for the user alone. On Android it lies
  in the app's private folder, on Windows next to `millennium.ini` with the rights of that
  folder.

## Settings and presets

`src/config/options.c` is one table with every setting: its group, name and help, its value
in each preset and what has to be on for it to matter. The settings page, the presets and
the speech are all made from it. A new setting needs a line there and one in
`runtime_config.c`, which reads and writes `millennium.ini`.

## Layout

| Path | Contents |
|---|---|
| `recomp/` | What the recompiler is told, and the hooks |
| `src/rom/` | Which version of the ROM it is, and where that one has things |
| `src/patches/` | What changes the game or reads its state |
| `src/game/` | The game's tables and rules: demons, items, places, fusion, talks, quests |
| `src/remaster/` | The Modern UI, the wide Classic UI, the database and the pages of the settings |
| `src/ui/` | Text, speech, screenshots, the second window and what is drawn over the original screen |
| `src/script/` | Reads the game's messages, and those of the fan translations' patches |
| `src/gfx/` | The picture in its layers, HD sprites, less flashing |
| `src/config/` | Settings and presets |
| `translations/` | The English and the quests |
| `mods/preloaded/` | The package that lets the launcher ask for the patch files |
| `libs/recomp-achievements/` | The Recomp Achievements library, unchanged, under its own license |
| `fonts/` | Atkinson Hyperlegible, under its own license |
| `cmake/` | Corrections to framework files |
| `android/` | The Android app around the game |
| `assets/icons/`, `launcher_assets/` | The icon, made by `tools/make_icons.py` |
| `scripts/` | Packages, the wiki and the scan for what must not be public |
| `tools/`, `tests/` | ROM check, routine finder, translation check, the Android build and tests |

## Android

The app runs the whole game in the framework's interpreter. That needs no code made from a
ROM, so one APK serves everybody, and it asks for the ROM on the device.
`tools/interp_tables.py` writes the three small files that take the place of the generated
code, from `recomp/` alone.

You need the Android SDK (platform 35, build tools, NDK 28), a JDK 17, CMake, Ninja and
Python. Gradle is not used:

```sh
export ANDROID_HOME=~/Android/Sdk JAVA_HOME=/path/to/jdk-17
python3 tools/build_android.py   # build-android/millennium-<version>-android-test.apk
```

Without more, the APK is signed with a test key made on your computer. Android only updates
an app with the key it was installed with, so a release needs one that stays the same. Make
it once, keep it and its password safe and out of the repository and name both in
`MIL_KEYSTORE` and `MIL_KEYSTORE_PASSWORD`:

```sh
keytool -genkeypair -keystore millennium-release.keystore -alias millennium \
    -keyalg RSA -keysize 4096 -validity 10000
```

- `android/java/millennium/` has the activity, the buttons on the screen and the window on the
  second display.
- `src/ui/android.c` stands in for `src/ui/second_window.c`. It draws the lower screen, passes on
  its taps, turns the buttons into a controller for SDL and gives player 1 to the controller
  used last.
- The second screen comes on by itself where the other display is less than 1.5 times as wide
  as high, as on a handheld. On a television the game should stay.
- Android ends programs without asking, so the app writes the battery save within half a
  second of a save in the game, and when it goes to the background. `src/ui/app_files.c`
  tries again if that failed, and gives each chosen file a place of its own.

Tested in the emulator (Android 14, x86-64) with one display and with two (choosing the ROM,
touch, a simulated controller, saving and force-closing the app), and playtested on a Galaxy
Tab A9+ (ARM, Android 16).

## Packages

A package holds no game code. It is a setup program with the recompiler and this source,
and it builds the game from the player's own ROM. It needs Rust, and a build
without generated code, from a clone with an empty `src/gen`:

```sh
cmake -S . -B build-setup -DCMAKE_BUILD_TYPE=Release -DSNESRECOMP_SETUP_HOST=ON
cmake --build build-setup -j4
SNESRECOMP_ROM=~/.cache/millennium/stock-j10.sfc \
    bash scripts/package_release.sh build-setup
```

The zip lands in `dist/`. `scripts/scan_release.py` looks in it for game data, generated
code and personal details, and a zip that fails is renamed. Run the scan without
arguments to check the repository before you commit.

The setup program also works without its window, which [RecompLauncher](https://recomplauncher.com) uses:

```sh
./millennium --prepare --rom=FILE   # build the game, with progress on the standard output
./millennium --play [options]       # start the finished game directly, or its launcher with --launcher
```

`src/setup.c` has both, and `tools/prepare.py` does the building. It keeps a clean copy of the ROM beside the game and
builds only if the package or the ROM is another one. If `RECOMPLAUNCHER_DATA` names a folder, the game with its saves,
settings and logs goes to `build/` in there. With `RECOMPLAUNCHER=1`, nothing is downloaded or looked up online.
`recomplauncher.json` tells RecompLauncher all this and which settings it can show. `tests/test_recomplauncher.py` holds
it against the code.
