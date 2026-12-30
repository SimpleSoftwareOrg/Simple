import os
import pathlib
import random
import shutil
import stat
import sys
import unittest
import unittest.mock

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from measures_world import DAY_S, MIDNIGHT, NOON, REAL_PRINT, SECOND, TODAY, World, at, raw_name, row
import duckdb
import lake_files
import measures_columns
import measures_names
import measures_rows


def print_extra_column(_, kind, path, after, into):
    lines = pathlib.Path(path).read_text(encoding="ascii").splitlines()[1:]
    rows = [line.split("\t")[1:] for line in lines if line.startswith(kind + "\t")]
    head = measures_columns.columns_of(kind) + ("extra",)
    text = "".join("\t".join(words) + "\n" for words in [head] + [tuple(line) + ("1",) for line in rows])
    pathlib.Path(into).write_text(text, encoding="ascii")


def write_empty_parquet(connection, query, path):
    connection.execute("COPY (SELECT * FROM (%s) LIMIT 0) TO %s (FORMAT parquet, COMPRESSION zstd)" % (query, lake_files.literal(path)))


def plain_minutes(machine_rows):
    buckets = {}
    for time_us, span_ms, fold, cpu_ours in machine_rows:
        if fold != 1 or span_ms <= 0:
            continue
        minute_us = (time_us // 60000000) * 60000000
        entry = buckets.setdefault(minute_us, [set(), 0, 0, []])
        entry[0].add(time_us // SECOND)
        if cpu_ours != "":
            entry[1] += cpu_ours * span_ms
            entry[2] += span_ms
            entry[3].append(cpu_ours)
    result = []
    for minute_us in sorted(buckets):
        seconds, weighted, total_span, values = buckets[minute_us]
        mean = weighted // total_span if total_span else None
        least = min(values) if values else None
        most = max(values) if values else None
        result.append((minute_us, len(seconds), mean, least, most))
    return result


class Measures(World):
    def test_new_rows_become_one_part_a_run(self):
        name = raw_name(0, 11)
        self.tell(name, row("source", 1, at(0, 11)), row("step", 2, at(0, 11)), row("step", 3, at(0, 11)))
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertEqual(self.out.strip(), "1 files read, 3 rows added, 0 rows too old; days: 0 joined, 0 shortened, 0 removed")
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertEqual(self.out.strip(), "0 files read, 0 rows added, 0 rows too old; days: 0 joined, 0 shortened, 0 removed")
        self.tell(name, row("step", 5, at(0, 11)))
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertEqual(self.files(), [
            "measure/source/2026-02-16/part-1-20260216T110000-7-1-1-1.parquet",
            "measure/step/2026-02-16/part-1-20260216T110000-7-1-2-3.parquet",
            "measure/step/2026-02-16/part-1-20260216T110000-7-1-5-5.parquet",
        ])
        self.assertEqual(self.numbers("step"), [2, 3, 5])

    def test_every_kind_of_measureprint_is_taken(self):
        folder = pathlib.Path(__file__).resolve().parents[3] / "measure" / "print" / "tests"
        catalog_kinds = tuple(measures_columns.FIELDS)
        expected = {kind: [] for kind in catalog_kinds}
        rows = []
        for file_name in ("rows_least.txt", "rows_most.txt"):
            lines = (folder / file_name).read_text(encoding="ascii").splitlines()
            self.assertEqual(len(lines), len(catalog_kinds) * 2)
            for index, kind in enumerate(catalog_kinds):
                head = lines[index * 2].split("\t")
                fields = lines[index * 2 + 1].split("\t")
                self.assertEqual(measures_columns.columns_of(kind), tuple(head))
                fields[3] = str(NOON * SECOND)
                expected[kind].append(tuple(fields))
                rows.append((kind, fields))
        self.tell(raw_name(0, 11), *rows)
        self.assertEqual(self.run_it(), 0, self.err)
        for kind in measures_names.KINDS:
            stored = self.stored(kind, "* EXCLUDE (hub, file_start)")
            actual = sorted(tuple("" if value is None else str(value) for value in line) for line in stored)
            self.assertEqual(actual, sorted(expected[kind]), kind)
            self.assertEqual(len(actual), 2, kind)

    def test_the_minute_counts_the_time(self):
        base = at(-1, 10, 5)
        self.tell(
            raw_name(-1, 10),
            row("machine", 2, base + 500000, span_ms=1000, cpu_ours=100, lost=2),
            row("machine", 3, base + 1500000, span_ms=3000, cpu_ours=201, lost=0),
            row("machine", 4, base + 1900000, span_ms=1000, lost=3),
            row("machine", 5, base + 30000000, fold=2, cpu_ours=999),
            row("machine", 6, base + 31000000, span_ms=0, cpu_ours=999),
            row("machine", 7, at(-1, 10, 6), cpu_ours=7),
        )
        self.settle()
        wanted = ("minute_us, seconds, cpu_ours_mean, cpu_ours_least, cpu_ours_most, "
                  "lost_mean, lost_least, lost_most, bent_mean, bent_least, bent_most, mem_ours_mean")
        self.assertEqual(self.minutes(wanted), [
            (at(-1, 10, 5), 2, 175, 100, 201, 5, 5, 5, None, None, None, None),
            (at(-1, 10, 6), 1, 7, 7, 7, None, None, None, None, None, None, None),
        ])

    def test_the_largest_figures(self):
        largest = 9223372036854775807
        self.tell(
            raw_name(-1, 10),
            row("machine", 2, at(-1, 10, 0, 1), span_ms=4294967295, cpu_ours=largest, lost=largest),
            row("machine", 3, at(-1, 10, 0, 2), span_ms=4294967295, cpu_ours=largest, lost=largest),
        )
        self.settle()
        wanted = "cpu_ours_mean, cpu_ours_least, cpu_ours_most, lost_mean, lost_least, lost_most"
        self.assertEqual(self.minutes(wanted), [(largest,) * 6])

    def test_sums_equal_plain_python(self):
        generator = random.Random(1436)
        step_by_day = {}
        machine_by_day = {}
        for day in (-3, -2, -1):
            step_list = []
            machine_list = []
            for hub in (1, 2):
                rows = []
                for index in range(200):
                    work_us = generator.randrange(10**9)
                    time_us = at(day, 10, index % 60, index % 50)
                    rows.append(row("step", index + 1, time_us, work_us=work_us))
                    step_list.append(work_us)
                for index in range(200):
                    span_ms = generator.choice((100, 1000))
                    cpu_ours = "" if generator.randrange(5) == 0 else generator.randrange(64000)
                    time_us = at(day, 11, index % 10, index % 60)
                    rows.append(row("machine", 201 + index, time_us, span_ms=span_ms, cpu_ours=cpu_ours))
                    machine_list.append((time_us, span_ms, 1, cpu_ours))
                self.tell(raw_name(day, 10), *rows, hub=hub)
            step_by_day[TODAY + day] = (len(step_list), sum(step_list))
            machine_by_day[TODAY + day] = plain_minutes(machine_list)
        self.settle()
        step_paths = sorted(str(path) for path in (self.lake / "measure" / "step").glob("*/*.parquet"))
        actual_steps = dict(
            (day, (count, total)) for day, count, total in duckdb.sql(
                "SELECT time_us // 86400000000, count(*), sum(work_us)::HUGEINT "
                "FROM read_parquet(%s) GROUP BY 1 ORDER BY 1" % step_paths
            ).fetchall()
        )
        self.assertEqual(actual_steps, step_by_day)
        expected_minutes = [entry for day in sorted(machine_by_day) for entry in machine_by_day[day]]
        self.assertEqual(self.minutes("minute_us, seconds, cpu_ours_mean, cpu_ours_least, cpu_ours_most"), expected_minutes)

    def test_a_late_part_joins_its_day(self):
        self.tell(
            raw_name(-2, 10),
            row("source", 1, at(-2, 9)),
            row("step", 10, at(-2, 10)),
            row("step", 11, at(-2, 10)),
            row("machine", 12, at(-2, 10, 0, 5), cpu_ours=10),
        )
        self.settle(NOON - DAY_S)
        self.assertEqual(self.minutes("minute_us, seconds, cpu_ours_mean"), [(at(-2, 10, 0), 1, 10)])
        self.tell(
            raw_name(-2, 9),
            row("source", 1, at(-2, 9)),
            row("step", 2, at(-2, 9)),
            row("step", 3, at(-2, 9)),
            row("machine", 4, at(-2, 9, 59, 5), cpu_ours=20),
            row("machine", 5, at(-2, 10, 0, 3), cpu_ours=30),
        )
        self.assertEqual(self.run_it(NOON), 0, self.err)
        step_files = [name for name in self.files() if name.startswith("measure/step/")]
        self.assertEqual(step_files, [
            "measure/step/2026-02-14/day.parquet",
            "measure/step/2026-02-14/part-1-20260214T090000-7-1-2-3.parquet",
        ])
        self.assertEqual(self.numbers("step"), [2, 3, 10, 11])
        self.assertEqual(self.run_it(NOON), 0, self.err)
        step_files = [name for name in self.files() if name.startswith("measure/step/")]
        self.assertEqual(step_files, ["measure/step/2026-02-14/day.parquet"])
        self.assertEqual(self.numbers("step"), [2, 3, 10, 11])
        self.assertEqual(self.numbers("source"), [1])
        self.assertEqual(self.minutes("minute_us, seconds, cpu_ours_mean"), [
            (at(-2, 9, 59), 1, 20),
            (at(-2, 10, 0), 2, 20),
        ])

    def test_a_late_line_of_the_same_second_counts(self):
        self.tell(raw_name(-2, 10), row("machine", 2, at(-2, 10, 0, 5), cpu_ours=10))
        self.settle(NOON - DAY_S)
        self.tell(raw_name(-2, 11), row("machine", 3, at(-2, 10, 0, 5) + 500000, cpu_ours=30))
        self.settle()
        self.assertEqual(self.minutes("minute_us, seconds, cpu_ours_mean"), [(at(-2, 10), 1, 20)])

    def test_saved_minutes_stay_when_older_files_are_gone(self):
        older = self.tell(
            raw_name(-2, 9),
            row("machine", 2, at(-2, 9, 58, 1), cpu_ours=10),
            row("machine", 3, at(-2, 9, 59, 1), cpu_ours=10),
            row("machine", 4, at(-2, 9, 59, 2), cpu_ours=10),
        )
        self.tell(
            raw_name(-2, 10),
            row("machine", 5, at(-2, 9, 59, 59), cpu_ours=40),
            row("machine", 6, at(-2, 10, 0, 1), cpu_ours=20),
        )
        self.settle(NOON - DAY_S)
        before = self.minutes()
        wanted = "minute_us, seconds, cpu_ours_mean"
        expected = [(at(-2, 9, 58), 1, 10), (at(-2, 9, 59), 3, 20), (at(-2, 10), 1, 20)]
        self.assertEqual(self.minutes(wanted), expected)
        shutil.rmtree(self.lake / "measure")
        older.unlink()
        self.settle()
        self.assertEqual(self.numbers("machine"), [5, 6])
        self.assertEqual(self.minutes(), before)

    def test_stored_minutes_stay_when_the_end_date_is_moved(self):
        self.tell(
            raw_name(-16, 9),
            row("machine", 2, at(-16, 9, 0, 1), cpu_ours=10),
            row("machine", 3, at(-16, 9, 1, 1), cpu_ours=10),
            row("machine", 4, at(-16, 9, 1, 2), cpu_ours=10),
        )
        self.settle(NOON - 15 * DAY_S)
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertEqual(self.numbers("machine"), [])
        self.configure("keep machine 30")
        self.tell(
            raw_name(-16, 10),
            row("machine", 5, at(-16, 9, 1, 59), cpu_ours=99),
            row("machine", 6, at(-16, 10, 0, 1), cpu_ours=20),
        )
        self.settle()
        self.assertEqual(self.numbers("machine"), [5, 6])
        self.assertEqual(self.minutes("minute_us, seconds, cpu_ours_mean"), [
            (at(-16, 9, 0), 1, 10),
            (at(-16, 9, 1), 2, 10),
            (at(-16, 10, 0), 1, 20),
        ])

    def test_a_source_told_again_is_stored_once(self):
        source_row = row("source", 1, at(-1, 8))
        self.tell(raw_name(-1, 8), source_row, row("step", 2, at(-1, 8)))
        self.tell(raw_name(0, 10), source_row, row("step", 3, at(0, 10)))
        self.tell(raw_name(0, 11), source_row, row("step", 4, at(0, 11)))
        self.settle()
        self.assertEqual(self.numbers("source"), [1])
        source_files = [name for name in self.files() if name.startswith("measure/source/")]
        self.assertEqual(source_files, ["measure/source/2026-02-15/day.parquet"])

    def test_the_own_loss_is_taken_once(self):
        name = raw_name(0, 10)
        self.tell(name, row("lost", 1, at(0, 10), writer=2))
        self.assertEqual(self.run_it(), 0, self.err)
        self.tell(name, row("lost", 2, at(0, 10), writer=2))
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertEqual(self.numbers("lost"), [1, 2])

    def test_r6_no_day_goes_before_its_minutes_are_there(self):
        self.tell(
            raw_name(-15, 10),
            row("source", 1, at(-15, 10)),
            row("machine", 2, at(-15, 10, 5, 1), cpu_ours=10),
        )
        self.settle(NOON - 14 * DAY_S)
        (self.lake / "minute" / "machine" / "2026-02.parquet").unlink()
        self.assertEqual(self.run_it(NOON), 0, self.err)
        self.assertEqual(self.minutes("minute_us, seconds, cpu_ours_mean"), [(at(-15, 10, 5), 1, 10)])
        self.assertEqual(self.files(), [])
        self.assertTrue(self.out.strip().endswith("0 joined, 0 shortened, 2 removed"), self.out)

    def test_exactly_at_the_end_date(self):
        self.tell(raw_name(-31, 10), row("visit", 2, at(-31, 10)))
        self.settle(NOON - 30 * DAY_S)
        self.tell(raw_name(-15, 10), row("machine", 2, at(-15, 10)), row("step", 3, at(-15, 10), seq=1))
        self.settle(NOON - 14 * DAY_S)
        self.assertEqual(self.run_it(MIDNIGHT - 1), 0, self.err)
        self.assertEqual(self.files(), [
            "measure/machine/2026-02-01/day.parquet",
            "measure/step/2026-02-01/day.parquet",
            "measure/visit/2026-01-16/day.parquet",
        ])
        self.assertEqual(self.run_it(MIDNIGHT), 0, self.err)
        self.assertEqual(self.files(), ["measure/step/2026-02-01/few.parquet"])
        self.assertEqual(self.numbers("step"), [])

    def test_the_slow_the_failed_and_one_of_100_stay(self):
        time_us = at(-15, 10)
        self.tell(
            raw_name(-15, 10),
            row("step", 2, time_us, seq=1),
            row("step", 3, time_us, seq=2, refused=1),
            row("step", 4, time_us, seq=3, longest_us=100000),
            row("step", 5, time_us, seq=4, longest_us=100001),
            row("step", 6, time_us, seq=5, wait_us=100001),
            row("step", 7, time_us, seq=0, steps=9, wait_us=100001),
            row("step", 8, time_us, seq=200),
            row("step", 9, time_us, seq=0, steps=9),
            row("step", 100, time_us, seq=0, steps=9),
            row("tap", 20, time_us, press_session=1000, press_number=1),
            row("tap", 21, time_us, press_session=1000, press_number=2, result=2),
            row("tap", 22, time_us, press_session=1000, press_number=3, result=3),
            row("tap", 23, time_us, press_session=1000, press_number=4, result=4),
            row("tap", 24, time_us, press_session=1000, press_number=5, reacted_us=100000),
            row("tap", 25, time_us, press_session=1000, press_number=6, reacted_us=100001),
            row("tap", 26, time_us, press_session=1000, press_number=7, answered_us=1000000),
            row("tap", 27, time_us, press_session=1000, press_number=8, answered_us=1000001),
            row("tap", 28, time_us, press_session=1000, press_number=9, drawn_us=1000001),
            row("tap", 29, time_us, press_session=1000, press_number=100),
            row("tap", 46, at(-14, 0, 0, 1), press_session=1000, press_number=50, result=2),
            row("wire", 40, time_us, press_session=1000, press_number=1),
            row("wire", 41, time_us, press_session=1000, press_number=2),
            row("wire", 42, time_us, press_session=1000, press_number=100),
            row("wire", 43, time_us, press_session=1000, press_number=0, connection=3, line=97),
            row("wire", 44, time_us, press_session=1000, press_number=0, connection=3, line=2),
            row("wire", 45, at(-15, 23, 59, 59), press_session=1000, press_number=50),
        )
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertTrue(self.out.startswith("1 files read, 26 rows added"), self.out)
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertTrue(self.out.strip().endswith("1 joined, 3 shortened, 0 removed"), self.out)
        self.assertEqual(self.numbers("step"), [3, 5, 6, 8, 100])
        self.assertEqual(self.numbers("tap"), [21, 22, 25, 27, 28, 29, 46])
        self.assertTrue((self.lake / "measure" / "tap" / "2026-02-02" / "day.parquet").exists())
        self.assertEqual(self.numbers("wire"), [41, 42, 43, 45])
        self.tell(raw_name(-15, 11), row("step", 300, time_us, seq=7, refused=1), row("step", 301, time_us, seq=8))
        self.settle()
        self.assertEqual(self.numbers("step"), [3, 5, 6, 8, 100, 300])

    def test_a_late_row_of_a_day_that_is_gone(self):
        self.tell(
            raw_name(-15, 10),
            row("source", 1, at(-15, 10)),
            row("machine", 2, at(-15, 10, 5, 1), cpu_ours=10),
        )
        self.settle(NOON - 14 * DAY_S)
        self.assertEqual(self.run_it(NOON), 0, self.err)
        self.tell(
            raw_name(-15, 9),
            row("machine", 2, at(-15, 10, 5, 30), cpu_ours=99),
            row("machine", 3, at(-15, 9, 0, 1), cpu_ours=50),
        )
        self.settle(NOON)
        self.assertEqual(self.minutes("minute_us, seconds, cpu_ours_mean"), [
            (at(-15, 9, 0), 1, 50),
            (at(-15, 10, 5), 1, 10),
        ])
        self.assertEqual(self.numbers("machine"), [])

    def test_strange_times(self):
        self.tell(
            raw_name(0, 11),
            row("step", 2, ""),
            row("step", 3, 4102444800000000),
            row("step", 4, -1),
            row("step", 5, at(-91)),
        )
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertIn("2 rows added, 2 rows too old", self.out)
        self.assertEqual(self.numbers("step"), [2, 3])
        self.assertEqual(self.files(), ["measure/step/2026-02-16/part-1-20260216T110000-7-1-2-3.parquet"])

    def test_an_early_time_keeps_its_day_and_a_far_one_does_not(self):
        self.tell(
            raw_name(0, 11),
            row("step", 2, at(-3, 5)),
            row("step", 3, at(2) - 1),
            row("step", 4, at(2)),
            row("step", 5, at(3)),
        )
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertEqual(self.files(), [
            "measure/step/2026-02-13/part-1-20260216T110000-7-1-2-2.parquet",
            "measure/step/2026-02-16/part-1-20260216T110000-7-1-4-5.parquet",
            "measure/step/2026-02-17/part-1-20260216T110000-7-1-3-3.parquet",
        ])

    def test_files_older_than_90_days(self):
        self.tell(raw_name(-91, 10), row("step", 2, at(-91, 10)))
        self.tell(raw_name(-90, 10), row("step", 3, at(-90, 10), refused=1))
        self.settle(NOON)
        self.assertEqual(self.numbers("step"), [3])
        self.assertEqual(self.files(), ["measure/step/2025-11-18/few.parquet"])
        self.assertTrue((self.lake / "measure" / "marks" / "2025-11-18.json").exists())
        self.assertEqual(self.run_it(NOON + DAY_S), 0, self.err)
        self.assertEqual(self.files(), [])
        self.assertFalse((self.lake / "measure" / "marks" / "2025-11-18.json").exists())

    def test_foreign_names_stay(self):
        self.assertEqual(self.run_it(), 0, self.err)
        folder = self.lake / "measure" / "step" / "2025-11-17"
        folder.mkdir(parents=True)
        for name in ("notes.txt", "day.parquet.old", "my-part-1-20251117T100000-7-1-1-1.parquet", "part-1-2-3.parquet"):
            (folder / name).write_text("keep", encoding="ascii")
        os.symlink(folder / "notes.txt", folder / "day.parquet")
        extras = (
            self.lake / "measure" / "step" / "2025-02-30" / "day.parquet",
            self.lake / "measure" / "other" / "2025-01-01" / "day.parquet",
            self.lake / "minute" / "machine" / "2020-13.parquet",
        )
        for path in extras:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("keep", encoding="ascii")
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertIn("0 removed", self.out)
        for name in ("notes.txt", "day.parquet.old", "my-part-1-20251117T100000-7-1-1-1.parquet", "part-1-2-3.parquet", "day.parquet"):
            self.assertTrue(os.path.lexists(folder / name), name)
        for path in extras:
            self.assertTrue(path.exists(), str(path))

    def test_the_batch_folder_belongs_to_the_program(self):
        self.assertEqual(self.run_it(), 0, self.err)
        folder = self.lake / "measure" / "batch" / "mine"
        folder.mkdir(parents=True)
        (folder / "notes.txt").write_text("gone", encoding="ascii")
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertFalse((self.lake / "measure" / "batch").exists())

    def test_dry_only_says_it(self):
        self.tell(
            raw_name(-15, 10),
            row("source", 1, at(-15, 10)),
            row("machine", 2, at(-15, 10)),
            row("step", 3, at(-15, 10)),
        )
        self.settle(NOON - 14 * DAY_S)
        before = self.files()
        self.assertEqual(self.run_it(NOON, words=("import", "--dry")), 0, self.err)
        self.assertEqual(self.out.splitlines(), [
            "remove measure/machine/2026-02-01/day.parquet",
            "shorten measure/step/2026-02-01",
            "remove measure/source/2026-02-01/day.parquet",
        ])
        self.assertEqual(self.files(), before)

    def test_one_bad_file_does_not_stop_the_others(self):
        bad_path = self.tell(raw_name(0, 10), row("step", 2, at(0, 10)))
        with open(bad_path, "a", encoding="ascii") as stream:
            stream.write("damaged\n")
        self.tell(raw_name(0, 11), row("step", 9, at(0, 11)))
        self.assertEqual(self.run_it(), 4, self.err)
        self.assertEqual(self.numbers("step"), [9])
        good_lines = [line for line in bad_path.read_text(encoding="ascii").splitlines() if line != "damaged"]
        bad_path.write_text("\n".join(good_lines) + "\n", encoding="ascii")
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertEqual(self.numbers("step"), [2, 9])

    def test_a_missing_folder_is_said(self):
        shutil.rmtree(self.home / "hub2")
        self.tell(raw_name(0, 10), row("step", 2, at(0, 10)))
        self.assertEqual(self.run_it(), 4, self.err)
        self.assertIn("files 2", self.err)
        self.assertEqual(self.numbers("step"), [2])

    def test_the_codes_of_the_program(self):
        recorded = self.home / "args.txt"
        script = self.home / "stub.sh"
        into = self.home / "out.txt"
        sample = self.tell(raw_name(0, 10), row("step", 2, at(0, 10)))
        for code in (0, 1, 2, 3, 4, 5, 6):
            script.write_text('#!/bin/sh\nprintf "%%s\\n" "$*" > "%s"\nexit %d\n' % (recorded, code), encoding="ascii")
            script.chmod(stat.S_IRWXU)
            if code == 0:
                REAL_PRINT(str(script), "step", str(sample), 17, str(into))
                self.assertEqual(recorded.read_text(encoding="ascii"), "step %s 17\n" % sample)
            elif code in (2, 3, 4, 5):
                with self.assertRaises(measures_rows.Odd):
                    REAL_PRINT(str(script), "step", str(sample), 17, str(into))
            else:
                with self.assertRaises(lake_files.Stop) as stopped:
                    REAL_PRINT(str(script), "step", str(sample), 17, str(into))
                self.assertEqual(stopped.exception.code, 6)
        with self.assertRaises(lake_files.Stop) as stopped:
            REAL_PRINT(str(self.home / "missing"), "step", str(sample), 17, str(into))
        self.assertEqual(stopped.exception.code, 6)

    def test_other_columns_stop_the_run(self):
        self.tell(raw_name(0, 11), row("step", 2, at(0, 11)))
        with unittest.mock.patch.object(measures_rows, "print_rows", print_extra_column):
            self.assertEqual(self.run_it(), 6, self.err)
        self.assertEqual(self.files(), ["measure/batch/rows"])
        self.assertFalse((self.lake / "measure" / "marks").exists())
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertEqual(self.files(), ["measure/step/2026-02-16/part-1-20260216T110000-7-1-2-2.parquet"])
        self.assertFalse((self.lake / "measure" / "batch").exists())

    def test_a_file_that_reads_back_otherwise(self):
        self.tell(raw_name(-1, 10), row("step", 2, at(-1, 10)))
        self.assertEqual(self.run_it(), 0, self.err)
        with unittest.mock.patch.object(lake_files, "write_parquet", write_empty_parquet):
            self.assertEqual(self.run_it(), 6, self.err)
        self.assertEqual(self.files(), [
            "measure/batch/out/measure/step/2026-02-15/day.parquet",
            "measure/step/2026-02-15/part-1-20260215T100000-7-1-2-2.parquet",
        ])
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertEqual(self.files(), ["measure/step/2026-02-15/day.parquet"])
        self.assertEqual(self.numbers("step"), [2])
        self.assertFalse((self.lake / "measure" / "batch").exists())

    def test_a_full_lake_still_gets_smaller(self):
        self.tell(
            raw_name(-15, 10),
            row("source", 1, at(-15, 10)),
            row("machine", 2, at(-15, 10, 5, 1), cpu_ours=10),
        )
        self.settle(NOON - 14 * DAY_S)
        (self.lake / "minute" / "machine" / "2026-02.parquet").unlink()
        self.configure(lake=("free 9999999",))
        self.tell(raw_name(0, 10), row("step", 9, at(0, 10)))
        self.assertEqual(self.run_it(NOON), 5, self.err)
        self.assertEqual(self.files(), [])
        self.assertEqual(self.minutes("minute_us, seconds, cpu_ours_mean"), [(at(-15, 10, 5), 1, 10)])
        self.assertEqual(self.numbers("step"), [])

    def test_two_runs_at_once(self):
        self.assertEqual(self.run_it(), 0, self.err)
        with lake_files.open_lake(str(self.lake), "measure.lock"):
            self.assertEqual(self.run_it(), 7, self.err)

    def test_made_again(self):
        for day in range(-20, 1):
            for hour, base in ((10, 10), (11, 20)):
                self.tell(
                    raw_name(day, hour),
                    row("source", 1, at(day, 9)),
                    row("step", base, at(day, hour)),
                    row("step", base + 1, at(day, hour), refused=1),
                    row("tap", base + 2, at(day, hour), press_session=1000, press_number=base, result=2),
                    row("wire", base + 3, at(day, hour), press_session=1000, press_number=base),
                    row("visit", base + 4, at(day, hour)),
                    row("machine", base + 5, at(day, hour, 0, 1), cpu_ours=10 + hour),
                    row("machine", base + 6, at(day, hour, 0, 2), cpu_ours=20 + hour),
                )
            self.settle(NOON + day * DAY_S)
        before = self.tables()
        shutil.rmtree(self.lake / "measure")
        shutil.rmtree(self.lake / "minute")
        self.settle(NOON)
        self.assertEqual(self.tables(), before)

    def test_damaged_notes(self):
        self.tell(raw_name(0, 10), row("step", 2, at(0, 10)))
        self.assertEqual(self.run_it(), 0, self.err)
        mark = self.lake / "measure" / "marks" / "2026-02-16.json"
        text = mark.read_text(encoding="utf-8")
        mark.write_text(text[:len(text) // 2], encoding="utf-8")
        self.assertEqual(self.run_it(), 3, self.err)

    def test_the_configuration(self):
        extra_hubs = tuple("files %d %s/h%d" % (number, self.home, number) for number in range(1, 18))
        bad_lines = (
            ("files 1000 %s/hub1" % self.home,),
            ("files 0 %s/hub1" % self.home,),
            ("keep machine 3651",),
            ("keep machine 0",),
            ("unknown 1",),
        )
        for line in bad_lines:
            self.configure(*line)
            self.assertEqual(self.run_it(), 2, line)
            self.assertIn("line 5", self.err, line)
        base = ("lake %s/lake.conf" % self.home, "measureprint %s/measureprint" % self.home)
        (self.home / "measures.conf").write_text("\n".join(base + extra_hubs) + "\n", encoding="utf-8")
        self.assertEqual(self.run_it(), 2)
        self.assertIn("line 19", self.err)
        not_fitting = (
            ("files 1 %s/hub2" % self.home,),
            ("files 3 %s/hub1" % self.home,),
            ("keep few 10",),
            ("keep minute 10",),
        )
        for line in not_fitting:
            self.configure(*line)
            self.assertEqual(self.run_it(), 2, line)
            self.assertIn("do not fit together", self.err, line)

    def test_a_day_at_one_line_a_second(self):
        generator = random.Random(1)
        values = [10000 + index * 100 for index in range(len(measures_columns.FIGURES))]
        lines = []
        for second in range(DAY_S):
            fields = {}
            for index, name in enumerate(measures_columns.FIGURES):
                values[index] = max(0, values[index] + generator.randint(-5, 5))
                fields[name] = values[index]
            kind, words = row("machine", second + 1, at(-1) + second * SECOND, **fields)
            lines.append(kind + "\t" + "\t".join(words) + "\n")
        path = self.home / "hub1" / raw_name(-1, 0)
        with open(path, "w", encoding="ascii") as stream:
            stream.write("#" * 63 + "\n")
            stream.writelines(lines)
        self.settle()
        day_size = (self.lake / "measure" / "machine" / "2026-02-15" / "day.parquet").stat().st_size
        month_size = (self.lake / "minute" / "machine" / "2026-02.parquet").stat().st_size
        print("day_bytes=%d month_bytes=%d" % (day_size, month_size))
        self.assertLess(day_size, 20000000)


if __name__ == "__main__":
    unittest.main()
