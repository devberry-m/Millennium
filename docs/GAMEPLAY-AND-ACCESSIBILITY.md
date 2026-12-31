# Bug fixes, comfort and accessibility

[Overview](FEATURES.md) · [Getting started](GETTING-STARTED.md) · [Interface and maps](WIDESCREEN-AND-MAPS.md) · [Hints and fusion](INTEL-AND-FUSION.md) · [Challenge](CHALLENGE-MODE.md) · [Language](TRANSLATIONS.md) · **Bug fixes, comfort and accessibility**

## Bug fixes

`Rules › Bug fixes`: `Off` · `On` (Enhanced, Experimental)

Some spells, items and formulas in the 1994 release are bugged. Every fix below was
traced in the original ROM code and verified by running it. **Bug fixes** applies all of
them at once, for both your party and enemies.

| What | Original 1994 behavior | With Bug fixes |
|---|---|---|
| **Sukukaja**, **Sukunda** | Accuracy buffs lower hit rate, and debuffs raise it | Works as intended |
| **Dekaja** | Clears debuffs instead of buffs | Clears enemy buffs |
| **Rikaja** | Always targets the player's side and corrupts stats | Clears debuffs for whichever side casts it |
| Buffing a debuffed stat | Can bleed into the adjacent stat | Only modifies its own stat |
| **Power Breath**, **Dark Breath** | Raise accuracy regardless of description | Raise the stats they claim to |
| Enemy **Water Wall**, **Fire Wall** | Reflect all spells or all physical attacks | Block one fire or ice attack, matching the player's versions |
| **Divine Judgment** | Always hits the hero | Targets the ally with the lowest Magic, as intended |
| **Saint's Flute** | Does nothing | Protects against Dark spells |
| **Auto-recover** (COMP) | Never cures ailments | Cures ailments as well as healing HP |
| **Armor** * | Rarely resists what it should; normal armor makes physical and gun hits deal 1.5x damage | Applies intended resistances |
| **Armor** with drain or reflect | Loses the effect if another equipped piece below it lacks it | Always applies regardless of other equipped pieces |
| **Tarukaja** with strong weapons * | Above 496 attack, damage overflows and drops sharply (reachable in one Tarukaja on endgame gear) | Scales cleanly up to the cap |
| **High-power skills** | Bonus skill damage can overflow the same way | Adds cleanly up to the same cap |
| **Ailment and instant-death spells** * | Guaranteed to hit once chance reaches 50% | Guaranteed only at 100% |
| Pressing **Y** in a battle spell or item list * | Freezes the game | Closes the list |
| **Magnetite** drops on 12 demons * | 8x too high or too low | Matches their level and race |

Items marked `*` were also patched by Atlus in Rev 1 or Rev 2 of the cartridge, as were
**Dekaja**, **Rikaja**'s side, the enemy walls, **Saint's Flute** and **Auto-recover**. With such a
ROM those stay mended when the option is off, and the option adds the rest. Atlus's overflow
fix still breaks above ~1000 attack; Millennium's does not.

With **Bug fixes** on, only your strongest affinity across all four armor slots applies
against each damage type: drain beats reflect, which beats resist.

The sliders for encounters, Magnetite, damage, EXP and Macca are covered under
[Challenge](CHALLENGE-MODE.md#rules).

## Comfort

- **Message speed**: `Fast` displays text instantly, speeds up menus and keeps combat
  snappy. `Fastest` also trims pauses between battle messages.
- **Faster walking**: indoor movement and turning take about a third less time.
- **Quick healing**: press `D` or click the left stick to heal the party using your own
  healing spells (costs normal MP, uses no items and does not revive fallen allies).
- **Auto-sort items**: keeps your inventory sorted.
- **After saving**: if you choose not to continue after saving, the original game tells
  you to power off the console and halts. `Title screen` returns to the title instead.
- **Key hints**: shows extra hotkeys along the bottom of the Modern UI while exploring (shows
  button prompts when using a controller).

## Controls

- **Keys and buttons**: every key and controller button can be changed, including those for
  save states, rewind and the window. **Reset to defaults** restores them all.
  [How to change them](GETTING-STARTED.md#changing-keys-and-buttons)
- **Menu sounds**: the settings, the database and the map use the game's own sounds for
  moving, confirming and canceling. They follow the volume, and the game's music continues
  where it stopped when you close the settings.
- **1.5x, 2x and 3x speed**: the whole game runs faster while you hold a key or button, or
  until you press it again. Useful for long walks or fights you know by heart. The picture
  stays at 60 frames per second, and music and sounds keep their normal tempo and pitch. The
  framework's fast-forward (`Tab`) is different: it runs as fast as your computer can,
  without sound.
- **Controller layout**: choose whether A or B confirms.

## Screenshots and videos

`I` saves a screenshot and `O` toggles video recording. Both save to `captures/` next to
the executable. Video recording requires [FFmpeg](https://ffmpeg.org/).

## The Classic UI in 4:3

![The Classic UI (4:3) in Japanese](images/fight-stock.png)

- **Status bar** (`H`): displays location, moon phase and Macca in a single bar below the
  4:3 viewport.
- **HD sprites**: loads 4x replacement sprites from `hd/sprites/` next to the executable
  (none are bundled). To dump sprite names and originals for reference, launch Millennium
  with `MIL_DUMP_SPRITES=/path/to/folder`. Those dumped files are copyrighted game assets,
  so do not redistribute them.

## Accessibility

![A battle with high contrast and the readable font](images/fight-contrast.png)

These options work in the Modern and the Classic UI and are never changed by presets.

- **Readable font**: switches from the pixel font to
  [Atkinson Hyperlegible](https://www.brailleinstitute.org/freefont/), designed by the
  Braille Institute for low-vision readers.
- **High contrast**: white text on solid black.
- **Less flashing**: softens full-screen flashes, and keeps the moon and the portraits
  still. It reduces eye strain, though it is not a medical safeguard against
  photosensitive seizures.
- **Speech**: reads dialogue, menus, shops, equipment, status screens, save slots,
  settings and the database aloud in English. While exploring indoors, it announces your
  facing direction, walls, doors, open paths and location; on the overworld it names
  nearby entrances. Uses speech-dispatcher on Linux and SAPI on Windows (not yet
  supported on macOS).

Speech does not describe graphics or maps, and has been verified from its generated text
rather than listened to end to end.
