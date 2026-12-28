# Preloaded mods

`millennium.scripts` holds no content. It only lets the launcher ask for the files of
the other English scripts, and is on from the start; see
[Language](../../docs/TRANSLATIONS.md).

Other packages go here, disabled by default:

```text
packages/<package-id>/<version>/
  manifest.toml
  ...
```

A manifest's `[[target]]` names this title as `game_id = "millennium-jpn"` with the
ROM's SHA-256, once for each version it is for; they are in `recomp/releases.inc`. `CMakeLists.txt` declares this folder
with `snesrecomp_target_mod_catalog`, and the framework copies `packages/` beside the
executable on every build. `snesrecomp/docs/MOD_PACKAGES.md` explains the format.
