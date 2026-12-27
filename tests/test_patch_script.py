"""Tests for the reader of the other English script, on a small made-up game and patch."""
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import check_patch  # noqa: E402


class PatchScript(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.folder.cleanup)
        cls.program = check_patch.build(Path(cls.folder.name), "-g", "-fsanitize=address,undefined",
                                        "-fno-sanitize-recover=all")
        if not cls.program:
            raise unittest.SkipTest("no C compiler, or no framework in snesrecomp/")

    def run_program(self, *arguments):
        return subprocess.run([self.program, *map(str, arguments)], capture_output=True, text=True, timeout=60)

    def test_reads_a_made_up_patch(self):
        done = self.run_program("made-up")
        self.assertEqual((done.returncode, done.stdout), (0, "0 failures\n"), done.stdout + done.stderr)

    def refused(self, patch: bytes) -> str:
        folder = Path(self.folder.name)
        (folder / "rom").write_bytes(b"\0" * 0x200000)
        (folder / "patch").write_bytes(patch)
        done = self.run_program("count", folder / "rom", folder / "patch")
        self.assertEqual((done.returncode, done.stdout), (2, ""), done.stderr)
        return done.stderr

    def test_refuses_other_files(self):
        patch = b"PATCH\0\0\0\0\1aEOF"
        self.assertIn("not the one needed", self.refused(patch))
        self.assertIn("unpack the RAR first", self.refused(b"Rar!\x1a\x07\0" + bytes(20)))
        self.assertIn("not found", self.refused(b""))
        archive = Path(self.folder.name) / "a.zip"
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as z:
            z.writestr("readme.txt", "x" * 1000)
            z.writestr("other.ips", patch)
        whole = archive.read_bytes()
        self.assertIn("not the one needed", self.refused(whole))
        for size in range(1, len(whole), 7):  # cut short anywhere
            self.assertIn("not the one needed", self.refused(whole[:size]))


if __name__ == "__main__":
    unittest.main()
