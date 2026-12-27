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

    def test_breakdown_all_counts_too_few_and_split_days(self):
        for offset, group in (
            (-2, ((1, 1), (2, 1), (3, 1), (4, 1))),
            (-1, ((11, 1), (12, 1), (13, 1), (14, 4), (15, 4), (16, 4))),
            (0, ((21, 1), (22, 1), (23, 1), (24, 1), (25, 1), (26, 4), (27, 4), (28, 4), (29, 3), (30, 3), (31, 3))),
        ):
            for person, browser in group:
                visit = (offset + 10) * 1000 + person
                self.add_visit(day_text(offset), visit, person, role=1, browser=browser, time_us=at_us(offset))
                self.add_seen(day_text(offset), visit, 1, 1, "desk", "", time_us=at_us(offset))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        browsers = {r["bucket"]: r for r in self.report_rows("breakdowns") if r["dimension"] == "browser"}
        self.assertEqual(set(browsers), {"all", "chrome", "other"})
        self.assertEqual((browsers["all"]["days_used"], browsers["all"]["days_not_known"]), ("1", "2"))
        self.assertEqual(browsers["all"]["people_summary"], "at most 6 on one day, on 1 days, not known on 2 days")
        self.assertEqual((browsers["chrome"]["days_used"], browsers["chrome"]["days_not_known"]), ("1", "2"))
        self.assertEqual((browsers["other"]["days_used"], browsers["other"]["days_not_known"]), ("1", "2"))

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
        self.assertTrue((self.lake / "use" / "demo" / "screens" / ("%s.parquet" % old_day)).exists())
        self.assertEqual(self.run_use(["build"], now=now_s(0)), 0, self.err)
        self.assertFalse((self.lake / "use" / "demo" / "screens" / ("%s.parquet" % old_day)).exists())
        self.assertTrue((self.lake / "use" / "demo" / "screens" / ("%s.parquet" % kept_day)).exists())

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
        old_parquet = self.lake / "use" / "demo" / "screens" / ("%s.parquet" % old_day)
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

    def test_row17_past_midnight_staff_evening_keeps_role_and_masks_people(self):
        d0, d1 = day_text(-1), day_text(0)
        self.configure("staff 7")
        for index in range(6):
            visit = 7000 + index
            mark = 701 + (index % 2)
            hour = 18 + index
            self.add_visit(d0, visit, mark, role=7, phase=1, time_us=at_us(-1, hour, 50))
            if index < 2:
                self.add_visit(d1, visit, mark, role=7, phase=2, length_s=10000, time_us=at_us(0, 2 + index, 10))
            elif index == 2:
                self.add_visit(d1, visit, 0, role=0, phase=2, length_s=10000, time_us=at_us(0, 3, 30))
            self.add_seen(d1, visit, 1, 1, "evening", "", time_us=at_us(0, 2, 10))
            self.add_seen(d1, visit, 2, 1, "evening", "save", time_us=at_us(0, 2, 10))
            self.add_seen(d1, visit, 3, 2, "evening", "save", time_us=at_us(0, 2, 10))
            self.add_trouble(d1, visit, 4, 2, "evening", "", time_us=at_us(0, 3, 30))
        for index in range(6):
            visit = 7200 + index
            mark = 720 + index
            self.add_visit(d0, visit, mark, role=7, phase=1, time_us=at_us(-1, 18 + index, 30))
            if index < 2:
                self.add_visit(d1, visit, mark, role=7, phase=2, length_s=9000, time_us=at_us(0, 2, 30))
            elif index == 2:
                self.add_visit(d1, visit, 0, role=0, phase=2, length_s=9000, time_us=at_us(0, 3, 10))
            self.add_seen(d1, visit, 1, 1, "evening_big", "", time_us=at_us(0, 2, 30))
            self.add_seen(d1, visit, 2, 1, "evening_big", "save", time_us=at_us(0, 2, 30))
            self.add_seen(d1, visit, 3, 2, "evening_big", "save", time_us=at_us(0, 2, 30))
            self.add_trouble(d1, visit, 4, 2, "evening_big", "", time_us=at_us(0, 3, 10))
        self.add_visit(d0, 8999, 899, role=3, phase=1, time_us=at_us(-1, 12, 0))
        self.add_visit(d0, 8999, 899, role=3, phase=2, length_s=60, time_us=at_us(-1, 12, 1))
        self.add_seen(d0, 8999, 1, 1, "ended_early", "", time_us=at_us(-1, 12, 0))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        screens = {}
        for row in self.read_table("screens", d1):
            screens.setdefault(row["screen"], {})[row["role"]] = row
        self.assertEqual(set(screens), {"evening", "evening_big"})
        self.assertEqual(screens["evening"]["all"]["status"], "too_few")
        self.assertIsNone(screens["evening"]["all"]["people_at_most"])
        self.assertEqual(set(screens["evening_big"]), {"7", "all"})
        for row in screens["evening_big"].values():
            self.assertEqual(row["status"], "ok")
            self.assertIsNone(row["people_at_most"])
        elems = [r for r in self.read_table("elements", d1) if r["screen"] == "evening_big"]
        self.assertEqual({r["role"] for r in elems}, {"7", "all"})
        for row in elems:
            self.assertIsNone(row["people_at_most"])
            self.assertIsNone(row["used_people_at_most"])
        paths = self.read_table("paths", d1)
        for row in paths:
            self.assertIsNone(row["people_at_most"])

    def test_row17_past_midnight_nonstaff_keeps_role_and_counts_one_person(self):
        d0, d1 = day_text(-1), day_text(0)
        for index in range(5):
            visit = 8000 + index
            self.add_visit(d0, visit, 201, role=2, phase=1, version="v1", time_us=at_us(-1, 23, 40 + index))
            self.add_seen(d1, visit, 1, 1, "night", "", version="", time_us=at_us(0, 1, index))
            self.add_seen(d1, visit, 2, 1, "night", "btn", version="", time_us=at_us(0, 1, index))
            self.add_seen(d1, visit, 3, 2, "night", "btn", version="", time_us=at_us(0, 1, index))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        screens = self.read_table("screens", d1)
        self.assertEqual(len(screens), 1)
        self.assertEqual(screens[0]["status"], "too_few")
        self.assertEqual(screens[0]["version"], "v1")
        for person in range(202, 206):
            visit = 8100 + person
            self.add_visit(d1, visit, person, role=2, phase=1, version="v1", time_us=at_us(0, 9, 0))
            self.add_seen(d1, visit, 1, 1, "night", "", version="v1", time_us=at_us(0, 9, 0))
        self.flush_raw(part_name="part-1-20260216T000000-1-1-1-2.parquet")
        self.assertEqual(self.run_use(["build", "--day", d1]), 0, self.err)
        screens = {r["role"]: r for r in self.read_table("screens", d1)}
        self.assertEqual(sorted(screens), ["2", "all"])
        self.assertEqual(screens["2"]["people_at_most"], 5)
        self.assertEqual(screens["all"]["people_at_most"], 5)
        elems = [r for r in self.read_table("elements", d1) if r["role"] == "all"]
        self.assertEqual(elems[0]["used_status"], "few people")
        self.assertIsNone(elems[0]["used_people_at_most"])

    def test_row17_past_midnight_nonstaff_zeroed_phase2_keeps_role_and_mark(self):
        d0, d1 = day_text(-1), day_text(0)
        for index in range(5):
            visit = 8200 + index
            self.add_visit(d0, visit, 301, role=2, phase=1, version="v1", time_us=at_us(-1, 23, 40 + index))
            self.add_visit(d1, visit, 0, role=0, phase=2, length_s=7200, version="", time_us=at_us(0, 2, index))
            self.add_seen(d1, visit, 1, 1, "night_p2", "", version="", time_us=at_us(0, 2, index))
            self.add_seen(d1, visit, 2, 1, "night_p2", "btn", version="", time_us=at_us(0, 2, index))
            self.add_seen(d1, visit, 3, 2, "night_p2", "btn", version="", time_us=at_us(0, 2, index))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        screens = self.read_table("screens", d1)
        self.assertEqual(len(screens), 1)
        self.assertEqual(screens[0]["role"], "all")
        self.assertEqual(screens[0]["status"], "too_few")
        self.assertEqual(screens[0]["version"], "v1")
        self.assertIsNone(screens[0]["people_at_most"])
        for person in range(302, 306):
            visit = 8300 + person
            self.add_visit(d1, visit, person, role=2, phase=1, version="v1", time_us=at_us(0, 9, 0))
            self.add_seen(d1, visit, 1, 1, "night_p2", "", version="v1", time_us=at_us(0, 9, 0))
        self.flush_raw(part_name="part-1-20260216T000000-1-1-1-2.parquet")
        self.assertEqual(self.run_use(["build", "--day", d1]), 0, self.err)
        screens = {r["role"]: r for r in self.read_table("screens", d1)}
        self.assertEqual(sorted(screens), ["2", "all"])
        self.assertEqual(screens["2"]["status"], "ok")
        self.assertEqual(screens["2"]["people_at_most"], 5)
        self.assertEqual(screens["2"]["sessions"], 9)
        self.assertEqual(screens["all"]["people_at_most"], 5)
        elems = [r for r in self.read_table("elements", d1) if r["role"] == "all"]
        self.assertEqual(len(elems), 1)
        self.assertEqual(elems[0]["used_status"], "few people")
        self.assertIsNone(elems[0]["used_people_at_most"])

    def test_row17_missing_start_row_with_and_without_staff(self):
        d1 = day_text(0)
        for index in range(1, 6):
            self.add_seen(d1, 9100 + index, 1, 1, "orphan", "", time_us=at_us(0))
            self.add_seen(d1, 9100 + index, 2, 1, "orphan", "go", time_us=at_us(0))
            self.add_seen(d1, 9100 + index, 3, 2, "orphan", "go", time_us=at_us(0))
            self.add_visit(d1, 9200 + index, 0, role=0, phase=1, time_us=at_us(0))
            self.add_seen(d1, 9200 + index, 1, 1, "real_guest", "", time_us=at_us(0))
            self.add_visit(d1, 9300 + index, 300 + index, role=1, phase=1, time_us=at_us(0))
            self.add_seen(d1, 9300 + index, 1, 1, "mixed", "", time_us=at_us(0))
            self.add_seen(d1, 9400 + index, 1, 1, "mixed", "", time_us=at_us(0))
            self.add_visit(d1, 9500 + index, 0, role=0, phase=1, time_us=at_us(0))
            self.add_seen(d1, 9500 + index, 1, 1, "trouble_orphan", "", time_us=at_us(0))
            self.add_seen(d1, 9500 + index, 2, 1, "trouble_orphan", "tbtn", time_us=at_us(0))
            self.add_trouble(d1, 9600 + index, 1, 2, "trouble_orphan", "tbtn", time_us=at_us(0))
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", d1]), 0, self.err)
        plain = {r["screen"]: r for r in self.read_table("screens", d1) if r["role"] == "all"}
        self.assertEqual(plain["orphan"]["people_at_most"], 5)
        self.assertEqual(plain["real_guest"]["people_at_most"], 5)
        self.assertEqual(plain["trouble_orphan"]["people_at_most"], 10)
        plain_telem = {(r["screen"], r["element"], r["role"]): r for r in self.read_table("elements", d1) if r["screen"] == "trouble_orphan"}
        self.assertEqual(plain_telem[("trouble_orphan", "tbtn", "all")]["people_at_most"], 10)
        self.configure("staff 7")
        self.assertEqual(self.run_use(["build", "--day", d1]), 0, self.err)
        masked = {(r["screen"], r["role"]): r for r in self.read_table("screens", d1)}
        self.assertEqual(masked[("orphan", "all")]["status"], "ok")
        self.assertIsNone(masked[("orphan", "all")]["people_at_most"])
        self.assertEqual(masked[("real_guest", "all")]["people_at_most"], 5)
        self.assertEqual(masked[("mixed", "1")]["people_at_most"], 5)
        self.assertIsNone(masked[("mixed", "0")]["people_at_most"])
        self.assertIsNone(masked[("mixed", "all")]["people_at_most"])
        elems = [r for r in self.read_table("elements", d1) if r["screen"] == "orphan"]
        self.assertTrue(elems)
        for row in elems:
            self.assertIsNone(row["people_at_most"])
            self.assertIsNone(row["used_people_at_most"])
        telems = [r for r in self.read_table("elements", d1) if r["screen"] == "trouble_orphan" and r["element"] == "tbtn"]
        self.assertEqual({r["role"] for r in telems}, {"0", "all"})
        for row in telems:
            self.assertIsNone(row["people_at_most"])
        paths = [r for r in self.read_table("paths", d1) if r["path"].startswith("orphan|")]
        self.assertTrue(paths)
        for row in paths:
            self.assertIsNone(row["people_at_most"])

    def test_row17_phase2_zeroed_missing_start_and_anon_midnight(self):
        d0, d1 = day_text(-1), day_text(0)
        for index in range(6):
            visit = 9700 + index
            self.add_visit(d1, visit, 0, role=0, phase=2, length_s=3600, brand="p2brand", time_us=at_us(0, 2, index))
            self.add_seen(d1, visit, 1, 1, "p2_only", "", time_us=at_us(0, 1, index))
            self.add_seen(d1, visit, 2, 1, "p2_only", "save", time_us=at_us(0, 1, index))
            self.add_seen(d1, visit, 3, 2, "p2_only", "save", time_us=at_us(0, 1, index))
            prev_visit = 9800 + index
            self.add_visit(d0, prev_visit, 0, role=0, phase=2, length_s=3600, time_us=at_us(-1, 23, index))
            self.add_seen(d1, prev_visit, 1, 1, "prev_p2_only", "", time_us=at_us(0, 1, index))
            anon_visit = 9900 + index
            self.add_visit(d0, anon_visit, 0, role=0, phase=1, version="v_anon", time_us=at_us(-1, 23, 50))
            self.add_visit(d1, anon_visit, 0, role=0, phase=2, length_s=3600, version="v_anon", brand="anonbrand", time_us=at_us(0, 1, index))
            self.add_seen(d1, anon_visit, 1, 1, "anon_mid", "", version="v_anon", time_us=at_us(0, 1, index))
        self.flush_raw()
        self.configure("staff 7")
        self.assertEqual(self.run_use(["build", "--day", d1]), 0, self.err)
        screens = {(r["screen"], r["role"]): r for r in self.read_table("screens", d1)}
        for name in ("p2_only", "prev_p2_only"):
            for role in ("0", "all"):
                self.assertEqual(screens[(name, role)]["status"], "ok")
                self.assertIsNone(screens[(name, role)]["people_at_most"])
        for role in ("0", "all"):
            self.assertEqual(screens[("anon_mid", role)]["people_at_most"], 6)
        elems = [r for r in self.read_table("elements", d1) if r["screen"] == "p2_only" and r["element"] == "save"]
        self.assertEqual({r["role"] for r in elems}, {"0", "all"})
        for row in elems:
            self.assertIsNone(row["people_at_most"])
            self.assertIsNone(row["used_people_at_most"])
        paths = self.read_table("paths", d1)
        p2_paths = [r for r in paths if r["path"].startswith(("p2_only|", "prev_p2_only|"))]
        self.assertTrue(p2_paths)
        for row in p2_paths:
            self.assertIsNone(row["people_at_most"])
        anon_paths = [r for r in paths if r["path"] == "anon_mid||visible"]
        self.assertEqual(len(anon_paths), 1)
        self.assertEqual(anon_paths[0]["people_at_most"], 6)
        brands = {(r["version"], r["bucket"]): r for r in self.read_table("breakdowns", d1) if r["dimension"] == "brand"}
        self.assertIsNone(brands[("v1", "p2brand")]["people_at_most"])
        self.assertEqual(brands[("v_anon", "anonbrand")]["people_at_most"], 6)

    def test_row19_stored_day_survives_each_missing_kind_and_prev_visit(self):
        d0, d1 = day_text(-1), day_text(0)
        self.add_visit(d0, 500, 500, role=2, phase=1, time_us=at_us(-1, 23, 50))
        self.add_seen(d1, 500, 1, 1, "desk", "", time_us=at_us(0, 0, 10))
        for p in range(1, 7):
            v = 1000 + p
            self.add_visit(d1, v, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(d1, v, 1, 1, "desk", "", time_us=at_us(0))
            self.add_trouble(d1, v, 2, 1, "desk", "", time_us=at_us(0))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        saved_tables = {
            rel: (self.lake / rel).read_bytes()
            for rel in self.use_files()
            if rel.endswith("%s.parquet" % d1)
        }
        self.assertEqual(len(saved_tables), 4)
        for kind, target_day, expected_text in (
            ("visit", d1, "visit"),
            ("seen", d1, "seen"),
            ("trouble", d1, "trouble"),
            ("visit", d0, "day before"),
        ):
            src = self.lake / "measure" / kind / target_day
            bak = self.home / ("bak_%s_%s" % (kind, target_day))
            src.rename(bak)
            try:
                self.assertEqual(self.run_use(["build"]), 0, self.err)
                self.assertIn(d1, self.err)
                self.assertIn(expected_text, self.err)
                self.assertIn("1 days kept as stored", self.out)
                after = {rel: (self.lake / rel).read_bytes() for rel in saved_tables}
                self.assertEqual(after, saved_tables, (kind, target_day))
                self.assertEqual(self.run_use(["build", "--day", d1]), 3, self.err)
                self.assertIn(d1, self.err)
                self.assertIn(expected_text, self.err)
                after_single = {rel: (self.lake / rel).read_bytes() for rel in saved_tables}
                self.assertEqual(after_single, saved_tables, (kind, target_day))
            finally:
                bak.rename(src)
        manifest_files = [rel for rel in self.use_files() if rel.endswith("%s.json" % d1)]
        self.assertEqual(len(manifest_files), 1)
        manifest_path = self.lake / manifest_files[0]
        manifest_bak = manifest_path.read_bytes()
        manifest_path.unlink()
        self.assertEqual(self.run_use(["build", "--day", d1]), 3, self.err)
        self.assertIn(d1, self.err)
        self.assertEqual({rel: (self.lake / rel).read_bytes() for rel in saved_tables}, saved_tables)
        manifest_path.write_bytes(manifest_bak)
        self.add_visit(d1, 1007, 7, role=1, phase=1, time_us=at_us(0))
        self.add_seen(d1, 1007, 1, 1, "desk", "", time_us=at_us(0))
        self.flush_raw(part_name="part-1-20260216T000000-1-1-1-2.parquet")
        self.assertEqual(self.run_use(["build", "--day", d1]), 0, self.err)
        rows = {r["role"]: r for r in self.read_table("screens", d1)}
        self.assertEqual(rows["all"]["people_at_most"], 8)

    def test_row19_hundreds_bucket_and_no_exact_count_in_manifest(self):
        d1 = day_text(0)
        for p in range(1, 121):
            self.add_visit(d1, 2000 + p, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(d1, 2000 + p, 1, 1, "desk", "", time_us=at_us(0))
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", d1]), 0, self.err)
        manifest_files = [rel for rel in self.use_files() if rel.endswith("%s.json" % d1)]
        self.assertEqual(len(manifest_files), 1)
        import json
        manifest_text = (self.lake / manifest_files[0]).read_text(encoding="utf-8")
        self.assertEqual(manifest_text, json.dumps(json.loads(manifest_text), sort_keys=True) + "\n")
        self.assertNotIn("120", manifest_text)
        saved = {rel: (self.lake / rel).read_bytes() for rel in self.use_files() if rel.endswith("%s.parquet" % d1)}
        self._raw = {}
        for p in range(1, 81):
            self.add_visit(d1, 2000 + p, p, role=1, phase=1, time_us=at_us(0))
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", d1]), 3, self.err)
        self.assertIn("visit", self.err)
        self.assertEqual({rel: (self.lake / rel).read_bytes() for rel in saved}, saved)
        self._raw = {}
        for p in range(1, 71):
            self.add_visit(d1, 2000 + p, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(d1, 2000 + p, 1, 1, "desk", "", time_us=at_us(0))
        self.flush_raw()
        shutil.rmtree(self.lake / "use")
        self.assertEqual(self.run_use(["build", "--day", d1]), 0, self.err)
        self._raw = {}
        for p in range(1, 61):
            self.add_visit(d1, 2000 + p, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(d1, 2000 + p, 1, 1, "desk", "", time_us=at_us(0))
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", d1]), 0, self.err)
        rows = {r["role"]: r for r in self.read_table("screens", d1)}
        self.assertEqual(rows["all"]["people_at_most"], 60)

    def test_row19_locks_and_cutoff_import(self):
        import subprocess
        d1 = day_text(0)
        for p in range(1, 6):
            self.add_visit(d1, 3000 + p, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(d1, 3000 + p, 1, 1, "desk", "", time_us=at_us(0))
        self.flush_raw()
        for lock_name in ("use.lock", "measure.lock"):
            holder = subprocess.Popen(
                [sys.executable, "-c",
                 "import fcntl, os, sys; f=open(sys.argv[1],'ab'); fcntl.flock(f, fcntl.LOCK_EX); sys.stdout.write('ok\\n'); sys.stdout.flush(); sys.stdin.read()",
                 str(self.lake / lock_name)],
                stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True,
            )
            try:
                self.assertEqual(holder.stdout.readline().strip(), "ok")
                self.assertEqual(self.run_use(["build", "--dry"]), 0, (lock_name, self.err))
                self.assertIn("build %s" % d1, self.out)
                self.assertEqual(self.run_use(["build"]), 7, (lock_name, self.err))
                self.assertEqual(self.use_files(), [])
            finally:
                holder.stdin.close()
                holder.stdout.close()
                holder.wait(timeout=5)
        batch_dir = self.lake / "measure" / "batch"
        batch_dir.mkdir(parents=True)
        self.assertEqual(self.run_use(["build", "--dry"]), 0, self.err)
        self.assertIn("build %s" % d1, self.out)
        self.assertEqual(self.run_use(["build"]), 7, self.err)
        self.assertIn("an import was cut off; run it first", self.err)
        self.assertTrue(batch_dir.is_dir())
        self.assertEqual(self.use_files(), [])

    def test_row19_cutoff_in_use_batch_recovers_tables_and_manifest_together(self):
        import json
        import os
        import unittest.mock
        import use_batch
        d1 = day_text(0)
        for p in range(1, 7):
            self.add_visit(d1, 4000 + p, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(d1, 4000 + p, 1, 1, "desk", "", time_us=at_us(0))
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", d1]), 0, self.err)
        manifest_rel = [rel for rel in self.use_files() if rel.endswith("%s.json" % d1)][0]
        table_rels = sorted(rel for rel in self.use_files() if rel.endswith("%s.parquet" % d1))
        self.assertEqual(len(table_rels), 4)
        orig_tables = {rel: (self.lake / rel).read_bytes() for rel in table_rels}
        orig_manifest = (self.lake / manifest_rel).read_bytes()
        for p in range(7, 107):
            self.add_visit(d1, 4000 + p, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(d1, 4000 + p, 1, 1, "desk", "", time_us=at_us(0))
        self.flush_raw(part_name="part-1-20260216T000000-1-1-1-2.parquet")
        batch = self.lake / "use" / "batch"
        real_replace = os.replace
        def cut_before_ready(src, dst):
            if str(dst).endswith("/ready"):
                raise RuntimeError("cut before ready")
            return real_replace(src, dst)
        with unittest.mock.patch.object(use_batch.os, "replace", side_effect=cut_before_ready):
            with self.assertRaises(RuntimeError):
                self.run_use(["build", "--day", d1])
        self.assertTrue(batch.is_dir())
        self.assertFalse((batch / "ready").exists())
        self.assertEqual({rel: (self.lake / rel).read_bytes() for rel in table_rels}, orig_tables)
        self.assertEqual((self.lake / manifest_rel).read_bytes(), orig_manifest)
        use_batch.recover(str(self.lake))
        self.assertFalse(batch.exists())
        self.assertEqual({rel: (self.lake / rel).read_bytes() for rel in table_rels}, orig_tables)
        self.assertEqual((self.lake / manifest_rel).read_bytes(), orig_manifest)
        real_put = lake_files.put
        seen_puts = []
        def cut_before_manifest(fresh, path):
            rel = os.path.relpath(path, self.lake)
            if rel == manifest_rel:
                raise RuntimeError("cut before manifest")
            seen_puts.append(rel)
            return real_put(fresh, path)
        with unittest.mock.patch.object(lake_files, "put", side_effect=cut_before_manifest):
            with self.assertRaises(RuntimeError):
                self.run_use(["build", "--day", d1])
        self.assertEqual(sorted(seen_puts), table_rels)
        self.assertTrue((batch / "ready").is_file())
        plan = json.loads((batch / "ready").read_text(encoding="utf-8"))
        self.assertEqual(sorted(plan["new"]), sorted(table_rels + [manifest_rel]))
        self.assertTrue((batch / "out" / manifest_rel).is_file())
        self.assertEqual((self.lake / manifest_rel).read_bytes(), orig_manifest)
        for p in range(1, 81):
            self.add_visit(d1, 4000 + p, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(d1, 4000 + p, 1, 1, "desk", "", time_us=at_us(0))
        (self.lake / "measure" / "visit" / d1 / "part-1-20260216T000000-1-1-1-2.parquet").unlink()
        (self.lake / "measure" / "seen" / d1 / "part-1-20260216T000000-1-1-1-2.parquet").unlink()
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", d1]), 3, self.err)
        self.assertFalse(batch.exists())
        recovered_manifest = json.loads((self.lake / manifest_rel).read_text(encoding="utf-8"))
        self.assertEqual(recovered_manifest["visit"], {"has": True, "hundreds": 1})
        self.assertEqual(recovered_manifest["seen"], {"has": True, "hundreds": 1})
        screens = {r["role"]: r for r in self.read_table("screens", d1)}
        self.assertEqual(screens["all"]["people_at_most"], 106)

    def test_row18_opens_counts_only_open_people(self):
        d0, d1 = day_text(-1), day_text(0)
        self.add_visit(d0, 6100, 1, role=1, phase=1, time_us=at_us(-1))
        self.add_seen(d0, 6100, 1, 1, "alpha", "", time_us=at_us(-1))
        self.add_visit(d1, 6100, 1, role=1, phase=1, time_us=at_us(0))
        self.add_seen(d1, 6100, 1, 1, "alpha", "", time_us=at_us(0))
        for p in range(2, 6):
            self.add_visit(d1, 6100 + p, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(d1, 6100 + p, 1, 1, "alpha", "btn", time_us=at_us(0))
        for p in range(1, 6):
            self.add_visit(d1, 6200 + p, p, role=1, phase=1, time_us=at_us(0))
            if p <= 4:
                self.add_seen(d1, 6200 + p, 1, 1, "beta", "", time_us=at_us(0))
            else:
                self.add_seen(d1, 6200 + p, 1, 1, "beta", "btn", time_us=at_us(0))
        for p in range(1, 7):
            self.add_visit(d1, 6300 + p, p, role=1, phase=1, time_us=at_us(0))
            if p <= 5:
                self.add_seen(d1, 6300 + p, 1, 1, "gamma", "", time_us=at_us(0))
            else:
                self.add_seen(d1, 6300 + p, 1, 1, "gamma", "btn", time_us=at_us(0))
        for p in range(1, 6):
            self.add_visit(d1, 6400 + p, p, role=1, phase=1, time_us=at_us(0))
            if p == 1:
                for step in range(100):
                    self.add_seen(d1, 6400 + p, 1 + step, 1, "rare_check", "", time_us=at_us(0))
                self.add_seen(d1, 6400 + p, 200, 2, "rare_check", "cold", time_us=at_us(0))
            else:
                self.add_seen(d1, 6400 + p, 1, 1, "rare_check", "cold_other", time_us=at_us(0))
        for p in range(1, 6):
            self.add_visit(d1, 6500 + p, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(d1, 6500 + p, 1, 1, "zero_open", "btn", time_us=at_us(0))
        for p in range(1, 6):
            self.add_visit(d1, 6600 + p, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(d1, 6600 + p, 1, 1, "split_open", "", time_us=at_us(0))
        for p in range(11, 16):
            self.add_visit(d1, 6600 + p, p, role=2, phase=1, time_us=at_us(0))
            if p <= 12:
                self.add_seen(d1, 6600 + p, 1, 1, "split_open", "", time_us=at_us(0))
            else:
                self.add_seen(d1, 6600 + p, 1, 1, "split_open", "btn", time_us=at_us(0))
        for p in (1, 2, 3, 4, 5):
            self.add_visit(d1, 6700 + p, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(d1, 6700 + p, 1, 1, "ov_open", "", time_us=at_us(0))
        for p in (6, 7, 8, 9, 10):
            self.add_visit(d1, 6700 + p, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(d1, 6700 + p, 1, 1, "ov_open", "tap_only", time_us=at_us(0))
        for p in (1, 2, 3, 4, 11):
            self.add_visit(d1, 6800 + p, p, role=2, phase=1, time_us=at_us(0))
            self.add_seen(d1, 6800 + p, 1, 1, "ov_open", "", time_us=at_us(0))
        for p in (5, 12, 13, 14, 15):
            self.add_visit(d1, 6800 + p, p, role=2, phase=1, time_us=at_us(0))
            self.add_seen(d1, 6800 + p, 1, 1, "ov_open", "tap_only", time_us=at_us(0))
        for p in range(1, 11):
            self.add_visit(d1, 6820 + p, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(d1, 6820 + p, 1, 1, "small_open_role", "", time_us=at_us(0))
            self.add_visit(d1, 6840 + p, p, role=2, phase=1, time_us=at_us(0))
            self.add_seen(d1, 6840 + p, 1, 1, "small_open_role", "", time_us=at_us(0))
        for p in range(1, 11):
            self.add_visit(d1, 6860 + p, p, role=3, phase=1, time_us=at_us(0))
            if p <= 4:
                self.add_seen(d1, 6860 + p, 1, 1, "small_open_role", "", time_us=at_us(0))
            else:
                self.add_seen(d1, 6860 + p, 1, 1, "small_open_role", "tap_only", time_us=at_us(0))
        for p in range(1, 6):
            self.add_visit(d0, 6900 + p, p, role=1, phase=1, time_us=at_us(-1))
            self.add_seen(d0, 6900 + p, 1, 1, "two_day", "", time_us=at_us(-1))
            self.add_visit(d1, 6950 + p, p, role=1, phase=1, time_us=at_us(0))
            if p == 1:
                self.add_seen(d1, 6950 + p, 1, 1, "two_day", "", time_us=at_us(0))
            else:
                self.add_seen(d1, 6950 + p, 1, 1, "two_day", "tap_only", time_us=at_us(0))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        screens = {}
        for row in self.read_table("screens", d1):
            screens.setdefault(row["screen"], {})[row["role"]] = row
        self.assertEqual(screens["alpha"]["all"]["status"], "ok")
        self.assertEqual(screens["alpha"]["all"]["people_at_most"], 5)
        self.assertIsNone(screens["alpha"]["all"]["opens"])
        self.assertEqual(screens["beta"]["all"]["status"], "ok")
        self.assertIsNone(screens["beta"]["all"]["opens"])
        self.assertEqual(screens["gamma"]["all"]["opens"], 5)
        self.assertEqual(screens["zero_open"]["all"]["opens"], 0)
        self.assertEqual(screens["rare_check"]["all"]["opens"], None)
        self.assertEqual(list(screens["split_open"]), ["all"])
        self.assertEqual(screens["split_open"]["all"]["opens"], 7)
        self.assertEqual(list(screens["ov_open"]), ["all"])
        self.assertEqual(screens["ov_open"]["all"]["opens"], 10)
        self.assertEqual(list(screens["small_open_role"]), ["all"])
        self.assertEqual(screens["small_open_role"]["all"]["opens"], 24)
        elems = {(r["screen"], r["element"]): r for r in self.read_table("elements", d1) if r["role"] == "all"}
        self.assertIsNone(elems[("rare_check", "cold")]["opens"])
        self.assertEqual(elems[("rare_check", "cold")]["used_status"], "few people")
        report = {r["screen"]: r for r in self.report_rows("screens", "--from", d0, "--to", d1) if r["role"] == "all"}
        self.assertEqual(report["two_day"]["opens"], "")
        self.assertEqual(report["two_day"]["days_used"], "2")

    def test_row16_program_required_and_validated(self):
        d1 = day_text(0)
        (self.home / "lake.conf").write_text("lake %s\nfree 1\n" % self.lake, encoding="utf-8")
        (self.home / "use.conf").write_text("lake %s/lake.conf\n" % self.home, encoding="utf-8")
        self.assertEqual(self.run_use(["build", "--dry"]), 2, self.err)
        self.assertIn("program", self.err)
        for bad in ("batch", "UPPER", "bad name", "a/b", "a.b", "a" * 65, ""):
            self.configure("program %s" % bad, program=None)
            self.assertEqual(self.run_use(["build", "--dry"]), 2, (bad, self.err))
        for good in ("app_1-2", "a" * 64):
            self.configure("program %s" % good, program=None)
            self.assertEqual(self.run_use(["build", "--dry"]), 0, (good, self.err))

    def test_row16_two_programs_same_sessions_isolated(self):
        d0, d1 = day_text(-1), day_text(0)
        for p in range(1, 7):
            self.add_visit(d0, 100 + p, 10 + p, program="alpha", role=7, phase=1, time_us=at_us(-1, 23, 50))
            self.add_seen(d1, 100 + p, 1, 1, "alpha_scr", "", program="alpha", time_us=at_us(0, 1, 0))
            self.add_trouble(d1, 100 + p, 2, 2, "alpha_scr", "", program="alpha", time_us=at_us(0, 1, 0))
            self.add_visit(d1, 100 + p, 20 + p, program="beta", role=2, phase=1, time_us=at_us(0, 10, 0))
            self.add_seen(d1, 100 + p, 1, 1, "beta_scr", "", program="beta", time_us=at_us(0, 10, 0))
            self.add_trouble(d1, 100 + p, 2, 1, "beta_scr", "", program="beta", time_us=at_us(0, 10, 0))
            self.add_visit(d0, 200 + p, 40 + p, program="beta", role=2, phase=1, time_us=at_us(-1, 23, 50))
            self.add_visit(d0, 200 + p, 30 + p, program="alpha", role=7, phase=1, time_us=at_us(-1, 23, 50))
            self.add_seen(d1, 200 + p, 1, 1, "beta_prev", "", program="beta", time_us=at_us(0, 1, 0))
            self.add_visit(d0, 300 + p, 50 + p, program="beta", role=2, phase=1, time_us=at_us(-1, 23, 50))
            self.add_seen(d1, 300 + p, 1, 1, "alpha_prev", "", program="alpha", time_us=at_us(0, 1, 0))
        self.flush_raw()
        alpha_conf = self.home / "alpha.conf"
        beta_conf = self.home / "beta.conf"
        gamma_conf = self.home / "gamma.conf"
        alpha_conf.write_text("lake %s/lake.conf\nprogram alpha\nstaff 7\nkeep 1\n" % self.home, encoding="utf-8")
        beta_conf.write_text("lake %s/lake.conf\nprogram beta\nlimit 1\nagreed 2026-01-01\nkeep 731\n" % self.home, encoding="utf-8")
        gamma_conf.write_text("lake %s/lake.conf\nprogram gamma\n" % self.home, encoding="utf-8")
        import contextlib
        import io
        import use
        def run_conf(conf, words, now=None):
            out, err = io.StringIO(), io.StringIO()
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                code = use.main([str(conf), *words], now_s(1) if now is None else now)
            return code, out.getvalue(), err.getvalue()
        def parse_rows(text):
            lines = text.strip().splitlines()
            head = lines[0].split("\t")
            return {(r["screen"], r["role"]): r for r in (dict(zip(head, line.split("\t"))) for line in lines[1:])}
        code, _, err = run_conf(alpha_conf, ["build"])
        self.assertEqual(code, 0, err)
        alpha_first = {rel: (self.lake / rel).read_bytes() for rel in self.use_files() if rel.startswith("use/alpha/")}
        self.assertTrue(alpha_first)
        code, _, err = run_conf(alpha_conf, ["build"])
        self.assertEqual(code, 0, err)
        alpha_second = {rel: (self.lake / rel).read_bytes() for rel in self.use_files() if rel.startswith("use/alpha/")}
        self.assertEqual(alpha_first, alpha_second)
        code, _, err = run_conf(beta_conf, ["build"])
        self.assertEqual(code, 0, err)
        beta_first = {rel: (self.lake / rel).read_bytes() for rel in self.use_files() if rel.startswith("use/beta/")}
        self.assertTrue(beta_first)
        code, _, err = run_conf(beta_conf, ["build"])
        self.assertEqual(code, 0, err)
        beta_second = {rel: (self.lake / rel).read_bytes() for rel in self.use_files() if rel.startswith("use/beta/")}
        self.assertEqual(beta_first, beta_second)
        code, out_a, err_a = run_conf(alpha_conf, ["report", "--kind", "screens", "--from", d1, "--to", d1])
        self.assertEqual(code, 0, err_a)
        rows_a = parse_rows(out_a)
        self.assertEqual(set(rows_a), {("alpha_scr", "7"), ("alpha_scr", "all"), ("alpha_prev", "0"), ("alpha_prev", "all")})
        row_a = rows_a[("alpha_scr", "7")]
        self.assertEqual((row_a["opens"], row_a["sessions"], row_a["people_summary"]), ("6", "6", "staff"))
        self.assertEqual((row_a["tap_beside"], row_a["tap_on_nothing"]), ("6", "0"))
        row_ap = rows_a[("alpha_prev", "0")]
        self.assertEqual((row_ap["opens"], row_ap["sessions"], row_ap["people_summary"]), ("6", "6", "staff"))
        self.assertEqual(row_ap["max_day_people_at_most"], "")
        code, out_b, err_b = run_conf(beta_conf, ["report", "--kind", "screens", "--from", d1, "--to", d1])
        self.assertEqual(code, 0, err_b)
        rows_b = parse_rows(out_b)
        self.assertEqual(set(rows_b), {("beta_scr", "2"), ("beta_scr", "all"), ("beta_prev", "2"), ("beta_prev", "all")})
        row_b = rows_b[("beta_scr", "2")]
        self.assertEqual((row_b["opens"], row_b["sessions"], row_b["max_day_people_at_most"]), ("6", "6", "6"))
        self.assertEqual((row_b["tap_on_nothing"], row_b["tap_beside"]), ("6", "0"))
        row_bp = rows_b[("beta_prev", "2")]
        self.assertEqual((row_bp["opens"], row_bp["sessions"], row_bp["max_day_people_at_most"]), ("6", "6", "6"))
        code, _, err_g = run_conf(gamma_conf, ["build"])
        self.assertEqual(code, 0, err_g)
        self.assertIn("gamma", err_g)
        self.assertIn("no rows", err_g)
        code, _, err_k = run_conf(alpha_conf, ["build"], now=now_s(5))
        self.assertEqual(code, 0, err_k)
        self.assertFalse(any(rel.startswith("use/alpha/") and d1 in rel for rel in self.use_files()))
        self.assertTrue(any(rel.startswith("use/beta/") and d1 in rel for rel in self.use_files()))

    def test_readme_measures_retention_defaults(self):
        measure_dir = pathlib.Path(__file__).resolve().parents[2] / "measure"
        if str(measure_dir) not in sys.path:
            sys.path.insert(0, str(measure_dir))
        import measures
        import measures_names
        self.assertEqual(measures.KEEP["use"], 30)
        self.assertEqual(measures.KEEP["machine"], 14)
        self.assertEqual(measures.KEEP["trace"], 14)
        self.assertEqual(measures.KEEP["rest"], 14)
        self.assertEqual(measures.KEEP["few"], 90)
        self.assertEqual(measures.KEEP["minute"], 731)
        self.assertEqual(measures_names.HISTORY_DAYS, 90)
        month_file = self.lake / "minute" / "machine" / "2020-01.parquet"
        month_file.parent.mkdir(parents=True, exist_ok=True)
        month_file.write_bytes(b"m")
        mark_file = self.lake / "measure" / "marks" / "2020-01-01.json"
        mark_file.parent.mkdir(parents=True, exist_ok=True)
        mark_file.write_text("{}\n", encoding="utf-8")
        use_file = self.lake / "use" / "demo" / "screens" / "2020-01-01.parquet"
        use_file.parent.mkdir(parents=True, exist_ok=True)
        use_file.write_bytes(b"u")
        old = measures_names.old_files(str(self.lake), measures.KEEP, now_s(1))
        self.assertIn("minute/machine/2020-01.parquet", old)
        self.assertIn("measure/marks/2020-01-01.json", old)
        self.assertFalse(any(name.startswith("use/") for name in old))

    def test_readme_batch_recovery_only_on_non_dry_build(self):
        import json
        dummy_rel = "use/demo/days/2026-02-17.json"
        batch_dir = self.lake / "use" / "batch"
        staged = batch_dir / "out" / dummy_rel
        staged.parent.mkdir(parents=True, exist_ok=True)
        staged.write_text("{}\n", encoding="utf-8")
        (batch_dir / "ready").write_text(json.dumps({"gone": [], "new": [dummy_rel]}), encoding="utf-8")
        self.assertEqual(self.run_use(["report", "--kind", "screens"]), 0, self.err)
        self.assertTrue(batch_dir.is_dir())
        self.assertFalse((self.lake / dummy_rel).exists())
        self.assertEqual(self.run_use(["build", "--dry"]), 0, self.err)
        self.assertTrue(batch_dir.is_dir())
        self.assertFalse((self.lake / dummy_rel).exists())
        self.assertEqual(self.run_use(["build", "--day", "2026-02-17"]), 3, self.err)
        self.assertFalse(batch_dir.exists())
        self.assertTrue((self.lake / dummy_rel).exists())

    def test_readme_opens_events_and_listed_tap_only_screen(self):
        day = day_text(0)
        parts = self.home / "parts.tsv"
        write_parts_file(parts, [("listed_tap", "btn")])
        self.configure("parts v1 %s" % parts)
        for p in range(1, 6):
            self.add_visit(day, 8000 + p, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(day, 8000 + p, 1, 1, "home", "", time_us=at_us(0))
            self.add_seen(day, 8000 + p, 2, 1, "home", "", time_us=at_us(0))
        for p in range(1, 5):
            self.add_visit(day, 8100 + p, 100 + p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(day, 8100 + p, 1, 1, "listed_tap", "btn", time_us=at_us(0))
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        screens = {(r["screen"], r["role"]): r for r in self.read_table("screens", day)}
        self.assertEqual(screens[("home", "all")]["opens"], 10)
        self.assertEqual(screens[("home", "all")]["people_at_most"], 5)
        self.assertEqual(screens[("listed_tap", "all")]["status"], "too_few")

    def test_readme_parts_zero_elem_and_unused_with_too_few(self):
        d0, d1 = day_text(-1), day_text(0)
        parts = self.home / "parts.tsv"
        write_parts_file(parts, [("desk", "idle"), ("tapscr", "idle"), ("admin", "idle")])
        self.configure("staff 7", "parts v1 %s" % parts)
        for p in range(1, 6):
            self.add_visit(d0, 8200 + p, p, role=7, phase=1, time_us=at_us(-1))
            self.add_seen(d0, 8200 + p, 1, 1, "desk", "", time_us=at_us(-1))
            self.add_visit(d0, 8300 + p, p, role=7, phase=1, time_us=at_us(-1))
            self.add_seen(d0, 8300 + p, 1, 1, "admin", "", time_us=at_us(-1))
            self.add_seen(d0, 8300 + p, 2, 1, "admin", "idle", time_us=at_us(-1))
        for p in range(1, 3):
            self.add_visit(d0, 8250 + p, 50 + p, role=1, phase=1, time_us=at_us(-1))
            self.add_seen(d0, 8250 + p, 1, 1, "desk", "", time_us=at_us(-1))
        self.add_visit(d0, 8400, 1, role=1, phase=1, time_us=at_us(-1))
        self.add_seen(d0, 8400, 1, 1, "tapscr", "", time_us=at_us(-1))
        for p in range(2, 6):
            self.add_visit(d0, 8400 + p, p, role=1, phase=1, time_us=at_us(-1))
            self.add_seen(d0, 8400 + p, 1, 1, "tapscr", "other", time_us=at_us(-1))
        for p in range(1, 5):
            self.add_visit(d1, 8500 + p, p, role=7, phase=1, time_us=at_us(0))
            self.add_seen(d1, 8500 + p, 1, 1, "admin", "", time_us=at_us(0))
            self.add_seen(d1, 8500 + p, 2, 1, "admin", "idle", time_us=at_us(0))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        elems = {(r["screen"], r["element"], r["role"]): r for r in self.read_table("elements", d0)}
        self.assertEqual(elems[("desk", "idle", "all")]["visible_status"], "never_visible")
        self.assertEqual(elems[("desk", "idle", "all")]["used_status"], "none")
        self.assertIsNone(elems[("desk", "idle", "all")]["people_at_most"])
        self.assertEqual(elems[("tapscr", "idle", "all")]["visible_status"], "never_visible")
        self.assertIsNone(elems[("tapscr", "idle", "all")]["opens"])
        rep = {(r["screen"], r["element"], r["role"]): r for r in self.report_rows("elements", "--from", d0, "--to", d1)}
        admin_idle = rep[("admin", "idle", "all")]
        self.assertEqual(admin_idle["days_used"], "0")
        self.assertEqual(admin_idle["days_not_known"], "1")
        self.assertEqual(admin_idle["max_day_people_at_most"], "")
        self.assertEqual(admin_idle["people_summary"], "not known on 1 days")

    def test_readme_current_version_unlisted_and_too_few_unlisted(self):
        d0, d1 = day_text(-1), day_text(0)
        parts_v1 = self.home / "parts_v1.tsv"
        parts_v2 = self.home / "parts_v2.tsv"
        write_parts_file(parts_v1, [("home", "old_only"), ("r_scr", "r_listed")])
        write_parts_file(parts_v2, [("home", "known"), ("r_scr", "r_listed")])
        self.configure("parts v1 %s" % parts_v1, "parts v2 %s" % parts_v2)
        for p in range(1, 6):
            self.add_visit(d0, 8600 + p, p, role=1, version="v1", phase=1, time_us=at_us(-1))
            self.add_seen(d0, 8600 + p, 1, 1, "home", "", version="v1", time_us=at_us(-1))
            self.add_seen(d0, 8600 + p, 2, 1, "home", "old_only", version="v1", time_us=at_us(-1))
            self.add_visit(d0, 8700 + p, 20 + p, role=1, version="v2", phase=1, time_us=at_us(-1))
            self.add_seen(d0, 8700 + p, 1, 1, "home", "", version="v2", time_us=at_us(-1))
            self.add_seen(d0, 8700 + p, 2, 1, "home", "unlisted", version="v2", time_us=at_us(-1))
            self.add_seen(d0, 8700 + p, 3, 1, "r_scr", "", version="v2", time_us=at_us(-1))
            self.add_seen(d0, 8700 + p, 4, 1, "r_scr", "r_listed", version="v2", time_us=at_us(-1))
            self.add_seen(d0, 8700 + p, 5, 1, "r_scr", "r_unlisted", version="v2", time_us=at_us(-1))
        for p in range(1, 5):
            self.add_visit(d1, 8800 + p, 40 + p, role=1, version="v2", phase=1, time_us=at_us(0))
            self.add_seen(d1, 8800 + p, 1, 1, "r_scr", "r_other", version="v2", time_us=at_us(0))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        d1_elems = {(r["screen"], r["element"]) for r in self.read_table("elements", d1) if r["role"] == "all"}
        self.assertIn(("r_scr", "r_listed"), d1_elems)
        self.assertNotIn(("r_scr", "r_unlisted"), d1_elems)
        rep = {(r["version"], r["screen"], r["element"], r["role"]): r
               for r in self.report_rows("elements", "--from", d0, "--to", d1, "--current-version", "v2")}
        old_row = rep[("v1", "home", "old_only", "all")]
        self.assertEqual((old_row["visible_status"], old_row["used_status"], old_row["people_summary"]), ("gone", "gone", "gone"))
        cur_row = rep[("v2", "home", "unlisted", "all")]
        self.assertEqual((cur_row["visible_status"], cur_row["used_status"], cur_row["people_summary"]), ("counted", "none", "nobody"))
        listed_row = rep[("v2", "r_scr", "r_listed", "all")]
        unlisted_row = rep[("v2", "r_scr", "r_unlisted", "all")]
        self.assertEqual((listed_row["visible_status"], listed_row["days_not_known"]), ("counted", "1"))
        self.assertEqual((unlisted_row["visible_status"], unlisted_row["days_not_known"]), ("counted", "0"))

    def test_readme_parts_troubled_only_element(self):
        day = day_text(0)
        parts = self.home / "parts.tsv"
        write_parts_file(parts, [("desk", "idle"), ("desk", "troubled_only"), ("desk", "troubled_few")])
        self.configure("parts v1 %s" % parts)
        for p in range(1, 7):
            self.add_visit(day, 9000 + p, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(day, 9000 + p, 1, 1, "desk", "", time_us=at_us(0))
            self.add_trouble(day, 9000 + p, 2, 2, "desk", "troubled_only", time_us=at_us(0))
            if p <= 2:
                self.add_trouble(day, 9000 + p, 3, 5, "desk", "troubled_few", time_us=at_us(0))
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        elems = {(r["element"], r["role"]): r for r in self.read_table("elements", day)}
        only = elems[("troubled_only", "all")]
        self.assertEqual((only["visible_status"], only["used_status"]), ("never_visible", "none"))
        self.assertEqual((only["visible_count"], only["used_count"], only["used_people_at_most"]), (0, 0, 0))
        self.assertEqual((only["sessions"], only["people_at_most"], only["tap_beside"]), (6, 6, 6))
        few = elems[("troubled_few", "all")]
        self.assertEqual((few["visible_status"], few["used_status"]), ("never_visible", "none"))
        self.assertEqual((few["visible_count"], few["used_count"], few["used_people_at_most"]), (0, 0, 0))
        self.assertIsNone(few["sessions"])
        self.assertIsNone(few["people_at_most"])
        self.assertIsNone(few["tap_repeated"])
        idle = elems[("idle", "all")]
        self.assertEqual((idle["visible_status"], idle["used_status"]), ("never_visible", "none"))
        self.assertEqual((idle["sessions"], idle["people_at_most"], idle["tap_beside"]), (0, 0, 0))

    def test_readme_paths_days_not_known_visit_only_day(self):
        d0, d1 = day_text(-1), day_text(0)
        parts_v2 = self.home / "parts_v2.tsv"
        write_parts_file(parts_v2, [("desk", "btn")])
        self.configure("parts v2 %s" % parts_v2)
        for p in range(1, 6):
            self.add_visit(d0, 9100 + p, p, role=1, version="v2", phase=1, time_us=at_us(-1))
            self.add_visit(d1, 9200 + p, p, role=1, version="v2", phase=1, time_us=at_us(0))
            self.add_seen(d1, 9200 + p, 1, 1, "desk", "", version="v2", time_us=at_us(0))
            self.add_visit(d1, 9300 + p, 20 + p, role=1, version="v3", phase=1, time_us=at_us(0))
            self.add_seen(d1, 9300 + p, 1, 1, "desk", "", version="v3", time_us=at_us(0))
        self.flush_raw()
        self.assertEqual(self.run_use(["build"]), 0, self.err)
        self.assertEqual([r["status"] for r in self.read_table("screens", d0) if r["version"] == "v2"], ["nobody"])
        rows = {(r["version"], r["path"]): r for r in self.report_rows("paths", "--from", d0, "--to", d1)}
        row_v2 = rows[("v2", "desk||visible")]
        self.assertEqual(row_v2["days_used"], "1")
        self.assertEqual(row_v2["days_not_known"], "1")
        self.assertEqual(row_v2["people_summary"], "at most 5 on one day, on 1 days, not known on 1 days")
        self.assertEqual(rows[("v3", "desk||visible")]["days_not_known"], "0")

    def test_readme_unknown_seen_ignored_for_elements(self):
        day = day_text(0)
        parts = self.home / "parts.tsv"
        write_parts_file(parts, [("desk", "mystery"), ("desk", "mystery_one"), ("desk", "split_mystery")])
        self.configure("parts v1 %s" % parts)
        for p in range(1, 6):
            self.add_visit(day, 9400 + p, p, role=1, phase=1, time_us=at_us(0))
            self.add_seen(day, 9400 + p, 1, 1, "desk", "", time_us=at_us(0))
            self.add_seen(day, 9400 + p, 2, 99, "desk", "mystery", time_us=at_us(0))
            self.add_seen(day, 9400 + p, 3, 1, "desk", "split_mystery", time_us=at_us(0))
            self.add_seen(day, 9400 + p, 4, 2, "desk", "split_mystery", time_us=at_us(0))
        self.add_seen(day, 9401, 5, 99, "desk", "mystery_one", time_us=at_us(0))
        self.add_seen(day, 9401, 6, 99, "desk", "unlisted_mystery", time_us=at_us(0))
        for p in range(1, 6):
            self.add_visit(day, 9410 + p, 10 + p, role=2, phase=1, time_us=at_us(0))
            self.add_seen(day, 9410 + p, 1, 1, "desk", "", time_us=at_us(0))
        self.add_seen(day, 9411, 2, 99, "desk", "split_mystery", time_us=at_us(0))
        self.add_visit(day, 9420, 20, role=1, phase=1, time_us=at_us(0))
        self.add_seen(day, 9420, 1, 1, "tiny", "", time_us=at_us(0))
        self.add_seen(day, 9420, 2, 99, "tiny", "unlisted_tiny", time_us=at_us(0))
        self.flush_raw()
        self.assertEqual(self.run_use(["build", "--day", day]), 0, self.err)
        elems = self.read_table("elements", day)
        by_key = {(r["screen"], r["element"], r["role"]): r for r in elems}
        for name in ("mystery", "mystery_one"):
            row = by_key[("desk", name, "all")]
            self.assertEqual((row["visible_status"], row["used_status"]), ("never_visible", "none"))
            self.assertEqual((row["visible_count"], row["used_count"], row["used_people_at_most"]), (0, 0, 0))
            self.assertEqual((row["sessions"], row["people_at_most"]), (0, 0))
        self.assertFalse(any(r["element"] == "unlisted_mystery" for r in elems))
        self.assertFalse(any(r["element"] == "unlisted_tiny" for r in elems))
        split_roles = sorted(r["role"] for r in elems if r["element"] == "split_mystery")
        self.assertEqual(split_roles, ["1", "2", "all"])


if __name__ == "__main__":
    unittest.main()
