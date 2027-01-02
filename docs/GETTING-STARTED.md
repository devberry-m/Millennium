# Getting started

[Overview](FEATURES.md) · **Getting started** · [Interface and maps](WIDESCREEN-AND-MAPS.md) · [Hints and fusion](INTEL-AND-FUSION.md) · [Challenge](CHALLENGE-MODE.md) · [Language](TRANSLATIONS.md) · [Bug fixes, comfort and accessibility](GAMEPLAY-AND-ACCESSIBILITY.md)

## First launch

Millennium does not include any game files. The download is a setup pack that builds the
game on your computer from your own ROM.

1. Unpack the zip into a writable folder. The [readme](../README.md#quick-start) lists the
   available packages and requirements (the current release has no Mac package; on macOS,
   [build Millennium from source](../README.md#build-from-source)). On Windows, choose a
   path with only plain English letters, such as `C:\Millennium`, because the build tools
   cannot read others. Your ROM can be in any folder.
2. Launch `millennium`. It asks for your ROM: the unpatched Japanese original
   of *Shin Megami Tensei II* (`.sfc` or `.smc`). The first release, Rev 1 and Rev 2 all
   [work](../README.md#supported-rom). If yours is zipped, unpack it first.
3. Click `Generate & rebuild…`. This only runs once and takes about 4 minutes on a fast
   computer, 10 to 15 on an older one. The folder then takes about 2 GB, with the build
   tools and the finished game.
4. The launcher comes back when it is done. Click **PLAY** and pick a preset.
5. Next time, start `build/millennium` (`build\millennium.exe` on Windows), or run the
   top-level `millennium` launcher again.
6. To update, close Millennium and unpack the new zip. Copy everything inside its folder
   into your old Millennium folder and replace the files there. Then start the top-level
   `millennium`, not the one in `build/`, and click `Generate & rebuild…` once more. Your
   saves and settings in `build/` stay.

## With RecompLauncher

[RecompLauncher](https://recomplauncher.com) can do the setup for you. Pick your ROM as `.sfc`, `.smc` or a `.zip` with
it, and it builds the game and starts it directly from then on. After an update it builds the game again by itself, from
a copy of the ROM that it keeps beside the game.

- **Settings:** the most important ones are on the game's page. All of them are in the game under **`Esc`**. Millennium still asks
  for a preset on the first start; what you set in RecompLauncher before that stays.
- **Millennium's own launcher** has the button setup, mods and other English scripts. To open it first, choose
  **Start With › Millennium's launcher**.
- **Saves and settings** are in the game's folder under `recompdata/build/`, with the saves in `saves/`. To bring those of
  an earlier Millennium folder along, copy `saves`, `millennium.ini`, `config.ini` and `keybinds.ini` from its `build/` to this one.
- **On Windows**, the library folder needs a path with only plain English letters, as for the package itself.

## On Android

The app requires Android 9 or later and contains no game data. There is no code-generation
step: install the APK, pick your ROM once with **Browse For ROM** and tap **PLAY**. If the
file picker looks empty, open its top-left menu and navigate to **Downloads** or wherever
your ROM is stored. The APK is on the [releases page](https://github.com/devberry-m/Millennium/releases),
or you can [build it yourself](TECHNICAL.md#android).

- **With a controller**, it plays just like on desktop. Whichever controller you used last
  takes priority.
- **Without a controller**, touch buttons appear on screen, with **Heal**, **Map**,
  **Database** and **Settings** along the top. They hide automatically when you press a
  controller button and return when you tap the screen.
- **On a tablet**, hold it in landscape with auto-rotate enabled.
- **Android's Back button** toggles the settings menu.
- **On dual-screen handhelds**, the lower display automatically shows the map while
  exploring, and menus, lists, choices and enemy info when active. Everything on it is
  tappable. `Display › Second screen` toggles it off, or turns it on for other secondary
  displays.
- **Your saves** live in `Android/data/io.github.devberry_m.millennium/files/saves`, which
  most devices expose over USB. Back them up before uninstalling the app.

## The demo sandbox

To try Millennium's features without playing through the opening hours, select **Demo
sandbox** on the first screen or later under `Esc`.

It drops you at the Valhalla Terminal right after winning the Colosseum, with Madam's
invitation waiting. The hero is level 20 alongside level 18 Hiroko, Nekomata, Unicorn,
Dvergr and Jack Frost, with Hannya in the COMP (and room for one more), 50,000 Macca and
6,000 Magnetite. Shops, the Cathedral of Shadows, the bar and the slums are right nearby.

The sandbox starts with the Experimental preset and without any Challenge options. Your
language, controls, menu sounds and accessibility settings stay as they are.

It uses its own folder, `saves/sandbox/`. Your real saves stay untouched, and any
settings you change in the sandbox revert when you choose **Leave sandbox**. **Start
over** resets the sandbox back to its initial save.

## Presets

![The first page with the four presets and the language](images/presets.png)

A preset fills in the settings. It is not tied to a save, and you can change it, or
any single setting, whenever you like.

| Setting | Original | Enhanced | Experimental |
|---|---|---|---|
| Interface | Classic UI (4:3) | Modern UI | Modern UI |
| Message speed | Original | Fast | Fast |
| Area map | Off | Full map and minimap | Full map and minimap |
| Demonic Compendium, descriptions, equipment preview, key hints | Off | On | On |
| Quick healing, auto-sort items | Off | On | On |
| After saving | The game stops | Title screen | Title screen |
| Fusion results | Off | On | On |
| Bug fixes | Off | On | On |
| Enemy info | Off | Off | Known |
| Quest log, auto-walk, faster walking | Off | Off | On |
| Alignment hints | Off | Off | Gauge and answers |
| Damage forecast, negotiation hints | Off | Off | Off |
| All sliders under Rules | 100% | 100% | 100% |

**Custom** starts from Enhanced, or from what you have now, and opens the settings.

Presets leave these alone: language, controller layout, second screen, HD sprites and
everything under [Challenge](CHALLENGE-MODE.md) and Accessibility.

## Settings

![The settings, with a small picture of the running game beside them](images/settings.png)

Press `Esc` or click the right stick to open settings. A live preview of the running game
sits beside the menu so you can see changes immediately. Any setting that does not apply
to the current interface is grayed out with a short explanation, and modified options are
marked when they differ from your preset.

`Q` and `E` (or the shoulder buttons) switch between the nine tabs: Display, Comfort, Intel,
Challenge, Rules, Achievements, Controls, Accessibility and Language. **Restart game** returns to the title
screen and asks for a second press so you don't lose unsaved progress by accident.

## Controls

You can change every key and button while you play, see [below](#changing-keys-and-buttons).
The tables list the defaults. The game's own buttons:

| Super Famicom | Keyboard |
|---|---|
| D-pad | Arrow keys |
| A, B | `X`, `Z` |
| X, Y | `S`, `A` |
| L, R | `C`, `V` |
| Start, Select | `Enter`, right `Shift` |

Millennium's own keys:

| Action | Keyboard | Controller | |
|---|---|---|---|
| Settings | `Esc` | Guide, or press the right stick | |
| Database | `B` | Right trigger | Modern UI |
| Map | `N` | Left trigger (Modern UI) | In the Classic UI, the map lies over the scene |
| Next and previous page | `E`, `Q` | R, L | In the settings, the database and on the pages of **Status** |
| Show or hide the small map | `M` | | |
| Heal the party | `D` | Press the left stick | Modern UI, while walking |
| Go on walking | `G` | | After auto-walk was stopped |
| Japanese or English | `T` | | |
| Show or hide the status bar | `H` | | Classic UI |
| 1.5x, 2x or 3x speed while held | Your choice | Your choice | See below |
| 1.5x, 2x or 3x speed on and off | Your choice | Your choice | See below |
| Screenshot | `I` or `Print Screen` | Select + L | Goes to `captures/` |
| Start and stop a video | `O` | Select + left stick | Goes to `captures/`, needs ffmpeg |

With **Controller layout** on *A confirms*, A or Cross confirms, B or Circle cancels and Y
or Triangle opens the menu while you walk. *Super Famicom* puts the buttons where
they were on the old controller.

From the framework:

| Action | Keyboard | Controller |
|---|---|---|
| Save a state, load a state | `Shift+F1` to `F10`, `F1` to `F10` | |
| Save states with pictures | `F11` | Select + R |
| Go back up to six seconds | `F12` | Select + right stick |
| Fast-forward | Hold `Tab` | |
| Fullscreen | `Alt+Enter` | |
| Window size | `Ctrl+Up`, `Ctrl+Down` | |
| Pause, frames per second, reset | `P`, `F`, `Ctrl+R` | |

### Changing keys and buttons

![The Controls tab in the settings, with a key and a controller button for every action](images/controls.png)

Open the settings and go to **Controls**. Every action has one key and one controller
button, from the game's own buttons to save states.

1. Choose the action, then *Keyboard* or *Controller* with Left and Right.
2. Press `Enter` (or the button that confirms), then the key or button you want. You can
   also click it with the mouse.

- **Combinations**: hold `Ctrl`, `Alt` or `Shift` and press a key, or hold Select and press
  a button, such as Select + right trigger. The game's own buttons take single keys and
  buttons only.
- **Already in use**: the two actions swap, and the settings tell you what changed.
- **Removing**: press `Delete`, or the game's X button on a controller (Y or Triangle by
  default).
- **Starting over**: **Reset to defaults** at the top restores all keys, all buttons and the
  controller layout. It asks first.
- **Always available**: *Settings* always keeps a key and a button. The arrow keys, `Enter`
  and `Esc` always work in menus, and the Guide button always opens the settings.

Changed keys and buttons have a gold mark, and hints on the screen show your own choice.
Presets never change your controls.

### Playing faster

Give **1.5x**, **2x** or **3x** speed a key or button in the settings, under **Controls**.
*Hold* lasts as long as you hold it. *Toggle* switches it on and off, and another speed
takes over directly. The screen shows the speed while it is on. Music and sounds keep their
tempo and pitch, and the settings, the database and the map are not affected.

### Your save file

Your Terminal saves are written to `saves/save.srm` when you close the game. The file from before stays
next to it as `save.srm.bak` and only changes when there is something new to save.

If the save cannot be read when the game starts, Millennium tells you and goes on with the backup.
Nothing is written until you save again, and then the file that could not be read is kept as
`save.srm.unread`. If there is no save but a backup, Millennium tells you that too and leaves the backup alone.

To go back to the backup, close the game, move `save.srm` somewhere else and rename `save.srm.bak` to
`save.srm`.

If you close the game right after confirming a save at a Terminal, Millennium finishes
that save first. It makes no save state during those few frames and refuses older states
captured partway through a Terminal write.
