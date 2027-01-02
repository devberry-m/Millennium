#!/usr/bin/env bash
# Package a Millennium release: a SETUP PACK.
#
# The zip does not contain the game. It contains a setup program (the host
# built with -DSNESRECOMP_SETUP_HOST=ON, i.e. without recompiled code), the
# recompiler and this source tree. On first run the player picks their own
# ROM and the launcher recompiles and rebuilds locally. No ROM, no src/gen,
# no src/gen.cfg, no recomp/funcs.h ever leaves this tree in a zip -- the framework's packager
# enforces that mechanically.
#
# Usage:
#   scripts/package_release.sh [<build-dir>] [<platform-tag>] [--embed-toolchain]
#
# Both positionals are optional; BUILD_DIR and PLATFORM still work as env vars.
# Defaults: build, and this computer's own, such as linux-x64. --embed-toolchain copies
# the cmake-clang-v1 pack named by RETCOMM_TOOLCHAIN_DIR into the zip so the
# player downloads nothing; for Linux, scripts/slim_toolchain.py first puts
# links in place of the pack's identical files.
#
# Writes: dist/millennium-<VERSION>-<platform-tag>.zip, after checking it with
# scripts/scan_release.py. Set SNESRECOMP_ROM to your ROM to have the zip
# searched for pieces of it as well.
set -euo pipefail

# `set -e` ends the script without a word, so name the command and line.
trap 'echo "::error::$(basename "${BASH_SOURCE[0]}") failed at line ${LINENO}: ${BASH_COMMAND}" >&2' ERR

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
cd "$ROOT"

EXTRA=()
POS=()
for a in "$@"; do
  case "$a" in
    --embed-toolchain|--no-embed-toolchain) EXTRA+=("$a") ;;
    *) POS+=("$a") ;;
  esac
done
BUILD_DIR="${POS[0]:-${BUILD_DIR:-build}}"
PLATFORM="${POS[1]:-${PLATFORM:-}}"
if [ -z "$PLATFORM" ]; then  # the names that the framework's packager knows
  case "$(uname -s)" in Darwin) OS=macos ;; MINGW*|MSYS*|CYGWIN*) OS=windows ;; *) OS=linux ;; esac
  case "$(uname -m)" in arm64|aarch64) ARCH=arm64 ;; *) ARCH=x64 ;; esac
  PLATFORM="$OS-$ARCH"
fi

IMPL="snesrecomp/tools/ci/stage_setup_host.sh"
if [ ! -f "$IMPL" ]; then
  echo "package_release.sh: $IMPL missing — the snesrecomp pin predates setup packs." >&2
  echo "  Fetch the framework: python3 tools/fetch_framework.py" >&2
  exit 1
fi

# stage_setup_host.sh already needs python3, so this does too.
PYTHON=python3
command -v "$PYTHON" >/dev/null 2>&1 && "$PYTHON" -c "" >/dev/null 2>&1 || PYTHON=python

# The packager runs Python inside the staged tree and builds a Rust program.
# Keep both from leaving this machine's folder names in the zip.
export PYTHONDONTWRITEBYTECODE=1
BUILDER_HOME="$HOME"
if command -v cygpath >/dev/null 2>&1; then
  BUILDER_HOME="$(cygpath -w "$HOME")"
  BUILDER_SLASH="${BUILDER_HOME//\\//}"
  export CARGO_ENCODED_RUSTFLAGS="$(printf '%s\x1f%s\x1f%s' \
    "--remap-path-prefix=\\\\?\\$BUILDER_HOME=home" \
    "--remap-path-prefix=$BUILDER_HOME=home" \
    "--remap-path-prefix=$BUILDER_SLASH=home")"
else
  export CARGO_ENCODED_RUSTFLAGS="--remap-path-prefix=$BUILDER_HOME=home"
fi

# Stage a clean view of BUILD_DIR so a reused build folder cannot leak user
# files (such as settings, saves or the mods' state.toml) into the setup
# pack. Tracked files in mods/, translations/ and fonts/ are packed directly from git ls-files by stage_setup_host.sh.
CLEAN_BUILD="dist/.clean-build-$$"
rm -rf "$CLEAN_BUILD"
mkdir -p "$CLEAN_BUILD"
SLIM_TOOLCHAIN="dist/.toolchain-$$"
STAGER="dist/.stage-$$.sh"
BUNDLER="dist/.bundle-$$.sh"
trap 'rm -rf "$CLEAN_BUILD" "$SLIM_TOOLCHAIN" "$STAGER" "$BUNDLER"' EXIT

"$PYTHON" - "$BUILD_DIR" "$CLEAN_BUILD" <<'PY'
import os, shutil, subprocess, sys
from pathlib import Path

build_dir, clean_dir = Path(sys.argv[1]), Path(sys.argv[2])
tracked = set(subprocess.check_output(["git", "ls-files"], text=True).splitlines())
for required in (
    "mods/preloaded/packages/millennium.scripts/1.0.0/manifest.toml",
    "translations/en/names.txt",
    "translations/en/journal.txt",
    "fonts/AtkinsonHyperlegible-Regular.ttf",
    "recomplauncher.json",
    "tools/prepare.py",
):
    if required not in tracked:
        sys.exit(f"package_release.sh: {required} is not tracked in git (stage files first)")

exe = None
for cand in (build_dir / "millennium.exe", build_dir / "Release" / "millennium.exe", build_dir / "millennium"):
    if cand.is_file():
        exe = cand
        break
if exe is None:
    sys.exit(
        f"error: millennium not found under {build_dir} — build the setup host first:\n"
        f"  cmake -S . -B {build_dir} -DCMAKE_BUILD_TYPE=Release -DSNESRECOMP_SETUP_HOST=ON"
    )
exe_dir = exe.parent
shutil.copy2(exe, clean_dir / exe.name)
cache = build_dir / "CMakeCache.txt"
if cache.is_file():
    shutil.copy2(cache, clean_dir / "CMakeCache.txt")

for folder in {exe_dir, build_dir}:
    for item in folder.iterdir():
        if not (item.is_file() or item.is_symlink()):
            continue
        name = item.name.lower()
        if name.endswith((".dll", ".dylib")) or ".so" in name:
            dst = clean_dir / item.name
            if not dst.exists() and not dst.is_symlink():
                shutil.copy2(item, dst, follow_symlinks=False)

sub_env = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
ui_tracked = set(
    subprocess.check_output(
        ["git", "-C", "recomp-ui", "ls-files", "assets/common", "assets/consoles/snes"],
        env=sub_env,
        text=True,
    ).splitlines()
)
allowed_fonts = {
    Path(p).name for p in ui_tracked
    if p.startswith("assets/common/fonts/") and not p.endswith(".md")
}
allowed_imgs = {
    Path(p).name for p in ui_tracked
    if (p.startswith("assets/common/img/") or p.startswith("assets/consoles/snes/img/"))
    and not p.endswith(".md")
} | {"brand_game.tga"}
src_fonts = exe_dir / "assets" / "fonts"
src_imgs = exe_dir / "assets" / "img"
if not src_fonts.is_dir():
    sys.exit(f"error: {src_fonts} missing — rebuild millennium to stage launcher assets")
(clean_dir / "assets" / "fonts").mkdir(parents=True, exist_ok=True)
(clean_dir / "assets" / "img").mkdir(parents=True, exist_ok=True)
for item in sorted(src_fonts.iterdir()):
    if item.is_file() and item.name in allowed_fonts:
        shutil.copy2(item, clean_dir / "assets" / "fonts" / item.name)
if src_imgs.is_dir():
    for item in sorted(src_imgs.iterdir()):
        if item.is_file() and item.name in allowed_imgs:
            shutil.copy2(item, clean_dir / "assets" / "img" / item.name)
src_icons = ROOT_ICONS = Path("assets/icons")
if src_icons.is_dir():
    (clean_dir / "icons").mkdir(parents=True, exist_ok=True)
    for item in sorted(src_icons.iterdir()):
        if item.is_file():
            shutil.copy2(item, clean_dir / "icons" / item.name)
PY

PACK="${RETCOMM_TOOLCHAIN_DIR:-${TOOLCHAIN_DIR:-}}"
if [[ "$PLATFORM" == linux-* && " ${EXTRA[*]+"${EXTRA[*]}"} " == *" --embed-toolchain "* && -d "$PACK/bin" ]]; then
  "$PYTHON" scripts/slim_toolchain.py "$PACK" "$SLIM_TOOLCHAIN"
  EXTRA+=(--toolchain-dir "$ROOT/$SLIM_TOOLCHAIN")
fi

# The framework's packager is run as a corrected copy; the original stays.
# - It finds the framework's source through git submodules. Here the framework
#   has folders with a git of their own, see tools/fetch_framework.py.
# - Its README.txt names one amount of disk space for every game and system.
#   Name what the unpacked pack takes with the finished game in it.
# - Its list of the DLLs that are part of Windows lacks WinHTTP, which the
#   achievements use, so the packager looks for a copy.
"$PYTHON" - "$IMPL" "$STAGER" "$PLATFORM" "$BUNDLER" <<'PY'
import sys
from pathlib import Path

source, target, platform, bundler = sys.argv[1:]


def correct(source, target, changes):
    with open(source, encoding="utf-8") as f:  # git on Windows may have written CRLF, which this reads as LF
        text = f.read()
    for old, new, times in changes:
        if text.count(old) != times:
            sys.exit(f"package_release.sh: {source} has changed, look at this correction again: {old}")
        text = text.replace(old, new)
    with open(target, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


changes = [(
    'SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"',
    'SCRIPT_DIR="${PWD}/snesrecomp/tools/ci"',
    1,
), (
    '"${SCRIPT_DIR}/bundle_runtime_libs.sh"',
    f'"${{PWD}}/{bundler}"',
    2,
), (
    'git -C "${ROOT}" ls-files -z --recurse-submodules \\\n',
    '{ git -C "${ROOT}" ls-files -z; for part in snesrecomp recomp-ui; do\n'
    '  git -C "${ROOT}/${part}" ls-files -z --recurse-submodules \\\n'
    '    | while IFS= read -r -d "" f; do printf "%s/%s\\0" "${part}" "${f}"; done\n'
    'done; } \\\n',
    1,
), (
    '  git -C "${ROOT}" submodule status --recursive | sed \'s/^[ +-]//; s/ (.*//\' \\\n'
    '    | awk \'{print $2"="$1}\'\n',
    '  for part in snesrecomp recomp-ui; do\n'
    '    echo "${part}=$(git -C "${ROOT}/${part}" rev-parse HEAD)"\n'
    '    git -C "${ROOT}/${part}" submodule status --recursive | sed \'s/^[ +-]//; s/ (.*//\' \\\n'
    '      | awk -v part="${part}" \'{print part"/"$2"="$1}\'\n'
    '  done\n',
    1,
)]
changes.append((
    "Requirements: about 2 GB of disk during the build.",
    "Requirements: about 2 GB of disk, with the build tools and the finished game.",
    1,
))
if platform.startswith("linux-"):
    changes.append((
        'linux-*) echo "Linux: glibc 2.35 or newer (Ubuntu 22.04+, SteamOS 3.x)." ;;',
        'linux-*) echo "Linux: glibc 2.35 or newer (Ubuntu 22.04+, SteamOS 3.x)."; '
        'echo "Unpack on a normal Linux drive (not exFAT or FAT): toolchain/ uses links." ;;',
        1,
    ))
correct(source, target, changes)
correct(Path(source).with_name("bundle_runtime_libs.sh"), bundler, [("|WINMM|", "|WINMM|WINHTTP|", 1)])
PY

bash "$STAGER" \
  --build-dir "$CLEAN_BUILD" \
  --artifact "$PLATFORM" \
  --exe-name millennium \
  --zip-prefix millennium \
  --display-name "Millennium" \
  --runtime-dir icons \
  --rom-hint "the stock Japanese cartridge of Shin Megami Tensei II (first release, Rev 1 or Rev 2)" \
  "${EXTRA[@]+"${EXTRA[@]}"}"

# A zip that fails the scan must not be left where it could be uploaded.
ZIP="dist/millennium-${RELEASE_VERSION:-$(tr -d '[:space:]' < VERSION)}-$PLATFORM.zip"
"$PYTHON" scripts/scan_release.py ${SNESRECOMP_ROM:+--rom "$SNESRECOMP_ROM"} "$ZIP" || {
  mv "$ZIP" "$ZIP.rejected"
  exit 1
}
