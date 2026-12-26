"""End-to-end tests for tools/lake/use/use.py covering every requirement of issue #1462."""

import datetime
import pathlib
import shutil
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from use_world import DAY_S, EPOCH_DAY, UseWorld, at_us, day_text, now_s, write_parts_file
import lake_files


class UseTest(UseWorld):
    def report_rows(self, kind, *words):
        self.assertEqual(self.run_use(["report", "--kind", kind, *words]), 0, self.err)
        lines = self.out.rstrip("\n").split("\n")
        head = lines[0].split("\t")
        return [dict(zip(head, line.split("\t"))) for line in lines[1:]]

    def open_screen(self, offset, people, role=1, screen="desk", uses=(), sees=(), version="v1"):
        """Each of `people` opens `screen` once on day `offset`, sees the elements of `sees` and `uses`, and uses those of `uses`."""
        day = day_text(offset)
        for person in people:
            visit = (offset + 100) * 100000 + role * 10000 + person
            fields = {"version": version, "time_us": at_us(offset)}
            self.add_visit(day, visit, role * 10000 + person, role=role, **fields)
            self.add_seen(day, visit, 1, 1, screen, "", **fields)
            for place, element in enumerate(tuple(uses) + tuple(sees), 2):
                self.add_seen(day, visit, place, 1, screen, element, **fields)
            for place, element in enumerate(uses, 50):
                self.add_seen(day, visit, place, 2, screen, element, **fields)

    def test_thousand_opens_by_five_and_five_hundred(self):
        day = day_text(0)
        for index in range(1000):
            person = (index % 5) + 1
            visit = 10000 + index
            self.add_visit(day, visit, person, role=1)
            self.add_seen(day, visit, 1, 1, "small_group", "")
        for index in range(1000):
            person = 1000 + (index % 500)
            visit = 20000 + index
            self.add_visit(day, visit, person, role=1)
            self.add_seen(day, visit, 1, 1, "large_group", "")
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        rows = {(r["screen"], r["role"]): r for r in self.read_table("screens", day)}
        self.assertEqual(rows[("small_group", "all")]["opens"], 1000)
        self.assertEqual(rows[("small_group", "all")]["people_at_most"], 5)
        self.assertEqual(rows[("large_group", "all")]["opens"], 1000)
        self.assertEqual(rows[("large_group", "all")]["people_at_most"], 500)

    def test_four_weeks_never_count_people(self):
        for offset in range(-27, 1):
            day = day_text(offset)
            for person in range(1, 7):
                visit = (offset + 100) * 100 + person
                self.add_visit(day, visit, person, role=1, time_us=at_us(offset))
                self.add_seen(day, visit, 1, 1, "counts", "", time_us=at_us(offset))
                self.add_seen(day, visit, 2, 1, "counts", "plus", time_us=at_us(offset))
                self.add_seen(day, visit, 3, 2, "counts", "plus", time_us=at_us(offset))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        for kind, count in (("screens", 2), ("elements", 2), ("breakdowns", 4), ("paths", 3)):
            rows = self.report_rows(kind)
            self.assertEqual(len(rows), count, self.out)
            for row in rows:
                self.assertEqual(row["max_day_people_at_most"], "6", kind)
                self.assertEqual(row["days_used"], "28", kind)
                self.assertEqual(row["days_not_known"], "0", kind)
                self.assertEqual(row["people_summary"], "at most 6 on one day, on 28 days", kind)

    def test_days_under_the_limit_are_not_called_unused(self):
        parts = self.home / "parts.tsv"
        write_parts_file(parts, [("desk", "save"), ("desk", "hidden"), ("desk", "idle")])
        self.configure("parts v1 %s" % parts)
        self.open_screen(-1, range(1, 5), uses=("save",), sees=("hidden",))
        self.open_screen(0, range(1, 6), sees=("idle",))
        self.add_trouble(day_text(-1), (99 * 100000) + 10001, 60, 5, "desk", "save", time_us=at_us(-1))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        rows = {(r["element"], r["role"]): r for r in self.report_rows("elements")}
        for role in ("1", "all"):
            for element in ("save", "hidden"):
                row = rows[(element, role)]
                self.assertEqual((row["visible_status"], row["used_status"]), ("not_known", "not_known"))
                self.assertEqual((row["visible_count"], row["used_count"], row["max_day_people_at_most"]), ("", "", ""))
                self.assertEqual((row["days_used"], row["days_not_known"]), ("0", "1"))
                self.assertEqual(row["people_summary"], "not known on 1 days")
            self.assertEqual((rows[("idle", role)]["visible_status"], rows[("idle", role)]["visible_count"]), ("counted", ""))
        only = {r["element"]: r for r in self.report_rows("elements", "--to", day_text(-1))}
        self.assertEqual((only["save"]["used_status"], only["save"]["people_summary"]), ("too_few", "too few"))
        screens = {r["role"]: r for r in self.report_rows("screens")}
        for role in ("1", "all"):
            self.assertEqual((screens[role]["opens"], screens[role]["tap_repeated"], screens[role]["days_not_known"]), ("5", "", "1"))
            self.assertEqual(screens[role]["people_summary"], "at most 5 on one day, on 1 days, not known on 1 days")

    def test_rare_is_not_said_with_a_day_under_the_limit(self):
        for repeat in range(20):
            self.open_screen(-1, range(repeat * 5 + 1, repeat * 5 + 6))
        self.add_seen(day_text(-1), 99 * 100000 + 10001, 60, 2, "desk", "cold", time_us=at_us(-1))
        self.open_screen(0, range(1, 4), uses=("cold",))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        first = {r["role"]: r for r in self.report_rows("elements", "--to", day_text(-1))}
        self.assertEqual((first["all"]["used_status"], first["all"]["people_summary"]), ("rare", "too few"))
        both = {r["role"]: r for r in self.report_rows("elements")}
        self.assertEqual((both["all"]["used_status"], both["all"]["days_used"], both["all"]["days_not_known"]), ("not_known", "1", "1"))

    def test_the_largest_day_does_not_speak_for_days_without_a_number(self):
        self.open_screen(-1, range(1, 7), uses=("save", "cold"))
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day_text(-1)]), 0, self.err)
        self.configure("limit 10")
        self.open_screen(0, range(1, 10), uses=("save",))
        self.open_screen(0, range(10, 11), uses=("cold",))
        self.open_screen(0, range(11, 131))
        self.open_screen(1, range(1, 10), uses=("save", "cold"))
        self.flush_raw()
        for offset in (0, 1):
            self.assertEqual(self.run_use(["build", "--day", day_text(offset)], now=now_s(2)), 0, self.err)
        day_rows = self.read_table("elements", day_text(0))
        self.assertEqual({(r["element"], r["used_status"]) for r in day_rows}, {("save", "few people"), ("cold", "rare")})
        for words, end in ((["--to", day_text(0)], ""), ([], ", not known on 1 days")):
            rows = self.report_rows("elements", *words)
            self.assertEqual(len(rows), 4)
            for row in rows:
                self.assertEqual((row["max_day_people_at_most"], row["days_used"], row["days_without_number"]), ("6", "2", "1"))
                self.assertEqual(row["people_summary"], "at most 6 on one day, on 2 days, without a number on 1 of them" + end)

    def test_a_role_not_known_lifts_the_limit_of_one_day(self):
        self.configure("limit 3", "agreed 2026-01-01")
        self.open_screen(-1, range(1, 4), uses=("save",))
        self.open_screen(0, range(1, 4), uses=("save",))
        self.open_screen(0, range(1, 2), role=0, uses=("save",))
        self.open_screen(0, range(4, 6))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        rows = {r["role"]: r for r in self.report_rows("elements")}
        self.assertEqual((rows["1"]["days_without_number"], rows["1"]["days_not_known"]), ("0", "1"))
        self.assertEqual(rows["all"]["people_summary"], "at most 3 on one day, on 2 days, without a number on 1 of them")

    def test_role_rows_say_which_days_are_missing(self):
        self.open_screen(-2, range(1, 11), role=1, uses=("save",))
        self.open_screen(-1, range(1, 7), role=1, uses=("save",))
        self.open_screen(-1, range(1, 7), role=2, uses=("save",))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        for kind in ("screens", "elements"):
            rows = {r["role"]: r for r in self.report_rows(kind)}
            self.assertEqual(rows["1"]["people_summary"], "at most 10 on one day, on 2 days", kind)
            self.assertEqual(rows["2"]["people_summary"], "at most 6 on one day, on 1 days", kind)
        self.open_screen(0, range(1, 21), role=1, uses=("save",))
        self.open_screen(0, range(1, 3), role=2, uses=("save",))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        for kind in ("screens", "elements"):
            rows = {r["role"]: r for r in self.report_rows(kind)}
            self.assertEqual(rows["1"]["people_summary"], "at most 10 on one day, on 2 days, not known on 1 days", kind)
            self.assertEqual(rows["2"]["days_not_known"], "1", kind)
            self.assertEqual(rows["all"]["people_summary"], "at most 22 on one day, on 3 days", kind)
        self.assertEqual({r["role"]: r["used_count"] for r in self.report_rows("elements")}, {"1": "", "2": "", "all": "44"})

    def test_page_that_nobody_opened_is_not_too_few(self):
        parts = self.home / "parts.tsv"
        write_parts_file(parts, [("desk", "save"), ("empty", "go"), ("four", "go")])
        self.configure("parts v1 %s" % parts)
        self.open_screen(0, range(1, 7))
        self.open_screen(0, range(11, 15), screen="four")
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        screens = {r["screen"]: r for r in self.report_rows("screens")}
        self.assertEqual([screens["empty"][name] for name in ("opens", "sessions", "max_day_people_at_most", "days_used", "tap_beside")], ["0"] * 5)
        self.assertEqual((screens["empty"]["people_summary"], screens["empty"]["days_not_known"]), ("nobody", "0"))
        self.assertEqual((screens["four"]["opens"], screens["four"]["people_summary"], screens["four"]["days_not_known"]), ("", "too few", "1"))
        elems = {r["screen"]: r for r in self.report_rows("elements")}
        self.assertEqual((elems["empty"]["visible_status"], elems["empty"]["used_status"], elems["empty"]["visible_count"]), ("never_visible", "none", "0"))
        self.assertEqual((elems["four"]["visible_status"], elems["four"]["used_status"], elems["four"]["visible_count"]), ("too_few", "too_few", ""))
        self.open_screen(1, range(11, 15), screen="empty")
        self.flush_raw()
        self.assertEqual(self.run_use(["build"], now=now_s(2)), 0, self.err)
        later = {r["screen"]: r for r in self.report_rows("screens")}
        self.assertEqual((later["empty"]["opens"], later["empty"]["max_day_people_at_most"], later["empty"]["people_summary"]), ("", "", "not known on 1 days"))

    def test_trouble_of_one_person_is_not_the_rest_of_the_screen(self):
        self.open_screen(0, range(1, 7))
        for person in range(1, 7):
            self.add_trouble(day_text(0), 100 * 100000 + 10000 + person, 2, 5, "desk", "alpha" if person < 6 else "beta")
            self.add_trouble(day_text(0), 100 * 100000 + 10000 + person, 3, 1, "desk", "gamma" if person < 6 else "")
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        for row in self.read_table("screens", day_text(0)):
            self.assertEqual((row["tap_repeated"], row["tap_on_nothing"]), (6, 6))
        rows = self.read_table("elements", day_text(0))
        self.assertEqual({(r["element"], r["tap_repeated"]) for r in rows}, {("alpha", None), ("beta", None), ("gamma", 0)})
        self.assertEqual({(r["element"], r["tap_on_nothing"]) for r in rows}, {("alpha", 0), ("beta", 0), ("gamma", None)})

    def test_seen_and_not_used_says_nobody(self):
        self.configure("staff 7")
        self.open_screen(-1, range(1, 8), sees=("idle", "mixed"))
        self.open_screen(0, range(1, 8), sees=("idle",))
        self.open_screen(0, range(1, 4), sees=("mixed",))
        self.add_seen(day_text(0), 100 * 100000 + 10001, 60, 2, "desk", "mixed")
        self.open_screen(0, range(1, 8), role=7, screen="admin", sees=("reset",))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        self.assertEqual({r["used_people_at_most"] for r in self.read_table("elements", day_text(0)) if r["element"] in ("idle", "reset")}, {0})
        rows = {r["element"]: r for r in self.report_rows("elements")}
        for element, seen in (("idle", "14"), ("reset", "7")):
            row = rows[element]
            self.assertEqual((row["visible_count"], row["used_status"], row["used_count"]), (seen, "none", "0"))
            self.assertEqual((row["max_day_people_at_most"], row["days_used"], row["people_summary"]), ("0", "0", "nobody"))
        self.assertEqual((rows["mixed"]["max_day_people_at_most"], rows["mixed"]["people_summary"]), ("", "too few"))

    def test_breakdowns_and_paths_say_which_days_are_missing(self):
        for offset, others in ((-1, 0), (0, 2)):
            self.open_screen(offset, range(1, 11 + 10 * (offset + 1)))
            for person in range(101, 101 + others):
                visit = 5000 + person
                self.add_visit(day_text(offset), visit, person, role=1, browser=3, time_us=at_us(offset))
                self.add_seen(day_text(offset), visit, 1, 1, "side", "", time_us=at_us(offset))
        self.open_screen(1, range(1, 4), screen="side")
        self.flush_raw()
        self.assertEqual(self.run_use(["build"], now=now_s(2)), 0, self.err)
        browsers = {r["bucket"]: r for r in self.report_rows("breakdowns") if r["dimension"] == "browser"}
        self.assertEqual(browsers["chrome"]["people_summary"], "at most 10 on one day, on 1 days, not known on 2 days")
        self.assertEqual(browsers["all"]["people_summary"], "at most 22 on one day, on 1 days, not known on 2 days")
        paths = self.report_rows("paths")
        self.assertEqual([(r["path"], r["people_summary"]) for r in paths], [("desk||visible", "at most 20 on one day, on 2 days, not known on 1 days")])

    def test_three_people_all_day_is_not_rare(self):
        day = day_text(0)
        for person in range(1, 11):
            for repeat in range(10):
                visit = person * 100 + repeat
                self.add_visit(day, visit, person, role=1)
                self.add_seen(day, visit, 1, 1, "board", "")
                self.add_seen(day, visit, 2, 1, "board", "hot")
                self.add_seen(day, visit, 3, 1, "board", "cold")
                self.add_seen(day, visit, 4, 1, "board", "edge")
        for person in (1, 2, 3):
            for repeat in range(10):
                visit = person * 100 + repeat
                self.add_seen(day, visit, 5, 2, "board", "hot")
        self.add_seen(day, 100, 6, 2, "board", "cold")
        self.add_seen(day, 100, 7, 2, "board", "edge")
        self.add_seen(day, 101, 7, 2, "board", "edge")
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        elems = {r["element"]: r for r in self.read_table("elements", day) if r["role"] == "all"}
        self.assertEqual(elems["hot"]["used_status"], "few people")
        self.assertIsNone(elems["hot"]["used_count"])
        self.assertIsNone(elems["hot"]["used_people_at_most"])
        self.assertEqual(elems["cold"]["used_status"], "rare")
        self.assertIsNone(elems["cold"]["used_count"])
        self.assertEqual(elems["edge"]["used_status"], "few people")
        self.assertIsNone(elems["edge"]["used_count"])

    def test_r15_four_people_are_too_few(self):
        day = day_text(0)
        for screen_idx, (screen, count) in enumerate((("four", 4), ("five", 5), ("six", 6)), 1):
            for person in range(1, count + 1):
                visit = screen_idx * 1000 + person
                self.add_visit(day, visit, person, role=1)
                self.add_seen(day, visit, 1, 1, screen, "")
        for person in range(1, 11):
            visit = 50000 + person
            self.add_visit(day, visit, person, role=1)
            self.add_seen(day, visit, 1, 1, "split_roles", "")
            self.add_seen(day, visit, 2, 1, "split_roles", "btn")
            self.add_seen(day, visit, 3, 2, "split_roles", "btn")
        for person in range(101, 105):
            visit = 60000 + person
            self.add_visit(day, visit, person, role=2)
            self.add_seen(day, visit, 1, 1, "split_roles", "")
        for person in range(1, 6):
            visit = 70000 + person
            self.add_visit(day, visit, person, role=1)
            self.add_seen(day, visit, 1, 1, "elem_split", "")
            self.add_seen(day, visit, 2, 1, "elem_split", "act")
            if person <= 2:
                self.add_seen(day, visit, 3, 2, "elem_split", "act")
        for person in range(11, 17):
            visit = 80000 + person
            self.add_visit(day, visit, person, role=2)
            self.add_seen(day, visit, 1, 1, "elem_split", "")
            self.add_seen(day, visit, 2, 1, "elem_split", "act")
            self.add_seen(day, visit, 3, 2, "elem_split", "act")
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        screens = self.read_table("screens", day)
        by_screen = {}
        for row in screens:
            by_screen.setdefault(row["screen"], {})[row["role"]] = row
        self.assertEqual(by_screen["four"]["all"]["status"], "too_few")
        self.assertIsNone(by_screen["four"]["all"]["opens"])
        self.assertIsNone(by_screen["four"]["all"]["people_at_most"])
        self.assertEqual(by_screen["five"]["all"]["status"], "ok")
        self.assertEqual(by_screen["five"]["all"]["people_at_most"], 5)
        self.assertEqual(by_screen["six"]["all"]["people_at_most"], 6)
        self.assertEqual(list(by_screen["split_roles"]), ["all"])
        self.assertEqual(by_screen["split_roles"]["all"]["people_at_most"], 14)
        elems = [r for r in self.read_table("elements", day) if r["screen"] == "elem_split" and r["element"] == "act"]
        self.assertEqual([r["role"] for r in elems], ["all"])
        self.assertEqual(elems[0]["used_people_at_most"], 8)

    def test_r15_limit_setting_agreed_and_guest(self):
        day = day_text(0)
        self.configure("limit 3")
        self.assertEqual(self.run_use(["build", "--day", day]), 2, self.err)
        self.assertIn("agreed", self.err)
        self.configure("limit 3", "agreed 2026-01-15", "guest 9")
        for person in range(1, 4):
            visit = 100 + person
            self.add_visit(day, visit, person, role=2)
            self.add_seen(day, visit, 1, 1, "member_only", "")
        for person in range(11, 15):
            visit = 200 + person
            self.add_visit(day, visit, person, role=9)
            self.add_seen(day, visit, 1, 1, "guest_only", "")
        for person in range(21, 26):
            visit = 300 + person
            self.add_visit(day, visit, person, role=9)
            self.add_seen(day, visit, 1, 1, "guest_five", "")
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        by_screen = {r["screen"]: r for r in self.read_table("screens", day) if r["role"] == "all"}
        self.assertEqual(by_screen["member_only"]["status"], "ok")
        self.assertEqual(by_screen["member_only"]["people_at_most"], 3)
        self.assertEqual(by_screen["guest_only"]["status"], "too_few")
        self.assertIsNone(by_screen["guest_only"]["people_at_most"])
        self.assertEqual(by_screen["guest_five"]["status"], "ok")
        self.assertEqual(by_screen["guest_five"]["people_at_most"], 5)

    def test_r15_staff_never_shown_by_person(self):
        day = day_text(0)
        self.configure("staff 7")
        for person in range(1, 7):
            visit = 100 + person
            self.add_visit(day, visit, person, role=7, brand="b1", browser=1, width_tens=100, height_tens=80, phase=2, length_s=20)
            self.add_seen(day, visit, 1, 1, "admin", "")
            self.add_seen(day, visit, 2, 1, "admin", "reset")
            self.add_seen(day, visit, 3, 2, "admin", "reset")
        for person in range(11, 17):
            visit = 200 + person
            self.add_visit(day, visit, person, role=1, brand="b1", browser=1, width_tens=100, height_tens=80, phase=2, length_s=20)
            self.add_seen(day, visit, 1, 1, "admin", "")
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        screens = {r["role"]: r for r in self.read_table("screens", day)}
        self.assertIsNone(screens["7"]["people_at_most"])
        self.assertIsNone(screens["all"]["people_at_most"])
        self.assertEqual(screens["1"]["people_at_most"], 6)
        elems = {r["role"]: r for r in self.read_table("elements", day) if r["element"] == "reset"}
        self.assertIsNone(elems["7"]["people_at_most"])
        self.assertIsNone(elems["7"]["used_people_at_most"])
        self.assertIsNone(elems["all"]["people_at_most"])
        self.assertIsNone(elems["all"]["used_people_at_most"])
        self.assertEqual(elems["1"]["people_at_most"], 0)
        for row in self.read_table("breakdowns", day):
            self.assertIsNone(row["people_at_most"])
        for row in self.read_table("paths", day):
            self.assertIsNone(row["people_at_most"])

    def test_r16_no_session_in_the_sums(self):
        day = day_text(0)
        visit_markers = [987654321098765 + i for i in range(6)]
        mark_markers = [112233445566778 + i for i in range(6)]
        for visit, mark in zip(visit_markers, mark_markers):
            self.add_visit(day, visit, mark, role=1, phase=2, length_s=15)
            self.add_seen(day, visit, 1, 1, "pay", "")
            self.add_seen(day, visit, 2, 1, "pay", "confirm")
            self.add_seen(day, visit, 3, 2, "pay", "confirm")
            self.add_trouble(day, visit, 4, 1, "pay", "blank")
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        forbidden = {"visit", "mark", "hub", "file_start", "start", "source", "number"}
        for table in ("screens", "elements", "breakdowns", "paths"):
            rows = self.read_table(table, day)
            self.assertTrue(rows, table)
            self.assertFalse(forbidden.intersection(rows[0].keys()), table)
            blob = str(rows)
            for marker in visit_markers + mark_markers:
                self.assertNotIn(str(marker), blob)
        for rel in self.use_files():
            raw_bytes = (self.lake / rel).read_bytes()
            for marker in visit_markers + mark_markers:
                self.assertNotIn(str(marker).encode("ascii"), raw_bytes)
                self.assertNotIn(marker.to_bytes(8, "little"), raw_bytes)
                self.assertNotIn(marker.to_bytes(8, "big"), raw_bytes)
        shutil.rmtree(self.lake / "measure")
        self.assertEqual(self.run_use(["report", "--kind", "all"]), 0, self.err)
        for marker in visit_markers + mark_markers:
            self.assertNotIn(str(marker), self.out)
        self.assertIn("pay", self.out)

    def test_old_version_element_is_not_unused(self):
        day1 = day_text(-1)
        day2 = day_text(0)
        p1 = self.home / "parts_v1.tsv"
        p2 = self.home / "parts_v2.tsv"
        write_parts_file(p1, [("home", "shared"), ("home", "legacy")])
        write_parts_file(p2, [("home", "shared")])
        self.configure("parts v1 %s" % p1, "parts v2 %s" % p2)
        for person in range(1, 6):
            self.add_visit(day1, 100 + person, person, role=1, version="v1", time_us=at_us(-1))
            self.add_seen(day1, 100 + person, 1, 1, "home", "", version="v1", time_us=at_us(-1))
            self.add_visit(day2, 200 + person, person, role=1, version="v2", time_us=at_us(0))
            self.add_seen(day2, 200 + person, 1, 1, "home", "", version="v2", time_us=at_us(0))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        day1_elems = {r["element"]: r for r in self.read_table("elements", day1) if r["role"] == "all"}
        day2_elems = {r["element"]: r for r in self.read_table("elements", day2) if r["role"] == "all"}
        self.assertIn("legacy", day1_elems)
        self.assertEqual(day1_elems["legacy"]["visible_status"], "never_visible")
        self.assertEqual(day1_elems["legacy"]["visible_count"], 0)
        self.assertNotIn("legacy", day2_elems)
        self.assertEqual(self.run_use(["report", "--kind", "elements", "--current-version", "v2"]), 0, self.err)
        lines = self.out.strip().splitlines()
        head = lines[0].split("\t")
        by_key = {}
        for line in lines[1:]:
            row = dict(zip(head, line.split("\t")))
            by_key[(row["version"], row["element"])] = row
        self.assertEqual(by_key[("v1", "legacy")]["visible_status"], "gone")
        self.assertEqual(by_key[("v1", "legacy")]["used_status"], "gone")
        self.assertEqual(by_key[("v1", "legacy")]["people_summary"], "gone")
        self.assertEqual(by_key[("v2", "shared")]["visible_status"], "never_visible")
        self.assertEqual(self.run_use(["report", "--kind", "elements", "--current-version", "v99"]), 2, self.err)

    def test_never_visible_distinct_from_seen_not_used(self):
        day = day_text(0)
        parts = self.home / "parts.tsv"
        write_parts_file(parts, [("home", "hidden_btn"), ("home", "seen_btn")])
        self.configure("parts v1 %s" % parts)
        for person in range(1, 6):
            self.add_visit(day, 100 + person, person, role=1)
            self.add_seen(day, 100 + person, 1, 1, "home", "")
            self.add_seen(day, 100 + person, 2, 1, "home", "seen_btn")
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        elems = {r["element"]: r for r in self.read_table("elements", day) if r["role"] == "all"}
        self.assertEqual(elems["hidden_btn"]["visible_count"], 0)
        self.assertEqual(elems["hidden_btn"]["visible_status"], "never_visible")
        self.assertEqual(elems["hidden_btn"]["used_count"], 0)
        self.assertEqual(elems["hidden_btn"]["used_status"], "none")
        self.assertEqual(elems["seen_btn"]["visible_count"], 5)
        self.assertEqual(elems["seen_btn"]["visible_status"], "counted")
        self.assertEqual(elems["seen_btn"]["used_count"], 0)
        self.assertEqual(elems["seen_btn"]["used_status"], "none")

    def test_restart_counts_twice_and_says_at_most(self):
        day = day_text(0)
        self.configure("limit 1", "agreed 2026-01-01")
        self.add_visit(day, 1, 555, role=1, start=1)
        self.add_seen(day, 1, 1, 1, "home", "", start=1)
        self.add_visit(day, 2, 555, role=1, start=1)
        self.add_seen(day, 2, 1, 1, "home", "", start=1)
        self.add_visit(day, 3, 555, role=1, start=2)
        self.add_seen(day, 3, 1, 1, "home", "", start=2)
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        row = self.read_table("screens", day)[0]
        self.assertEqual(row["sessions"], 3)
        self.assertEqual(row["people_at_most"], 2)
        self.assertEqual(self.run_use(["report", "--kind", "screens"]), 0, self.err)
        self.assertIn("at most 2 on one day, on 1 days", self.out)

    def test_same_day_twice_same_bytes(self):
        day = day_text(0)
        for person in range(1, 7):
            self.add_visit(day, 100 + person, person, role=1, phase=2, length_s=45, browser=1, width_tens=128, height_tens=72, brand="nova")
            self.add_seen(day, 100 + person, 1, 1, "home", "")
            self.add_seen(day, 100 + person, 2, 1, "home", "go")
            self.add_seen(day, 100 + person, 3, 2, "home", "go")
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        first = {rel: (self.lake / rel).read_bytes() for rel in self.use_files()}
        self.assertTrue(first)
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        second = {rel: (self.lake / rel).read_bytes() for rel in self.use_files()}
        self.assertEqual(first, second)

    def test_ghost_taps_and_forms_left(self):
        day = day_text(0)
        for person in range(1, 7):
            visit = 100 + person
            self.add_visit(day, visit, person, role=1)
            self.add_seen(day, visit, 1, 1, "form", "")
            self.add_trouble(day, visit, 2, 1, "form", "")
            self.add_trouble(day, visit, 3, 7, "form", "email", touched=3)
            if person <= 2:
                self.add_trouble(day, visit, 4, 2, "form", "submit")
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        row = [r for r in self.read_table("screens", day) if r["role"] == "all"][0]
        self.assertEqual(row["tap_on_nothing"], 6)
        self.assertEqual(row["forms_left"], 6)
        self.assertIsNone(row["tap_beside"])
        self.assertEqual(row["tap_repeated"], 0)
        self.assertIsNone(row["forms_begun"])
        self.assertIsNone(row["forms_finished"])

    def test_paths_up_to_eight_steps_and_differencing(self):
        day = day_text(0)
        for person in range(1, 7):
            visit = 100 + person
            self.add_visit(day, visit, person, role=1)
            for step in range(1, 10):
                self.add_seen(day, visit, step, 1, "s%d" % step, "")
        for person in range(11, 16):
            visit = 200 + person
            self.add_visit(day, visit, person, role=1)
            self.add_seen(day, visit, 1, 1, "x", "")
            self.add_seen(day, visit, 2, 1, "y", "")
        self.add_visit(day, 300, 30, role=1)
        self.add_seen(day, 300, 1, 1, "x", "")
        self.add_seen(day, 300, 2, 1, "z", "")
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        paths = self.read_table("paths", day)
        max_len = max(r["length"] for r in paths)
        self.assertEqual(max_len, 8)
        x_paths = [r for r in paths if r["path"].startswith("x|")]
        self.assertEqual(len(x_paths), 1)
        self.assertEqual(x_paths[0]["sessions"], 6)

    def test_breakdowns_one_dimensional_and_suppression(self):
        day = day_text(0)
        for person in range(1, 7):
            self.add_visit(day, 100 + person, person, role=1, browser=1, width_tens=192, height_tens=108, brand="acme", phase=2, length_s=5)
            self.add_seen(day, 100 + person, 1, 1, "home", "")
        for person in range(11, 13):
            self.add_visit(day, 200 + person, person, role=1, browser=3, width_tens=128, height_tens=72, brand="rareb", phase=2, length_s=4000)
            self.add_seen(day, 200 + person, 1, 1, "home", "")
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        rows = self.read_table("breakdowns", day)
        dims = {r["dimension"] for r in rows}
        self.assertEqual(dims, {"length", "browser", "window_size", "brand"})
        by_browser = [r for r in rows if r["dimension"] == "browser"]
        self.assertEqual([r["bucket"] for r in by_browser], ["all"])
        self.assertEqual(by_browser[0]["sessions"], 8)

    def test_parts_and_config_refusals_and_exit_codes(self):
        bad_parts = self.home / "bad_parts.tsv"
        bad_parts.write_text("bad header\n", encoding="ascii")
        self.configure("parts v1 %s" % bad_parts)
        self.assertEqual(self.run_use(["build"]), 4, self.err)
        bad_hash = self.home / "bad_hash.tsv"
        write_parts_file(bad_hash, [("home", "btn")])
        lines = bad_hash.read_text(encoding="ascii").splitlines()
        cols = lines[1].split("\t")
        cols[1] = "deadbeef"
        bad_hash.write_text(lines[0] + "\n" + "\t".join(cols) + "\n", encoding="ascii")
        self.configure("parts v1 %s" % bad_hash)
        self.assertEqual(self.run_use(["build"]), 4, self.err)
        self.configure("unknown 1")
        self.assertEqual(self.run_use(["build"]), 2, self.err)
        self.configure("limit 3", "agreed 2026-02-30")
        self.assertEqual(self.run_use(["build"]), 2, self.err)
        self.configure("guest 1", "staff 1")
        self.assertEqual(self.run_use(["build"]), 2, self.err)
        self.configure()
        with lake_files.open_lake(str(self.lake), "use.lock"):
            self.assertEqual(self.run_use(["build"]), 7, self.err)

    def test_dry_run_and_retention(self):
        old_day = day_text(-732)
        kept_day = day_text(-731)
        for day_str, offset in ((old_day, -732), (kept_day, -731)):
            for person in range(1, 6):
                self.add_visit(day_str, abs(offset) * 100 + person, person, role=1, time_us=at_us(offset))
                self.add_seen(day_str, abs(offset) * 100 + person, 1, 1, "home", "", time_us=at_us(offset))
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--dry"], now=now_s(0)), 0, self.err)
        self.assertNotIn("build %s" % old_day, self.out)
        self.assertIn("build %s" % kept_day, self.out)
        self.assertEqual(self.use_files(), [])
        self.assertEqual(self.run_use(["build"], now=now_s(-730)), 0, self.err)
        self.assertTrue((self.lake / "use" / "screens" / ("%s.parquet" % old_day)).exists())
        self.assertEqual(self.run_use(["build"], now=now_s(0)), 0, self.err)
        self.assertFalse((self.lake / "use" / "screens" / ("%s.parquet" % old_day)).exists())
        self.assertTrue((self.lake / "use" / "screens" / ("%s.parquet" % kept_day)).exists())

    def test_anonymous_mark_zero_and_missing_visit_row(self):
        day = day_text(0)
        for index in range(1, 6):
            self.add_visit(day, 100 + index, 0, role=0)
            self.add_seen(day, 100 + index, 1, 1, "anon", "")
        for index in range(1, 6):
            self.add_seen(day, 900 + index, 1, 1, "orphan", "")
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        rows = {r["screen"]: r for r in self.read_table("screens", day) if r["role"] == "all"}
        self.assertEqual(rows["anon"]["status"], "ok")
        self.assertEqual(rows["anon"]["people_at_most"], 5)
        self.assertEqual(rows["orphan"]["status"], "ok")
        self.assertEqual(rows["orphan"]["people_at_most"], 5)

    def test_screen_trouble_role_differencing_end_to_end(self):
        day = day_text(0)
        for p in range(1, 7):
            v = 100 + p
            self.add_visit(day, v, p, role=1)
            self.add_seen(day, v, 1, 1, "home", "")
            if p <= 2:
                for k in range(5):
                    self.add_trouble(day, v, 2 + k, 2, "home", "")
        for p in range(11, 17):
            v = 200 + p
            self.add_visit(day, v, p, role=2)
            self.add_seen(day, v, 1, 1, "home", "")
            if p <= 15:
                self.add_trouble(day, v, 2, 2, "home", "")
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        rows = self.read_table("screens", day)
        self.assertEqual([r["role"] for r in rows], ["all"])
        self.assertEqual(rows[0]["tap_beside"], 15)

    def test_path_people_residual_end_to_end(self):
        day = day_text(0)
        for p in range(1, 6):
            v = 100 + p
            self.add_visit(day, v, p, role=1)
            self.add_seen(day, v, 1, 1, "a", "")
            self.add_seen(day, v, 2, 2, "b", "ok")
        for s in range(5):
            v = 200 + s
            self.add_visit(day, v, 6, role=1)
            self.add_seen(day, v, 1, 1, "a", "")
            self.add_seen(day, v, 2, 2, "c", "no")
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        rows = self.read_table("paths", day)
        self.assertEqual([r["length"] for r in rows], [1])
        self.assertEqual(rows[0]["sessions"], 10)
        self.assertEqual(rows[0]["people_at_most"], 6)

    def test_build_day_refuses_when_raw_missing(self):
        day = day_text(0)
        old_day = day_text(-732)
        for p in range(1, 7):
            self.add_visit(day, 100 + p, p, role=1)
            self.add_seen(day, 100 + p, 1, 1, "home", "")
            self.add_visit(old_day, 200 + p, p, role=1, time_us=at_us(-732))
            self.add_seen(old_day, 200 + p, 1, 1, "old_scr", "", time_us=at_us(-732))
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", old_day], now=now_s(-730)), 0, self.err)
        self.assertEqual(self.run_use(["build", "--day", day], now=now_s(-730)), 0, self.err)
        before = self.read_table("screens", day)
        old_parquet = self.lake / "use" / "screens" / ("%s.parquet" % old_day)
        self.assertEqual([r["role"] for r in before], ["1", "all"])
        self.assertTrue(old_parquet.exists())
        shutil.rmtree(self.lake / "measure")
        self.assertEqual(self.run_use(["build", "--day", day], now=now_s(0)), 3, self.err)
        self.assertEqual(self.read_table("screens", day), before)
        self.assertTrue(old_parquet.exists())

    def test_overlapping_roles_roll_up_end_to_end(self):
        day = day_text(0)
        for p in (1, 2, 3, 4, 5):
            self.add_visit(day, 100 + p, p, role=1)
            self.add_seen(day, 100 + p, 1, 1, "ov_screen", "")
        for p in (1, 2, 3, 4, 6):
            self.add_visit(day, 200 + p, p, role=2)
            self.add_seen(day, 200 + p, 1, 1, "ov_screen", "")
        for p in range(1, 11):
            self.add_visit(day, 300 + p, p, role=1)
            self.add_seen(day, 300 + p, 1, 1, "ov_elem", "")
            if p <= 5:
                self.add_seen(day, 300 + p, 2, 1, "ov_elem", "btn")
                self.add_seen(day, 300 + p, 3, 2, "ov_elem", "btn")
        for p in (1, 2, 3, 4, 5, 11, 12, 13, 14, 15):
            self.add_visit(day, 400 + p, p, role=2)
            self.add_seen(day, 400 + p, 1, 1, "ov_elem", "")
            if p in (1, 2, 3, 4, 11):
                self.add_seen(day, 400 + p, 2, 1, "ov_elem", "btn")
                self.add_seen(day, 400 + p, 3, 2, "ov_elem", "btn")
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        screens = [r for r in self.read_table("screens", day) if r["screen"] == "ov_screen"]
        self.assertEqual([r["role"] for r in screens], ["all"])
        self.assertEqual(screens[0]["people_at_most"], 6)
        elems = [r for r in self.read_table("elements", day) if r["screen"] == "ov_elem" and r["element"] == "btn"]
        self.assertEqual([r["role"] for r in elems], ["all"])
        self.assertEqual(elems[0]["used_people_at_most"], 6)

    def test_orphan_seen_keeps_guest_floor(self):
        day = day_text(0)
        self.configure("limit 3", "agreed 2026-01-01", "guest 9")
        for p in range(1, 4):
            self.add_seen(day, 900 + p, 1, 1, "checkout", "")
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        rows = self.read_table("screens", day)
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]["status"], "too_few")
        self.assertIsNone(rows[0]["opens"])
        self.assertIsNone(rows[0]["people_at_most"])

    def test_multiday_reports_preserve_suppressed_null(self):
        d1, d2 = day_text(-1), day_text(0)
        for p in range(1, 11):
            for r in range(10):
                v = 1000 + p * 10 + r
                self.add_visit(d1, v, p, role=1, time_us=at_us(-1))
                self.add_seen(d1, v, 1, 1, "board", "", time_us=at_us(-1))
                if p <= 3:
                    self.add_seen(d1, v, 2, 1, "board", "hot", time_us=at_us(-1))
                    self.add_seen(d1, v, 3, 2, "board", "hot", time_us=at_us(-1))
                if p == 1 and r == 0:
                    self.add_seen(d1, v, 4, 1, "board", "cold", time_us=at_us(-1))
                    self.add_seen(d1, v, 5, 2, "board", "cold", time_us=at_us(-1))
                if p == 1 and r < 2:
                    self.add_seen(d1, v, 6, 1, "board", "vis_only_few", time_us=at_us(-1))
                if p <= 6 and r == 0:
                    self.add_seen(d1, v, 7, 1, "board", "mix", time_us=at_us(-1))
                    self.add_seen(d1, v, 8, 2, "board", "mix", time_us=at_us(-1))
            if p <= 2:
                self.add_trouble(d1, 1000 + p * 10, 9, 2, "board", "", time_us=at_us(-1))
        for p in range(1, 11):
            v = 2000 + p
            self.add_visit(d2, v, p, role=1, time_us=at_us(0))
            self.add_seen(d2, v, 1, 1, "board", "", time_us=at_us(0))
            self.add_seen(d2, v, 2, 1, "board", "seen_once", time_us=at_us(0))
            if p <= 3:
                for k in range(10):
                    self.add_seen(d2, v, 3 + k, 2, "board", "mix", time_us=at_us(0))
        for p in range(1, 5):
            v = 3000 + p
            self.add_visit(d1, v, 100 + p, role=1, time_us=at_us(-1))
            self.add_seen(d1, v, 1, 1, "sparse", "", time_us=at_us(-1))
        for p in range(1, 7):
            v = 4000 + p
            self.add_visit(d2, v, 100 + p, role=1, time_us=at_us(0))
            self.add_seen(d2, v, 1, 1, "sparse", "", time_us=at_us(0))
        parts = self.home / "parts.tsv"
        write_parts_file(parts, [("board", "hot"), ("board", "cold"), ("board", "vis_only_few"), ("board", "mix"), ("board", "seen_once")])
        self.configure("parts v1 %s" % parts)
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        self.assertEqual(self.run_use(["report", "--kind", "elements", "--from", d1, "--to", d2]), 0, self.err)
        el_lines = self.out.strip().splitlines()
        el_head = el_lines[0].split("\t")
        elems = {}
        for line in el_lines[1:]:
            row = dict(zip(el_head, line.split("\t")))
            elems[row["element"]] = row
        self.assertEqual(elems["hot"]["visible_count"], "")
        self.assertEqual(elems["hot"]["used_count"], "")
        self.assertEqual(elems["hot"]["days_used"], "1")
        self.assertEqual(elems["cold"]["visible_count"], "")
        self.assertEqual(elems["cold"]["used_count"], "")
        self.assertEqual(elems["vis_only_few"]["visible_count"], "")
        self.assertEqual(elems["vis_only_few"]["used_count"], "0")
        self.assertEqual(elems["mix"]["used_count"], "")
        self.assertEqual(elems["mix"]["days_used"], "2")
        self.assertEqual(elems["seen_once"]["days_used"], "0")
        self.assertEqual(self.run_use(["report", "--kind", "screens", "--from", d1, "--to", d2]), 0, self.err)
        sc_lines = self.out.strip().splitlines()
        sc_head = sc_lines[0].split("\t")
        screens = {}
        for line in sc_lines[1:]:
            row = dict(zip(sc_head, line.split("\t")))
            screens[row["screen"]] = row
        self.assertEqual(screens["board"]["tap_beside"], "")
        self.assertEqual(screens["sparse"]["days_used"], "1")

    def test_multiday_staff_masks_max_and_few_people(self):
        d1, d2 = day_text(-1), day_text(0)
        self.configure("staff 7")
        for p in range(1, 7):
            self.add_visit(d1, 100 + p, p, role=7, time_us=at_us(-1))
            self.add_seen(d1, 100 + p, 1, 1, "admin", "", time_us=at_us(-1))
            self.add_seen(d1, 100 + p, 2, 1, "admin", "common_btn", time_us=at_us(-1))
            self.add_seen(d1, 100 + p, 3, 2, "admin", "common_btn", time_us=at_us(-1))
            if p <= 3:
                self.add_seen(d1, 100 + p, 4, 1, "admin", "rare_btn", time_us=at_us(-1))
                self.add_seen(d1, 100 + p, 5, 2, "admin", "rare_btn", time_us=at_us(-1))
            self.add_visit(d2, 200 + p, p, role=1, time_us=at_us(0))
            self.add_seen(d2, 200 + p, 1, 1, "admin", "", time_us=at_us(0))
            self.add_seen(d2, 200 + p, 2, 1, "admin", "common_btn", time_us=at_us(0))
            self.add_seen(d2, 200 + p, 3, 2, "admin", "common_btn", time_us=at_us(0))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        for kind in ("screens", "elements", "breakdowns", "paths"):
            self.assertEqual(self.run_use(["report", "--kind", kind]), 0, self.err)
            lines = self.out.strip().splitlines()
            head = lines[0].split("\t")
            for line in lines[1:]:
                row = dict(zip(head, line.split("\t")))
                if row.get("role") == "1":
                    self.assertEqual(row["people_summary"], "at most 6 on one day, on 1 days", kind)
                    continue
                self.assertEqual(row["max_day_people_at_most"], "", kind)
                self.assertEqual(row["people_summary"], "staff", kind)


if __name__ == "__main__":
    unittest.main()
