import fcntl
import os
import pathlib
import subprocess
import sys
import tempfile
import time
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import rows_kit

from rows_kit import checkrows

WRITER = """import pathlib, sys
sys.path.insert(0, sys.argv[1])
import checkrows
folder, day, text, count = pathlib.Path(sys.argv[2]), sys.argv[3], sys.argv[4], int(sys.argv[5])
for _ in range(count):
    checkrows.append(folder, day, text)
"""

SMALL_DISK = """import resource, runpy, signal, sys
signal.signal(signal.SIGXFSZ, signal.SIG_IGN)
resource.setrlimit(resource.RLIMIT_FSIZE, (int(sys.argv[1]),) * 2)
sys.argv = sys.argv[2:]
runpy.run_path(sys.argv[0], run_name="__main__")
"""


class AppendAndReadTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.base = pathlib.Path(folder.name)
        self.days = self.base / "days"
        self.block = rows_kit.sample_block()

    def spawn_writer(self, count):
        return subprocess.Popen(
            [sys.executable, "-I", "-B", "-c", WRITER, str(rows_kit.TOOL_DIR), str(self.days), "2026-01-01", self.block, str(count)],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )

    def test_two_writers_leave_whole_blocks(self):
        writers = [self.spawn_writer(1000) for _ in range(8)]
        try:
            for writer in writers:
                _, err = writer.communicate(timeout=30)
                self.assertEqual(writer.returncode, 0, err)
        finally:
            for writer in writers:
                if writer.poll() is None:
                    writer.kill()
                    writer.wait()
        path = self.days / "2026-01-01.tsv"
        result = rows_kit.run_cli("read", path)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(result.stdout.strip(), f"{path}: 8000 blocks, 8000 checks")

    def test_a_writer_waits_for_the_other(self):
        checkrows.append(self.days, "2026-01-01", self.block)
        path = self.days / "2026-01-01.tsv"
        old_size = path.stat().st_size
        handle = os.open(path, os.O_RDWR)
        writer = None
        try:
            fcntl.flock(handle, fcntl.LOCK_EX)
            writer = self.spawn_writer(1)
            time.sleep(0.5)
            self.assertIsNone(writer.poll())
            self.assertEqual(path.stat().st_size, old_size)
        finally:
            fcntl.flock(handle, fcntl.LOCK_UN)
            os.close(handle)
        _, err = writer.communicate(timeout=10)
        self.assertEqual(writer.returncode, 0, err)
        self.assertEqual(path.stat().st_size, old_size + len(self.block.encode()))

    def test_a_half_block_is_cut_away(self):
        checkrows.append(self.days, "2026-01-01", self.block)
        checkrows.append(self.days, "2026-01-01", self.block)
        path = self.days / "2026-01-01.tsv"
        full = path.read_bytes()
        for cut in range(len(full) + 1):
            path.write_bytes(full[:cut])
            checkrows.append(self.days, "2026-01-01", self.block)
            ok, message = checkrows.read_file(path)
            self.assertTrue(ok, f"cut {cut}: {message}")

    def test_a_day_that_cannot_be_written_ends_with_two(self):
        runs = self.base / "runs"
        runs.write_text("")
        (self.base / "file").write_text("x")
        (self.days / "1970-01-01.tsv").mkdir(parents=True)
        for folder in (self.base / "file", self.base / "file/below", self.days):
            result = rows_kit.run_cli("--root", self.base, "block", runs, "--required", "0", "--time", "1", "--append", folder)
            self.assertEqual((result.returncode, result.stdout), (2, ""), result.stderr)
            self.assertTrue(result.stderr.startswith(f"checkrows: {folder / '1970-01-01.tsv'}: "), result.stderr)

    def test_a_full_disk_leaves_the_file_as_it_was(self):
        checkrows.append(self.days, "1970-01-01", self.block)
        path = self.days / "1970-01-01.tsv"
        old = path.read_bytes()
        runs = self.base / "runs"
        runs.write_text("")
        words = [str(len(old) + 10), str(rows_kit.SCRIPT), "block", str(runs), "--required", "0", "--time", "1", "--append", str(self.days)]
        result = subprocess.run([sys.executable, "-I", "-B", "-c", SMALL_DISK, *words], capture_output=True, text=True, check=False)
        self.assertEqual((result.returncode, path.read_bytes()), (2, old), result.stderr)

    def test_half_a_block_at_the_end_is_named_by_read(self):
        path = self.base / "day.tsv"
        lines = self.block.splitlines(keepends=True)
        path.write_text(checkrows.HEAD + lines[0])
        result = rows_kit.run_cli("read", path)
        self.assertEqual(result.returncode, 1)
        self.assertEqual(result.stdout.strip(), f"{path}:3: the block has no end")

        path.write_text(checkrows.HEAD + self.block[:-1])
        result = rows_kit.run_cli("read", path)
        self.assertEqual(result.returncode, 1)
        self.assertEqual(result.stdout.strip(), f"{path}:4: the line has no end")

        path.write_text("")
        result = rows_kit.run_cli("read", path)
        self.assertEqual(result.returncode, 1)
        self.assertEqual(result.stdout.strip(), f"{path}:1: the file is empty")

    def test_read_names_the_first_bad_line(self):
        path = self.base / "bad.tsv"
        question, check, end = self.block.splitlines(keepends=True)
        cases = [
            ("wrong head\t1\n" + self.block, 1),
            (checkrows.HEAD + question + check + check + end, 4),
            (checkrows.HEAD + question + check.replace("\t0\tgreen\t", "\t0\tred\t") + end, 3),
            (checkrows.HEAD + question + check + end.replace("\tcomplete\n", "\tnot complete\n"), 4),
            (checkrows.HEAD + question + check[:-1] + "\textra\n" + end, 3),
        ]
        for text, line_number in cases:
            path.write_text(text)
            result = rows_kit.run_cli("read", path)
            self.assertEqual(result.returncode, 1, text)
            self.assertTrue(result.stdout.startswith(f"{path}:{line_number}: "), result.stdout)


if __name__ == "__main__":
    unittest.main()
