import contextlib
import io
import os
import shutil
import subprocess
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import lakekit
from lakekit import (DAY, HOUR, MARKER, MINUTE, NOW, action, build_id, command_end, day_of, job, lake, lake_builds, lake_files, log_name)

BUCK2 = os.environ.get("BUCK2_PROGRAM", "")
RULES = """
def _run(ctx):
    out = ctx.actions.declare_output("out.txt")
    ctx.actions.run(cmd_args("/bin/sh", "-c", ctx.attrs.script, "sh", out.as_output()), category = "make_text", local_only = True)
    return [DefaultInfo(default_output = out)]

run = rule(impl = _run, attrs = {"script": attrs.string()})

def _machines(ctx):
    here = ExecutionPlatformInfo(
        label = ctx.label.raw_target(),
        configuration = ConfigurationInfo(constraints = {}, values = {}),
        executor_config = CommandExecutorConfig(local_enabled = True, remote_enabled = False),
    )
    return [DefaultInfo(), ExecutionPlatformRegistrationInfo(platforms = [here])]

machines = rule(impl = _machines, attrs = {})
"""
TARGETS = """
load(":rules.bzl", "machines", "run")
machines(name = "machines")
run(name = "one", script = "echo %s; echo one > $1")
run(name = "two", script = "echo two > $1")
run(name = "bad", script = "echo %s; echo %s >&2; exit 7")
""" % (MARKER, MARKER, MARKER)
PROJECT = {
    ".buckroot": "",
    ".buckconfig": "[cells]\nroot = .\nprelude = prelude\n[build]\nexecution_platforms = root//app:machines\n[buildfile]\nname = BUCK\n",
    "prelude/prelude.bzl": "", "prelude/.buckconfig": "[buildfile]\nname = BUCK\n",
    "app/rules.bzl": RULES, "app/BUCK": TARGETS,
}


class Case(lakekit.Home):
    def setUp(self):
        super().setUp()
        self.jobs()
        self.program()
        self.use("HOME/buck2")

    def use(self, program, *lines):
        """The words of the configuration for this program; the folder with the builds has a space in its name."""
        (self.home / "builds" / "with space").mkdir(parents=True, exist_ok=True)
        self.configure("buck2 '%s' '%s' '%s'" % (program, "HOME/builds/out", "HOME/builds/with space"), *lines)

    def do_copy(self):
        self.assertEqual(self.run_lake("copy"), lake.DONE, self.err)

    def copy_and_import(self):
        self.do_copy()
        self.do_import()

    def all_but_raw(self):
        return b"".join(path.read_bytes() for path in self.lake.rglob("*") if path.is_file() and "raw" not in path.parts)


    def stopped_at_each_step(self, command, files):
        """Kills a run on the lake as it is at each step in turn, and runs it again: the files are those of a run without a stop."""
        self.lake.rename(self.home / "old")
        shutil.copytree(self.home / "old", self.lake)
        old = self.files(files)
        self.assertEqual(self.run_lake(command), lake.DONE)
        new = self.files(files)
        self.assertNotEqual(new, old)
        for left in range(1000):
            shutil.rmtree(self.lake)
            shutil.copytree(self.home / "old", self.lake)
            done = subprocess.run([sys.executable, "-I", "-B", lakekit.__file__, str(NOW), str(left),
                                   str(self.home / "lake.conf"), command], stdout=subprocess.DEVNULL, check=False)
            for name, data in self.files(files).items():
                self.assertIn(data, (old.get(name), new[name]), (left, name))
            if done.returncode == 0:
                break
            self.assertEqual(done.returncode, -9, left)
            self.assertEqual(self.run_lake(command), lake.DONE)
            self.assertEqual(self.files(files), new, left)
            self.assertEqual([name for name in self.raw() if not lake_builds.LOG.fullmatch(name)], [])
        self.assertGreater(left, 8)
        return new


class RealBuild(Case):
    def setUp(self):
        super().setUp()
        if not BUCK2:
            self.skipTest("set BUCK2_PROGRAM to the program buck2")
        self.project = self.home / "builds" / "with space" / "project"
        for name, text in PROJECT.items():
            (self.project / name).parent.mkdir(parents=True, exist_ok=True)
            (self.project / name).write_text(text, encoding="ascii")
        self.addCleanup(self.buck2, "kill")
        self.use(BUCK2)

    def buck2(self, *words):
        return subprocess.run([BUCK2, *words], cwd=self.project, capture_output=True, text=True, timeout=60, check=False)

    def test_the_tables_say_what_the_summary_says(self):
        done = self.buck2("build", "//app:one", "//app:two")
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertNotEqual(self.buck2("build", "//app:two", "//app:bad").returncode, 0)
        write = lake_files.write_parquet

        def write_plain(connection, query, path):
            write(connection, query, path)
            connection.execute("COPY (FROM read_parquet('%s')) TO '%s' (FORMAT parquet, COMPRESSION uncompressed)" % (path, path))
        lake_files.write_parquet = write_plain
        self.addCleanup(setattr, lake_files, "write_parquet", write)
        for _ in range(100):  # Buck2 writes a log on after its command has ended
            self.do_copy()
            if len(self.raw()) == 2:
                break
            lake.time.sleep(0.1)
        self.assertEqual(len(self.raw()), 2, self.out + self.err)
        self.do_import(now=lake.time.time_ns() // 1000000)
        builds = self.ask("SELECT build, command, success, actions, failed_actions, printf('%.1fs', duration_us / 1000000) FROM builds "
                          "ORDER BY time")
        self.assertEqual([build[1:5] for build in builds], [("build", "True", "2", "0"), ("build", "False", "1", "1")])
        for build, _, _, actions, _, duration in builds:
            done = self.buck2("log", "summary", str(next(self.project.glob("buck-out/v2/log/*_%s_*" % build))))
            self.assertEqual((done.returncode, bool(done.stdout)), (0, True), done.stderr)
            summary = done.stdout
            counts = [int(line.split()[-1]) for line in summary.splitlines() if line.endswith("actions") or " actions: " in line]
            self.assertEqual((len(counts), sum(counts)), (4, int(actions)), summary)
            self.assertIn("- Duration: %s\n" % duration, summary)
        self.assertEqual(self.ask("SELECT target, category, kind, exit, memory FROM actions ORDER BY target"), [
            ("root//app:bad", "make_text", "local", "7", ""), ("root//app:one", "make_text", "local", "0", ""),
            ("root//app:two", "make_text", "local", "0", "")])
        found = self.all_but_raw()
        self.assertIn(b"root//app:bad", found)
        self.assertNotIn(MARKER.encode(), found)
        self.assertNotIn(b"/bin/sh", found)


class Copy(Case):
    def test_an_unfinished_log_waits(self):
        lines = [action(NOW, said='{"SpanEnd":{"data":{"Command":{}}}}'), action(NOW, "Command")]
        self.log(NOW, 1, *lines)
        self.log(NOW, 2, "cut-off\n", command_end(NOW))
        copier = lake_builds.Copier(str(self.lake), str(self.home / "buck2"), [str(self.home / "builds")], 90)
        self.assertEqual((copier.look(NOW), len(copier.waiting), self.raw(), self.shows()), (0, 2, [], 2))
        self.assertEqual((copier.look(NOW), len(copier.waiting), self.raw(), self.shows()), (0, 2, [], 2))
        path = self.log(NOW, 1, *lines, command_end(NOW))
        self.assertEqual((copier.look(NOW), len(copier.waiting), self.raw(), self.shows()), (1, 1, [log_name(NOW, 1)], 3))
        self.assertEqual((self.lake / "raw" / "2023-11" / path.name).read_bytes(), path.read_bytes())
        self.assertEqual((copier.look(NOW), self.shows()), (0, 3))

    def test_a_log_that_vanishes_leaves_no_file(self):
        self.log(NOW, 1, command_end(NOW))
        self.log(NOW, 2, command_end(NOW), folder="out/other")
        real = lake_builds.size_of

        def size_of(path):
            size = real(path)
            if build_id(1) in path:
                shutil.rmtree(self.home / "builds" / "out" / "v2")
            return size
        lake_builds.size_of = size_of
        self.addCleanup(setattr, lake_builds, "size_of", real)
        self.do_copy()
        self.assertEqual((self.raw(), self.err), ([log_name(NOW, 2)], ""))

    def test_an_unfinished_log_is_copied_again_after_a_program_that_failed(self):
        good = (self.home / "buck2").read_text(encoding="ascii")
        for number, failing in enumerate(("echo 'no such program' >&2; exit 1", "kill -9 $$"), 1):
            with self.subTest(failing):
                (self.home / "buck2").write_text("#!/bin/sh\n%s\n" % failing, encoding="ascii")
                self.log(NOW, number, action(NOW, "a"))
                self.assertEqual(self.run_lake("copy"), lake.PROGRAM)
                self.assertIn("cannot read 1 of these copies", self.err)
                (self.home / "buck2").write_text(good, encoding="ascii")
                self.do_import()
                self.assertIn("builds: 0 logs read, 0 files written, 1 logs cannot be read", self.out)
                self.log(NOW, number, action(NOW, "a"), action(NOW, "b"))
                self.do_copy()
                self.assertEqual(self.out, "0 logs copied, 1 unfinished, 0 passed over\n")
                path = self.log(NOW, number, action(NOW, "a"), action(NOW, "b"), command_end(NOW))
                self.do_copy()
                self.assertEqual(self.out, "1 logs copied, 0 unfinished, 0 passed over\n")
                self.assertEqual((self.lake / "raw" / "2023-11" / path.name).read_bytes(), path.read_bytes())
                self.do_import()
                self.assertEqual(self.ask("SELECT actions FROM builds WHERE build = '%s'" % build_id(number)), [("2",)])
                shows = self.shows()
                self.do_copy()
                self.assertEqual((self.out, self.shows()), ("0 logs copied, 0 unfinished, 0 passed over\n", shows))

    def test_a_smaller_log_of_the_same_build_does_not_replace_the_copy(self):
        whole = self.log(NOW, 1, action(NOW), command_end(NOW))
        self.do_copy()
        self.log(NOW, 1, command_end(NOW), folder="with space/v2")
        whole.unlink()
        self.do_copy()
        self.assertEqual(self.out, "0 logs copied, 0 unfinished, 0 passed over\n")
        self.do_import()
        self.assertEqual(self.ask("SELECT actions FROM builds"), [("1",)])

    def test_a_log_that_may_not_be_read_is_passed_over(self):
        closed = self.log(NOW - HOUR, 1, command_end(NOW))
        closed.chmod(0)
        self.log(NOW, 2, command_end(NOW))
        self.assertEqual(self.run_lake("copy"), lake.SOURCE)
        self.assertEqual((self.out, self.raw()), ("1 logs copied, 0 unfinished, 1 passed over\n", [log_name(NOW, 2)]))
        closed.chmod(0o600)
        self.do_copy()
        self.assertEqual(self.raw(), [log_name(NOW - HOUR, 1), log_name(NOW, 2)])

    def test_only_errors_of_the_source_are_passed_over(self):
        self.log(NOW, 1, command_end(NOW))
        self.log(NOW, 2, command_end(NOW))
        failing = []

        class Broken(io.BytesIO):
            def read(self, *_):
                raise OSError(5, "Input/output error")

            def write(self, _):
                raise OSError(28, "No space left on device")

        def open_broken(path, mode="r", **more):
            return Broken() if mode == failing[0] and (mode == "wb" or build_id(1) in path) else open(path, mode, **more)
        lake_builds.open = open_broken
        self.addCleanup(delattr, lake_builds, "open")
        failing[:] = ["rb"]
        self.assertEqual(self.run_lake("copy"), lake.SOURCE)
        self.assertEqual((self.out, self.raw()), ("1 logs copied, 0 unfinished, 1 passed over\n", [log_name(NOW, 2)]))
        failing[:] = ["wb"]
        with self.assertRaisesRegex(OSError, "No space left"):
            self.run_lake("copy")

    def test_a_stop_at_any_step_of_a_copy_is_repaired(self):
        self.log(NOW - DAY, 1, command_end(NOW))
        self.do_copy()
        self.log(NOW - HOUR, 2, command_end(NOW))
        self.log(NOW - MINUTE, 3, action(NOW))
        self.log(NOW, 4, "damaged")
        self.assertEqual(len(self.stopped_at_each_step("copy", "raw/*/*")), 3)

    def test_the_same_build_in_two_folders_is_one_build(self):
        self.log(NOW, 1, action(NOW), command_end(NOW))
        self.log(NOW, 1, action(NOW), command_end(NOW), folder="with space/v2")
        self.do_copy()
        self.assertEqual((self.raw(), self.out), ([log_name(NOW, 1)], "1 logs copied, 0 unfinished, 0 passed over\n"))
        self.do_import()
        self.assertEqual(self.ask("SELECT count(*) FROM builds"), [("1",)])

    def test_logs_are_found_at_most_six_levels_deep_and_behind_no_link(self):
        end = command_end(NOW)
        self.log(NOW, 1, end, folder="out/b/c/d/e/f")
        self.log(NOW, 2, end, folder="out/h/c/d/e/f/g")
        self.log(NOW, 6, end, folder="out/b/c/d/e/f/below")
        self.log(NOW, 3, end, folder="elsewhere")
        (self.home / "builds" / "out" / "link").symlink_to(self.home / "builds" / "elsewhere")
        (self.home / "builds" / "out" / "w").mkdir()
        (self.home / "builds" / "out" / "w" / "log").symlink_to(self.home / "builds" / "elsewhere" / "log")
        path = self.log(NOW, 4, end, folder="out/v2")
        (path.parent / log_name(NOW, 5)).symlink_to(self.home / "lake.conf")
        (path.parent / "20231114-120000_build_x_events.pb.zst").write_text(end, encoding="ascii")
        self.do_copy()
        self.assertEqual(self.raw(), [log_name(NOW, 1), log_name(NOW, 4)])

    def test_it_looks_again_and_again(self):
        waits = []

        def sleep(seconds):
            waits.append(seconds)
            self.log(int(lake.time.time()) * 1000, len(waits), command_end(NOW))
            if len(waits) == 3:
                raise KeyboardInterrupt
        self.log(int(lake.time.time()) * 1000, 9, command_end(NOW)).chmod(0)
        real = lake.time.sleep
        lake.time.sleep = sleep
        self.addCleanup(setattr, lake.time, "sleep", real)
        with contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(lake.main([str(self.home / "lake.conf"), "copy", "--every", "60"]), lake.DONE)
        self.assertEqual(out.getvalue().splitlines(), ["%d logs copied, 0 unfinished, 1 passed over" % copied for copied in (0, 1, 1)])
        self.assertEqual((waits, len(self.raw())), ([60, 60, 60], 2))

    def test_it_needs_no_duckdb(self):
        self.log(int(lake.time.time()) * 1000, 1, command_end(NOW))
        done = subprocess.run([os.path.realpath(sys.executable), "-I", "-S", "-B", lake.__file__, str(self.home / "lake.conf"), "copy"],
                              capture_output=True, text=True, env={"LAKE_UV": "/bin/false", "PATH": "/usr/bin:/bin"}, check=False)
        self.assertEqual((done.returncode, done.stdout), (0, "1 logs copied, 0 unfinished, 0 passed over\n"), done.stderr)


class Import(Case):
    def test_an_action_has_its_columns(self):
        self.log(NOW, 1, action(NOW, "a", failed=True, exit_code=3, memory=4096, said=MARKER), action(NOW + 5, "b", kind=4),
                 action(NOW + 6, "c", kind=77), command_end(NOW + 1000, False), command="test")
        self.use("HOME/buck2", "machine desk")
        self.copy_and_import()
        self.assertEqual(self.ask("FROM builds"), [
            ("desk", "", "", "2023-11-14 11:59:59", build_id(1), "2000000", "test", "False", "3", "1")])
        self.assertEqual(self.ask("FROM actions ORDER BY target"), [
            ("desk", "", "", "2023-11-14 11:59:59", build_id(1), "1000000", "300", "c_compile", "root//lib:a", "local", "3", "10", "4096"),
            ("desk", "", "", "2023-11-14 11:59:59.005000", build_id(1), "1000000", "300", "c_compile", "root//lib:b", "simple", "", "10",
             ""),
            ("desk", "", "", "2023-11-14 11:59:59.006000", build_id(1), "1000000", "300", "c_compile", "root//lib:c", "number_77", "", "10",
             "")])

    def test_success_is_what_the_log_says(self):
        ends = [command_end(NOW, True), command_end(NOW, False), command_end(NOW, None), command_end(NOW, True).split("\n")[0] + "\n",
                command_end(NOW, None, result={"error": {"message": MARKER}}),
                command_end(NOW, True, result={"test_response": {"executor_exit_code": 32}}),
                command_end(NOW, True, result={"test_response": {"executor_exit_code": 0}})]
        for number, end in enumerate(ends):
            self.log(NOW, number, end)
        self.copy_and_import()
        self.assertEqual([success for success, in self.ask("SELECT success FROM builds ORDER BY build")],
                         ["True", "False", "True", "", "False", "False", "True"])

    def test_a_damaged_log_is_counted_and_read_again_only_by_another_program(self):
        self.log(NOW, 1, "damaged", action(NOW), command_end(NOW))
        self.log(NOW, 2, action(NOW), "{no json\n", *[action(NOW)] * 1000, command_end(NOW))
        self.log(NOW, 3, action(NOW), command_end(NOW))
        self.log(NOW, 4, '{"stops":1}\n', action(NOW), command_end(NOW))
        self.copy_and_import()
        self.assertIn("builds: 1 logs read, 2 files written, 3 logs cannot be read", self.out)
        self.assertEqual(self.ask("SELECT build FROM builds"), [(build_id(3),)])
        self.assertEqual(self.ask("SELECT build FROM actions"), [(build_id(3),)])
        self.assertEqual(len(self.raw()), 4)
        shows = self.shows()
        self.do_import()
        self.assertIn("builds: 0 logs read, 0 files written, 3 logs cannot be read", self.out)
        self.assertEqual(self.shows(), shows)
        self.program(version="two", damaged="nothing")
        self.do_import()
        self.assertEqual(self.shows(), shows + 3)
        self.assertNotIn(MARKER.encode(), self.all_but_raw())

    def test_a_later_build_of_a_day_joins_its_files(self):
        midnight = NOW // DAY * DAY
        self.log(midnight - 1000, 1, action(midnight - 500, "a"), action(midnight + 5000, "b"), command_end(midnight + 6000, seconds=7))
        self.copy_and_import()
        self.log(midnight + HOUR, 2, action(midnight + HOUR, "c"), command_end(midnight + HOUR))
        self.copy_and_import()
        self.assertIn("1 logs read, 2 files written", self.out)
        self.assertEqual(self.ask("SELECT target, strftime(time, '%d') FROM actions ORDER BY target"), [
            ("root//lib:a", "13"), ("root//lib:b", "14"), ("root//lib:c", "14")])
        self.assertEqual(self.ask("SELECT build, strftime(time, '%d') FROM builds ORDER BY build"), [
            (build_id(1), "13"), (build_id(2), "14")])

    def test_a_damaged_table_is_named_and_stays(self):
        self.log(NOW, 1, command_end(NOW))
        self.copy_and_import()
        path = self.lake / "builds" / "2023-11" / "builds-20231114.parquet"
        path.write_bytes(b"no parquet")
        self.log(NOW, 2, command_end(NOW))
        self.do_copy()
        self.assertEqual(self.run_lake("import"), lake.PROGRAM)
        self.assertIn("builds-20231114.parquet", self.err)
        self.assertEqual(path.read_bytes(), b"no parquet")

    def test_what_is_missing_is_said(self):
        self.jobs(job("buck2 build //a"), job("make"), job("buck2 test //a", asked=NOW - HOUR + 1000))
        self.log(NOW, 1, command_end(NOW))
        self.log(NOW - 20 * DAY, 2, command_end(NOW - 20 * DAY))
        self.copy_and_import()
        self.assertIn("the last 14 days: 2 jobs that name buck2, 1 builds with a log\n", self.out)
        self.assertEqual(self.ask("SELECT count(*) FROM builds"), [("2",)])

    def test_a_stop_at_any_step_of_an_import_is_repaired(self):
        midnight = NOW // DAY * DAY
        self.log(midnight - 1000, 1, action(midnight - 500, "a"), action(midnight + 5000, "b"), command_end(midnight + 6000, seconds=7))
        self.copy_and_import()
        self.log(midnight - HOUR, 2, action(midnight - HOUR, "c"), action(midnight + HOUR, "d"), command_end(midnight - HOUR))
        self.log(midnight + HOUR, 4, "damaged")
        self.do_copy()
        self.assertEqual(len(self.stopped_at_each_step("import", "*/*/*.parquet")), 3)


class Room(Case):
    def test_a_link_in_raw_is_not_followed(self):
        old, new = NOW - 91 * DAY, NOW - 89 * DAY
        month, outside = self.lake / "raw" / "2023-08", self.home / "outside"
        self.lake.mkdir(mode=0o700)
        month.mkdir(parents=True)
        (outside / "2023-07").mkdir(parents=True)
        (self.lake / "raw" / "notes").mkdir()
        stay = [outside / log_name(old, 1), outside / "2023-07" / log_name(old, 2), month / log_name(new, 3),
                month / (log_name(old, 4) + "x"), month / log_name(old, 5).replace("_build_", "__"), self.lake / "raw" / log_name(old, 6),
                self.lake / "raw" / "notes" / log_name(old, 10)]
        go = [month / log_name(old, 7), month / log_name(old - DAY, 8, "test")]
        for path in stay + go:
            path.write_text(command_end(NOW), encoding="ascii")
        links = [month / log_name(old, 9), self.lake / "raw" / "2023-07"]
        links[0].symlink_to(stay[0])
        links[1].symlink_to(outside / "2023-07")
        before = sorted(self.lake.rglob("*"))
        self.assertEqual(self.run_lake("import", "--dry"), lake.DONE)
        self.assertEqual(sorted(self.out.splitlines()), sorted("would remove " + str(path.relative_to(self.lake)) for path in go))
        self.assertEqual(sorted(self.lake.rglob("*")), before)
        self.do_import()
        self.assertEqual([path for path in go if path.exists()], [])
        self.assertEqual([path for path in stay + links if not path.exists()], [])

    def test_the_configuration_says_how_long_a_copy_stays(self):
        self.log(NOW - 4 * DAY, 1, command_end(NOW - 4 * DAY))
        self.log(NOW - 6 * DAY, 2, command_end(NOW - 6 * DAY))
        self.do_copy()
        self.use("HOME/buck2", "raw-days 5")
        self.do_import()
        self.assertEqual(self.raw(), [log_name(NOW - 4 * DAY, 1)])
        copier = lake_builds.Copier(str(self.lake), str(self.home / "buck2"), [str(self.home / "builds")], 5)
        self.assertEqual(copier.look(NOW), 0)

    def test_above_the_limit_nothing_is_added_and_every_table_stays(self):
        self.log(NOW, 1, action(NOW), command_end(NOW))
        self.use("HOME/buck2", "most 1")
        self.copy_and_import()
        before = self.files()
        self.assertEqual(len(before), 2)
        self.log(NOW, 2, command_end(NOW))
        self.jobs(job("make"))
        with open(self.lake / "raw" / "large", "wb") as large:
            large.truncate(10**9)
        for command in ("copy", "import"):
            self.assertEqual(self.run_lake(command), lake_files.FULL)
            self.assertIn("holds 1 GB or more", self.err)
            self.assertEqual(self.files(), before)
            self.assertEqual(self.raw(), [log_name(NOW, 1), "large"])

    def test_only_one_copy_works_and_an_import_may_work_beside_it(self):
        with lake_files.open_lake(str(self.lake), "copy.lock"):
            self.assertEqual(self.run_lake("copy"), lake_files.BUSY)
            self.do_import()


if __name__ == "__main__":
    unittest.main()
