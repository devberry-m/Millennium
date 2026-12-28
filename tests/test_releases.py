"""Tests for recomp/releases.inc, the list of what later releases of the ROM have elsewhere, and for what reads it. Those that
need the ROMs take them from where tools/verify_rom.py puts them, and are left out without."""
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import find_routines  # noqa: E402
import releases  # noqa: E402
import script_text  # noqa: E402
import verify_rom  # noqa: E402

RUNNER = ROOT / "snesrecomp" / "runner" / "src"
LATER = releases.RELEASES[1:]


def rom(release):
    path = verify_rom.CACHE / verify_rom.CACHED[release.number]
    if not path.exists():
        raise unittest.SkipTest(f"no {path}")
    return path.read_bytes()


class TheList(unittest.TestCase):
    def test_has_three_releases(self):
        self.assertEqual([r.number for r in releases.RELEASES], [0, 1, 2])

    def test_rom_identity_is_the_first_release(self):
        text = (ROOT / "rom_identity.txt").read_text(encoding="utf-8")
        said = dict(re.findall(r"^(\w+)\s*=\s*(.*)$", text, re.M))
        first = releases.RELEASES[0]
        self.assertEqual((said["expected_crc32"], said["expected_sha1"], said["expected_sha256"]),
                         (f"{first.crc32:08x}", first.sha1, first.sha256))

    def test_mod_package_is_for_all(self):
        for path in (ROOT / "mods/preloaded/packages").glob("*/*/manifest.toml"):
            found = re.findall(r'^rom_sha256 = "(\w+)"', path.read_text(encoding="utf-8"), re.M)
            self.assertEqual(found, [r.sha256 for r in releases.RELEASES], path)

    def test_keeps_the_order_of_places(self):
        starts = [move[0] for move in releases.MOVES]
        self.assertEqual(starts, sorted(set(starts)))
        for release in LATER:
            for (a, *_), (b, *_) in zip(releases.MOVES, releases.MOVES[1:]):
                if a >> 16 == b >> 16:
                    here, there = releases.moved(a, release.number), releases.moved(b, release.number)
                    self.assertLess(here, there, f"{a:06X} {b:06X}")
                    self.assertEqual(here >> 16, a >> 16)


class InC(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if not compiler or not (RUNNER / "common_rtl.h").exists():
            raise unittest.SkipTest("no C compiler, or no framework in snesrecomp/")
        folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(folder.cleanup)
        cls.program = Path(folder.name) / "releases"
        include = [ROOT / "src", ROOT / "recomp", RUNNER, RUNNER / "snes"]
        subprocess.run([compiler, "-std=gnu11", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                        *(f"-I{i}" for i in include), str(ROOT / "tests/releases.c"), str(ROOT / "src/rom/release.c"),
                        "-o", str(cls.program)], check=True)

    def ask(self, lines):
        done = subprocess.run([self.program], input="\n".join(lines) + "\n", capture_output=True, text=True, timeout=60)
        self.assertEqual((done.returncode, done.stderr), (0, ""))
        return done.stdout.splitlines()

    def test_translates_like_the_tools(self):
        places = sorted({at + by for at, *_ in releases.MOVES for by in (-1, 0, 1, 300)
                         if (at + by) >> 16 == at >> 16 and at + by & 0x8000}
                        | {0x008000, 0x00FFFF, 0x058000, 0x7E1914, 0x0082E9, 0x001914})
        jobs = [(r.number, at) for r in releases.RELEASES for at in places]
        for (number, at), answer in zip(jobs, self.ask([f"{n} {at:X}" for n, at in jobs]), strict=True):
            here, back, _ = (int(word, 16) for word in answer.split())
            self.assertEqual(here, releases.moved(at, number), f"{number} {at:06X}")
            again = releases.moved(back, number)
            self.assertEqual(again, here, f"{number} {at:06X} came back as {back:06X}")

    def test_inserted_code_is_no_place_of_the_first_release(self):
        """It counts as the byte before the next thing that both have."""
        jobs = []
        for (a, *one), (b, *two) in zip(releases.MOVES, releases.MOVES[1:]):
            for release in LATER:
                more = two[release.number] - one[release.number]
                if a >> 16 == b >> 16 and more > 0:
                    jobs.append((release.number, b + two[release.number] - more, b - 1))
        self.assertTrue(jobs)
        for (number, here, first), answer in zip(jobs, self.ask([f"{n} {h:X}" for n, h, _ in jobs]), strict=True):
            self.assertEqual(int(answer.split()[2], 16), first, f"{number} {here:06X}")

    def test_mirrored_banks(self):
        at = releases.MOVES[-1][0]
        answers = self.ask([f"2 {at:X}", f"2 {at | 0x800000:X}"])
        plain, mirror = ([int(word, 16) for word in a.split()] for a in answers)
        self.assertEqual([word | 0x800000 for word in plain], mirror)

    def test_message_in_parts(self):
        self.assertEqual(self.ask(["message 0 21D1", "message 0 21D2", "message 1 21D0", "message 1 21D1", "message 1 21D2",
                                   "message 2 3000"]),
                         ["21D1 1 21D1.0", "21D2 1 21D2.0", "21D0 1 21D0.0", "21D1 3 21D1.0 21D1.1 21D1.2",
                          "21D4 1 21D2.0", "3000 1 3000.0"])


class AgainstTheRoms(unittest.TestCase):
    def test_digests(self):
        for release in releases.RELEASES:
            with self.subTest(release.name):
                image = rom(release)
                self.assertEqual(verify_rom.problems(image), [])
                self.assertEqual(releases.release_of(image), release)

    def test_the_code_is_there(self):
        """Every instruction of the first release, in the banks of the list. A few were rewritten: 1 in 200 may be missing."""
        first = find_routines.Rom(rom(releases.RELEASES[0]))
        listed = {move[0] >> 16 for move in releases.MOVES}
        code = [i for i in find_routines.analyse(first).code.values() if i.addr >> 16 in listed]
        self.assertGreater(len(code), 50000)
        for release in LATER:
            with self.subTest(release.name):
                there = find_routines.Rom(rom(release), release.number)
                missing = [i.addr for i in code if there.read(there.at(i.addr), 1) != i.code]
                self.assertLess(len(missing), len(code) / 200, [f"{at:06X}" for at in missing[:20]])

    def test_event_scripts_start_where_the_list_says(self):
        """Two tables name them all: a place with a direction, then where its script is."""
        taken_first = 0x21F2DF  # the later releases take the item before the talk, with two bytes in front
        def scripts(release, table):
            script = script_text.Script(rom(release))
            at = script.place(table)
            while script.word(at) != 0xFFFF and 0x20 <= script.byte(at + 4) < 0x30:
                yield script.word(at), script.long(at + 2)
                at += 5
        for table in (0x03A352, 0x0394FA):
            first = dict(scripts(releases.RELEASES[0], table))
            self.assertGreater(len(first), 100)
            for release in LATER:
                with self.subTest(release.name, table=f"{table:06X}"):
                    there = dict(scripts(release, table))
                    self.assertLessEqual(there.keys(), first.keys())
                    self.assertLessEqual(len(first) - len(there), 3)  # three places have lost theirs
                    wrong = [f"{first[where]:06X}" for where, at in there.items() if first[where] != taken_first
                             and releases.moved(first[where], release.number) != at]
                    self.assertEqual(wrong, [])

    def test_every_hook_is_at_its_instruction(self):
        first = find_routines.Rom(rom(releases.RELEASES[0]))
        for release in LATER:
            there = find_routines.Rom(rom(release), release.number)
            for path in sorted((ROOT / "recomp").glob("bank*.cfg")):
                bank = int(path.stem[4:], 16)
                for words in map(str.split, path.read_text().splitlines()):
                    for i in find_routines.PLACES.get(words[0], ()) if words else ():
                        at = int(words[i], 16)
                        at = at if len(words[i]) > 4 else bank << 16 | at
                        if at & 0x8000:
                            with self.subTest(release=release.name, place=f"{at:06X}"):
                                self.assertEqual(there.read(there.at(at), 1), first.read(at, 1))


class TheScript(unittest.TestCase):
    def test_is_the_same_by_its_first_numbers(self):
        """Rev 1 only ends one message in another way; the text is the same."""
        first = script_text.Script(rom(releases.RELEASES[0]))
        messages = {m.number: m.codes for m in first.messages()}
        names = dict(script_text.names(first))
        self.assertGreater(len(messages), 5000)
        for release in LATER:
            with self.subTest(release.name):
                script = script_text.Script(rom(release))
                self.assertEqual(dict(script_text.names(script)), names)
                there = {m.number: m.codes for m in script.messages()}
                self.assertEqual(there.keys(), messages.keys())
                other = [f"{n:04X}" for n in messages if script_text.pieces(script_text.Message(n, 0, messages[n]))
                         != script_text.pieces(script_text.Message(n, 0, there[n]))]
                self.assertEqual(other, [])


class Configuration(unittest.TestCase):
    def test_addresses_move_and_the_rest_stays(self):
        number = LATER[0].number
        body = "bank = 29\ntier_down_stubs\n# text 9854\nmod_operand 9854  # why\nfunc Name 9854 entry_mx:1,1\n"
        at = releases.moved(0x299854, number) & 0xFFFF
        self.assertNotEqual(at, 0x9854)
        done = find_routines.translate(body, 0x29, number)
        self.assertEqual([line.split() for line in done.splitlines()],
                         [["bank", "=", "29"], ["tier_down_stubs"], ["#", "text", "9854"],
                          ["mod_operand", f"{at:04x}", "#", "why"], ["func", "Name", f"{at:04x}", "entry_mx:1,1"]])

    def test_refuses_words_it_does_not_know(self):
        with self.assertRaises(ValueError):
            find_routines.translate("new_word 9854\n", 0x29, 1)


if __name__ == "__main__":
    unittest.main()
