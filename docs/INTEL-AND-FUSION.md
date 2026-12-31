# Hints and fusion

[Overview](FEATURES.md) · [Getting started](GETTING-STARTED.md) · [Interface and maps](WIDESCREEN-AND-MAPS.md) · **Hints and fusion** · [Challenge](CHALLENGE-MODE.md) · [Language](TRANSLATIONS.md) · [Bug fixes, comfort and accessibility](GAMEPLAY-AND-ACCESSIBILITY.md)

The original game keeps most of its numbers hidden. Each intel feature has its own toggle
under `Esc › Intel`, and all of them can be turned off. They require the Modern UI.

Most options support a **Known** mode. A demon counts as known once you have defeated or
recruited it. Millennium stores this in unused bytes of your save file, so your saves stay
compatible with the original game.

## Enemy info

`Off` (Original, Enhanced) · `Known` (Experimental) · `All`

![A battle with a card about the enemy](images/known.png)

Shows a card with the enemy's level, race, alignment, HP and affinities (weaknesses,
resistances, drains and reflects). `All` displays this for every enemy, including bosses.
Active status ailments appear below HP. Whenever buffs, debuffs or barriers are active on
either side, another card summarizes them (percent modifiers, walls, mirrors and fog).
When fighting two enemy groups or browsing a submenu, resistances are tucked away to save
space.

## Damage forecast

`Off` (all presets) · `Known` · `All`

![A spell is chosen, and the card says what it would do](images/spell.png)

Highlight a sword, gun, spell, skill or item to see expected damage, hit chance, secondary
effects and predicted knockouts. It also flags weaknesses, resistances, reflects, drains,
immunities and active barriers. When two enemy groups are present, both are shown. Your
current [difficulty](CHALLENGE-MODE.md#difficulty) is factored in.

These numbers come directly from the game's own code running the attack repeatedly on a
sandboxed copy of RAM. Its RNG is separate from the real battle, so you see true odds
without spoiling or altering the actual roll.

## Negotiation hints

`Off` (all presets) · `Can join` · `Known demons` · `All demons`

![An answer to a demon, with a note that says where it leads](images/talk.png)

| Setting | What you see |
|---|---|
| **Can join** | Whether this race can be recruited and the recommended level (below it they rarely join) |
| **Known demons** | For known demons, also where each response leads and the chance to recruit on a good answer |
| **All demons** | The same for every demon |

As with damage forecasts, the game's own code simulates each response ahead on a copy of
RAM. That takes a fraction of a second, so hints may pop in shortly after the prompt. In a
[Nuzlocke run](CHALLENGE-MODE.md#nuzlocke-run), the hint also flags when you have already
recruited in the current area.

## Fusion

`Off` · `On` (Enhanced, Experimental) · `Full details`

![Choosing the second demon: the result of each choice, and a page about the chosen one](images/fuse.png)

In the original game, you only see the result after confirming. Here the Cathedral of
Shadows uses the full window and lists the resulting demon beside every choice. While
picking the first demon, the right pane previews every compatible partner. On the final
pick, it shows the result's stats and skills, with a plus sign beside the inherited
ones, plus warnings if your level is too low, you already own that demon or your
alignment conflicts. When RNG determines the outcome, it lists each possible result and
its odds. `On` hides weaknesses until you know the resulting demon; `Full details` shows
them immediately.

![The page with everything the stock can make](images/fusions.png)

The **Fusions** tab in the database lists every 2-demon and 3-demon fusion your current
roster can make, from anywhere. Sword fusions are excluded from that tab.

When fusing swords (with another sword or with a demon), the preview shows the resulting
weapon's stats and stat deltas for everyone who can equip it.

## Alignment hints

`Off` (Original, Enhanced) · `Gauge` · `Gauge and answers` (Experimental) · `Exact amounts`

![A question of the story, with a mark at one answer](images/question.png)

Your alignment determines which demons will join you, what gear you can equip and which
ending you get.

- **Gauge** displays your current alignment and notifies you whenever it shifts.
- **Gauge and answers** also marks dialogue choices that shift toward Law or Chaos.
- **Exact amounts** adds the numeric shift.

Markers account for the full scene triggered by a choice; if a later question in that
scene decides the shift, the note says so.
