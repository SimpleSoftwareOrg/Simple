import contextlib
import importlib.util
import io
import os
import pathlib
import random
import re
import sys
import tempfile
import time
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[3]
SCRIPT = ROOT / "tools" / "daysums" / "daysums.py"
NAMES_FILE = ROOT / "lib" / "fmt" / "hwline" / "src" / "hwline_names.c"
DAY = "2026-01-20"
BEGIN = 1768863600000
END = 1768950000000
NOW = 1768977000000
MINUTE = 60000
HOUR = 60 * MINUTE
SPRING_BEGIN = 1774738800000
AUTUMN_BEGIN = 1792879200000
MACHINE_LINE = "machine-1\t2026-01-20\t3\tbarn\t0\t1382400\t345600\t172800\t864000\t49152000\t100000000\t\n"
ACCOUNT_LINE = "account-1\t2026-01-20\t7\tnora\t1380\tseven_day\t50000\t150000\t1768874400000\t900000\t1200\t300\t4500\t0\t1\t30000\n"
BASE_VALUES = {
    "cpu_size": 16000,
    "cpu_ours": 4000,
    "cpu_others": 2000,
    "cpu_free": 10000,
    "mem_size": 65536000,
    "mem_free": 16384000,
    "disk0_free_kib": 100000000,
}


def load_daysums():
    spec = importlib.util.spec_from_file_location("daysums", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


daysums = load_daysums()


def format_line(at_ms, span_ms, fold, values):
    fields = [""] * daysums.FIELDS
    fields[0] = str(at_ms)
    fields[1] = str(span_ms)
    fields[2] = fold
    fields[3] = "60"
    fields[4] = "barn"
    fields[daysums.PLACE["whole"]] = "1"
    for name, value in values.items():
        fields[daysums.PLACE[name]] = "" if value is None else str(value)
    return ",".join(fields) + "\n"


def file_name_for(at_ms):
    return time.strftime("hw1m-%Y%m%dT%H%M%S000.csv", time.gmtime(at_ms // 1000))


def write_by_utc_day(folder, entries):
    grouped = {}
    for at_ms, line in entries:
        grouped.setdefault(file_name_for(at_ms), []).append(line)
    for name, lines in grouped.items():
        (folder / name).write_text("".join(lines), encoding="ascii")


def build_entries(begin, first, last, offset=0, override=None, **values):
    merged = BASE_VALUES | values
    entries = []
    for index in range(first, last + 1):
        at_ms = begin + index * MINUTE - 1 + offset
        for fold in ("mean", "min", "max"):
            row = dict(merged)
            if fold == "max":
                row["mem_size"] = 1
                row["mem_free"] = 1
                row["disk0_free_kib"] = 1
            if override is not None:
                override(index, fold, row)
            entries.append((at_ms, format_line(at_ms, MINUTE, fold, row)))
    return entries


def minutes(folder, begin, first, last, override=None, **values):
    write_by_utc_day(folder, build_entries(begin, first, last, override=override, **values))


def answer_row(identifier, at_ms, account="nora", tokens=("1000", "150", "50", "", "200", "100")):
    fields = [identifier, "claude", str(at_ms), "record", account, "sess1", "", "", "claude-sonnet-4-5", *tokens]
    return "\t".join(fields) + "\n"


def limit_row(account, window, at_ms, share):
    return "\t".join([account, "sess1", window, str(at_ms), str(share), "", "0", "history"]) + "\n"


def make_standin(path, record_dir, out_name, out_text, exit_code=0):
    body = (
        "#!/usr/bin/env python3\n"
        "import os, shutil, sys\n"
        f"record = {str(record_dir)!r}\n"
        "os.makedirs(record, exist_ok=True)\n"
        "folder = sys.argv[1]\n"
        "for name in os.listdir(folder):\n"
        "    shutil.copy2(os.path.join(folder, name), os.path.join(record, name))\n"
        "with open(os.path.join(record, 'args.txt'), 'w', encoding='ascii') as stream:\n"
        "    stream.write('\\n'.join(sys.argv[1:]) + '\\n')\n"
        f"with open(os.path.join(folder, {out_name!r}), 'w', encoding='ascii') as stream:\n"
        f"    stream.write({out_text!r})\n"
        f"sys.exit({exit_code})\n"
    )
    path.write_text(body, encoding="ascii")
    path.chmod(0o755)


class DaysumsTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.home = pathlib.Path(temp.name)
        self.machine = self.home / "barn"
        self.machine.mkdir()
        self.state = self.home / "state"
        self.state.mkdir()
        self.programs = self.home / "programs"
        self.programs.mkdir()
        self.seen_report = self.home / "seen_report"
        self.seen_gaps = self.home / "seen_gaps"
        self.goals = self.home / "goals.tsv"
        self.settings = self.home / "settings.toml"

    def write_settings(self, text):
        self.settings.write_text(text, encoding="ascii")

    def machine_settings(self):
        self.write_settings(
            'zone = "Europe/Berlin"\n'
            "[[machine]]\n"
            "number = 3\n"
            'name = "barn"\n'
            f'folder = "{self.machine}"\n'
        )

    def account_settings(self, with_goals=True, send=None):
        lines = [
            'zone = "Europe/Berlin"',
            f'state = "{self.state}"',
            f'programs = "{self.programs}"',
        ]
        if with_goals:
            lines.append(f'goals = "{self.goals}"')
        if send is not None:
            lines.append("send = [" + ", ".join(repr(item) for item in send) + "]")
        lines += ["[[account]]", "number = 7", 'name = "nora"', 'window = "seven_day"']
        self.write_settings("\n".join(lines) + "\n")

    def full_settings(self, send=None):
        self.account_settings(with_goals=True, send=send)
        extra = f'\n[[machine]]\nnumber = 3\nname = "barn"\nfolder = "{self.machine}"\n'
        self.settings.write_text(self.settings.read_text(encoding="ascii") + extra, encoding="ascii")

    def install_standins(self, tokens=None, gaps=None):
        if tokens is None:
            tokens = "account\tnora\t2\t1000\t150\t50\t\t200\t100\t4500\t0\t1\n"
        if gaps is None:
            gaps = "nora\tseven_day\t50000\t30000\t0\tassessed\n"
        make_standin(self.programs / "usage-report", self.seen_report, "tokens.tsv", tokens)
        make_standin(self.programs / "usage-gaps", self.seen_gaps, "gaps.tsv", gaps)

    def prepare_account(self, samples=None, answers=None, goals="account\tgoal_percent\toff_points\nnora\t90\t0\n"):
        if samples is None:
            samples = [
                limit_row("nora", "seven_day", BEGIN - 10 * MINUTE, 100000),
                limit_row("nora", "seven_day", BEGIN + 2 * HOUR, 130000),
                limit_row("nora", "seven_day", BEGIN + 3 * HOUR, 150000),
            ]
        if answers is None:
            answers = [answer_row("a1", BEGIN + 2 * HOUR + 50 * MINUTE)]
        (self.state / "limits.tsv").write_text("".join(samples), encoding="ascii")
        (self.state / "answers.tsv").write_text("".join(answers), encoding="ascii")
        (self.state / "owners.tsv").write_text("sess1\tnora\tpin\n", encoding="ascii")
        self.goals.write_text(goals, encoding="ascii")

    def invoke(self, arguments, now_ms=NOW):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = daysums.main(arguments, now_ms)
        return code, out.getvalue(), err.getvalue()

    def write_script(self, name, body):
        path = self.home / name
        path.write_text("#!/usr/bin/env python3\n" + body, encoding="ascii")
        path.chmod(0o755)
        return path

    def check_broken(self, code, out, err, messages):
        self.assertEqual((code, len(out.splitlines()), len(err.splitlines())), (3, 2, messages))

    def test_a_whole_day_of_a_machine(self):
        self.machine_settings()
        minutes(self.machine, BEGIN, 1, 1440)
        code, out, err = self.invoke([str(self.settings), DAY])
        self.assertEqual((code, out, err), (0, MACHINE_LINE, ""))

    def test_days_with_23_and_25_hours(self):
        self.machine_settings()
        minutes(self.machine, SPRING_BEGIN, 1, 1380)
        code, out, _ = self.invoke([str(self.settings), "2026-03-29"], SPRING_BEGIN + 2 * 86400000)
        self.assertEqual(code, 0)
        self.assertEqual(out.strip().split("\t")[4:9], ["0", "1324800", "331200", "165600", "828000"])
        empty_folder = self.home / "shed"
        empty_folder.mkdir()
        self.machine = empty_folder
        self.machine_settings()
        minutes(self.machine, AUTUMN_BEGIN, 1, 1500)
        code, out, _ = self.invoke([str(self.settings), "2026-10-25"], AUTUMN_BEGIN + 2 * 86400000)
        self.assertEqual(code, 0)
        self.assertEqual(out.strip().split("\t")[4:9], ["0", "1440000", "360000", "180000", "900000"])

    def test_missing_hours_are_said_and_not_filled(self):
        self.machine_settings()
        entries = build_entries(BEGIN, 1, 600) + build_entries(BEGIN, 781, 1440)
        write_by_utc_day(self.machine, entries)
        code, out, _ = self.invoke([str(self.settings), DAY])
        self.assertEqual(code, 0)
        self.assertEqual(out.strip().split("\t")[4:9], ["180", "1209600", "302400", "151200", "756000"])
        for child in self.machine.iterdir():
            child.unlink()
        code, out, _ = self.invoke([str(self.settings), DAY])
        self.assertEqual(code, 0)
        self.assertEqual(out, "machine-1\t2026-01-20\t3\tbarn\t1440\t\t\t\t\t\t\t\n")

    def test_the_sum_of_ours_others_and_free_is_what_it_had(self):
        self.machine_settings()
        rng = random.Random(1)
        entries = []
        for index in range(1, 1441):
            ours = rng.randint(0, 16000)
            others = rng.randint(0, 16000 - ours)
            free = 16000 - ours - others
            span = rng.randint(59000, 60000)
            at_ms = BEGIN + index * MINUTE - 1
            values = BASE_VALUES | {"cpu_ours": ours, "cpu_others": others, "cpu_free": free}
            entries.append((at_ms, format_line(at_ms, span, "mean", values)))
        write_by_utc_day(self.machine, entries)
        code, out, _ = self.invoke([str(self.settings), DAY])
        self.assertEqual(code, 0)
        had, ours, others, free = [int(item) for item in out.strip().split("\t")[5:9]]
        self.assertIn(had - (ours + others + free), (0, 1, 2))

    def test_a_line_with_a_hole_counts_as_missing(self):
        self.machine_settings()

        def hole(index, fold, row):
            if index <= 60 and fold == "mean":
                row["cpu_ours"] = None

        minutes(self.machine, BEGIN, 1, 1440, override=hole)
        code, out, _ = self.invoke([str(self.settings), DAY])
        self.assertEqual(code, 0)
        self.assertEqual(out.strip().split("\t")[4:9], ["60", "1324800", "331200", "165600", "828000"])

    def test_the_ends_of_the_day(self):
        self.machine_settings()
        entries = [(at_ms, format_line(at_ms, 500, "mean", BASE_VALUES)) for at_ms in (BEGIN - 1, BEGIN, END - 1, END)]
        write_by_utc_day(self.machine, entries)
        code, out, _ = self.invoke([str(self.settings), DAY])
        self.assertEqual(code, 0)
        self.assertEqual(out.strip().split("\t")[4:9], ["1439", "16", "4", "2", "10"])

    def test_memory_and_disk_come_from_the_min_lines(self):
        self.machine_settings()

        def drop(index, fold, row):
            if index == 700 and fold == "min":
                row["mem_free"] = 10384000
                row["disk0_free_kib"] = 90000000

        minutes(self.machine, BEGIN, 1, 1440, override=drop)
        code, out, _ = self.invoke([str(self.settings), DAY])
        expected = MACHINE_LINE.replace("49152000", "55152000").replace("100000000", "90000000")
        self.assertEqual((code, out), (0, expected))

    def test_two_meters_do_not_count_twice(self):
        self.machine_settings()
        first = build_entries(BEGIN, 1, 1440)
        second = build_entries(BEGIN, 1, 1440, offset=30000)
        write_by_utc_day(self.machine, first)
        grouped = {}
        for at_ms, line in second:
            grouped.setdefault(file_name_for(at_ms + 1000), []).append(line)
        for name, lines in grouped.items():
            (self.machine / name).write_text("".join(lines), encoding="ascii")
        code, out, _ = self.invoke([str(self.settings), DAY])
        self.assertEqual(code, 0)
        self.assertEqual(out.strip().split("\t")[4:6], ["0", "1382400"])

    def test_broken_lines_are_left_out(self):
        self.machine_settings()
        def neg(index, fold, row):
            if index == 12 and fold == "mean":
                row["cpu_free"] = -1
        entries = build_entries(BEGIN, 1, 1440, override=neg)
        patched, extra = [], None
        for at_ms, line in entries:
            minute = (at_ms + 1 - BEGIN) // MINUTE
            if minute == 10 and ",mean," in line:
                patched.append((at_ms, line[:-3]))
            elif minute == 11 and ",mean," in line:
                patched.append((at_ms, ",".join(line.split(",")[:-1]) + "\n"))
            elif minute == 13 and ",mean," in line:
                extra = line[:20]
            else:
                patched.append((at_ms, line))
        write_by_utc_day(self.machine, patched)
        (self.machine / file_name_for(BEGIN + 13 * MINUTE + 500)).write_text(extra, encoding="ascii")
        self.assertEqual(self.invoke([str(self.settings), DAY])[1].strip().split("\t")[4], "4")

    def test_the_day_of_an_account(self):
        self.account_settings()
        self.install_standins()
        self.prepare_account()
        code, out, err = self.invoke([str(self.settings), DAY])
        self.assertEqual((code, out, err), (0, ACCOUNT_LINE, ""))

    def filtered_inputs(self):
        samples = [
            limit_row("nora", "seven_day", BEGIN - 61 * MINUTE, 90000),
            limit_row("nora", "seven_day", BEGIN - 10 * MINUTE, 100000),
            limit_row("nora", "seven_day", BEGIN + HOUR, ""),
            limit_row("nora", "seven_day", BEGIN + 2 * HOUR, 130000),
            limit_row("nora", "seven_day", BEGIN + 3 * HOUR, 150000),
            limit_row("nora", "seven_day", END, 160000),
            limit_row("nora", "seven_day_other", BEGIN + HOUR, 110000),
        ]
        answers = [
            answer_row("too_early", BEGIN - 71 * MINUTE), answer_row("before_one", BEGIN - 1),
            answer_row("at_begin", BEGIN), answer_row("before_end", END - 1), answer_row("at_end", END),
            "half_line\tclaude\t" + str(BEGIN + HOUR),
        ]
        return samples, answers

    def test_only_the_day_reaches_the_programs(self):
        self.account_settings()
        self.install_standins()
        samples, answers = self.filtered_inputs()
        self.prepare_account(samples=samples, answers=answers)
        before = {path.name: path.read_bytes() for path in sorted(self.state.iterdir())}
        self.assertEqual(self.invoke([str(self.settings), DAY])[0], 0)
        self.assertEqual(before, {path.name: path.read_bytes() for path in sorted(self.state.iterdir())})
        gap_limits = (self.seen_gaps / "limits.tsv").read_text(encoding="ascii").splitlines()
        self.assertEqual([int(row.split("\t")[3]) for row in gap_limits], [BEGIN - 10 * MINUTE, BEGIN + 2 * HOUR, BEGIN + 3 * HOUR])
        gap_answers = (self.seen_gaps / "answers.tsv").read_text(encoding="ascii").splitlines()
        self.assertEqual([row.split("\t")[0] for row in gap_answers], ["before_one", "at_begin", "before_end"])
        self.assertEqual((self.seen_gaps / "args.txt").read_text(encoding="ascii").splitlines()[1], str(END))
        report_answers = (self.seen_report / "answers.tsv").read_text(encoding="ascii").splitlines()
        self.assertEqual([row.split("\t")[0] for row in report_answers], ["at_begin", "before_end"])

    def test_not_known_is_empty(self):
        self.account_settings()
        self.install_standins(tokens="account\tomar\t1\t1\t1\t1\t1\t1\t1\t1\t0\t0\n", gaps="nora\tseven_day\t0\t0\t0\tassessed\n")
        self.prepare_account(samples=[limit_row("nora", "seven_day", BEGIN + HOUR, 120000)])
        code, out, _ = self.invoke([str(self.settings), DAY])
        fields = out[:-1].split("\t")
        self.assertEqual((code, fields[6], fields[7], fields[8], fields[10:16]), (0, "", "120000", str(BEGIN + HOUR), ["0"] * 5 + [""]))
        self.prepare_account(samples=[])
        code, out, _ = self.invoke([str(self.settings), DAY])
        fields = out[:-1].split("\t")
        self.assertEqual((code, fields[6], fields[7], fields[8], fields[15]), (0, "", "", "", ""))
        self.install_standins(tokens="account\tnora\t1\t\t\t\t\t\t\t\t0\t1\n", gaps="nora\tseven_day\t50000\t\t\tnot-assessed\n")
        self.prepare_account()
        code, out, _ = self.invoke([str(self.settings), DAY])
        fields = out[:-1].split("\t")
        self.assertEqual((code, fields[6], fields[10], fields[11], fields[15]), (0, "50000", "", "", ""))

    def test_stretches_without_samples(self):
        self.account_settings()
        self.install_standins()
        full = [limit_row("nora", "seven_day", BEGIN + hour * HOUR, 100000 + hour) for hour in range(24)]
        self.prepare_account(samples=full)
        code, out, _ = self.invoke([str(self.settings), DAY])
        self.assertEqual((code, out.split("\t")[4]), (0, "0"))
        with_hole = [row for hour, row in enumerate(full) if hour not in (5, 6)]
        self.prepare_account(samples=with_hole)
        code, out, _ = self.invoke([str(self.settings), DAY])
        self.assertEqual((code, out.split("\t")[4]), (0, "180"))

    def test_a_lost_source_does_not_hide_the_others(self):
        self.full_settings()
        self.install_standins()
        minutes(self.machine, BEGIN, 1, 1440)
        self.prepare_account()
        (self.state / "limits.tsv").unlink()
        self.check_broken(*self.invoke([str(self.settings), DAY]), 1)
        self.prepare_account(answers=[answer_row("bad", "oops")])
        code, out, err = self.invoke([str(self.settings), DAY])
        self.check_broken(code, out, err, 2)
        self.assertEqual(out.splitlines()[1].split("\t")[10:15], [""] * 5)
        self.prepare_account()
        self.settings.write_text(self.settings.read_text(encoding="ascii").replace(str(self.machine), str(self.home / "gone")), encoding="ascii")
        self.check_broken(*self.invoke([str(self.settings), DAY]), 1)
        self.full_settings()
        self.prepare_account(goals="who\tgoal_percent\toff_points\nnora\t90\t0\n")
        self.check_broken(*self.invoke([str(self.settings), DAY]), 1)

    def test_damaged_limits_are_reported_as_missing(self):
        self.full_settings()
        self.install_standins()
        minutes(self.machine, BEGIN, 1, 1440)
        good = limit_row("nora", "seven_day", BEGIN + HOUR, 100000)
        bad_tables = [
            limit_row("nora", "seven_day", "oops", 100000),
            limit_row("nora", "seven_day", BEGIN + HOUR, "oops"),
            limit_row("nora", "seven_day", "", 100000),
            limit_row("nora", "seven_day", 2**63, 100000),
            limit_row("nora", "seven_day", BEGIN + HOUR, 2**32),
            good.replace("\t\t0\t", "\t\tq\t"),
            good.replace("\t\t0\t", "\toops\t0\t"),
            good.replace("\t\t0\t", f"\t{2**63}\t0\t"),
            good.replace("sess1", "s" * 65),
            limit_row("o" * 33, "seven_day", BEGIN + HOUR, 100000),
            limit_row("nora", "", BEGIN + HOUR, 100000),
            limit_row("nora", "seven_day", BEGIN + 3 * HOUR, 100000) + good,
        ]
        for table in bad_tables:
            self.prepare_account(samples=[table])
            code, out, err = self.invoke([str(self.settings), DAY])
            self.check_broken(code, out, err, 1)
            lines = out.splitlines()
            self.assertEqual(lines[0] + "\n", MACHINE_LINE)
            fields = lines[1].split("\t")
            self.assertEqual((fields[6], fields[7], fields[8], fields[15]), ("", "", "", ""))
            self.assertRegex(err, "limits.tsv is (damaged|not in order)")

    def test_a_table_that_a_program_refuses_is_a_lost_source(self):
        self.full_settings()
        minutes(self.machine, BEGIN, 1, 1440)
        self.prepare_account()
        cases = [("usage-report", 2, "the prices or owners.tsv"), ("usage-report", 3, "answers.tsv"),
                 ("usage-gaps", 2, "owners.tsv or limits.tsv"), ("usage-gaps", 3, "answers.tsv")]
        for name, ended, source in cases:
            with self.subTest(name=name, ended=ended):
                self.install_standins()
                make_standin(self.programs / name, self.home / "seen_other", "other.tsv", "", ended)
                code, out, err = self.invoke([str(self.settings), DAY])
                fields = ACCOUNT_LINE[:-1].split("\t")
                for place in range(10, 15) if name == "usage-report" else (6, 15):
                    fields[place] = ""
                self.assertEqual((code, out), (3, MACHINE_LINE + "\t".join(fields) + "\n"))
                self.assertEqual(err, f"daysums: {name} cannot use {source}\n")

    def test_a_program_that_fails_ends_the_run(self):
        self.full_settings()
        minutes(self.machine, BEGIN, 1, 1440)
        self.prepare_account()
        for name in ("usage-report", "usage-gaps"):
            for ended in (1, 5, 6):
                with self.subTest(name=name, ended=ended):
                    self.install_standins()
                    make_standin(self.programs / name, self.home / "seen_other", "other.tsv", "", ended)
                    self.assertEqual(self.invoke([str(self.settings), DAY]), (6, "", f"daysums: {name} ended with code {ended}\n"))
            (self.programs / name).unlink()
            self.assertEqual(self.invoke([str(self.settings), DAY]), (6, "", f"daysums: {name} did not run to its end\n"))
            self.install_standins()

    def test_twenty_digit_uint64_values(self):
        self.account_settings()
        self.prepare_account()
        tokens = "account\tnora\t1\t100\t0\t0\t0\t0\t0\t10000000000000000000\t18446744073709551615\t10000000000000000000\n"
        gaps = "nora\tseven_day\t50000\t18446744073709551615\t0\tassessed\n"
        self.install_standins(tokens=tokens, gaps=gaps)
        code, out, err = self.invoke([str(self.settings), DAY])
        self.assertEqual((code, err), (0, ""))
        fields = out[:-1].split("\t")
        self.assertEqual(fields[12:16], ["10000000000000000000", "18446744073709551615", "10000000000000000000", "18446744073709551615"])
        with self.assertRaises(ValueError):
            daysums.number("18446744073709551616")

    def test_twice_is_the_same(self):
        self.full_settings()
        self.install_standins()
        minutes(self.machine, BEGIN, 1, 1440)
        self.prepare_account()
        first = self.invoke([str(self.settings), DAY])
        second = self.invoke([str(self.settings), DAY])
        self.assertEqual(first, second)
        self.assertEqual(first[0], 0)

    def test_the_lines_are_handed_over(self):
        self.full_settings()
        self.install_standins()
        minutes(self.machine, BEGIN, 1, 1440)
        self.prepare_account()
        _, expected, _ = self.invoke([str(self.settings), DAY])
        kept = self.home / "kept.txt"
        taker = self.write_script("taker.py", f"import sys\nopen({str(kept)!r}, 'wb').write(sys.stdin.buffer.read())\n")
        self.full_settings(send=[sys.executable, str(taker)])
        code, out, err = self.invoke([str(self.settings), DAY, "--send"])
        self.assertEqual((code, out, err, kept.read_text(encoding="ascii")), (0, "", "", expected))
        failer = self.write_script("failer.py", "import sys\nsys.exit(5)\n")
        self.full_settings(send=[sys.executable, str(failer)])
        self.assertEqual(self.invoke([str(self.settings), DAY, "--send"])[0], 6)
        self.full_settings()
        self.assertEqual(self.invoke([str(self.settings), DAY, "--send"])[0], 2)

    def test_the_day_must_be_over(self):
        self.machine_settings()
        minutes(self.machine, BEGIN, 1, 1440)
        self.assertEqual(self.invoke([str(self.settings), "2026-01-21"], NOW)[0], 4)
        code, out, _ = self.invoke([str(self.settings), "yesterday"], NOW)
        self.assertEqual((code, out), (0, MACHINE_LINE))
        self.assertEqual(self.invoke([str(self.settings), DAY], END)[0], 0)
        self.assertEqual(self.invoke([str(self.settings), DAY], END - 1)[0], 4)

    def test_wrong_words(self):
        self.machine_settings()
        for arguments in ([str(self.settings)], [str(self.settings), "2026-1-2"], [str(self.settings), "2026-02-30"],
                          [str(self.settings), DAY, "--sent"]):
            self.assertEqual(self.invoke(arguments)[0], 1, arguments)
        bad_settings = [
            'zone = "Europe/Berlin"\nextra = 1\n',
            'zone = "Mars/Base"\n',
            'zone = "Europe/Berlin"\n[[machine]]\nnumber = 1\nname = "barn"\nfolder = "a"\n[[machine]]\nnumber = 1\nname = "shed"\nfolder = "b"\n',
            'zone = "Europe/Berlin"\n[[machine]]\nnumber = 0\nname = "barn"\nfolder = "a"\n',
            'zone = "Europe/Berlin"\nstate = "a"\nprograms = "b"\n[[account]]\nnumber = 1\nname = "nora"\nwindow = "five_hour"\n',
            'zone = "Europe/Berlin"\nprograms = "b"\n[[account]]\nnumber = 1\nname = "nora"\nwindow = "seven_day"\n',
        ]
        for text in bad_settings:
            self.write_settings(text)
            self.assertEqual(self.invoke([str(self.settings), DAY])[0], 2, text)

    def test_a_window_outside_of_printable_ascii_is_refused(self):
        self.install_standins()
        self.prepare_account()
        kept = self.home / "kept.txt"
        taker = self.write_script("taker.py", f"import sys\nopen({str(kept)!r}, 'wb').write(sys.stdin.buffer.read())\n")
        self.account_settings(send=[sys.executable, str(taker)])
        good = self.settings.read_text(encoding="ascii")
        message = "daysums: the window of an account is a weekly one, in printable ASCII without a tab\n"
        for window in ("seven_day_\\u00e9", "seven_day_\\tx", "seven_day:\\u001f", "seven_day:\\u007f", "lamp\\u00e9-weekly", "lamp\\t-weekly"):
            with self.subTest(window=window):
                self.write_settings(good.replace('window = "seven_day"', f'window = "{window}"'))
                for more in ([], ["--send"]):
                    self.assertEqual(self.invoke([str(self.settings), DAY, *more]), (2, "", message))
        self.assertFalse(kept.exists() or self.seen_report.exists() or self.seen_gaps.exists())

    def test_a_weekly_window_of_printable_ascii_is_taken(self):
        self.account_settings()
        good = self.settings.read_text(encoding="ascii")
        for window in ("seven_day", "seven_day_", "seven_day_overage_included", "seven_day:a ~", "lamp-weekly", "a ~-weekly"):
            with self.subTest(window=window):
                self.write_settings(good.replace('window = "seven_day"', f'window = "{window}"'))
                self.assertEqual(daysums.read_settings(str(self.settings)).accounts[0]["window"], window)

    def test_the_places_are_those_of_hwline(self):
        text = NAMES_FILE.read_text(encoding="ascii")
        names = re.findall(r'"([a-z0-9_]+)"', text)[:daysums.FIELDS]
        self.assertEqual(len(names), daysums.FIELDS)
        self.assertEqual((names[0], names[58]), ("at_ms", "whole"))
        for name, place in daysums.PLACE.items():
            self.assertEqual(names[place], name)

    def real_programs(self):
        self.programs = pathlib.Path(os.environ["USAGE_PROGRAMS"]).resolve()
        self.full_settings()
        minutes(self.machine, BEGIN, 1, 1440)
        self.prepare_account()

    @unittest.skipUnless(os.environ.get("USAGE_PROGRAMS"), "USAGE_PROGRAMS is not set")
    def test_damaged_tables_with_the_real_programs(self):
        self.real_programs()
        good = answer_row("a1", BEGIN + HOUR)
        for name, table, messages in (("answers.tsv", "\t".join(good.split("\t")[:4]) + "\n", 2), ("answers.tsv", good.replace("1000", "x1"), 2),
                                      ("owners.tsv", "sess1\n", 2), ("limits.tsv", "nora\n", 1)):
            with self.subTest(name=name, table=table):
                self.prepare_account()
                (self.state / name).write_text(table, encoding="ascii")
                code, out, err = self.invoke([str(self.settings), DAY])
                self.check_broken(code, out, err, messages)
                self.assertEqual(out.splitlines()[0] + "\n", MACHINE_LINE)
                self.assertIn(name, err)

    @unittest.skipUnless(os.environ.get("USAGE_PROGRAMS"), "USAGE_PROGRAMS is not set")
    def test_which_rises_are_used_with_the_real_programs(self):
        self.real_programs()
        cases = [("20000", [(2 * HOUR, 130000), (10 * HOUR, 150000)]), ("50000", [(-59 * MINUTE, 100000), (10 * HOUR, 150000)]),
                 ("50000", [(-HOUR, 100000), (10 * HOUR, 150000)]), ("0", [(-61 * MINUTE, 100000), (2 * HOUR, 150000), (3 * HOUR, 150000)]),
                 ("10000", [(2 * HOUR, 130000), (10 * HOUR, 10000)]), ("20000", [(2 * HOUR, 130000), (3 * HOUR, 150000), (24 * HOUR, 190000)]),
                 ("", [(2 * HOUR, 130000)])]
        for used, samples in cases:
            with self.subTest(samples=samples):
                self.prepare_account(samples=[limit_row("nora", "seven_day", BEGIN + after, share) for after, share in samples])
                code, out, _ = self.invoke([str(self.settings), DAY])
                self.assertEqual((code, out.splitlines()[1].split("\t")[6]), (0, used))

    @unittest.skipUnless(os.environ.get("USAGE_PROGRAMS"), "USAGE_PROGRAMS is not set")
    def test_with_the_real_programs(self):
        self.real_programs()
        self.account_settings()
        code, out, err = self.invoke([str(self.settings), DAY])
        self.assertEqual((code, err), (0, ""))
        fields = out[:-1].split("\t")
        self.assertEqual((fields[6], fields[10], fields[11], fields[15]), ("50000", "1200", "300", "30000"))


if __name__ == "__main__":
    unittest.main()
