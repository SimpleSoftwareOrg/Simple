"""Tests of tools/lake/ticketwords/ticketwords.py with a made-up gh that answers from a file. No network, nothing real."""

import contextlib
import fcntl
import importlib.util
import io
import json
import os
import pathlib
import re
import shutil
import tempfile
import time
import unittest

HERE = pathlib.Path(__file__).resolve().parent
SPEC = importlib.util.spec_from_file_location("ticketwords", HERE.parent / "ticketwords.py")
ticketwords = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ticketwords)

MOMENT = 1800000000000
HARD = 'a\r\nb\n"q" \\ \x00\x01 \u2028 {"id":"amber-9","kind":"x"}\n{"a":1}\n\u0416\U0001f600'
FIRST = (b'{"id":"amber-1","kind":"ticket","project":"amber","title":"Title 1","time_ms":1767225600000,"state":"open",'
         b'"link":"https://tickets.example/1","author":"agent","text":"Body 1"}\n'
         b'{"id":"amber-1-c10","kind":"message","project":"amber","title":"Title 1","time_ms":1767323045000,'
         b'"link":"https://tickets.example/c10","author":"agent","text":"Answer to 1"}\n')
BASE = "out OUT\ngh GH\nproject amber invented/amber\n"


def fault(code, answer):
    return {"code": code, "out": answer if isinstance(answer, str) else json.dumps(answer)}


def not_found(*path, **data):
    return fault(1, {"data": {"repository": data or None}, "errors": [{"type": "NOT_FOUND", "path": path, "message": "Could not resolve"}]})


NO_SUCH = not_found("repository")
USED_UP = fault(1, {"errors": [{"type": "RATE_LIMITED", "message": "API rate limit exceeded for user ID 7."}]})


def said(number, body, **more):
    return {"fullDatabaseId": str(number), "body": body, "url": "https://tickets.example/c%d" % number, "createdAt": "2026-01-02T03:04:05Z",
            "authorAssociation": "MEMBER", "author": {"__typename": "User"}, **more}


def ticket(number, pull=False, **more):
    row = {"number": number, "title": "Title %d" % number, "body": "Body %d" % number, "url": "https://tickets.example/%d" % number,
           "state": "OPEN", "createdAt": "2026-01-01T00:00:00Z", "updatedAt": "2026-01-01T00:00:00Z", "authorAssociation": "MEMBER",
           "author": {"__typename": "User"}, "labels": [], "comments": [said(number * 10, "Answer to %d" % number)]}
    if pull:
        row["reviews"] = [said(number * 10 + 1, "Review of %d" % number)]
    else:
        row.update({"stateReason": None, "duplicateOf": None, "closedByPullRequestsReferences": {"nodes": []}})
    return {**row, **more}


def many():
    """250 tickets; every fifth is a pull request with a review. Together 550 things."""
    return [ticket(number, pull=number % 5 == 0) for number in range(1, 251)]


def closer(number, state="MERGED", repository="Invented/Amber"):
    return {"number": number, "state": state, "repository": {"nameWithOwner": repository}}


def closed(number, *closers, **more):
    return ticket(number, comments=[], state="CLOSED", closedByPullRequestsReferences={"nodes": list(closers)}, **more)


def day(moment_ms):
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(moment_ms // 1000))


class Home(unittest.TestCase):
    def setUp(self):
        self.addCleanup(setattr, ticketwords, "ask", ticketwords.ask)
        self.addCleanup(setattr, ticketwords, "SECONDS", ticketwords.SECONDS)
        self.addCleanup(setattr, ticketwords.time, "time_ns", time.time_ns)
        self.fresh()

    def fresh(self, *tickets, name="amber"):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home, self.name = pathlib.Path(folder.name), name
        self.out, self.config = self.home / "out", self.home / "tickets.conf"
        shutil.copy(HERE / "fake_gh.py", self.home / "gh")
        os.chmod(self.home / "gh", 0o700)
        self.configure("# invented\n\n" + BASE.replace("project amber", "project " + name))
        self.world(*tickets)

    def configure(self, text):
        self.config.write_text(text.replace("OUT", str(self.out)).replace("GH", str(self.home / "gh")), encoding="utf-8")

    def world(self, *tickets, faults=None):
        """What gh answers from now on; `faults` has the number of a call from 1 and the answer it gets instead."""
        (self.home / "world.json").write_text(json.dumps({"tickets": tickets, "faults": faults or {}}))
        (self.home / "calls.jsonl").write_text("")

    def run_it(self, *more):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = ticketwords.main([str(self.config), *more])
        self.printed, self.err = out.getvalue(), err.getvalue()
        return code

    def good(self, *more):
        self.assertEqual(self.run_it(*more), 0, self.err)

    def calls(self):
        return [json.loads(line) for line in (self.home / "calls.jsonl").read_text().splitlines()]

    def files(self):
        return {path.name: path.read_bytes() for path in sorted((self.out / self.name).glob("*.things.jsonl"))}

    def rows(self):
        return [json.loads(line) for content in self.files().values() for line in content.split(b"\n") if line]

    def texts(self):
        return [row["text"] for row in self.rows()]

    def about(self, name="about.json"):
        path = self.out / self.name / name
        return json.loads(path.read_text()) if path.exists() else None


class Form(Home):
    def keeps_the_form(self, row):
        self.assertLessEqual(set(row), {"id", "kind", "project", "title", "time_ms", "state", "link", "replaced_by", "author", "text"})
        self.assertRegex(row["id"], r"\Aamber-[0-9]+(-c[0-9]+)?\Z")
        self.assertIn(row["kind"], ("ticket", "review", "message"))
        self.assertIn(row["author"], ("agent", "program", "outside"))
        self.assertIs(type(row["time_ms"]), int)
        self.assertLessEqual(len(row["title"].encode()), 200)
        self.assertNotRegex(row["title"], "[\r\n]")

    def test_250_tickets_give_three_files(self):
        self.fresh(*many())
        self.good()
        self.assertEqual({name: content.count(b"\n") for name, content in self.files().items()},
                         {"000100.things.jsonl": 220, "000200.things.jsonl": 220, "000300.things.jsonl": 110})
        self.assertTrue(self.files()["000100.things.jsonl"].startswith(FIRST))
        rows = self.rows()
        self.assertEqual([row["kind"] for row in rows[8:11]], ["ticket", "message", "review"])
        self.assertEqual(len({row["id"] for row in rows}), 550)
        for row in rows:
            self.keeps_the_form(row)
        self.assertEqual(self.about()["source"], "tickets-amber")
        self.assertEqual(self.printed, "amber: 7 files written, 0 refused\n")

    def test_a_body_comes_back_byte_for_byte_or_is_refused(self):
        self.fresh(ticket(1, body=HARD, comments=[said(5, HARD), said(6, "half \ud800"), said(7, "good")]))
        self.good()
        self.assertEqual(self.texts(), [HARD, HARD, "good"])
        self.assertEqual([row["id"] for row in self.rows()], ["amber-1", "amber-1-c5", "amber-1-c7"])
        self.assertEqual(self.printed, "amber: 1 files written, 1 refused\n")

    def test_the_limits_of_title_and_text(self):
        sign = "\u0416"
        self.fresh(ticket(1, title=sign * 101, labels=["b", "a"], body="x"), ticket(2, title=sign * 100), ticket(3, title="a" + sign * 101),
                   ticket(4, title="one\ntwo\u2028three", body=None), ticket(5, body="y" * 1048576, comments=[]),
                   ticket(6, body="y" * 1048577, comments=[]))
        self.good()
        found = {row["id"]: row for row in self.rows() if row["kind"] == "ticket"}
        self.assertEqual(sorted(found), ["amber-1", "amber-2", "amber-3", "amber-4", "amber-5"])
        self.assertEqual(found["amber-1"]["title"], sign * 100)
        self.assertEqual(found["amber-1"]["text"], sign * 101 + "\nlabels: a, b\nx")
        self.assertEqual((found["amber-2"]["title"], found["amber-2"]["text"]), (sign * 100, "Body 2"))
        self.assertEqual(found["amber-3"]["title"], "a" + sign * 99)
        self.assertEqual((found["amber-4"]["title"], found["amber-4"]["text"]), ("one two three", ""))

    def test_a_link_of_more_than_300_bytes_is_refused(self):
        self.fresh(ticket(1, comments=[], url="l" * 300), ticket(2, comments=[], url="l" * 301))
        self.good()
        self.assertEqual([row["id"] for row in self.rows()], ["amber-1"])
        self.assertEqual(self.printed, "amber: 1 files written, 1 refused\n")

    def test_who_wrote(self):
        cases = {("OWNER", "User"): "agent", ("MEMBER", "User"): "agent", ("COLLABORATOR", "User"): "agent",
                 ("CONTRIBUTOR", "User"): "outside", ("NONE", "User"): "outside", ("NONE", None): "outside",
                 ("NONE", "Bot"): "program", ("MEMBER", "Bot"): "program"}
        self.fresh(*(ticket(number, comments=[], authorAssociation=who, author=kind and {"__typename": kind})
                     for number, (who, kind) in enumerate(cases, 1)))
        self.good()
        self.assertEqual([row["author"] for row in self.rows()], list(cases.values()))

    def test_only_the_ticket_system_says_what_replaced_a_ticket(self):
        self.fresh(closed(1, closer(9)), closed(2, closer(9, "OPEN")), closed(3, closer(8), closer(9)),
                   closed(4, closer(9, repository="other/place")), closed(5, stateReason="DUPLICATE", duplicateOf=closer(1)),
                   closed(6, closer(9), stateReason="DUPLICATE"),
                   ticket(7, comments=[], closedByPullRequestsReferences={"nodes": [closer(9)]}), closed(8, body="replaces #7, Closes #7"),
                   ticket(9, True, state="MERGED", body="Closes #1", comments=[], reviews=[]))
        self.good()
        self.assertEqual([(row["state"], row.get("replaced_by")) for row in self.rows()],
                         [("closed", "amber-9"), ("closed", None), ("closed", None), ("closed", None), ("closed", "amber-1"),
                          ("closed", None), ("open", None), ("closed", None), ("merged", None)])

    def test_a_review_without_words_is_left_out(self):
        self.fresh(ticket(1, True, comments=[said(5, "")], reviews=[said(4, ""), said(3, "Good")]))
        self.good()
        self.assertEqual([row["id"] for row in self.rows()], ["amber-1", "amber-1-c3"])

    def test_more_than_100_comments_or_reviews(self):
        self.fresh(ticket(1, comments=[said(number, "c%d" % number) for number in range(1, 251)]),
                   ticket(2, True, reviews=[said(number, "r%d" % number) for number in range(1, 102)], comments=[said(102, "last")]))
        self.good()
        self.assertEqual([row["id"] for row in self.rows()],
                         ["amber-1", *("amber-1-c%d" % number for number in range(1, 251)),
                          "amber-2", *("amber-2-c%d" % number for number in range(1, 103))])
        self.assertEqual([call["after"] for call in self.calls()], [None, "100", "200", None, "100"])

    def test_a_project_name_may_end_in_a_number(self):
        self.fresh(ticket(1), name="amber-2")
        self.good()
        self.assertEqual(self.texts(), ["Body 1", "Answer to 1"])
        self.world(ticket(1, body="New", updatedAt=day(time.time_ns() // 1000000)))
        self.good()
        self.assertEqual([(row["id"], row["text"]) for row in self.rows()], [("amber-2-1", "New"), ("amber-2-1-c10", "Answer to 1")])


class Again(Home):
    def test_a_ticket_changed_during_the_run_is_read_again_by_the_next(self):
        real = ticketwords.ask
        self.fresh(ticket(1), ticket(2, True))
        ticketwords.time.time_ns = lambda: MOMENT * 1000000

        def slow(*arguments, **variables):
            answer = real(*arguments, **variables)
            ticketwords.time.time_ns = lambda: (MOMENT + 7200000) * 1000000
            return answer

        ticketwords.ask = slow
        self.good()
        ticketwords.ask = real
        self.assertEqual(self.about(), {"source": "tickets-amber", "read_ms": MOMENT})
        self.world(ticket(1, body="New", updatedAt=day(MOMENT + 60000)), ticket(2, True, body="Newer", updatedAt=day(MOMENT + 60000)))
        self.good()
        self.assertEqual([row["text"] for row in self.rows() if row["kind"] == "ticket"], ["New", "Newer"])
        self.assertEqual(self.calls()[0]["since"], "2027-01-15T07:00:00Z")

    def test_more_than_100_changed_issues_are_all_read(self):
        """One issue was changed in the very second the question begins with; the start of the first run has milliseconds.

        Of the pull requests only the last one was changed: it comes first, and the old ones behind it end the run.
        """
        ticketwords.time.time_ns = lambda: (MOMENT + 500) * 1000000
        pulls = [ticket(number, True) for number in range(151, 301)]
        self.fresh(*(ticket(number) for number in range(1, 151)), *pulls)
        self.good()
        edge, later = day(MOMENT - 3600000), day(MOMENT + 60000)
        self.world(*(ticket(number, body="New", updatedAt=edge if number == 1 else later) for number in range(1, 151)),
                   *pulls[:-1], ticket(300, True, body="New", updatedAt=later))
        self.good()
        self.assertEqual([(call["after"], call.get("since")) for call in self.calls()],
                         [(None, "2027-01-15T07:00:00Z"), ("100", "2027-01-15T07:00:00Z"), (None, None)])
        self.assertEqual(self.texts().count("New"), 151)

    def test_a_run_that_stopped_in_the_middle_is_not_called_whole(self):
        self.fresh(*many())
        self.good()
        whole = self.files()
        rows_and_next = {1: (0, [None, "100", None]), 2: (200, ["100", None]), 3: (400, [None])}
        for step, (rows, after) in rows_and_next.items():
            with self.subTest(step=step):
                self.fresh()
                self.world(*many(), faults={str(step): USED_UP})
                self.assertEqual(self.run_it(), 5)
                self.assertEqual((self.about(), len(self.rows())), (None, rows))
                start = self.about("progress.json")
                self.world(*many())
                self.good()
                self.assertEqual([call["after"] for call in self.calls()], after)
                self.assertEqual(self.files(), whole)
                self.assertIsNone(self.about("progress.json"))
                if start:
                    self.assertEqual(self.about()["read_ms"], start["start_ms"])

    def stopped_later_run(self):
        """A first run over everything, then a later one that was stopped at the pull requests; only ticket 1 has other words."""
        self.fresh(ticket(1), ticket(2, True))
        self.good()
        self.world(ticket(1, body="New"), ticket(2, True), faults={"2": USED_UP})
        self.assertEqual(self.run_it(), 5)
        self.assertFalse(self.about("progress.json")["whole"])
        self.world(ticket(1, body="New"), ticket(2, True))

    def test_a_run_over_all_does_not_go_on_from_a_smaller_one(self):
        self.stopped_later_run()
        self.good("--all")
        self.assertEqual([(call["after"], call.get("since")) for call in self.calls()], [(None, None), (None, None)])
        self.assertEqual(self.texts()[0], "New")

    def test_a_stopped_run_of_another_repository_is_not_gone_on_with(self):
        self.stopped_later_run()
        self.configure(BASE.replace("invented/amber", "invented/other"))
        self.good()
        self.assertEqual([call["name"] for call in self.calls()], ["other", "other"])

    def test_a_second_run_without_changes_writes_no_file(self):
        self.fresh(*many())
        self.good()
        paths = sorted((self.out / "amber").glob("*.things.jsonl"))
        before = [(path.stat().st_ino, path.stat().st_mtime_ns) for path in paths]
        for more in ((), ("--all",)):
            self.good(*more)
            self.assertEqual([(path.stat().st_ino, path.stat().st_mtime_ns) for path in paths], before)

    def test_a_changed_or_deleted_comment_after_a_run_over_all(self):
        self.fresh(ticket(1, comments=[said(5, "old"), said(6, "gone")]))
        self.good()
        self.world(ticket(1, comments=[said(5, "new")]))
        self.good()
        self.assertEqual(self.texts(), ["Body 1", "old", "gone"])
        self.good("--all")
        self.assertEqual(self.texts(), ["Body 1", "new"])

    def test_a_deleted_ticket_is_gone_after_a_run_over_all(self):
        self.fresh(ticket(1), ticket(2), ticket(150))
        self.good()
        self.world(ticket(1))
        self.good("--all")
        self.assertEqual({name: len(content) for name, content in self.files().items()},
                         {"000100.things.jsonl": 349, "000200.things.jsonl": 0})


class Refusals(Home):
    def test_each_bad_answer_has_its_code_and_one_line(self):
        half = {"data": {"repository": {"page": None}}, "errors": [{"type": "X", "message": "Something went wrong"}]}
        cases = {"not signed in": (fault(4, ""), 6), "wrong token": (fault(1, {"message": "Bad credentials", "status": "401"}), 6),
                 "wrong name": (NO_SUCH, 8), "used up": (USED_UP, 5),
                 "too fast": (fault(1, {"message": "You have exceeded a secondary rate limit.", "status": "403"}), 5),
                 "a page of the network": (fault(1, "<html>"), 4), "nothing": (fault(0, ""), 4), "half an answer": (fault(0, half), 4),
                 "no page": (fault(0, {"data": {"repository": {"page": None}}}), 4),
                 "no repository": (fault(0, {"data": {"repository": None}}), 4)}
        for name, (answer, code) in cases.items():
            with self.subTest(name):
                self.fresh()
                self.world(ticket(1), faults={"1": answer})
                self.assertEqual(self.run_it(), code)
                self.assertRegex(self.err, r"\Aticketwords: [^\n]+\n\Z")
                self.assertEqual((self.about(), self.files()), (None, {}))

    def test_a_ticket_that_goes_away_during_the_run_is_no_wrong_name(self):
        long = ticket(1, comments=[said(number, "c") for number in range(1, 102)])
        self.fresh()
        self.world(long, ticket(2), faults={"2": not_found("repository", "ticket", ticket=None)})
        self.assertEqual(self.run_it(), 4)
        self.world(ticket(2))
        self.good()
        self.assertEqual([row["id"] for row in self.rows()], ["amber-2", "amber-2-c20"])

    def test_a_gh_that_does_not_end(self):
        self.fresh()
        self.world(ticket(1), faults={"1": {**NO_SUCH, "seconds": 5}})
        ticketwords.SECONDS = 0.5
        self.assertEqual(self.run_it(), 4)

    def test_a_missing_gh(self):
        self.fresh(ticket(1))
        os.unlink(self.home / "gh")
        self.assertEqual(self.run_it(), 4)

    def test_a_wrong_name_does_not_stop_the_other_project(self):
        self.fresh()
        self.configure(BASE + "project birch invented/birch\n")
        self.world(ticket(1), faults={"1": NO_SUCH})
        self.assertEqual(self.run_it(), 8)
        self.assertIsNone(self.about())
        self.name = "birch"
        self.assertEqual([row["id"] for row in self.rows()], ["birch-1", "birch-1-c10"])

    def test_the_limit_is_the_code_also_after_a_wrong_name(self):
        self.fresh()
        self.configure(BASE + "project birch invented/birch\n")
        self.world(ticket(1), faults={"1": NO_SUCH, "2": USED_UP})
        self.assertEqual(self.run_it(), 5)
        self.assertEqual(self.err.count("\n"), 2)

    def test_wrong_configurations(self):
        cases = {BASE.replace("amber inv", ".amber inv"): 3, BASE.replace("amber inv", "am/ber inv"): 3,
                 BASE.replace("amber inv", "lock inv"): 3,
                 BASE.replace("invented/amber", "invented"): 3, BASE + "project amber invented/other\n": 4, BASE + "gh x\n": 4,
                 "gh\n" + BASE: 1, BASE + "what x\n": 4, BASE + "project birch a/b c\n": 4,
                 "out OUT\ngh GH\n": None, "project amber invented/amber\nout OUT\n": None}
        for text, line in cases.items():
            with self.subTest(text):
                self.configure(text)
                self.assertEqual(self.run_it(), 2)
                self.assertEqual(re.findall(r"line ([0-9]+) is wrong", self.err), [str(line)] if line else [])
                self.assertFalse(self.out.exists())

    def test_the_folder_is_private_and_only_one_run_works(self):
        self.fresh(ticket(1))
        self.good()
        modes = {path.name: path.stat().st_mode & 0o777 for path in (self.out, *self.out.rglob("*"))}
        self.assertEqual(modes, {"out": 0o700, "lock": 0o600, "amber": 0o700, "about.json": 0o600, "000100.things.jsonl": 0o600})
        os.chmod(self.out, 0o755)
        self.assertEqual(self.run_it(), 3)
        os.chmod(self.out, 0o700)
        with open(self.out / "lock", "ab") as lock:
            fcntl.flock(lock, fcntl.LOCK_SH)
            self.assertEqual(self.run_it(), 7)

    def test_wrong_calls(self):
        with contextlib.redirect_stderr(io.StringIO()):
            for arguments in ([], ["a", "--al"], ["a", "--all", "b"]):
                self.assertEqual(ticketwords.main(arguments), 1)


if __name__ == "__main__":
    unittest.main()
