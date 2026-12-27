# Translations

`en/` holds Millennium's built-in English script, translated from the Japanese by an AI
and not yet proofread by a bilingual editor. Each line is a key, a space and the English:

| File | Key |
|---|---|
| `names.txt` | `table.index`: demons, races, items, spells, places and menu choices. `text.address`: other names |
| `descriptions.txt` | What items and skills do, a sentence each. Its first lines explain the keys |
| `journal.txt` | The quests, which are Millennium's own and not in the game. The file explains itself at its top |
| `table0.txt` to `table6.txt` | `message.piece`: a piece of dialogue. Tables 4 and 5 are talks with demons, 6 is battle |

A piece is the text between two waits for a button. In the English:

- `|` starts a new line. Other lines wrap by themselves.
- `{hero}`, `{item}`, `{number}` and the like stand for what the game writes
  there. Keep the ones the Japanese has; they may change places.
- The box holds four lines of 188 pixels, about 30 letters each.
  `tools/check_translation.py` lists the pieces that do not fit.
- A name may have a shorter form after a `|`, for narrow columns.

To change a line you saw in the game, search for its English and edit it. The
file is read when the game starts.

To see the Japanese beside the keys, run `python3 tools/extract_script.py`. It
writes to `~/.cache/millennium/script`. That text is the game's: do not add it
here, and do not copy from another translation. Names and tone are in
`glossary.md`.
