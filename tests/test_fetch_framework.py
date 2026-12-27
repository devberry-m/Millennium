import contextlib
import importlib.util
import io
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('fetch_framework', ROOT / 'tools/fetch_framework.py')
framework = importlib.util.module_from_spec(spec)
spec.loader.exec_module(framework)


def git(folder, *args):
    return subprocess.run(['git', '-C', str(folder), '-c', 'user.name=t', '-c', 'user.email=t',
                           '-c', 'commit.gpgsign=false', *args], check=True, capture_output=True, text=True).stdout.strip()


class FetchFramework(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.source = self.root / 'source'
        self.source.mkdir()
        git(self.source, 'init', '-q')
        self.commits = []
        for text in 'one', 'two':
            (self.source / 'file').write_text(text)
            git(self.source, 'add', 'file')
            git(self.source, 'commit', '-q', '-m', text)
            self.commits.append(git(self.source, 'rev-parse', 'HEAD'))
        self.folder = self.root / 'copy'

    def fetch(self, commit):
        with contextlib.redirect_stdout(io.StringIO()):
            framework.fetch(self.folder, str(self.source), commit)

    def test_every_pin_has_a_source(self):
        pins = framework.read_pins((ROOT / 'framework_pins.txt').read_text())
        self.assertEqual(set(pins), set(framework.SOURCES) | set(framework.INSIDE))
        for commit in pins.values():
            self.assertRegex(commit, r'^[0-9a-f]{40}$')

    def test_new_folder_then_another_commit(self):
        for commit, text in zip(self.commits, ('one', 'two')):
            self.fetch(commit)
            self.assertEqual((self.folder / 'file').read_text(), text)
            self.assertEqual(framework.commit_of(self.folder), commit)

    def test_changed_files_are_not_overwritten(self):
        self.fetch(self.commits[0])
        (self.folder / 'file').write_text('mine')
        with self.assertRaises(subprocess.CalledProcessError):
            self.fetch(self.commits[1])
        self.assertEqual((self.folder / 'file').read_text(), 'mine')

    def test_folder_without_git_stays(self):
        self.folder.mkdir()
        (self.folder / 'file').write_text('packed')
        self.fetch(self.commits[1])
        self.assertEqual([p.name for p in self.folder.iterdir()], ['file'])
        self.assertEqual((self.folder / 'file').read_text(), 'packed')


if __name__ == '__main__':
    unittest.main()
