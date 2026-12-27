# Language

[Overview](FEATURES.md) · [Getting started](GETTING-STARTED.md) · [Interface and maps](WIDESCREEN-AND-MAPS.md) · [Hints and fusion](INTEL-AND-FUSION.md) · [Challenge](CHALLENGE-MODE.md) · **Language** · [Bug fixes, comfort and accessibility](GAMEPLAY-AND-ACCESSIBILITY.md)

`Esc › Language`, or press `T` at any time.

| Choice | Where it comes from |
|---|---|
| **Japanese (original)** | Your ROM |
| **English: Aeon Genesis** | The fan translation of 2004, version 1.00, from a patch file that you have |
| **English: A Friendly Irin** | Improvements to that translation, version 1.09 of 2024, from another patch file |
| **English: Millennium (AI)** | `translations/en/`, part of Millennium |

The menu only lists what is there. Without the patch files that is Japanese and
Millennium's own English.

![The Classic UI (4:3) in English](images/fight-english.png)

## How it works

The underlying game always runs in Japanese. Millennium identifies which text is currently
on screen and renders the English overlay on top. Because of that, you can toggle
languages mid-sentence, saves stay identical across languages and text pacing stays true
to the original.

This covers story dialogue, demon negotiation, combat, menus, shops, demon/item/spell/place
names and door signs in the Modern and the Classic UI.

## The fan translations

[Aeon Genesis](http://agtp.romhack.net/) translated the game in 2004: Gideon Zhi led
the project and changed the ROM, Ian Kelley translated. A Friendly Irin improved it in
2024, with terms from the official English versions of the series and shorter names for
items. Millennium does not include their texts. It reads them from the patches that you
have:

| Patch | File | Version |
|---|---|---|
| [Aeon Genesis](https://www.romhacking.net/translations/687/) | `smt2e.ips`, or the zip it came in | 1.00 |
| [A Friendly Irin](https://www.romhacking.net/translations/6712/) | `smt2e_QoL.ips` or `smt2e_QoL-alt.ips`. Unpack the RAR first. | 1.09 |

1. Open **Mods** in the launcher, choose **Other English scripts** and select the
   file. A Friendly Irin's patch needs Aeon Genesis's as well, so select both.
2. Start the game. It now uses this translation, unless you had picked another one.
   `Esc › Language` changes it.

Keep using your Japanese ROM; do not patch it. Millennium applies the patches to a copy
in memory, only to read the text from it. The files stay where they are, so do not move
them. If one cannot be used, `Esc › Language` says why. Other versions are refused.

- **Pages.** Their English often takes more room than the Japanese. It is then divided
  into pages, and a small arrow shows that there is more. Any button turns the page. In
  the few scenes that go on without a button, the pages turn by themselves, quickly;
  the log in the database keeps the text.
- **What is missing.** Ten messages and seven names have no English in Aeon Genesis's
  patch, or five with A Friendly Irin's `smt2e_QoL.ips`. For these you see Millennium's
  own.
- **Only the text.** What A Friendly Irin's patch changes in the menus themselves, such
  as more room for skills, is not taken over. Millennium draws these itself.
- **What stays Millennium's.** The signs over doors, the quests, the hints, the
  settings and everything else that the game itself does not say.

## Who translated Millennium's own

Claude Opus 5.6 translated it directly from the Japanese text in the ROM without using
any other translation. Automated checks verify that every line is present, fits its text
box and preserves the game's names and numbers, but **a bilingual editor has not proofread
it yet**. Expect occasional phrasing or speaker-attribution quirks where Japanese omits
subjects.

Where terms overlap with the first game, Millennium matches
[Pascal](https://github.com/devberry-m/pascal).

## Improving it

Every line lives in a plain text file under `translations/en/`, loaded on startup. Search
for the line you saw in game, edit it and relaunch.
[translations/README.md](../translations/README.md) documents the format and
[translations/glossary.md](../translations/glossary.md) lists naming conventions.

## Limits

- Text baked into graphics stays in Japanese.
- Japanese text may briefly flash for a single frame when a dialog box opens.
- Only the two fan patches listed above are supported.
