"""A fusion that could not be worked out must not look like a random one."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RUNNER = ROOT / "snesrecomp/runner/src"


@unittest.skipUnless(shutil.which("cc") and RUNNER.is_dir(), "a C compiler and the framework")
class Fusion(unittest.TestCase):
    def test_no_answer(self):
        with tempfile.TemporaryDirectory() as folder:
            program = Path(folder) / "fusion"
            subprocess.run(["cc", "-std=gnu11", "-O0", f"-I{ROOT / 'src'}",
                            f"-I{RUNNER}", f"-I{RUNNER / 'snes'}", str(ROOT / "tests/fusion.c"), "-o", str(program)], check=True)
            done = subprocess.run([program], capture_output=True, text=True, timeout=60)
        self.assertEqual((done.returncode, done.stdout), (0, ""), done.stderr)


if __name__ == "__main__":
    unittest.main()
