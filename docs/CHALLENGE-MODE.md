# Challenge: difficulty, Nuzlocke and randomizer

[Overview](FEATURES.md) · [Getting started](GETTING-STARTED.md) · [Interface and maps](WIDESCREEN-AND-MAPS.md) · [Hints and fusion](INTEL-AND-FUSION.md) · **Challenge** · [Language](TRANSLATIONS.md) · [Bug fixes, comfort and accessibility](GAMEPLAY-AND-ACCESSIBILITY.md)

New ways to play for those who know the game well, and an easier one for those who do
not. All of it is off until you turn it on under `Esc › Challenge` or `Esc › Rules`. It
works in the Modern and the Classic UI, and you can combine it as you like. With all of it off, the
game plays as it did in 1994.

![The Challenge page of the settings](images/challenge.png)

- **Challenge** has the bigger changes. Presets never touch them. All but a Nuzlocke run
  can be switched at any time, even in the middle of a battle.
- **Rules** has the sliders for damage, experience, money, encounters and Magnetite, and
  the [bug fixes](GAMEPLAY-AND-ACCESSIBILITY.md#bug-fixes).

## Difficulty

`Easy` · `Normal` · `Hard` · `Merciless`

Hard and Merciless start gently and ramp up from the midgame onward. Neither lowers EXP
or Macca, since cutting rewards only adds grinding. If you want to adjust those too, use
the sliders under **Rules**.

| | Easy | Normal | Hard | Merciless |
|---|---|---|---|---|
| **Damage taken** | 65% | 100% | 115% to 130% | 125% to 140% |
| **Damage dealt** | 130% | 100% | 95% to 85% | 90% to 80% |
| **Regular enemies use smart AI** | Never | Never | 10% to 30% of turns | 15% to 40% of turns |
| **Bosses use smart AI** | Never | Never | Always | Always |
| **Boss stun-lock cooldown** | 0 turns | 0 turns | 1 turn | 2 turns |
| **Extra boss skill** | No | No | No | Yes |
| **Boss double-turn threshold** | No | No | No | Below 25% HP early, 40% late |

Ranges scale from level 1 enemies up to the strongest late-game foes. Boss damage scales
up through the midgame and then eases off, since late-game bosses are already tough. Ten
outlier bosses from simulated testing, including Matador and Indara, hit slightly softer
than the table values.

- **Smart AI:** In 1994, enemies picked attacks and targets at random. Smart AI evaluates
  party weaknesses, resistances, reflects, low-HP targets and raw damage. Better moves are
  weighted higher rather than chosen deterministically, so enemies stay unpredictable and
  never read your inputs.
- **Boss stun-lock cooldown:** In the original game, shock, freeze, sleep and bind can
  lock many bosses out of acting indefinitely. On Hard and Merciless they still cost the
  boss a turn, but it gains brief immunity afterward.
- **Extra boss skill:** Adds a fitting skill from the game's own skill list.
- **Damage forecast** reflects your chosen difficulty.

## Nuzlocke run

The rules that Pokémon players invented for themselves, in a game where demons join by
talking:

1. **One demon in each area.** In every place with a name of its own, and in every part of
   the worlds outdoors, only one demon can join you by talking. After that, others there
   leave instead. Demons from fusion and from the story do not count.
2. **Fallen demons are gone for good**, also from your save files. Those are updated at
   once, so closing the game does not bring a demon back.
3. **People can be revived**, because the story needs them. If you lose a battle, you
   continue from your last save, without the demons you have lost.
4. **No going back.** You cannot rewind or load save states during a run. From the title
   screen you can load a state, but it continues as a standard game, and the save files
   of your run stay as they were. Saving at Terminals works as always.

**To start one,** turn on **Nuzlocke run** before you start a new game, or before its
first battle. Later it cannot be turned on.

**To leave one,** select **Nuzlocke run** in the settings and confirm. The run continues
as a standard game with everything you have, and cannot become a Nuzlocke run again.

In the Modern UI, the bottom line shows whether a demon can still join you in this area.
The save files are marked, and **Negotiation hints** tell you when an area is used. The
**Challenge** page of the settings lists the demons you have lost.

![The bottom line shows that a recruit is available in this area](images/nuzlocke.png)

## Randomizer

Every playthrough gets a seed of its own and keeps it. You can switch both settings off
and on as often as you like, and everything will be in the same place each time.

- **Random items › Chests and drops:** Chests hold other items, and demons drop other
  ones: things to use, incense and gear that suits the level of the demons around. An early
  chest will not hold the best sword of the game.
- **Random items › Chests, drops and shops:** Shops also trade their goods among each
  other. A replacement is of the same kind and costs between half and twice as much.
  Everything that was sold is still sold somewhere, and the common cures stay where they
  are.
- **Random demons:** The demons you meet by chance trade places with others of about their
  level: two levels away at most among the weakest, and up to six later on. All of them can
  still be met somewhere. Bosses and demons of the story stay where they are.

**To share a seed,** look at the help text of one of these settings: it shows yours while
you play. Whoever writes it into `millennium.ini` (`Seed = 12345`, from 1 to 65535) before
starting a new game gets the same items, shops and demons. `Seed = 0` means a new one for
each playthrough.

**What stays safe:** Key items, money in chests, fused swords and what the story needs
stay where they are. Treasures of which there is only one trade places among themselves, so
each is still there exactly once. The shop pages and the Compendium show what is really
there.

## Limits

- **Level cap:** Nobody at the cap gets experience from battles until the story moves on.
  It starts at level 14, stays a little above the next bosses and is gone at Keter Castle.
  The help text tells you the current cap. Nobody loses levels.
- **Battle item limit:** `No limit`, `5 items`, `3 items`, `1 item` or `No items` for the
  whole party in one battle. There is no limit outside of battle.
- **Summon limit:** `Original`, `2 demons`, `1 demon` or `No demons`. Extra demons that are
  already with you stay until you return them.

## Rules

The sliders go from 0 to 200% in steps of 25%. In `millennium.ini` any whole number works.

- **Damage taken** and **Damage dealt** stack with your difficulty setting. At 0%, hits
  still deal at least 1 damage. If Merciless hits a bit too hard, setting Damage taken to
  75% keeps the smarter AI and extra boss skills.
- **Experience** and **Money** scale battle rewards.
- **Encounter rate** scales random encounter frequency. Story battles always trigger, and
  the danger bar still reflects the original encounter rate of the area.
- **Fiends** are five ultra-rare demons found on specific tiles. In 1994 the spawn chance
  was 1 in 256 per visit, and zero at full moon. With "Always appear", one spawns as soon
  as you step on its tile. Save at a Terminal before hunting another, just as in the
  original.
- **Magnetite use** scales how much MAG your active demons consume as you walk.

## Some combinations to try

| For | Turn on |
|---|---|
| A second playthrough | Hard, Random items in chests, drops and shops, Random demons |
| No grinding past the bosses | Merciless, Level cap |
| The lonely summoner | Hard, 1 demon, 3 items |
| Everything at once | Merciless, Nuzlocke run, Random demons, Level cap |
| Just the story | Easy, Encounter rate 50% |
