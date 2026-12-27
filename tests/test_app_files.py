"""Tests for what the Android app does with files: where a chosen one goes, and saves that could not be written."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


class AppFiles(unittest.TestCase):
    def test_app_files(self):
        compiler = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if not compiler:
            self.skipTest("no C compiler")
        with tempfile.TemporaryDirectory() as folder:
            program = Path(folder) / "app_files"
            subprocess.run([compiler, "-std=gnu11", "-Wall", "-Wextra", "-g", "-fsanitize=address,undefined",
                            "-fno-sanitize-recover=all", f"-I{ROOT / 'src'}", str(ROOT / "tests/app_files.c"),
                            str(ROOT / "src/ui/app_files.c"), "-o", str(program)], check=True)
            done = subprocess.run([program], capture_output=True, text=True, timeout=60)
        self.assertEqual((done.returncode, done.stdout), (0, "0 failures\n"), done.stdout + done.stderr)


if __name__ == "__main__":
    unittest.main()
