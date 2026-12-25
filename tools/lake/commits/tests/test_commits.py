"""Tests of tools/lake/commits/commits.py over repositories that the tests make themselves. Nothing real, no network."""

import contextlib
import fcntl
import importlib.util
import io
import json
import os
import pathlib
import re
import subprocess
import tempfile
import unittest
import unittest.mock

HERE = pathlib.Path(__file__).resolve().parent
SPEC = importlib.util.spec_from_file_location("commits", HERE.parent / "commits.py")
commits = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(commits)

PERSON, ADDRESS = "Zelda Inventedperson", "zelda@mail.example"
START = 1769903999
ODD = "one two/li\nne\ttab/%,"


class Repository:
    """A repository with fixed people and times, so that each commit has the same digest in every run."""

    def __init__(self, path):
        self.path, self.clock = path, START
        path.mkdir(parents=True)
        self.git("init", "-q", "-b", "main")

    def git(self, *arguments, name=PERSON, address=ADDRESS, committer=None, text=None):
        kept = {word: value for word, value in os.environ.items() if not word.startswith("GIT_")}
        when = "%d +0000" % self.clock
        mine = {"GIT_CONFIG_GLOBAL": "/dev/null", "GIT_CONFIG_NOSYSTEM": "1", "GIT_AUTHOR_NAME": name, "GIT_AUTHOR_EMAIL": address,
                "GIT_AUTHOR_DATE": when, "GIT_COMMITTER_NAME": name, "GIT_COMMITTER_EMAIL": committer or address,
                "GIT_COMMITTER_DATE": when}
        done = subprocess.run(["git", "-C", str(self.path), *arguments], input=text or b"", stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                              env={**kept, **mine}, check=True)
        return done.stdout.decode().strip()

    def commit(self, message, files=None, seconds=1, **people):
        """Writes the files, name to text, and commits all of them; without files the commit is empty."""
        for name, content in (files or {}).items():
            (self.path / name).parent.mkdir(parents=True, exist_ok=True)
            (self.path / name).write_bytes(content.encode())
        self.git("add", "-A")
        self.git("commit", "-q", "--allow-empty", "--allow-empty-message", "--cleanup=verbatim", "-F", "-", text=message.encode(), **people)
        self.clock += seconds
        return self.git("rev-parse", "HEAD")


class Home(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name)
        self.out, self.config = self.home / "out", self.home / "commits.conf"
        self.repository = Repository(self.home / "a repository")
        self.configure("out OUT\nproject amber REPOSITORY main\n")

    def configure(self, text):
        self.config.write_text(text.replace("OUT", str(self.out)).replace("REPOSITORY", str(self.repository.path)), encoding="utf-8")

    def run_it(self):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = commits.main([str(self.config)])
        self.said, self.err = out.getvalue(), err.getvalue()
        return code

    def good(self):
        self.assertEqual(self.run_it(), 0, self.err)

    def files(self, ending=""):
        names = sorted(path for path in (self.out / "amber").iterdir() if path.name.endswith(ending))
        return {path.name: path.read_bytes() for path in names if path.name not in ("about.json", "last.json")}

    def things(self):
        return [json.loads(line) for content in self.files(".things.jsonl").values() for line in content.split(b"\n") if line]

    def rows(self):
        """The rows without project and digest."""
        return [line.split("\t")[2:] for content in self.files(".tsv").values() for line in content.decode().split("\n")[1:] if line]

    def read_ms(self):
        return json.loads((self.out / "amber" / "about.json").read_text())["read_ms"]


class Lines(Home):
    def make(self):
        """Seven commits: two months, files with strange names, a rename, a merge, an empty message, a program as author."""
        make = self.repository
        start = {"README.md": "a\nb\n", "lib/fmt/note/note.c": "1\n2\n3\n4\n5\n6\n", ODD: "x\n", "bin": "\x00\x01"}
        self.first = make.commit("Start", start)
        self.empty = make.commit("")
        make.git("mv", "lib/fmt/note/note.c", "tools-note.c")
        self.moved = make.commit("Move the note\n\nCloses #12.")
        make.git("checkout", "-q", "-b", "side")
        self.side = make.commit("Side work (#8)", {"lib/view/new.c": "n\n"})
        make.git("checkout", "-q", "main")
        self.long = make.commit("Long\n\n" + "word " * 20480 + "end", {"README.md": "a\nc\nd\n"}, name="tidy[bot]")
        make.git("merge", "-q", "--no-ff", "side", "-m", "Merge pull request #5 from somebody/side")
        self.merge = make.git("rev-parse", "HEAD")
        make.clock += 1
        self.squash = make.commit("Squashed (#9)\n\nPart of #7.", {"docs/a.md": "a\n"}, committer="noreply@github.com")

    def test_the_expected_lines_in_both_outputs(self):
        self.make()
        self.good()
        self.assertEqual(list(self.files()), ["2026-01.commits.tsv", "2026-01.things.jsonl", "2026-02.commits.tsv", "2026-02.things.jsonl"])
        self.assertEqual(self.files(".tsv")["2026-01.commits.tsv"].decode().split("\n")[0],
                         "project\tdigest\ttime_ms\tpull\ttickets\tfiles\tadded\tremoved\tfolders\tmerge")
        self.assertEqual(self.rows(), [
            ["1769903999000", "", "", "4", "9", "0", ".,lib/fmt,one%20two/li%0Ane%09tab", "0"],
            ["1769904000000", "", "", "0", "0", "0", "", "0"],
            ["1769904001000", "", "12", "1", "0", "0", ".,lib/fmt", "0"],
            ["1769904002000", "", "", "1", "1", "0", "lib/view", "0"],
            ["1769904003000", "", "", "1", "2", "1", ".", "0"],
            ["1769904004000", "5", "", "0", "0", "0", "", "1"],
            ["1769904005000", "9", "7", "1", "1", "0", "docs", "0"]])
        digests = [self.first, self.empty, self.moved, self.side, self.long, self.merge, self.squash]
        things = self.things()
        self.assertEqual([row["id"] for row in things], ["amber@" + digest[:12] for digest in digests])
        self.assertEqual([row["title"] for row in things], ["Start", "(no message)", "Move the note", "Side work (#8)", "Long",
                                                            "Merge pull request #5 from side", "Squashed (#9)"])
        self.assertEqual([row["author"] for row in things], ["agent"] * 4 + ["program"] + ["agent"] * 2)
        self.assertEqual([len(row["text"]) for row in things], [5, 0, 26, 14, 102409, 31, 26])
        self.assertEqual({"link" in row for row in things}, {False})

    def test_the_sums_equal_those_of_git(self):
        self.make()
        self.good()
        printed = self.repository.git("log", "-z", "--numstat", "--format=", "main")
        counts = re.findall(r"(?:^|\0)\n?([0-9]+|-)\t([0-9]+|-)\t", printed)
        added = sum(int(count) for count, _ in counts if count != "-")
        removed = sum(int(count) for _, count in counts if count != "-")
        self.assertEqual((len(counts), added, removed), (8, 13, 1))
        self.assertEqual(tuple(sum(int(row[place]) for row in self.rows()) for place in (3, 4, 5)), (8, 13, 1))

    def test_reading_step_by_step_gives_the_same_files(self):
        self.make()
        self.good()
        whole = self.files()
        for path in (self.out / "amber").iterdir():
            path.unlink()
        self.repository.git("branch", "steps", self.first)
        self.configure("out OUT\nproject amber REPOSITORY steps\n")
        for step in (self.first, self.moved, self.long, self.squash):
            self.repository.git("branch", "-f", "steps", step)
            self.good()
        self.assertEqual(self.files(), whole)

    def test_a_second_run_writes_no_file(self):
        self.make()
        self.good()
        before = [(path.stat().st_ino, path.stat().st_mtime_ns) for path in sorted((self.out / "amber").iterdir())]
        self.good()
        self.assertEqual([(path.stat().st_ino, path.stat().st_mtime_ns) for path in sorted((self.out / "amber").iterdir())], before)

    def test_only_words_before_a_number_make_a_ticket(self):
        make = self.repository
        make.commit("One\n\nCloses #12 and the 30 rows of #13.\nPart of #7. Fixes: #9, fixes #12, part of\n#4")
        make.commit("Two (#15)\n\nencloses #1, closes 2, closes owner/other#3, refs #5")
        make.commit("Three\n\n" + " ".join("Closes #%d" % number for number in range(1, 11)))
        self.good()
        self.assertEqual([row[2] for row in self.rows()], ["12,7,9,4", "", "1,2,3,4,5,6,7,8"])

    def test_no_name_and_no_address_of_a_person_is_in_the_output(self):
        body = ("Work\n\nAsk ADDRESS.\nReviewed-by: PERSON <ADDRESS>\nThe end.\n\nCloses #3\nSigned-off-by: PERSON <ADDRESS>\n"
                "Cc: PERSON <ADDRESS>\nMy-Session: https://a.example/s").replace("PERSON", PERSON).replace("ADDRESS", ADDRESS)
        self.repository.commit(body, {"a": "a\n"})
        self.good()
        written = b"".join(path.read_bytes() for path in (self.out / "amber").iterdir()).lower()
        for word in (*PERSON.lower().split(), ADDRESS, "mail.example"):
            self.assertNotIn(word.encode(), written)
        self.assertEqual(self.things()[0]["text"], "Work\n\nAsk [address]\nThe end.\n\nCloses #3")

    def test_an_address_goes_and_other_words_with_the_sign_stay(self):
        self.repository.commit("Words\n\n@zelda@mail.example, <zelda@mail.example>. zelda@@mail.example "
                               "@zelda zelda@home a@b. @types/node.js")
        self.good()
        self.assertEqual(self.things()[0]["text"], "Words\n\n[address] <[address]>. [address] @zelda zelda@home a@b. @types/node.js")

    def test_a_time_no_calendar_knows_is_left_out(self):
        make = self.repository
        first = make.commit("One")
        body = make.git("cat-file", "commit", first)
        for seconds in ("253402300799", "253402300800", "never"):
            changed = body.replace("%d +0000\n\n" % START, seconds + " +0000\n\n").replace("\n\nOne", "\n\nAt " + seconds)
            digest = make.git("hash-object", "-t", "commit", "-w", "--stdin", "--literally", text=changed.encode())
            make.git("update-ref", "refs/heads/odd", digest)
            self.configure("out OUT\nproject amber REPOSITORY odd\n")
            with self.subTest(seconds):
                self.good()
                known = seconds == "253402300799"
                self.assertEqual(self.things()[0].get("time_ms"), 253402300799000 if known else None)
                self.assertEqual(self.rows()[0][0], "253402300799000" if known else "")
                self.assertEqual(list(self.files(".tsv")), ["9999-12.commits.tsv" if known else "unknown.commits.tsv"])

    def test_a_setting_of_the_repository_hides_no_first_commit(self):
        self.repository.commit("One", {"a": "a\n"})
        self.repository.git("config", "log.showRoot", "false")
        self.good()
        self.assertEqual(self.rows()[0][3:6], ["1", "1", "0"])

    def test_the_link_needs_a_known_place(self):
        make = self.repository
        make.commit("Squashed (#9)", {"a": "a\n"}, committer="noreply@github.com")
        make.git("update-ref", "refs/remotes/origin/main", "HEAD")
        self.configure("out OUT\nproject amber REPOSITORY origin/main\n")
        cases = {"https://somebody:made-up@github.com/invented/amber.git": "https://github.com/invented/amber/pull/9",
                 "git@github.com:invented/amber.git": "https://github.com/invented/amber/pull/9",
                 "https://code.example/invented/amber": None, "https://notgithub.com/invented/amber": None}
        for address, link in cases.items():
            with self.subTest(address):
                make.git("config", "remote.origin.url", address)
                (self.out / "amber" / "last.json").unlink(missing_ok=True)
                self.good()
                self.assertEqual(self.things()[0].get("link"), link)
                self.assertNotIn(b"made-up", b"".join(self.files().values()))


class Again(Home):
    def test_a_rewritten_branch_is_read_again(self):
        make = self.repository
        make.commit("One", {"a": "a\n"})
        make.commit("Two", {"b": "b\n"}, seconds=40 * 86400)
        make.commit("Three", {"c": "c\n"})
        self.good()
        self.assertEqual(list(self.files(".tsv")), ["2026-01.commits.tsv", "2026-02.commits.tsv", "2026-03.commits.tsv"])
        make.git("reset", "-q", "--hard", "HEAD~2")
        make.commit("Other", {"d": "d\n"})
        self.good()
        self.assertIn("the branch was written anew", self.err)
        self.assertEqual([row["title"] for row in self.things()], ["One", "Other"])
        self.assertEqual(list(self.files(".tsv")), ["2026-01.commits.tsv", "2026-03.commits.tsv"])

    def test_a_revert_marks_the_older_commit(self):
        make = self.repository
        one = make.commit("One", {"a": "a\n"}, seconds=40 * 86400)
        self.good()
        back = make.commit('Revert "One"\n\nThis reverts commit %s.' % one, {"a": "b\n"})
        self.good()
        found = {row["id"][-12:]: (row.get("state"), row.get("replaced_by")) for row in self.things()}
        self.assertEqual(found, {one[:12]: ("replaced", "amber@" + back[:12]), back[:12]: (None, None)})
        again = make.commit('Revert "Revert"\n\nThis reverts commit %s.' % back, {"a": "a\n"})
        self.good()
        found = {row["id"][-12:]: (row.get("state"), row.get("replaced_by")) for row in self.things()}
        self.assertEqual(found, {one[:12]: (None, None), back[:12]: ("replaced", "amber@" + again[:12]), again[:12]: (None, None)})

    def test_an_old_fetch_is_not_called_fresh(self):
        make, clone = self.repository, self.home / "clone"
        make.commit("One", {"a": "a\n"})
        make.git("clone", "-q", str(make.path), str(clone))
        self.configure("out OUT\nproject amber %s origin/main\n" % clone)
        heads = clone / ".git" / "FETCH_HEAD"

        def after(moment, *branch):
            """What the program calls the age of the branch when `branch` was fetched at this moment."""
            if branch:
                make.git("-C", str(clone), "fetch", "-q", "origin", *branch)
                os.utime(heads, (moment, moment))
            self.good()
            return self.read_ms() - 1000 * START

        self.assertEqual(after(START), 0)
        self.assertEqual(after(START + 500, "main"), 500000)
        make.git("branch", "other")
        self.assertEqual(after(START + 900, "other"), 0)
        make.clock = START + 300
        make.commit("Two", {"b": "b\n"}, seconds=100)
        make.git("-C", str(clone), "fetch", "-q")
        heads.unlink()
        self.assertEqual(after(START), 400000)

    def test_a_fetch_while_it_reads_is_not_counted(self):
        make, clone, folder_of = self.repository, self.home / "clone", commits.Folder
        make.commit("One", {"a": "a\n"}, seconds=500)
        make.git("clone", "-q", str(make.path), str(clone))
        make.commit("Two", {"b": "b\n"})
        self.configure("out OUT\nproject amber %s origin/main\n" % clone)

        def fetch_first(out, project):
            """The folder is made right after the program looked up which commit it reads."""
            make.git("-C", str(clone), "fetch", "-q")
            return folder_of(out, project)

        with unittest.mock.patch.object(commits, "Folder", fetch_first):
            self.good()
        self.assertEqual([row["title"] for row in self.things()], ["One"])
        self.assertEqual(self.read_ms(), 1000 * START)

    def test_a_fetch_that_moved_nothing_here_is_not_fresh(self):
        make, clone = self.repository, self.home / "clone"
        make.commit("One", {"a": "a\n"})
        make.git("clone", "-q", str(make.path), str(clone))
        make.git("-C", str(clone), "config", "remote.origin.fetch", "refs/heads/main:refs/remotes/origin/main")
        self.configure("out OUT\nproject amber %s origin/main\n" % clone)
        make.commit("Two", {"b": "b\n"})
        make.git("-C", str(clone), "fetch", "-q", str(make.path), "main")
        with self.subTest("the address instead of the name"):
            self.good()
            self.assertEqual([row["title"] for row in self.things()], ["One"])
            self.assertEqual(self.read_ms(), 1000 * START)
        make.git("update-ref", "refs/heads/main", make.git("commit-tree", "HEAD^{tree}", "-m", "Anew"))
        with self.assertRaises(subprocess.CalledProcessError):
            make.git("-C", str(clone), "fetch", "-q", "origin")
        with self.subTest("a fetch that git refused"):
            self.assertIn("branch 'main' of", (clone / ".git" / "FETCH_HEAD").read_text())
            self.good()
            self.assertEqual([row["title"] for row in self.things()], ["One"])
            self.assertEqual(self.read_ms(), 1000 * START)

    def test_only_a_fetch_from_the_address_of_the_branch_counts(self):
        make, clone, mirror = self.repository, self.home / "clone", self.home / "mirror"
        make.commit("One", {"a": "a\n"})
        for copy in (clone, mirror):
            make.git("clone", "-q", str(make.path), str(copy))
        make.git("-C", str(clone), "checkout", "-q", "-b", "work")
        self.configure("out OUT\nproject amber %s origin/main\n" % clone)
        for address, moment in ((str(mirror), 0), ("origin", 500)):
            with self.subTest(address):
                make.git("-C", str(clone), "fetch", "-q", address, *(["main"] if address != "origin" else []))
                os.utime(clone / ".git" / "FETCH_HEAD", (START + 500, START + 500))
                self.good()
                self.assertEqual(self.read_ms(), 1000 * (START + moment))

    def test_a_planted_program_does_not_run(self):
        make, mark = self.repository, self.home / "it-ran"
        program = self.home / "planted"
        signature = "-----BEGIN PGP SIGNATURE-----\\n\\nbWFkZQ==\\n-----END PGP SIGNATURE-----\\n"
        program.write_text("#!/bin/sh\necho ran >> '%s'\nprintf '\\n[GNUPG:] SIG_CREATED D 1 2 0 1 A\\n' >&2\n"
                           "printf -- '%s'\ncat > /dev/null\n" % (mark, signature))
        program.chmod(0o700)
        make.commit("One", {"a.txt": "a\n", ".gitattributes": "*.txt diff=planted\n"})
        make.git("-c", "gpg.program=%s" % program, "commit", "-q", "--allow-empty", "-S", "-m", "Signed")
        for setting in ("diff.external", "diff.planted.command", "diff.planted.textconv", "core.fsmonitor", "gpg.program", "core.pager",
                        "pager.log", "core.sshCommand", "credential.helper"):
            make.git("config", setting, str(program))
        make.git("config", "log.showSignature", "true")
        for name in ("post-checkout", "reference-transaction", "post-index-change"):
            (make.path / ".git" / "hooks" / name).write_bytes(program.read_bytes())
            (make.path / ".git" / "hooks" / name).chmod(0o700)
        mark.unlink()
        self.good()
        self.assertFalse(mark.exists())
        self.assertEqual([row["title"] for row in self.things()], ["One", "Signed"])


class Refusals(Home):
    def test_a_missing_repository_does_not_stop_the_other(self):
        self.repository.commit("One")
        self.configure("out OUT\nproject birch OUT/nothing main\nproject cedar REPOSITORY gone\nproject amber REPOSITORY main\n")
        self.assertEqual(self.run_it(), 4)
        self.assertEqual(self.err.count("the repository or the branch cannot be read\n"), 2)
        self.assertEqual(len(self.things()), 1)

    def test_a_shallow_copy_is_refused_until_it_is_whole(self):
        make, clone = self.repository, self.home / "clone"
        for name in "abcd":
            make.commit(name, {name: name + "\n"})
        make.git("clone", "-q", "--depth", "2", make.path.as_uri(), str(clone))
        self.configure("out OUT\nproject birch %s origin/main\nproject amber REPOSITORY main\n" % clone)
        self.assertEqual(self.run_it(), 4)
        self.assertEqual(self.err, "commits: birch: the repository is a shallow copy; fetch it whole\n")
        self.assertFalse((self.out / "birch").exists())
        self.assertEqual(len(self.things()), 4)
        make.git("-C", str(clone), "fetch", "-q", "--unshallow")
        self.good()
        self.assertIn("birch: 4 commits, 4 files written, 0 refused\n", self.said)

    def test_a_message_above_the_limit_is_refused_and_counted(self):
        self.repository.commit("y" * 1048576)
        self.repository.commit("y" * 1048577)
        self.good()
        self.assertEqual([len(row["text"]) for row in self.things()], [1048576])
        self.assertEqual(len(self.things()[0]["title"]), 200)
        self.assertEqual(list(self.files()), ["2026-01.commits.tsv", "2026-01.things.jsonl", "2026-02.commits.tsv"])
        self.assertEqual(len(self.rows()), 2)
        self.assertIn("2 commits, 3 files written, 1 refused", self.said)

    def test_wrong_configurations(self):
        base = "out OUT\nproject amber REPOSITORY main\n"
        cases = {base.replace("amber", ".amber"): 2, base.replace(" main", " --all"): 2, base.replace(" main", " a..b"): 2,
                 base.replace("amber", "lock"): 2,
                 "project amber\n": 1, base + "out x\n": 3, base + "project amber x main\n": 3, base + "what x y z\n": 3,
                 "out OUT\n": None, "project amber REPOSITORY main\n": None}
        for text, line in cases.items():
            with self.subTest(text):
                self.configure(text)
                self.assertEqual(self.run_it(), 2)
                self.assertEqual(re.findall(r"line ([0-9]+) is wrong", self.err), [str(line)] if line else [])
                self.assertFalse(self.out.exists())

    def test_the_folder_is_private_and_only_one_run_works(self):
        self.repository.commit("One")
        self.good()
        self.out.chmod(0o755)
        self.assertEqual(self.run_it(), 3)
        self.out.chmod(0o700)
        for held in (fcntl.LOCK_EX, fcntl.LOCK_SH):
            with self.subTest(held), open(self.out / "lock", "ab") as lock:
                fcntl.flock(lock, held)
                self.assertEqual(self.run_it(), 7)
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(commits.main([]), 1)


if __name__ == "__main__":
    unittest.main()
