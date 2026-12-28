#!/usr/bin/env python3
"""interp_tables.py OUT_DIR: the C files a build needs that runs the whole game in the interpreter.

Such a build holds no recompiled code. Its dispatch table is empty, and the hook and operand tables come from
recomp/*.cfg alone: addresses and names of this port's own functions. No ROM is read. The build runs every release of the
ROM, so each place is in the tables as often as it lies somewhere else."""
import dataclasses
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(REPO / 'snesrecomp/recompiler'), str(REPO / 'snesrecomp/recompiler/v2')]
sys.dont_write_bytecode = True
from find_routines import translate  # noqa: E402
from releases import RELEASES, write_built_from  # noqa: E402
from snes65816 import rom_offset  # noqa: E402
from v2.cfg_loader import load_bank_cfg  # noqa: E402
from v2.program_emit import collect_mod_hooks, emit_mod_hook_table, emit_mod_operand_table  # noqa: E402

DISPATCH = '''/* No recompiled code: every routine runs in the interpreter. */
#include "cpu_state.h"

const DispatchEntry g_dispatch_table[] = {{0xFFFFFFFFu, {NULL, NULL, NULL, NULL}, 0}};
const unsigned g_dispatch_table_count = 0u;
const AotResumeEntry g_aot_resume_table[] = {{0xFFFFFFFFu, 0, NULL}};
const unsigned g_aot_resume_count = 0u;
const RamRoutineGuard g_ram_routine_guards[] = {{0xFFFFFFFFu, 0u, 0u}};
const unsigned g_ram_routine_guard_count = 1u;
'''


def places(release):
    """The hooks and operands of recomp/*.cfg, where this release of the ROM has them."""
    banks = {}
    with tempfile.TemporaryDirectory() as folder:
        for path in sorted((REPO / 'recomp').glob('bank*.cfg')):
            bank, copy = int(path.stem[4:], 16), Path(folder) / path.name
            copy.write_text(translate(path.read_text(), bank, release.number))
            banks[bank] = load_bank_cfg(str(copy))
    sites = {rom_offset(bank, getattr(site, 'pc', site) & 0xFFFF)
             for bank, cfg in banks.items() for site in getattr(cfg, 'mod_operand', ())}
    return collect_mod_hooks(banks), sites


def main():
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    found, sites = {}, set()
    for release in RELEASES:
        hooks, operands = places(release)
        sites |= operands
        for hook in hooks:
            other = found.get(hook.offset, hook)
            if other.function != hook.function:
                sys.exit(f'{hook.function} in {release.name} is where another release has {other.function}: '
                         'arming one would arm both')
            targets = tuple(sorted({*other.targets, *hook.targets}))
            found[hook.offset] = dataclasses.replace(hook, targets=targets)
    hooks = [dataclasses.replace(hook, slot=slot) for slot, (_, hook) in enumerate(sorted(found.items()))]
    files = {'dispatch_v2.c': DISPATCH, 'mod_hooks_v2.c': emit_mod_hook_table(hooks),
             'mod_operands_v2.c': emit_mod_operand_table(sorted(sites))}
    for name, text in files.items():
        target = out / name
        if not target.exists() or target.read_text() != text:
            target.write_text(text)
    write_built_from(out, None)
    print(f'{len(hooks)} hooks, {len(sites)} operands')


if __name__ == '__main__':
    main()
