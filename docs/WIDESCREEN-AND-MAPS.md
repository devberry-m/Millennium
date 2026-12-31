# Interface, maps and the database

[Overview](FEATURES.md) · [Getting started](GETTING-STARTED.md) · **Interface and maps** · [Hints and fusion](INTEL-AND-FUSION.md) · [Challenge](CHALLENGE-MODE.md) · [Language](TRANSLATIONS.md) · [Bug fixes, comfort and accessibility](GAMEPLAY-AND-ACCESSIBILITY.md)

## Modern UI

`Display › Interface › Modern UI`

![A corridor in Valhalla with the place, the moon and a small map in the corners, and the party below](images/corridor.png)

The original game shows the viewport in a small box with the party below it and draws
menus on top of both. The Modern UI rebuilds the HUD to fit a wide window while leaving the
underlying game untouched. Its look is made from the game itself: the slate of the frame,
the green grid of the COMP, and the moon, icons and scenes, which are read from your ROM.

- **The party** stays visible with level, race, HP, MP, status ailments and a color stripe
  for Law, Neutral or Chaos.
- **Location info** sits at the top left with the floor, facing direction and moon phase,
  plus the alignment gauge and active quest if enabled.
- **The danger bar** between the viewport and the party is the original's encounter gauge.
  It shows how likely each step is to trigger a battle where you stand: blue and green
  mean low risk, yellow and orange mean high risk, and the faster it pulses the higher the
  chance. On the overworld it sits above the party. The *Encounter rate* slider does not
  affect this bar.
- **Menus** open beside the viewport, with descriptions for the selected item, spell or
  demon next to them.
- **In battle**, the commands stand at the upper right, clear of the enemies. The active
  party member's card has a red frame while the rest display their queued commands.
  **SWORD** and **GUN** show equipped weapons, and **TALK** notes whether negotiation
  can work if hints are enabled. The current action stays visible above its result. Ally
  names are blue and enemy names are red. Translucent enemies, which flickered every
  other frame on SNES hardware, render as steady semi-transparent sprites.
- **Macca and Magnetite** sit along the bottom alongside your party's MAG cost per step.
  When you have fewer than 500 steps of MAG left, the step count turns red.

![An item is chosen from the bag, with a card that explains it](images/item.png)

The Modern UI also works in Japanese (`T`): dialogue, names, locations, items and spells
render using the ROM's own font inside the same layout, while UI headings and descriptions
stay in English.

The title screen and the original *Config* menu stay centered in 4:3. In a portrait
window (taller than wide), Millennium falls back to the Classic UI in 4:3.

### Status and equipment

![A demon with its portrait, HP, stats, combat values and skills](images/status.png)

**Status** puts everything on one screen: portrait, HP, MP, EXP, alignment, base stats,
derived combat stats, equipment and skills. Each skill shows its cost (MP for spells, or
HP for physical skills, which spend a share of max HP), and its name is green or orange
to match. Level-up stat points are spent on the same screen. Use `Q` and `E` (or L and
R) to cycle through the party and then the demons in your COMP.

![A weaker sword is chosen, and attack would drop from 55 to 38](images/equipment.png)

Under **Item › Equip**, your current stats sit next to a preview of the equipped change.

### Save files, summoning and party order

Save slots show the location, moon phase, Macca and everyone's HP and MP. When summoning,
dismissing or returning demons, all COMP slots (up to 12) appear at once with their
summon costs. When reordering the party, the header shows which slot you are filling.

### Name entry

All characters appear on screen at once instead of the original four rows of sixteen, with
your entered name and its English rendering shown above.

### Shops

![The armor shop with the selected piece explained](images/shop.png)

The original game only lists names and prices. With **Descriptions** on, you get an
explanation and your owned count for each item. With **Equipment preview** on, you also
see stat deltas for every party member who can equip it alongside what they currently
wear. Equipment preview works in 4:3 as well.

### Overworld

![The underground world, with a label at an entrance and the party on the right](images/outdoors.png)

Millennium, the underground world and the demon world each have their own overworld map.
Entrances display the location name once you have visited them. With quests enabled, a
gold marker points to your next objective and pins to the screen edge while it is off
screen.

## Classic UI

`Display › Interface › Classic UI (4:3)`, `Classic UI (Wide)` or `Classic UI (Wide, framed)`

![Classic UI (Wide, framed): the viewport in the middle, the party below](images/classic-frame.png)

The Classic UI is the interface of 1994. **4:3** shows it as it was. Two wide versions keep the
original pixel font, borders and menus without stretching:

- **Wide, framed** centers the viewport with the moon, direction, Magnetite, minimap and
  commands around it, and the party below.
- **Wide** fills the window with the viewport and overlays the original menus and
  dialogue, with the danger bar and party along the bottom.

![Classic UI (Wide): the viewport fills the window](images/classic-scene.png)

The title and save screens stay centered. Options for the Classic UI, like the status bar,
work in all three.

## Second screen

`Display › Second screen` (requires the Modern UI)

Opens a second window for the map, enemy info, menus, lists and dialogue choices so
nothing covers the viewport. Everything in it is clickable: the first click inspects an
item, spell or command, and the second confirms it. With auto-walk on, clicking the map
walks the party there. Closing the window turns the setting off.

![The second window in a fight, with the enemy at the top and the commands at the right](images/second-screen.png)

## Maps

`Comfort › Area map`

![The map of a floor with its shops and a route marked on it](images/map.png)

Press `N` for a map of the current floor and every other floor you have visited. You can
also keep a minimap in the corner while exploring (`M` toggles it). Both work in 4:3 as
well, where `N` overlays the floor map on the viewport.

Only tiles you have seen are drawn. Secret walls look like normal walls until you walk
through them, and unexplored doors have a gray dot.

### Overworld maps

![The underground world as far as the party has explored, with location names and a route](images/world.png)

Millennium, the underground world and the demon world sit at the top of the map list and
can be viewed from anywhere. The map reveals everywhere you have walked and the areas
around locations you have entered, leaving unexplored terrain dark.

The original game does not track overworld exploration, so Millennium stores it in unused
bytes of your save file.

### Auto-walk

`Intel › Auto-walk`

1. Open the map and press `Enter` (or A on a controller).
2. Move the cursor. `Q` and `E` cycle through landmarks. The footer shows what is on the
   tile and the step count.
3. Press `Enter` again to start walking.

Auto-walk follows the shortest explored path and avoids damage floors, spinners and
teleporters. It sends normal movement inputs, so encounters, moon phases and Magnetite
behave as usual. A battle, cutscene or any button press stops it; press `G` to resume.

It works on the overworld too, routing around entrances and event tiles unless there is no
other path.

## Database

Press `B` or the right trigger to pause the game (music keeps playing) and open the
database.

| Page | Contents | Setting |
|---|---|---|
| **Map** | Every visited floor and all three overworlds | Area map |
| **Quests** | Active and completed objectives | Quest log |
| **Compendium** | Every demon you have met | Demonic Compendium |
| **Fusions** | Every fusion your current demons can make | Fusion results |
| **Log** | The last 240 messages from this session | Always on |

### Quests

`Intel › Quest log`

![The quests page](images/quests.png)

The original game has no quest log. Millennium adds 80 main-story objectives across all
three routes plus 10 side quests. Progress is read directly from your game flags, so it
works on existing saves too.

Each entry starts with what to do and marks the destination on your maps without spoiling
what happens next. While you walk, the current objective stays at the top left.

### Demonic Compendium

`Comfort › Demonic Compendium`

![A demon's page in the Compendium](images/demons.png)

Tracks every demon you have defeated or recruited: sprite, stats, alignment, skill
descriptions, affinities, encounter locations and fusion recipes. Press `Enter` to sort by
race, name or level. This is a reference log only; you cannot summon from it.
