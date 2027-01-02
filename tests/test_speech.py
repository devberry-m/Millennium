"""A temporarily unavailable Linux speech service should recover without another message."""
import os
import selectors
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(sys.platform.startswith('linux') and shutil.which('cc'), 'Linux with a C compiler')
class Speech(unittest.TestCase):
    def test_first_connection_fails(self):
        with tempfile.TemporaryDirectory() as folder:
            source = ROOT / 'tests/speech.c'
            client = Path(folder) / 'client'
            subprocess.run(['cc', '-DTEST_SERVICE', '-shared', '-fPIC', source,
                            '-o', Path(folder) / 'libspeechd.so.2'], check=True)
            subprocess.run(['cc', '-I', ROOT / 'src', source, ROOT / 'src/ui/speech.c',
                            '-ldl', '-pthread', '-o', client], check=True)
            env = dict(os.environ, LD_LIBRARY_PATH=folder)
            env.pop('MIL_LOG_SPEECH', None)
            with subprocess.Popen([client], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  stderr=subprocess.PIPE, bufsize=0, env=env) as proc:
                try:
                    with selectors.DefaultSelector() as ready:
                        ready.register(proc.stdout, selectors.EVENT_READ)
                        for line in (b'unavailable\n', b'current phrase\n'):
                            self.assertTrue(ready.select(timeout=8), 'speech timed out')
                            self.assertEqual(proc.stdout.readline(), line)
                finally:
                    proc.stdin.close()
                    proc.wait(timeout=5)

    def test_switching_while_the_service_is_slow(self):
        with tempfile.TemporaryDirectory() as folder:
            source, client = ROOT / 'tests/speech.c', Path(folder) / 'client'
            subprocess.run(['cc', '-DTEST_SERVICE', '-shared', '-fPIC', source, '-o', Path(folder) / 'libspeechd.so.2'], check=True)
            built = subprocess.run(['cc', '-g', '-fsanitize=thread', '-I', ROOT / 'src', source, ROOT / 'src/ui/speech.c',
                                    '-ldl', '-pthread', '-o', client], capture_output=True)
            env = dict(os.environ, LD_LIBRARY_PATH=folder)
            env.pop('MIL_LOG_SPEECH', None)
            if built.returncode:
                self.skipTest('no thread sanitizer')
            done = subprocess.run([client, 'switch'], capture_output=True, text=True, env=env, timeout=30)
        if 'unexpected memory mapping' in done.stderr:
            self.skipTest('the thread sanitizer does not run here')
        self.assertEqual(done.returncode, 0, done.stderr)
        said, after = done.stdout.split('off\n')
        self.assertIn('never', said)
        self.assertEqual(after.strip(), '', 'spoken after it was switched off')
