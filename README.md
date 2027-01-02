<p align="center">
  <img src="docs/images/banner.png" alt="Millennium: a native PC port of Shin Megami Tensei II (1994), showing the same battle in the Classic UI in Japanese and in the Modern UI in English"><i>"There is no longer any way to stop demons from coming into this world. Unless humans learn to use the power of demons, they won't survive.<br>...I give you this program only because you seem to be one with power."</i>
</p>

**Millennium** turns the 1994 Super Famicom release of ***Shin Megami Tensei II*** into a native app for **Windows, Linux and Android**. It compiles the cartridge's machine code into C on your own computer with [snesrecomp](https://github.com/RetroPortingToolKit/snesrecomp) and adds modern features: **English text, a widescreen Modern UI, automapping, a Demonic Compendium, enemy weakness info, fusion previews, a quest log, difficulty modes, Nuzlocke runs, a randomizer, bug fixes and screen-reader speech**.

It is the sequel to **[Pascal](https://github.com/devberry-m/pascal)**, which does the same for the first game.

**Play it as it shipped in 1994, or turn on only what you want.** The original game runs underneath, unchanged. Every feature has its own toggle that you can flip at any time.

> [!IMPORTANT]
> **You need your own dump of the Japanese cartridge.** Neither this repository nor any release download contains a ROM, game assets or code generated from the ROM. The screenshots on these pages show Millennium running with a stock Japanese ROM.

<p align="center">
  <a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
</p>

<p align="center">
  <a href="#quick-start"><b>Quick start</b></a> ·
  <a href="#choose-a-preset"><b>Presets</b></a> ·
  <a href="#what-millennium-adds"><b>Features</b></a> ·
  <a href="#player-guide"><b>Player guide</b></a> ·
  <a href="#controls"><b>Controls</b></a> ·
  <a href="#supported-rom"><b>Supported ROM</b></a> ·
  <a href="#project-status"><b>Status</b></a> ·
  <a href="#build-from-source"><b>Build</b></a> ·
  <a href="#credits-and-license"><b>Credits</b></a>
</p>

---

## Before and after

![The same battle twice. Left: the Classic UI of 1994 in 4:3 and Japanese. Right: the Modern UI in English with the party's cards, the moon and a corridor as wide as the window](docs/images/before-after.png)

This is the exact same moment in battle. Press **`Esc`** to change the interface, or **`T`** to toggle between Japanese and English mid-sentence:

<p align="center">
  <img src="docs/images/live-switch.gif" alt="One moment of a battle in Classic UI (4:3), Classic UI (Wide) and Modern UI, first in English, then in Japanese, with the current settings highlighted above the picture" width="820">
</p>

---

## Quick start

Code generated from the ROM is never distributed, so Millennium ships as a **setup pack** that builds the game on your computer the first time you run it. You don't need any extra developer tools beyond what the table lists.

1. **Unpack** the zip for your system from **[Releases](https://github.com/devberry-m/Millennium/releases)** into a folder you can write to:

   | System | Package | Needs |
   |---|---|---|
   | **Windows** (64-bit) | `millennium-<version>-windows-x64.zip` | Nothing else |
   | **Linux** (x86_64) | `millennium-<version>-linux-x64.zip` | glibc 2.35 or later (Ubuntu 22.04, SteamOS 3), X11 or Wayland, OpenGL, ALSA or PulseAudio |
   | **Android** 9 or later (arm64) | `millennium-<version>-android.apk` | Nothing to generate: [install it, choose your ROM and play](docs/GETTING-STARTED.md#on-android) |

   **macOS:** the current release has no Mac package. You can [build Millennium from source](#build-from-source) instead.

2. **Launch `millennium`** and select your ROM: the [Japanese original](#supported-rom) in any of its three versions, unpatched, as `.sfc` or `.smc`.
3. **Click `Generate & rebuild…`.** This only runs once and takes about 4 minutes on a fast computer, 10 to 15 on an older one. The folder then takes about 2 GB, with the build tools and the finished game. The launcher comes back when it is done.
4. **Click `PLAY`** and pick a preset. Next time, launch `build/millennium` (`build\millennium.exe` on Windows), or run the top-level `millennium` launcher again.

**With [RecompLauncher](https://recomplauncher.com)** you only pick your ROM, which may also be zipped. It builds the game, starts it directly and shows Millennium's main settings on the game's page. See [With RecompLauncher](docs/GETTING-STARTED.md#with-recomplauncher).

> [!TIP]
> **Just want to look around? Try the demo sandbox.** You can launch it from the first screen or under **`Esc`**. It loads a ready-made save right after becoming champion of Valhalla: level 20, with Hiroko, four active demons, one in the COMP, 50,000 Macca and 6,000 Magnetite. Your own saves and settings stay untouched.

---

## Choose a preset

![The first page with the four presets Original, Enhanced, Experimental and Custom, and the language above them](docs/images/presets.png)

A preset just fills in your starting settings. You can change any of them later.

| Preset | What you get |
|---|---|
| **Original** | The 1994 game as it shipped: Classic UI in 4:3, original pace and original bugs. Every extra is off. |
| **Enhanced** | Quality of life and the Modern UI: a layout for wide windows, faster text, maps, the Demonic Compendium, fusion previews, descriptions, sorted items, quick healing and bug fixes. |
| **Experimental** | Everything in Enhanced, plus known enemy weaknesses, quests, auto-walk, faster walking and Law/Chaos dialogue markers. |
| **Custom** | Opens the settings menu so you can build your own setup. |

Language, controller layout, second screen, menu sounds, accessibility and everything under [Challenge](docs/CHALLENGE-MODE.md) are outside presets. Damage forecasts and negotiation hints are off in all of them, and all Rules sliders stay at 100% until you change them.

---

## What Millennium adds

### Modern UI

A new interface made for wide windows. Your party stays visible with HP and MP, and menus open beside the viewport instead of covering it.

<table>
  <tr>
    <td width="50%">
      <img src="docs/images/shop.png" alt="An armor shop in Valhalla. Beside the list, a card shows what the selected armor does and who benefits from it"><br>
      <b>Shops</b>: Item descriptions, how many you own and stat comparisons for every party member.
    </td>
    <td width="50%">
      <img src="docs/images/outdoors.png" alt="The underground world map, with place names at entrances and the party at the side"><br>
      <b>Overworld</b>: Millennium, the underground world and the demon world, with labels for every location you have visited.
    </td>
  </tr>
  <tr>
    <td width="50%">
      <img src="docs/images/demons.png" alt="The Demonic Compendium showing a demon's stats, skills, affinities and fusion recipes"><br>
      <b>Demonic Compendium</b>: Every demon you have met: stats, skills, where it appears and how to fuse it.
    </td>
    <td width="50%">
      <img src="docs/images/quests.png" alt="The quests page showing active and completed objectives"><br>
      <b>Quests</b>: Active objectives and locations for the main story and side quests.
    </td>
  </tr>
</table>

Prefer the 1994 look? The **Classic UI** keeps the original pixel font and menus, in 4:3 or in two wide versions without stretching. A **second screen** moves the map, menus and enemy info into their own window. The Modern UI works in Japanese too.

<table>
  <tr>
    <td width="50%">
      <img src="docs/images/classic-frame.png" alt="Classic UI (Wide, framed): the viewport centered in a wide window with the original menus around it"><br>
      <b>Classic UI (Wide, framed)</b>: Viewport in the center, original menus around it.
    </td>
    <td width="50%">
      <img src="docs/images/classic-scene.png" alt="Classic UI (Wide): the viewport fills the window with the original menus overlaid"><br>
      <b>Classic UI (Wide)</b>: Viewport fills the window.
    </td>
  </tr>
</table>

### Optional battle and fusion intel

![A battle with the enemy's level, weaknesses and resistances on a card at the left](docs/images/known.png)

Every intel feature has its own toggle. Most can be set to off, **known** demons only or **all** demons. A demon counts as known once you have defeated or recruited it.

<table>
  <tr>
    <td width="50%">
      <img src="docs/images/fuse.png" alt="Choosing the second demon for a fusion, with the result and its stats beside the list"><br>
      <b>Fusion</b>: Preview the result beside each choice, plus a full list of every fusion your current party and COMP can make.
    </td>
    <td width="50%">
      <img src="docs/images/talk.png" alt="Talking to a demon, with a note beside each answer showing where it leads"><br>
      <b>Negotiation</b>: See whether a demon can join, where each answer leads and the recruitment odds.
    </td>
  </tr>
  <tr>
    <td width="50%">
      <img src="docs/images/question.png" alt="A story dialogue choice with a marker on the answer that shifts toward Law"><br>
      <b>Law and Chaos</b>: An alignment gauge and markers on dialogue choices that shift it.
    </td>
    <td width="50%">
      <img src="docs/images/spell.png" alt="Choosing a spell in battle, with expected damage and hit chance"><br>
      <b>Damage forecast</b>: Expected damage, hit rate and predicted knockouts before you commit.
    </td>
  </tr>
</table>

### Automapping and auto-walk

![The map of Valhalla Downtown with its shops and a route marked on it](docs/images/map.png)

Press **`N`** to open a map of every floor you have explored, plus all three overworlds. With auto-walk enabled, pick a destination and press **`Enter`** to walk there along the shortest known path. Encounters and Magnetite work normally, and pressing any button stops auto-walk.

![The underground world as far as the party has explored, with a route to one of the locations](docs/images/world.png)

### Challenge modes

![The Challenge page of the settings](docs/images/challenge.png)

**Easy**, **Hard** and **Merciless** difficulties, where bosses (and often regular enemies) pick smarter attacks. **Nuzlocke runs** limited to one recruited demon per area. A **randomizer** for chests, drops, shops and demons with shareable seeds. A **level cap**, battle item/summon limits and sliders for damage, EXP, Macca, encounter rate and Magnetite. [Read the full Challenge guide](docs/CHALLENGE-MODE.md).

### And more

| | |
|---|---|
| **Bug fixes** | Sukukaja, Dekaja and other broken spells work properly, armor resistances actually apply and Tarukaja no longer overflows strong attacks. [Full bug fix list](docs/GAMEPLAY-AND-ACCESSIBILITY.md#bug-fixes) |
| **Quality of life** | 1.5x, 2x and 3x speed, keys and buttons you can all change, the game's own menu sounds in the settings, faster text and combat, one-button quick heal, auto-sorted inventory and returning to the title screen after saving |
| **Achievements** | [RetroAchievements](https://retroachievements.org) in casual mode with the original rules and any interface or language, RecompLauncher's own achievements when you start Millennium from there and an optional Discord status. [How they work](docs/GAMEPLAY-AND-ACCESSIBILITY.md#achievements) |
| **Accessibility** | Readable font, high contrast mode, reduced flashing and screen-reader speech for menus, dialogue and navigation |
| **Capture** | Screenshots (`I`) and video recording (`O`, requires [FFmpeg](https://ffmpeg.org/)) |
| **Framework features** | Save states, rewind, fast-forward, fullscreen and shaders |

---

## Player guide

These pages come with every download, in `docs/`:

- **[Overview and all settings](docs/FEATURES.md)**
- **[Getting started](docs/GETTING-STARTED.md)**: first start, sandbox, presets, controls
- **[Interface and maps](docs/WIDESCREEN-AND-MAPS.md)**: the Modern and Classic UI, maps, auto-walk, quests, the Compendium
- **[Hints and fusion](docs/INTEL-AND-FUSION.md)**: enemies, damage, talks, fusion, Law and Chaos
- **[Challenge](docs/CHALLENGE-MODE.md)**: difficulty, Nuzlocke runs, the randomizer, limits and sliders
- **[Language](docs/TRANSLATIONS.md)**: how the English works and how to improve it
- **[Bug fixes, comfort and accessibility](docs/GAMEPLAY-AND-ACCESSIBILITY.md)**

---

## Controls

| Action | Keyboard | Controller |
|---|---|---|
| **Walk, choose** | Arrow keys | D-pad or left stick |
| **Confirm, cancel** | `X`, `Z` | A, B (*Super Famicom* layout: the other way round) |
| **Menu** (while walking) | `X` | Y, or the button that confirms |
| **Settings** | `Esc` | Guide, or press the right stick |
| **Database**: map, quests, compendium, fusions, log | `B`, then `Q` and `E` | Right trigger, then L and R |
| **Map** | `N` (`M` hides the small one) | Left trigger |
| **Heal the party** | `D` | Press the left stick |
| **Go on walking** | `G` |  |
| **Japanese or English** | `T` |  |
| **Screenshot, video** | `I`, `O` | Select + L, Select + left stick |
| **Save states, rewind** | `F11`, `F12` | Select + R, Select + right stick |
| **Fast-forward, fullscreen** | `Tab`, `Alt+Enter` |  |
| **1.5x, 2x and 3x speed**, hold or toggle | Your choice | Your choice |

These are the defaults. You can change every key and button in the game: press `Esc` and go to
**Controls**. **Reset to defaults** brings these back.

---

## Supported ROM

The Japanese original of *Shin Megami Tensei II* for the Super Famicom, without patches. Copies with a copier header (`.smc`) work too. The cartridge was released three times, with small corrections by Atlus, and all three versions work:

| Version | Cartridge | CRC32 | SHA-1 |
|---|---|---|---|
| **First release** | SHVC-ZE | `20d31588` | `c87207bb39edee9009a97d6cb0a8026df668d6b8` |
| **Rev 1** | SHVC-ZE-1 | `84268a75` | `5df931d1b2fa2f4d28036c2641a043490e9a8cdf` |
| **Rev 2** | SHVC-ZE-2 | `e38228a7` | `84bb8a37b2575762d825d820d76175071bee1ca2` |

Each is 2,097,152 bytes, or 512 more with a copier header, and has `DIGITAL DEVIL STORY 2` in its header. The SHA-256 digests are in [`recomp/releases.inc`](recomp/releases.inc).

- **On a computer**, a copy of Millennium is built from one version and then plays only that one. For another, unpack the download into a new folder. The Android app plays all three.
- **Save files** from Terminals work in every version. Save states only work in the version they were made in.
- **The fan scripts** can be used with every version, although their patches were made for the first release.

To check a dump, and to unpack a zip or remove a copier header, run:

```sh
python3 tools/verify_rom.py /path/to/your-dump.sfc
```

It names the version, leaves your file alone and puts a clean copy into `~/.cache/millennium/`: `stock-j10.sfc`, `rev1.sfc` or `rev2.sfc`.

---

## Project status

Millennium is playable on Linux, Windows and Android, backed by an automated test suite that checks it against the stock Japanese ROM in all three versions.

- **Verified against the stock game:** 192 randomized sessions across 30 locations plus seven fixed routes covering walking, combat, negotiation, shops and fusion. With display-only features enabled, the game's memory matches the stock ROM step for step.
- **Broad coverage:** every event script, every enemy and all three endings have been exercised, and Hard and Merciless were tuned with simulated battles.
- **Full playthroughs still in progress:** while Linux and Android (Galaxy Tab A9+) have been playtested directly, nobody has finished a complete start-to-finish run yet. Save often and keep more than one save.
- **Platforms still needing more tests:** on Windows, the setup and a short session have been tried on one Windows 10 computer, and the automated checks run in Wine.
- **No Mac package yet.** The code is meant to run on macOS too, but it has not been tested on a Mac. You can try to [build it from source](#build-from-source).
- **Built-in English script:** translated from the Japanese ROM by an AI and not yet proofread by a bilingual editor. Screen-reader speech has been verified from its output text rather than listened to end to end.

[What has been checked](docs/TECHNICAL.md#what-has-been-checked) · [Known faults and gaps](docs/FEATURES.md#known-faults-and-gaps)

### Made with AI

Most of the code, the built-in English script, the quest log and this documentation were written with **Claude Opus 5.6**, **Gemini Carbon** and **GPT-6**, directed by **devberry-m**. The app icon was drawn with AI tools and chosen by **devberry-m**. Much of Millennium builds on [Pascal](https://github.com/devberry-m/pascal). The built-in English was translated solely from the Japanese text in the ROM, not from any existing fan translation. If you have the fan translation patches, Millennium can [load those instead](docs/TRANSLATIONS.md#the-fan-translations).

---

## Build from source

You need Git, CMake 3.20 or later, Ninja or Make, a C11 and C++17 compiler (MinGW-w64 on Windows), Python 3.11 or later and Rust 1.85 or later. On Ubuntu and Debian also:

```sh
sudo apt-get install -y ninja-build libgl-dev libegl-dev libx11-dev libxext-dev \
  libxrandr-dev libxcursor-dev libxi-dev libxfixes-dev libxss-dev libxtst-dev \
  libxkbcommon-dev libwayland-dev wayland-protocols libasound2-dev libpulse-dev
```

Then:

```sh
python3 tools/fetch_framework.py
python3 tools/verify_rom.py /path/to/your-dump.sfc
sh tools/regen.sh --rom ~/.cache/millennium/stock-j10.sfc   # or rev1.sfc, rev2.sfc

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
./build/millennium
```

The code in `src/gen/` comes from your ROM. Never commit or share it. To make a setup pack, see [Packages](docs/TECHNICAL.md#packages).

Before you commit, run the tests and the scan for things that must not be public:

```sh
python3 -B -m unittest discover -s tests
python3 scripts/scan_release.py
```

To improve the English, see [translations/README.md](translations/README.md).

---

## Credits and license

**The game.** Atlus and everyone who made *Shin Megami Tensei II* in 1994, among them Kouji Okada, Kazuma Kaneko, Ryutaro Ito and Tsukasa Masuko.

**The framework.** [snesrecomp](https://github.com/RetroPortingToolKit/snesrecomp) and [recomp-ui](https://github.com/mstan/recomp-ui) by Matthew Stanley (`mstan`) and the RetroPortingToolKit, [retcomm-toolchains](https://github.com/TechnicallyComputers/retcomm-toolchains), and what they build on: [snesrev](https://github.com/snesrev), [LakeSnes](https://github.com/elzo-d/LakeSnes) by elzo-d, snes9x and ares. Their notices are in [`snesrecomp/THIRD_PARTY_ATTRIBUTION.md`](https://github.com/RetroPortingToolKit/snesrecomp/blob/ef5c51ca303a0cc631178267e2f0b5ff8abf0299/THIRD_PARTY_ATTRIBUTION.md).

**Knowledge.** [smt1dasm](https://github.com/spannerisms/smt1dasm) by spannerisms, a disassembly of the first game that helped to understand the second. No code of it is in here.

**The other English scripts.** [Aeon Genesis](http://agtp.romhack.net/), whose fan translation of 2004 can be read from its patch, and A Friendly Irin, who [improved it](https://www.romhacking.net/translations/6712/). No text of theirs is in here.

**Libraries and fonts.** [SDL3](https://libsdl.org/), [Dear ImGui](https://github.com/ocornut/imgui), [stb](https://github.com/nothings/stb), [tinyfiledialogs](https://sourceforge.net/projects/tinyfiledialogs/), [Atkinson Hyperlegible](https://www.brailleinstitute.org/freefont/) by the Braille Institute ([SIL Open Font License](fonts/AtkinsonHyperlegible-OFL.txt)), and Lato, Noto Sans Symbols 2 and OpenMoji in the launcher. Speech uses [speech-dispatcher](https://freebsoft.org/speechd) on Linux and SAPI on Windows. Videos use [FFmpeg](https://ffmpeg.org/). Achievements use the [Recomp Achievements](https://github.com/elripalda/RecompAchievements) library by Ripalda ([its license](libs/recomp-achievements/LICENSE)) with [rcheevos](https://github.com/RetroAchievements/rcheevos) and [cJSON](https://github.com/DaveGamble/cJSON). RetroAchievements support powered by [RetroAchievements](https://retroachievements.org).

**License.** Copyright 2026 devberry-m. Millennium's source is under the [PolyForm Noncommercial License 1.0.0](LICENSE). Submodules and libraries keep their own licenses. None of this covers the game: all rights to *Shin Megami Tensei II*, its characters, story, music and pictures belong to Atlus and their owners. Millennium is a non-commercial fan project, not connected with Atlus or SEGA.
