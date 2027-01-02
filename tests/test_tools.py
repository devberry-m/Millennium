"""Tests for the ROM tools. All input is synthetic."""
import io
import re
import subprocess
import sys
import tempfile
import unittest
import unittest.mock
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import build_android  # noqa: E402
import find_routines  # noqa: E402
import fix_stack_guard  # noqa: E402
import verify_rom  # noqa: E402
import windows_rebuild  # noqa: E402


class VerifyRom(unittest.TestCase):
    def test_strips_only_a_copier_header(self):
        body = bytes(range(256)) * 128
        self.assertEqual(verify_rom.strip_copier_header(b"\0" * 512 + body), (body, True))
        self.assertEqual(verify_rom.strip_copier_header(body), (body, False))

    def test_checksum_mirrors_the_tail(self):
        image = b"\1" * 0x100000 + b"\2" * 0x80000
        self.assertEqual(verify_rom.header_checksum(image),
                         (0x100000 + 2 * 2 * 0x80000) & 0xFFFF)

    def test_rejects_patched_title(self):
        image = bytearray(verify_rom.ROM_SIZE)
        image[0x7FC0:0x7FD5] = b"SHIN MEGAMI TENSEI   "
        self.assertIn("fan-patched", verify_rom.problems(bytes(image))[0])

    def test_rejects_short_image(self):
        self.assertTrue(verify_rom.problems(b"\0" * 1024))

    def test_reads_single_rom_zip(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "a.zip"
            with zipfile.ZipFile(path, "w") as archive:
                archive.writestr("readme.txt", "x")
                archive.writestr("__MACOSX/._game.sfc", b"appledouble")
                archive.writestr("._game.sfc", b"appledouble2")
                archive.writestr("game.sfc", b"rom")
            self.assertEqual(verify_rom.read_image(path), b"rom")

    def test_refuses_to_write_inside_the_repository(self):
        with self.assertRaises(SystemExit), unittest.mock.patch("sys.stderr", io.StringIO()):
            verify_rom.main(["x.sfc", "-o", str(ROOT / "roms" / "x.sfc")])

    def test_refuses_same_input_and_output_including_links(self):
        with tempfile.TemporaryDirectory() as folder:
            base = Path(folder)
            archive_path = base / "bundle.zip"
            with zipfile.ZipFile(archive_path, "w") as archive:
                archive.writestr("notes.txt", "keep me")
                archive.writestr("game.sfc", b"rom")
            original = archive_path.read_bytes()
            symlink_path = base / "sym.zip"
            symlink_path.symlink_to(archive_path)
            hardlink_path = base / "hard.zip"
            hardlink_path.hardlink_to(archive_path)
            for target in (archive_path, symlink_path, hardlink_path):
                with self.assertRaises(SystemExit), unittest.mock.patch("sys.stderr", io.StringIO()):
                    verify_rom.main([str(archive_path), "-o", str(target)])
                self.assertEqual(archive_path.read_bytes(), original)

    def test_write_atomic_replaces_target_without_mutating_hardlinked_peer(self):
        with tempfile.TemporaryDirectory() as folder:
            base = Path(folder)
            out = base / "out.sfc"
            peer = base / "peer.sfc"
            out.write_bytes(b"old")
            peer.hardlink_to(out)
            verify_rom.write_atomic(out, b"new")
            self.assertEqual(out.read_bytes(), b"new")
            self.assertEqual(peer.read_bytes(), b"old")


class FindRoutines(unittest.TestCase):
    """A made-up program: a jump table whose targets return in different ways."""
    CODE = {
        0x8000: "C2 30"         # REP #$30
                "08"            # PHP
                "A9 14 80 48"   # LDA #$8014 / PHA: targets return to $8015
                "BD 20 80"      # LDA $8020,X
                "85 E0"         # STA $E0
                "6C E0 00",     # JMP ($00E0)
        0x8015: "E2 20 28 60",  # SEP #$20 / PLP / RTS
        0x8020: "30 80 40 80",  # the table; $8024 starts another one
        0x8024: "50 80 50 80",
        0x8030: "BD 24 80"      # LDA $8024,X
                "22 E9 82 00"   # JSL to the yield routine
                "E2 30 60",     # SEP #$30 / RTS
        0x8040: "68 E2 30 28 60",  # PLA / SEP #$30 / PLP / RTS: returns for the caller
    }

    def setUp(self):
        rom = bytearray(0x8000)
        for addr, code in self.CODE.items():
            code = bytes.fromhex(code)
            rom[addr - 0x8000:addr - 0x8000 + len(code)] = code
        self.rom = find_routines.Rom(bytes(rom))
        roots = unittest.mock.patch.object(find_routines, "find_roots", lambda rom: [(0x8000, (1, 1))])
        with roots, unittest.mock.patch.object(find_routines, "LOOP_TABLES", {}):
            self.found = find_routines.analyse(self.rom)

    def test_table_ends_where_other_data_starts(self):
        self.assertEqual(self.found.tables[0x800C], (0x8020, [0x8030, 0x8040]))
        self.assertEqual(self.found.returns[0x800C], 0x8015)

    def test_widths_survive_a_yield_and_an_early_return(self):
        self.assertEqual(self.found.exits[(0x8030, (0, 0))], {(1, 1)})
        self.assertEqual(self.found.exits[(0x8040, (0, 0))], {find_routines.CALLERS})
        self.assertEqual(self.found.exits[(0x8000, (1, 1))], {(0, 0)})

    def test_operand_size_follows_the_widths(self):
        self.assertEqual(self.rom.decode(0x8003, 0, 0).next, 0x8006)
        self.assertEqual(self.rom.decode(0x8003, 1, 0).next, 0x8005)
        self.assertIsNone(self.rom.decode(0x8003, None, 0))

    def test_the_address_that_per_pushes_is_no_branch(self):
        rom = find_routines.Rom(bytes.fromhex("62 27 00") + bytes(0x7FFD))
        self.assertIsNone(rom.decode(0x8000, 0, 0).target)


class FixStackGuard(unittest.TestCase):
    def test_long_return_has_the_lower_limit(self):
        guard = f"    if ({fix_stack_guard.GUARD}) return;\n"
        text = (f"  L_8000_M1X1:\n{guard}  L_8001_M1X1:\n{guard}"
                f"    /* {fix_stack_guard.LONG_RETURN} */\n")
        first, second = fix_stack_guard.widen(text).split("  L_8001_M1X1:")
        self.assertIn("0x1FFEu", first)
        self.assertIn("0x1FFDu", second)

    def test_separates_function_prologues_and_protects_jsl_entry_frames(self):
        guard = f"    if ({fix_stack_guard.GUARD}) return;\n"
        text = (
            f"RecompReturn fn_prev(CpuState *cpu) {{\n{guard}  L_8000_M1X1:\n    return;\n}}\n"
            f"RecompReturn fn_jsl(CpuState *cpu) {{\n    /* _entry_s + 3u */\n{guard}  L_8010_M1X1:\n{guard}}}\n"
        )
        widened = fix_stack_guard.widen(text)
        prev_fn, jsl_fn = widened.split("RecompReturn fn_jsl")
        self.assertIn("0x1FFEu", prev_fn)
        prologue, body = jsl_fn.split("  L_8010_M1X1:")
        self.assertIn("0x1FFDu", prologue)
        self.assertIn("0x1FFEu", body)


class AndroidAssets(unittest.TestCase):
    def test_unpacked_source(self):
        with tempfile.TemporaryDirectory() as folder:
            repo = Path(folder)
            asset = repo / 'fonts/sub/font'
            asset.parent.mkdir(parents=True)
            asset.touch()
            with unittest.mock.patch('subprocess.check_output', side_effect=AssertionError('unexpected git call')):
                self.assertEqual(build_android.tracked('fonts', repo), [asset])

    def test_checkout_ignores_untracked_files(self):
        with tempfile.TemporaryDirectory() as folder:
            repo = Path(folder)
            (repo / 'fonts').mkdir()
            asset = repo / 'fonts/font'
            asset.touch()
            (repo / 'fonts/extra').touch()
            subprocess.run(['git', 'init', '-q', folder], check=True)
            subprocess.run(['git', '-C', folder, 'add', 'fonts/font'], check=True)
            self.assertEqual(build_android.tracked('fonts', repo), [asset])


class AndroidNotices(unittest.TestCase):
    @unittest.skipUnless((build_android.ROOT / 'snesrecomp').is_dir(), 'needs tools/fetch_framework.py')
    def test_holds_the_notices_of_the_linked_code(self):
        files = build_android.notices()
        for name in ('snesrecomp/THIRD_PARTY_ATTRIBUTION.md', 'recomp-ui/src/third_party/imgui/LICENSE.txt',
                     'snesrecomp/external/shared-cores/recomp-audio-core/LICENSE',
                     'snesrecomp/external/shared-cores/recomp-persistence-core/LICENSES/RETRO-RUNTIME-MIT.txt'):
            self.assertIn(f'licenses/{name}', files)

    def test_stops_if_a_notice_is_missing(self):
        with tempfile.TemporaryDirectory() as folder, self.assertRaises(SystemExit):
            build_android.notices(Path(folder))


class AndroidVersionCode(unittest.TestCase):
    def test_grows_from_beta_to_release(self):
        order = ["0.0.1", "0.1.0-beta.1", "0.1.0-beta.12", "0.1.0-rc.1", "0.1.0-rc.2", "0.1.0", "0.1.1", "0.10.0"]
        codes = [build_android.version_code(v) for v in order]
        self.assertEqual(codes, sorted(set(codes)))

    def test_every_stage_has_its_own(self):
        stages = ["dev", *(f"{stage}{n}" for stage, most in (("alpha", 19), ("beta", 31), ("rc", 48)) for n in range(1, most + 1))]
        codes = [build_android.version_code(v) for v in ("0.0.9", *(f"0.1.0-{s}" for s in stages), "0.1.0", "0.1.1-dev")]
        self.assertEqual(codes, sorted(set(codes)))
        self.assertEqual(build_android.version_code("0.1.6"), 100699)

    def test_refuses_what_it_cannot_order(self):
        for version in ("0.1.0-beta", "0.1.0-beta32", "0.1.0-rc0", "0.1.0-rc49", "0.1.0-dev2", "0.1.0-test", "0.1", "0.1000.0"):
            with self.assertRaises(SystemExit, msg=version):
                build_android.version_code(version)


class CheckTranslationFont(unittest.TestCase):
    def test_measures_the_letters_of_the_message_box(self):
        import check_translation

        rom, packed = bytearray(0x165000), b"\xFF\xFF" * 16 + b"\x7F\xFF"  # empty tiles, then the end
        start = check_translation.Script.offset(0x2CC815)
        rom[start:start + len(packed)] = packed
        font = check_translation.Lettering(bytes(rom))
        self.assertGreater(font.width_of["m"], font.width_of["i"])
        self.assertEqual(font.lines("one|two"), 2)


class WindowsRebuild(unittest.TestCase):
    """The second half of the setup on Windows, with a stand-in for CMake."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name) / "Millennium"
        self.build = self.root / "build"
        self.build.mkdir(parents=True)
        self.calls = []
        self.fails = None  # the step that does

    def configured_for(self, root, build):
        (self.build / "CMakeCache.txt").write_text(
            f"# This is the CMakeCache file.\n# For build in directory: {build}\n"
            f"CMAKE_HOME_DIRECTORY:INTERNAL={root}\n", encoding="utf-8")
        for name in ("build.ninja", "cmake_install.cmake"):
            (self.build / name).touch()

    def run_step(self, command):
        step = "build" if "--build" in command else "configure"
        self.calls.append(step)
        if step == self.fails:
            return False
        if step == "configure":
            self.configured_for(self.root, self.build)
        return True

    def rebuild(self):
        out = windows_rebuild.Output(io.StringIO())
        out.run = self.run_step
        with unittest.mock.patch("builtins.print"):
            return windows_rebuild.rebuild(self.root, self.build, "cmake", "millennium", out)

    def test_configures_once(self):
        self.assertTrue(self.rebuild())
        self.assertTrue(self.rebuild())
        self.assertEqual(self.calls, ["configure", "build", "build"])

    def test_configures_again_after_a_move(self):
        self.configured_for("C:/Old/Millennium", "c:/Old/Millennium/build")
        self.assertTrue(self.rebuild())
        self.assertEqual(self.calls, ["configure", "build"])

    def test_configures_again_after_a_half_finished_one(self):
        self.configured_for(self.root, self.build)
        (self.build / "build.ninja").unlink()
        self.assertTrue(self.rebuild())
        self.assertEqual(self.calls, ["configure", "build"])

    def test_a_failed_step_is_the_last(self):
        self.fails = "configure"
        self.assertFalse(self.rebuild())
        self.assertEqual(self.calls, ["configure"])
        self.fails = "build"
        self.assertFalse(self.rebuild())
        self.assertEqual(self.calls, ["configure", "configure", "build"])

    def test_reports_what_a_program_said_before_it_failed(self):
        log = io.StringIO()
        out = windows_rebuild.Output(log)
        says = "print('-- Test - Failed'); print('a.c:1: error: no'); raise SystemExit(-7)"
        with unittest.mock.patch("builtins.print"):
            self.assertFalse(out.run([sys.executable, "-c", says]))
            self.assertFalse(out.run([str(self.root / "missing")]))
        self.assertEqual(out.errors[0], "a.c:1: error: no")
        self.assertIn("missing", out.errors[1])
        self.assertIn("-- Test - Failed", log.getvalue())

    def test_takes_the_compiler_of_the_pack(self):
        pack = self.root / "toolchain"
        sdl = pack / "deps" / "lib" / "cmake" / "SDL3"
        sdl.mkdir(parents=True)
        (sdl / "SDL3Config.cmake").touch()
        found = {"PATH": "before", "PYTHONHOME": "other", "CC": "other"}
        windows_rebuild.use_pack(pack, found)
        self.assertEqual(found["PATH"].split(windows_rebuild.os.pathsep),
                         [str(pack / "bin"), str(pack / "python"), "before"])
        self.assertEqual(found["CC"], str(pack / "bin" / "clang.exe"))
        self.assertEqual(found["RC"], str(pack / "bin" / "llvm-windres.exe"))
        self.assertEqual(found["SDL3_DIR"], str(sdl))
        self.assertNotIn("PYTHONHOME", found)
        self.assertNotIn("ZLIB_ROOT", found)  # this pack has none

    def test_reconfigures_when_source_revisions_change(self):
        (self.root / "SOURCE_REVISIONS").write_text("rev-1\n", encoding="utf-8")
        self.assertTrue(self.rebuild())
        self.assertEqual((self.build / "compiled_revisions.txt").read_text(encoding="utf-8"), "rev-1\n")
        self.assertTrue(self.rebuild())
        (self.root / "SOURCE_REVISIONS").write_text("rev-2\n", encoding="utf-8")
        self.assertTrue(self.rebuild())
        self.assertEqual(self.calls, ["configure", "build", "build", "configure", "build"])
        self.assertEqual((self.build / "compiled_revisions.txt").read_text(encoding="utf-8"), "rev-2\n")

    def test_files_from_the_future_are_pulled_back(self):
        early, late, built = self.root / "a.c", self.root / "b.c", self.build / "c.o"
        for path, stamp in ((early, 1000), (late, 4e9), (built, 4e9)):
            path.touch()
            windows_rebuild.os.utime(path, (stamp, stamp))
        windows_rebuild.pull_back_future_files(self.root, self.build)
        self.assertEqual(early.stat().st_mtime, 1000)
        self.assertLess(late.stat().st_mtime, 4e9)
        self.assertEqual(built.stat().st_mtime, 4e9)


class ReleaseWorkflow(unittest.TestCase):
    def test_steps_have_their_inputs(self):
        """The scripts stop at a variable that is not set, so each IN_ name needs its line under env."""
        root = Path(__file__).resolve().parents[1]
        text = (root / ".github/workflows/release.yml").read_text(encoding="utf-8")
        used = 0
        for job in re.split(r"(?m)^  (?=[a-z_]+:$)", text[text.index("\njobs:"):]):
            head, *steps = re.split(r"(?m)^      - ", job)
            for step in steps:
                for name in set(re.findall(r"\$\{(IN_[A-Z_]+)", step)):
                    used += 1
                    with self.subTest(step=step.splitlines()[0], name=name):
                        self.assertRegex(head + step, rf"(?m)^ +{name}: \$\{{\{{")
        self.assertGreater(used, 0)


class SyncWikiTest(unittest.TestCase):
    def test_infers_ssh_scheme_and_refuses_private_commit_email(self):
        sys.path.insert(0, str(ROOT / "scripts"))
        import sync_wiki

        self.assertEqual(
            sync_wiki.infer_repo_web_url("ssh://git" + "@github.com/owner/repo.git"),
            "https://github.com/owner/repo",
        )
        with tempfile.TemporaryDirectory() as folder:
            repo = Path(folder)
            subprocess.run(["git", "-C", str(repo), "init", "-q"], check=True)
            subprocess.run(["git", "-C", str(repo), "config", "--local", "user.name", "Dev"], check=True)
            subprocess.run(["git", "-C", str(repo), "config", "--local", "user.email", "dev" + "@example.invalid"], check=True)
            with self.assertRaises(RuntimeError):
                sync_wiki._wiki_commit_identity(repo)
            noreply = "1+dev" + "@users.noreply.github.com"
            subprocess.run(
                ["git", "-C", str(repo), "config", "--local", "user.email", noreply],
                check=True,
            )
            self.assertEqual(sync_wiki._wiki_commit_identity(repo), ("Dev", noreply))


if __name__ == "__main__":
    unittest.main()
