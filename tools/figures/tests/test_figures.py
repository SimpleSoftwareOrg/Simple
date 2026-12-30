"""Tests of tools/figures/figures.py: two invented inputs give two tables, and what is not known stays empty."""

import contextlib
import importlib.util
import io
import os
import pathlib
import re
import shutil
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve()
SPEC = importlib.util.spec_from_file_location("figures", HERE.parents[1] / "figures.py")
figures = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(figures)

NAMES = HERE.parents[3] / "lib" / "fmt" / "hwline" / "src" / "hwline_names.c"
NOW = 1800000065432
END = 1800000060000
MACHINE = {
    "cpu_size": 16000, "cpu_free": 4000, "mem_size": 65536000, "mem_free": 16384000, "read_kib": 120, "write_kib": 3400,
    "net_in_kib": 15, "net_out_kib": 7, "cpu_heat": 61, "disk0_size_kib": 1000000, "disk0_free_kib": 250000,
}
WINDOWS = (
    "nora\tfive_hour\t300000\t\t\t100000\t1800012000000\t1800014520000\tunknown-reset\t1799999940000\n"
    "nora\tseven_day\t440000\t1800200000000\t1\t20000\t1800090000000\t1800140000000\tempties\t1799999940000\n"
    "omar\tseven_day\t0\t1800300000000\t0\t\t\t\tno-rate\t1799999940000\n"
)
ACCOUNTS = (
    "account\twindow\tused_ppm\tstart_ms\tstart_certain\tspeed_ppm_per_hour\tearly_end_ms\tlate_end_ms\tstate\tnewest_ms\n"
    "nora\tfive_hour\t300000\t\t\t100000\t1800012000000\t1800014520000\tunknown-reset\t1799999940000\n"
    "nora\tseven_day\t440000\t1800200000000\t0\t20000\t1800090000000\t1800140000000\tempties\t1799999940000\n"
    "omar\tseven_day\t0\t1800300000000\t1\t\t\t\tno-rate\t1799999940000\n"
)
MACHINES_HEAD = (
    "machine\tnewest_ms\tcpu_size\tmem_size_kib\tcurve_end_ms\tcpu_permille\tmem_permille\tread_kib\twrite_kib\t"
    "net_in_kib\tnet_out_kib\tcpu_heat\tdisk0_size_kib\tdisk0_free_kib\tdisk1_size_kib\tdisk1_free_kib\n"
)


def meter(at_ms, fold="one", machine="barn", **values):
    """One line of hwmeter; a value of None is an empty field."""
    named = {**MACHINE, "at_ms": at_ms, "span_ms": 1000, "fold": fold, "machine": machine, "whole": 1, **values}
    fields = [""] * figures.FIELDS
    for name, place in figures.PLACE.items():
        fields[place] = "" if named.get(name) is None else str(named[name])
    fields[3] = "1"
    return ",".join(fields) + "\n"


def seconds(first_ms, last_ms, **values):
    return "".join(meter(at_ms, **values) for at_ms in range(first_ms, last_ms + 1, 1000))


def curve_of(before, value, count):
    """60 numbers: `before` empty ones, `count` times the value, then empty ones."""
    return ",".join([""] * before + [value] * count + [""] * (60 - before - count))


class Figures(unittest.TestCase):
    def setUp(self):
        self.work = pathlib.Path(tempfile.mkdtemp(prefix="figures-"))
        self.addCleanup(shutil.rmtree, self.work, True)
        self.out = self.work / "out"
        self.out.mkdir()
        self.windows = self.work / "windows.tsv"
        self.windows.write_text(WINDOWS)

    def folder(self, name, **files):
        """A folder of `hwmeter keep`; the word s075900000 stands for hw1s-20270115T075900000.csv."""
        folder = self.work / name
        folder.mkdir()
        for word, text in files.items():
            (folder / ("hw1%s-20270115T%s.csv" % (word[0], word[1:]))).write_text(text)
        return folder

    def run_it(self, *arguments):
        said = []
        with contextlib.redirect_stdout(io.StringIO()) as printed:
            code = figures.main([str(self.out), *map(str, arguments)], NOW, said.append)
        self.assertEqual(printed.getvalue(), "")
        return code, said

    def table(self, name):
        return (self.out / name).read_text()

    def row(self, name="machines.tsv", place=1):
        lines = [line.split("\t") for line in self.table(name).splitlines()]
        return dict(zip(lines[0], lines[place], strict=True))

    def test_golden_tables(self):
        barn = self.folder("barn", s075000000=seconds(END - 660000, END), m000000000=meter(END, "mean") + meter(END, "min"))
        code, said = self.run_it("--windows", self.windows, "--meter", barn)
        self.assertEqual((code, said), (0, []))
        self.assertEqual(self.table("accounts.tsv"), ACCOUNTS)
        curve = ",".join(["750"] * 60)
        row = ["barn", str(END), "16000", "65536000", str(END), curve, curve, "120", "3400", "15", "7", "61"]
        self.assertEqual(self.table("machines.tsv"), MACHINES_HEAD + "\t".join([*row, "1000000", "250000", "", ""]) + "\n")
        self.assertEqual(sorted(os.listdir(self.out)), ["accounts.tsv", "machines.tsv"])

    def test_not_known_stays_empty(self):
        self.windows.write_text(WINDOWS + "omar\tweekly\t\t\t\t\t\t\tno-rate\t\n")
        self.run_it("--windows", self.windows)
        first = self.row("accounts.tsv", 1)
        self.assertEqual((first["start_ms"], first["start_certain"]), ("", ""))
        third = self.row("accounts.tsv", 3)
        self.assertEqual((third["used_ppm"], third["speed_ppm_per_hour"], third["early_end_ms"]), ("0", "", ""))
        refused = self.row("accounts.tsv", 4)
        self.assertEqual((refused["used_ppm"], refused["newest_ms"], refused["state"]), ("", "", "no-rate"))
        lines = seconds(END - 19000, END - 10000, cpu_free=None) + seconds(END - 9000, END, cpu_free=16000)
        barn = self.folder("barn", s075900000=lines, m000000000=meter(END, "mean", cpu_heat=None, write_kib=0))
        self.run_it("--meter", barn)
        row = self.row()
        self.assertEqual((row["cpu_heat"], row["write_kib"], row["disk1_free_kib"]), ("", "0", ""))
        self.assertEqual(row["cpu_permille"], curve_of(59, "0", 1))
        self.assertEqual(row["mem_permille"], curve_of(58, "750", 2))

    def test_a_stopped_meter_gives_an_old_time_and_no_flat_line(self):
        stop = END - 240000
        lines, minute = seconds(END - 900000, stop), meter(stop, "mean")
        self.run_it("--meter", self.folder("barn", s074500000=lines, m000000000=minute))
        row = self.row()
        self.assertEqual((row["newest_ms"], row["curve_end_ms"]), ("1799999820000", str(END)))
        self.assertEqual(row["cpu_permille"], curve_of(0, "750", 36))
        old = END - 2400000
        self.run_it("--meter", self.folder("shed", s072000000=seconds(old - 60000, old), m000000000=meter(old, "mean")))
        row = self.row()
        self.assertEqual((row["newest_ms"], row["cpu_permille"]), ("1799997660000", "," * 59))

    def test_without_one_input_the_other_table_is_written(self):
        gone, barn = self.work / "gone", self.folder("barn", m000000000=meter(END, "mean"))
        (self.out / "accounts.tsv").write_text("old\n")
        code, said = self.run_it("--windows", gone, "--meter", barn)
        self.assertEqual((code, self.table("accounts.tsv")), (3, "old\n"))
        self.assertEqual(said, ["accounts.tsv is not written: %s: it cannot be read (FileNotFoundError)" % gone])
        self.assertEqual(self.row()["machine"], "barn")
        (self.out / "accounts.tsv").unlink()
        (self.out / "machines.tsv").unlink()
        code, said = self.run_it("--windows", self.windows)
        self.assertEqual((code, said), (3, ["machines.tsv is not written: no --meter was given"]))
        self.assertEqual(os.listdir(self.out), ["accounts.tsv"])

    def test_one_lost_folder_does_not_hide_the_others(self):
        barn, shed = self.folder("a", m000000000=meter(END, "mean")), self.folder("b", m000000000="")
        attic = self.folder("c", m000000000=meter(END - 60000, "mean", "attic"))
        code, said = self.run_it("--windows", self.windows, "--meter", barn, "--meter", shed, "--meter", attic)
        self.assertEqual((code, said), (3, ["meter folder %s: it has no line of a minute" % shed]))
        self.assertEqual([self.row(place=place)["machine"] for place in (1, 2)], ["attic", "barn"])

    def test_the_edges_of_a_slot(self):
        lines = "".join(meter(END - back) for back in (600000, 599999, 10000, 9999)) + meter(END + 1)
        self.run_it("--meter", self.folder("barn", s075000000=lines, m000000000=meter(END, "mean")))
        self.assertEqual(self.row()["cpu_permille"], "750" + "," * 58 + "750,750")

    def test_a_mean_counts_the_passed_time(self):
        lines = meter(END - 3000, cpu_free=16000) + meter(END, cpu_free=0, span_ms=3000)
        self.run_it("--meter", self.folder("barn", s075900000=lines, m000000000=meter(END, "mean")))
        self.assertEqual(self.row()["cpu_permille"], curve_of(59, "750", 1))
        self.run_it("--meter", self.folder("shed", s075900000=meter(END, cpu_free=5333), m000000000=meter(END, "mean")))
        self.assertEqual(self.row()["cpu_permille"], curve_of(59, "666", 1))

    def test_lines_of_several_files_make_one_curve(self):
        files = {"s074000000": seconds(END - 800000, END - 300000), "s075600000": seconds(END - 299000, END)}
        self.run_it("--meter", self.folder("barn", m000000000=meter(END, "mean"), **files))
        self.assertEqual(self.row()["cpu_permille"], ",".join(["750"] * 60))

    def test_damaged_lines_do_not_count(self):
        good = meter(END - 1000)
        wrong = meter(END, cpu_free="-1") + meter(END, cpu_free=0, whole=0)
        lines = "at_ms,span_ms\n" + good + wrong + meter(END, cpu_free=0)[:-1]
        self.run_it("--meter", self.folder("barn", s075900000=lines, m000000000=meter(END, "mean") + "18000"))
        self.assertEqual(self.row()["cpu_permille"], curve_of(59, "750", 1))

    def test_wrong_windows_are_refused_with_the_line(self):
        cases = {
            WINDOWS + "omar\tseven_day\n": "line 4 has 2 columns, not 10",
            WINDOWS.replace("300000", "3e5"): "line 1 is not a line of usage-windows",
            WINDOWS.replace("\t1\t", "\t2\t"): "line 2 is not a line of usage-windows",
            WINDOWS[:-1]: "its last line has no end",
            WINDOWS.splitlines(True)[2] * 257: "it gives 257 rows in 15013 bytes, more than a screen takes",
        }
        for text, reason in cases.items():
            self.windows.write_text(text)
            code, said = self.run_it("--windows", self.windows)
            self.assertEqual((code, said[0]), (3, "accounts.tsv is not written: %s: %s" % (self.windows, reason)))
        self.windows.write_text("")
        self.run_it("--windows", self.windows)
        self.assertEqual(self.table("accounts.tsv"), ACCOUNTS.splitlines(True)[0])

    def test_wrong_calls(self):
        for arguments in ([], ["--windows", "x"], ["out", "--windows"], ["out", "--other", "x"], ["out", "x"],
                          ["out", "--windows", "x", "--windows", "y"]):
            said = []
            self.assertEqual(figures.main(arguments, NOW, said.append), 1)
            self.assertEqual(said, ["figures.py OUT [--windows FILE] [--meter FOLDER]...: the tables accounts.tsv and "
                                    "machines.tsv for a screen."])
        said = []
        call = [str(self.work / "none"), "--windows", str(self.windows)]
        self.assertEqual(figures.main(call, NOW, said.append), 2)
        self.assertEqual(said, ["%s cannot be written (FileNotFoundError)" % (self.work / "none")])

    def test_the_places_are_those_of_hwline(self):
        names = re.findall(r'"([a-z0-9_]+)"', NAMES.read_text())[: figures.FIELDS]
        self.assertEqual(names[-1], "whole")
        self.assertEqual({name: names.index(name) for name in figures.PLACE}, figures.PLACE)


if __name__ == "__main__":
    unittest.main()
