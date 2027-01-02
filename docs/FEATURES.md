# Player guide

**Overview** · [Getting started](GETTING-STARTED.md) · [Interface and maps](WIDESCREEN-AND-MAPS.md) · [Hints and fusion](INTEL-AND-FUSION.md) · [Challenge](CHALLENGE-MODE.md) · [Language](TRANSLATIONS.md) · [Bug fixes, comfort and accessibility](GAMEPLAY-AND-ACCESSIBILITY.md)

Millennium runs the 1994 Super Famicom release of *Shin Megami Tensei II* as a native
app with optional enhancements you can toggle at any time. The guide has six parts:

- **[Getting started](GETTING-STARTED.md)**: first launch, the demo sandbox, presets,
  settings and controls
- **[Interface, maps and the database](WIDESCREEN-AND-MAPS.md)**: Modern and Classic UI, shops,
  overworld, automaps, auto-walk, quests and the Demonic Compendium
- **[Intel and fusion](INTEL-AND-FUSION.md)**: enemy info, damage forecasts, negotiation,
  fusion and Law/Chaos hints
- **[Challenge](CHALLENGE-MODE.md)**: difficulty modes, Nuzlocke runs, the randomizer,
  limits and sliders
- **[Language](TRANSLATIONS.md)**: how the English scripts work and their limitations
- **[Bug fixes, quality of life and accessibility](GAMEPLAY-AND-ACCESSIBILITY.md)**:
  original bugs fixed, pacing, achievements, capture, classic display options and
  screen-reader speech

For implementation details, see the [technical notes](TECHNICAL.md).

## Known faults and gaps

- **No full playthrough yet.** Linux and Android have been playtested directly, but
  nobody has completed a start-to-finish run yet. Save often and keep more than one save.
- **Built-in English not proofread.** The built-in English script was translated by an
  AI and has not been proofread by a bilingual editor yet.
- **Screen-reader speech.** Speech output has been verified from its generated text
  rather than listened to end to end.
- **Platform testing.** Linux and Android (Galaxy Tab A9+) have been playtested on real
  hardware. Windows had its setup and a short session on one Windows 10 computer, besides
  the automated checks in Wine. macOS and dual-screen Android handhelds still need
  real-hardware testing.
- **Achievements and Discord status.** RetroAchievements, RecompLauncher and the Discord
  status have been tested against stand-ins on Linux, Windows (Wine) and Android, not yet
  with a real RetroAchievements account or the real Discord app.
- **Challenge balance.** Hard, Merciless and the level cap were tuned using simulated
  battles and may still need tweaks from full playthroughs.
- In the Modern UI, the title screen and the original *Config* screen still use the
  original 4:3 view.
- Staff names in the credits remain in Japanese.
- Two quirks of the original game are left alone even with *Bug fixes* enabled: enemy
  Mediarahan only heals as much as Medirama, and higher Luck lowers critical hit rate. It
  is unclear whether either was intentional.

## All settings

Settings live in `millennium.ini` next to the executable, one `Key = number` per line.
Only edit the file while the game is closed. If the file is missing, Millennium prompts
for a preset again.

| Setting | Key | Values | Needs |
|---|---|---|---|
| **Display** | | | |
| Interface | `Remaster` | 0 Classic UI (4:3), 1 Modern UI, 2 Classic UI (Wide, framed), 3 Classic UI (Wide) | |
| Second screen | `SecondScreen` | 0, 1 | Modern UI |
| HD sprites | `HdSprites` | 0, 1 | Classic UI |
| **Comfort** | | | |
| Message speed | `MessageSpeed` | 0 Original, 1 Fast, 2 Fastest | |
| Faster walking | `FastSteps` | 0, 1 | |
| Quick healing | `QuickHeal` | 0, 1 | Modern UI |
| Auto-sort items | `SortItems` | 0, 1 | |
| Area map | `AreaMap` | 0 Off, 1 Full map, 2 Full map and minimap | |
| Status bar | `Hud` | 0, 1 | Classic UI |
| Demonic Compendium | `Compendium` | 0, 1 | Modern UI |
| Its order | `DemonOrder` | 0 Race, 1 Name, 2 Level | |
| Descriptions | `Descriptions` | 0, 1 | Modern UI |
| Equipment preview | `StatPreview` | 0, 1 | |
| After saving | `TitleAfterSave` | 0 Original, 1 Title screen | |
| Key hints | `KeyHints` | 0, 1 | Modern UI |
| Menu sounds | `MenuSounds` | 0, 1 | |
| **Intel** | | | |
| Enemy info | `EnemyInfo` | 0 Off, 1 Known, 2 All | Modern UI |
| Damage forecast | `DamageForecast` | 0 Off, 1 Known, 2 All | Modern UI |
| Fusion results | `FusionResults` | 0 Off, 1 On, 2 Full details | Modern UI |
| Negotiation hints | `TalkHints` | 0 Off, 1 Can join, 2 Known demons, 3 All demons | Modern UI |
| Alignment hints | `AlignmentHints` | 0 Off, 1 Gauge, 2 Gauge and answers, 3 Exact amounts | Modern UI |
| Quest log | `Journal` | 0, 1 | Modern UI |
| Auto-walk | `AutoWalk` | 0, 1 | Modern UI, Area map |
| **[Challenge](CHALLENGE-MODE.md)** | | | |
| Difficulty | `Difficulty` | 0 Easy, 1 Normal, 2 Hard, 3 Merciless | |
| Nuzlocke run | `Nuzlocke` | 0, 1 | A new game |
| Random items | `RandomItems` | 0 Off, 1 Chests and drops, 2 Chests, drops and shops | |
| Random demons | `RandomDemons` | 0, 1 | |
| Seed for both | `Seed` | 0 A new one each time, or 1 to 65535 | Only in the file |
| Level cap | `LevelCap` | 0, 1 | |
| Battle item limit | `BattleItems` | 0 No limit, 1 for 5 items, 2 for 3 items, 3 for 1 item, 4 No items | |
| Summon limit | `PartyDemons` | 0 Original, 1 for 2 demons, 2 for 1 demon, 3 No demons | |
| **[Rules](CHALLENGE-MODE.md#rules)** | | | |
| Damage taken | `DamageTaken` | 0 to 200 | |
| Damage dealt | `DamageDealt` | 0 to 200 | |
| Experience | `Experience` | 0 to 200 | |
| Money | `Money` | 0 to 200 | |
| Encounter rate | `EncounterRate` | 0 to 200 | |
| Fiends | `Fiends` | 0 Original, 1 Always appear | |
| Magnetite use | `MagnetiteUse` | 0 to 200 | |
| [Bug fixes](GAMEPLAY-AND-ACCESSIBILITY.md#bug-fixes) | `Bugfixes` | 0, 1 | |
| **[Achievements](GAMEPLAY-AND-ACCESSIBILITY.md#achievements)** | | | |
| Discord status | `DiscordStatus` | 0, 1 | Desktop only |
| **Controls** | | | |
| Controller layout | `PadLayout` | 0 A confirms, 1 Super Famicom | |
| Keys and buttons | See below the table | | |
| **Accessibility** | | | |
| Less flashing | `LessFlashing` | 0, 1 | |
| Readable font | `ReadableFont` | 0, 1 | |
| Speech | `Speech` | 0, 1 | |
| High contrast | `HighContrast` | 0, 1 | |
| **Language** | `English` | 0 Japanese, 1 English | |
| Which English | `Script` | 0 The last there is of 1 and 2, or else 3; 1 Aeon Genesis, 2 A Friendly Irin, 3 Millennium | English |
| **Preset** | `Ruleset` | 0 Original, 1 Enhanced, 2 Experimental | |

Keys and buttons are easiest to change in the settings, under **Controls**.
`millennium.ini` lists only those that differ from the default, as a name with `Key` or
`Button`, such as `SpeedToggleKey = 43` (0 is none). The game's own keys are in
`keybinds.ini`. The game's own buttons and the framework's keys are in `config.ini`.
