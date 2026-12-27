#!/usr/bin/env python3
"""Fetch snesrecomp and recomp-ui at the commits in framework_pins.txt.

    python3 tools/fetch_framework.py

A folder that is at its commit already stays as it is. One at another commit is
moved to the pinned one, unless files in it were changed. A folder without git,
as in a setup pack, is left alone.
"""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCES = {
    'snesrecomp': 'https://github.com/RetroPortingToolKit/snesrecomp',
    'recomp-ui': 'https://github.com/RetroPortingToolKit/recomp-ui',
}
# These come with snesrecomp, as its submodules.
INSIDE = {
    'recomp-net': 'snesrecomp/lib/recomp-net',
    'retcomm-rbengine': 'snesrecomp/lib/retcomm-rbengine',
}


def read_pins(text):
    lines = (line.split('#')[0].strip() for line in text.splitlines())
    return dict(line.split('=', 1) for line in lines if line)


def git(folder, *args):
    subprocess.run(['git', '-C', str(folder), *args], check=True)


def commit_of(folder):
    done = subprocess.run(['git', '-C', str(folder), 'rev-parse', '-q', '--verify', 'HEAD'],
                          capture_output=True, text=True)
    return done.stdout.strip()


def fetch(folder, url, commit):
    if folder.is_dir() and any(folder.iterdir()) and not (folder / '.git').exists():
        print(f'{folder.name}: a folder without git, left as it is')
        return
    if not (folder / '.git').exists():
        subprocess.run(['git', 'init', '-q', str(folder)], check=True)
    if commit_of(folder) != commit:
        git(folder, 'fetch', '-q', '--depth', '1', url, commit)
        git(folder, '-c', 'advice.detachedHead=false', 'checkout', '-q', commit)
    git(folder, 'submodule', 'update', '-q', '--init', '--recursive', '--depth', '1')
    print(f'{folder.name}: {commit}')


def main():
    pins = read_pins((ROOT / 'framework_pins.txt').read_text(encoding='utf-8'))
    try:
        for name, url in SOURCES.items():
            fetch(ROOT / name, url, pins[name])
    except subprocess.CalledProcessError as error:
        sys.exit(f'fetch_framework.py: git ended with {error.returncode}, see its message above')
    for name, path in INSIDE.items():
        if (ROOT / path / '.git').exists() and commit_of(ROOT / path) != pins[name]:
            sys.exit(f'fetch_framework.py: {path} is not at the commit in framework_pins.txt')


if __name__ == '__main__':
    main()
