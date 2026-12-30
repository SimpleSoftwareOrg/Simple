"""Tests of landscan over repositories that the tests make themselves, with the real git and a stand-in for gitleaks or the real one."""

import unittest

import scankit
from scankit import BEGIN, END, digest, key_lines, letters, service_key

KEY = service_key("first")
PATH = "notes/a.txt"
LINE = "x %s y" % KEY
SAID = digest("github-pat", PATH, LINE)


class Finding(scankit.Place):
    def setUp(self):
        super().setUp()
        self.secrets = [KEY]

    def test_a_planted_key_is_found(self):
        head = self.commit({PATH: "one\n%s\n" % LINE})
        self.assert_found(self.look(self.base, head), ("github-pat", "file", head, PATH, "2", SAID), commits=1, files=1)
        self.git("checkout", "-q", "-B", "main", self.base)
        head = self.commit({}, "Work\n\nsay %s\n" % KEY)
        self.assert_found(self.look(self.base, head), ("github-pat", "message", head, "-", "3", "-"), commits=1, files=0)
        self.git("checkout", "-q", "-B", "main", self.base)
        self.git("-c", "user.name=x %s" % KEY, "commit", "-q", "--allow-empty", "-m", "Work")
        head = self.git("rev-parse", "HEAD")
        rows = [("github-pat", "author", head, "-", number, "-") for number in ("3", "4")]
        self.assert_found(self.look(self.base, head), *rows, commits=1, files=0)
        self.git("checkout", "-q", "-B", "main", self.base)
        head = self.commit({"notes/%s.txt" % KEY: "one\n"})
        self.assert_found(self.look(self.base, head), ("github-pat", "name", head, "(withheld)", "-", "-"), commits=1, files=1)

    def test_a_key_in_the_name_of_a_branch_is_found(self):
        head = self.commit({PATH: "one\n"})
        self.assert_found(self.look(self.base, head), commits=1, files=1)
        self.git("branch", "work/" + KEY)
        self.assert_found(self.look(self.base, head), ("github-pat", "branch", head, "-", "-", "-"), commits=1, files=1)

    def commit_with_header(self, header):
        person = "example <example@example.invalid> 1767225600 +0000"
        text = "tree %s\nparent %s\nauthor %s\ncommitter %s\n%s\n\nWork\n"
        raw = self.home / "raw"
        raw.write_text(text % (self.git("rev-parse", "HEAD^{tree}"), self.base, person, person, header))
        return self.git("hash-object", "-t", "commit", "-w", str(raw))

    def test_a_key_in_another_line_of_a_commit_is_found(self):
        head = self.commit_with_header("x-note " + KEY)
        self.assert_found(self.look(self.base, head), ("github-pat", "head", head, "-", "5", "-"), commits=1, files=0)

    def test_a_private_key_in_the_tag_that_a_merge_keeps_is_found(self):
        lines = [BEGIN, *key_lines("tag", 4), END]
        self.secrets += lines[1:5]
        tag = ["mergetag object " + self.base, "type commit", "tag v1", "tagger example <example@example.invalid> 1767225600 +0000", "", "Tag", ""]
        head = self.commit_with_header("\n ".join([*tag, *lines]))
        self.assert_found(self.look(self.base, head), ("private-key", "head", head, "-", "12", "-"), commits=1, files=0)

    def test_places_that_look_the_same_are_all_counted(self):
        keys = [service_key("left"), service_key("right")]
        self.secrets += keys
        head = self.commit({"notes/%s.txt" % key: "one\n" for key in keys})
        self.assert_found(self.look(self.base, head), *[("github-pat", "name", head, "(withheld)", "-", "-")] * 2, commits=1, files=2)
        self.git("checkout", "-q", "-B", "main", self.base)
        head = self.commit({PATH: "one\n"})
        for key in keys:
            self.git("branch", "work/" + key)
        self.assert_found(self.look(self.base, head), *[("github-pat", "branch", head, "-", "-", "-")] * 2, commits=1, files=1)

    def test_a_key_that_a_later_commit_repairs_is_found(self):
        first = self.commit({PATH: "one\n%s\n" % LINE})
        head = self.commit({PATH: "one\n"})
        self.assert_found(self.look(self.base, head), ("github-pat", "file", first, PATH, "2", SAID), commits=2, files=2)

    def test_a_key_that_only_a_merge_brings_is_found(self):
        self.commit({"left.txt": "left\n"})
        self.git("checkout", "-q", "-b", "right", self.base)
        self.commit({"right.txt": "right\n"})
        self.git("merge", "-q", "--no-ff", "--no-commit", "main")
        head = self.commit({PATH: "one\n%s\n" % LINE})
        self.assert_found(self.look(self.base, head), ("github-pat", "file", head, PATH, "2", SAID), commits=3, files=3)

    def test_a_key_that_was_there_before_is_not_new(self):
        old = self.commit({PATH: "one\n%s\n" % LINE})
        self.assert_found(self.look(old, self.commit({PATH: "one\n%s\ntwo\n" % LINE})), commits=1, files=1)
        self.git("checkout", "-q", "-B", "main", old)
        self.git("mv", PATH, "notes/b.txt")
        self.assert_found(self.look(old, self.commit({})), commits=1, files=1)

    def test_a_key_that_is_new_only_in_its_middle_is_found(self):
        lines = [BEGIN, *key_lines("middle", 4), END]
        self.secrets += lines[1:5]
        old = self.commit({PATH: "\n".join(["one", *lines[:2], "to come", *lines[3:]]) + "\n"})
        head = self.commit({PATH: "\n".join(["one", *lines]) + "\n"})
        row = ("private-key", "file", head, PATH, "4", digest("private-key", PATH, *lines))
        self.assert_found(self.look(old, head), row, commits=1, files=1)

    def test_a_new_key_behind_an_old_beginning_is_found(self):
        lines = [BEGIN, *key_lines("behind", 4), END]
        self.secrets += lines[1:5]
        before = ["A key begins with", BEGIN, "w" * 70]
        old = self.commit({PATH: "\n".join(before) + "\n"})
        head = self.commit({PATH: "\n".join(before + lines) + "\n"})
        row = ("private-key", "file", head, PATH, "5", digest("private-key", PATH, *lines))
        self.assert_found(self.look(old, head), row, commits=1, files=1)

    def test_a_second_key_far_behind_an_old_one_is_found(self):
        lines, text = [BEGIN, *key_lines("second", 4), END], ["t" * 99]
        self.secrets += lines[1:5]
        before = [*text * 39, BEGIN, *key_lines("landed", 50), END, *text * 60]
        old = self.commit({PATH: "\n".join(["a", *before]) + "\n"})
        head = self.commit({PATH: "\n".join(["b", *before, *lines]) + "\n"})
        row = ("private-key", "file", head, PATH, "154", digest("private-key", PATH, *lines))
        self.assert_found(self.look(old, head), row, commits=1, files=1)

    def test_a_key_joined_to_an_old_one_is_found(self):
        fresh, joined = key_lines("fresh", 4), END + BEGIN
        self.secrets += fresh
        behind = [joined, *key_lines("second", 4), END]
        old = self.commit({PATH: "\n".join([BEGIN, *key_lines("landed", 4), *behind]) + "\n"})
        head = self.commit({PATH: "\n".join([BEGIN, *fresh, *behind]) + "\n"})
        row = ("private-key", "file", head, PATH, "2", digest("private-key", PATH, BEGIN, *fresh, joined))
        self.assert_found(self.look(old, head), row, commits=1, files=1)

    def test_a_beginning_without_its_end_is_no_find(self):
        text = ["t" * 99]
        middle = [*text * 39, BEGIN, *key_lines("landed", 50), END, *text * 15]
        old = self.commit({PATH: "\n".join(["a", *middle, "a"]) + "\n", "notes/b.txt": BEGIN + "\n"})
        self.commit({PATH: "\n".join(["b", *middle, "a"]) + "\n"})
        self.commit({PATH: "\n".join(["c", *middle, "a"]) + "\n"})
        head = self.commit({PATH: "\n".join(["c", *middle, "b"]) + "\n"})
        self.assert_found(self.look(old, head), commits=3, files=3)
        self.assert_found(self.look(head, self.commit({"notes/b.txt": BEGIN + "\n" + "w" * 70 + "\n"})), commits=1, files=1)

    def test_a_find_does_not_reach_into_the_next_file(self):
        old = self.commit({"a.txt": "curl\n"})
        head = self.commit({"a.txt": "one\ncurl\n", "b.txt": "-u example:%s\n" % letters("user", 20)})
        self.assert_found(self.look(old, head), commits=1, files=2)

    def test_a_submodule_that_was_there_before_is_not_new(self):
        self.secrets = [KEY]
        heads = []
        for target in (self.base, "1" * 40):
            self.git("update-index", "--add", "--cacheinfo", "160000,%s,notes/%s" % (target, KEY))
            self.git("commit", "-q", "-m", "Work")
            heads.append(self.git("rev-parse", "HEAD"))
        self.assert_found(self.look(*heads), commits=1, files=1)
        self.assert_found(self.look(self.base, heads[0]), ("github-pat", "name", heads[0], "(withheld)", "-", "-"), commits=1, files=1)

    def test_no_output_holds_the_key(self):
        rest = letters("rest", 40)
        self.secrets = [KEY, rest]
        head = self.commit({"notes/copy-%s.txt" % rest: "x %s\n" % ("ya" + "29." + rest), "notes/%s" % KEY: LINE}, LINE)
        code, said = self.look(self.base, head)
        self.assertEqual((code, len(said)), (1, 5))
        self.assertEqual([row.split("\t")[4] for row in said if "\tfile\t" in row or "\tname\t" in row], ["(withheld)"] * 3)
        self.assert_not_looked(self.look(self.base, KEY), "git cannot read the repository or one of the two commits")
        self.assert_not_looked(self.look(self.base, head, "/none/" + KEY), "the file of own words cannot be read")

    def test_a_key_in_a_long_line_or_a_long_file_is_found(self):
        head = self.commit({PATH: "a" * 15989 + " " + KEY + " " + "b" * 24000 + "\n"})
        code, said = self.look(self.base, head)
        self.assertEqual((code, said[0].split("\t")[1:6]), (1, ["github-pat", "file", head, PATH, "1"]))
        lines = key_lines("long", 8)
        self.secrets += lines
        head = self.commit({"long.txt": "\n".join(["-" * 99] * 1197 + [BEGIN, *lines, END] + ["-" * 99] * 1000) + "\n"})
        code, said = self.look(head + "^", head)
        self.assertEqual({tuple(row.split("\t")[1:6]) for row in said[:-1]}, {("private-key", "file", head, "long.txt", "1198")})
        self.assertEqual(code, 1)

    def test_a_long_private_key_across_pieces_is_found(self):
        wide_lines = [BEGIN, *key_lines("wide", 50), END]
        huge_lines = [BEGIN, *key_lines("huge", 130), END]
        self.secrets += wide_lines[1:51] + huge_lines[1:131]
        pad = ("p" * 99 + "\n") * 850
        for label, files, expected in (
            ("utf16-padded", {"a_pad.txt": pad, "b.bin": ("\n".join(["t" * 99] * 47 + wide_lines + ["t" * 99] * 100) + "\n").encode("utf-16-le")},
             [["private-key", "file", "b.bin", "48"]]),
            ("utf8-padded", {"a_pad.txt": pad, "b.txt": "\n".join(["t" * 99] * 155 + huge_lines + ["t" * 99] * 100) + "\n"},
             [["private-key", "file", "b.txt", "156"]]),
            ("utf16-window-edge", {"b.bin": ("\n".join(["t" * 99] * 255 + wide_lines + ["t" * 99] * 100) + "\n").encode("utf-16-le")},
             [["private-key", "file", "b.bin", "256"]]),
            ("utf16-single-400", {"b.bin": ("\n".join(["t" * 99] * 400 + wide_lines + ["t" * 99] * 100) + "\n").encode("utf-16-le")},
             [["private-key", "file", "b.bin", "401"]]),
            ("utf16-single-1010", {"b.bin": ("\n".join(["t" * 99] * 1010 + wide_lines + ["t" * 99] * 100) + "\n").encode("utf-16-le")},
             [["private-key", "file", "b.bin", "1011"]]),
            ("utf16-single-1064", {"b.bin": ("\n".join(["t" * 99] * 1064 + wide_lines + ["t" * 99] * 100) + "\n").encode("utf-16-le")},
             [["private-key", "file", "b.bin", "1065"]]),
        ):
            with self.subTest(label=label):
                self.git("checkout", "-q", "-B", "main", self.base)
                head = self.commit(files)
                code, said = self.look(self.base, head)
                rows = [[part for index, part in enumerate(row.split("\t")) if index in (1, 2, 4, 5)] for row in said[:-1]]
                self.assertEqual((code, rows), (1, expected))

    def test_a_private_key_at_the_window_limit_is_found(self):
        body = key_lines("limit", 1228)
        body[-1] += "A" * 53
        lines = [BEGIN, *body, END]
        self.secrets += body
        self.assertEqual(len("\n".join(lines) + "\n"), 79927)
        head = self.commit({"limit.txt": "\n".join(lines) + "\n"})
        self.assert_found(self.look(self.base, head), ("private-key", "file", head, "limit.txt", "1", digest("private-key", "limit.txt", *lines)),
                          commits=1, files=1)
        self.git("checkout", "-q", "-B", "main", self.base)
        body[-1] += "A"
        over = [BEGIN, *body, END]
        self.assertEqual(len("\n".join(over) + "\n"), 79928)
        head = self.commit({"over.txt": "\n".join(over) + "\n"})
        self.assert_found(self.look(self.base, head), commits=1, files=1)

    def test_a_private_key_is_found_with_small_pipes(self):
        lines = [BEGIN, *key_lines("pipe", 50), END]
        self.secrets += lines[1:-1]
        head = self.commit({PATH: "\n".join(["t" * 99] * 270 + lines + ["t" * 99] * 480) + "\n"})
        self.use_small_pipes()
        self.assert_found(self.look(self.base, head), ("private-key", "file", head, PATH, "271", digest("private-key", PATH, *lines)),
                          commits=1, files=1)

    def test_a_key_between_other_bytes_is_found(self):
        wide = (LINE + "\n").encode("utf-16-le")
        head = self.commit({".gitattributes": "*.bin -diff\n", "a.bin": b"\x00\x01\xff\n" + wide, "b.bin": b"x\x00" + KEY.encode() + b"\x00y\xff\n"})
        code, said = self.look(self.base, head)
        self.assertEqual([row.split("\t")[1:6] for row in said[:-1]],
                         [["github-pat", "file", head, "a.bin", "2"], ["github-pat", "file", head, "b.bin", "1"]])
        self.assertEqual(code, 1)

    def test_only_the_first_200_finds_are_printed(self):
        head = self.commit({PATH: "".join("x %s y\n" % service_key("number %d" % number) for number in range(201))})
        code, said = self.look(self.base, head)
        self.assertEqual((code, len(said), said[200]), (1, 201, "landscan: 1 commits, 1 changed files, 201 found, 0 known"))
        self.assertEqual([row.split("\t")[5] for row in said[:200]], [str(number) for number in range(1, 201)])

    def test_a_path_is_printed_in_plain_signs(self):
        head = self.commit({"a\tb\n\x1b[1m\u00fc.txt": LINE})
        code, said = self.look(self.base, head)
        self.assertEqual((code, len(said), said[0].split("\t")[4]), (1, 2, "a\\tb\\n\\x1b[1m\\xfc.txt"))


class Known(scankit.Place):
    ROW = "%s\t%s\tan invented key in a note\n" % (PATH, SAID)

    def test_the_change_cannot_bring_its_own_exception(self):
        self.secrets = [KEY]
        known = self.commit({".landscan": self.ROW})
        head = self.commit({PATH: "one\n%s\n" % LINE})
        self.assert_found(self.look(self.base, head), ("github-pat", "file", head, PATH, "2", SAID), commits=2, files=2)
        self.assert_found(self.look(known, head), commits=1, files=1, known=1)

    def test_a_known_place_holds_for_one_file_and_one_line(self):
        other = service_key("second")
        self.secrets = [KEY, other]
        known = self.commit({".landscan": self.ROW})
        head = self.commit({PATH: LINE + "\nx %s y\n" % other, "notes/b.txt": LINE})
        rows = [("github-pat", "file", head, PATH, "2", digest("github-pat", PATH, "x %s y" % other)),
                ("github-pat", "file", head, "notes/b.txt", "1", digest("github-pat", "notes/b.txt", LINE))]
        self.assert_found(self.look(known, head), *rows, commits=1, files=2, known=1)

    def test_a_known_find_in_an_overlap_or_with_null_bytes_is_counted_once(self):
        self.secrets = [KEY]
        long_line = "a" * 10000 + " " + KEY + " " + "b" * 10000
        null_line = (LINE + "\0").encode()
        cases = (
            ("window-overlap", "\n".join(["t" * 99] * 600 + [LINE] + ["t" * 99] * 400) + "\n", LINE),
            ("null-byte", null_line, null_line.decode()),
            ("long-line-overlap", long_line + "\n", long_line),
        )
        for label, content, raw_line in cases:
            with self.subTest(label=label):
                self.git("checkout", "-q", "-B", "main", self.base)
                known = self.commit({".landscan": "%s\t%s\tknown\n" % (PATH, digest("github-pat", PATH, raw_line))})
                head = self.commit({PATH: content})
                self.assert_found(self.look(known, head), commits=1, files=1, known=1)

    def test_a_wrong_file_of_known_places_is_refused(self):
        for text in ("%s\t%s\n" % (PATH, SAID), "%s\t%s\t \n" % (PATH, SAID), "%s\t%s\tshort\n" % (PATH, SAID[1:]), "\t%s\tno path\n" % SAID):
            with self.subTest(text=text):
                old = self.commit({".landscan": text})
                self.assert_not_looked(self.look(old, self.commit({})), "the file of known places has a wrong line")
        row = "%s\t%s\tknown" % (PATH, SAID)
        old = self.commit({".landscan": "\n".join([row] * 1000)})
        self.assert_found(self.look(old, self.commit({})), commits=1, files=0)
        old = self.commit({".landscan": "\n".join([row] * 1001)})
        self.assert_not_looked(self.look(old, self.commit({})), "the file of known places has over 1000 lines")
        (self.tree / ".landscan").unlink()
        (self.tree / ".landscan").symlink_to("README.md")
        old = self.commit({})
        self.assert_not_looked(self.look(old, self.commit({})), "the file of known places is no file")


class Words(scankit.Place):
    def own(self, text):
        path = self.home / "words"
        path.write_text(text)
        return path

    def test_own_words_are_found_in_any_letter_size(self):
        self.secrets = ["mber", "MBER", "змислена", "ЗМИСЛЕНА"]
        head = self.commit({PATH: "one\nat AMBER lane 5\n", "amber lane.txt": "one\n"}, "Work for ИЗМИСЛЕНА")
        rows = [("own-word-3", "message", head, "-", "1", "-"), ("own-word-1", "name", head, "(withheld)", "-", "-"),
                ("own-word-1", "file", head, PATH, "2", "-")]
        self.assert_found(self.look(self.base, head, self.own("Amber Lane\n\nИзмислена\n")), *rows, commits=1, files=2)
        self.assert_found(self.look(self.base, head, self.own("Amber Road\n")), commits=1, files=2)

    def test_own_words_in_files_with_withheld_paths_are_all_counted(self):
        self.secrets = ["mber"]
        head = self.commit({"amber lane/%d.txt" % number: "one\nat amber lane\n" for number in range(10)})
        code, said = self.look(self.base, head, self.own("Amber Lane\n"))
        rows = ["\t".join(("landscan: found", "own-word-1", kind, head, "(withheld)", line, "-")) for kind, line in (("file", "2"), ("name", "-"))]
        self.assertEqual((code, sorted(said[:-1])), (1, sorted(rows * 10)))
        self.assertEqual(said[-1], "landscan: 1 commits, 10 changed files, 20 found, 0 known")

    def test_a_path_that_was_there_before_is_not_new(self):
        other = service_key("second")
        self.secrets = ["mber", "MBER", KEY, other]
        words, names = self.own("Amber Lane\n"), ("notes/amber lane.txt", "notes/%s.txt" % KEY)
        old = self.commit(dict.fromkeys(names, "one\n"))
        head = self.commit(dict.fromkeys(names, "one\ntwo\n"))
        self.assert_found(self.look(old, head, words), commits=1, files=2)
        last = self.commit({names[0]: "one\ntwo\nat AMBER lane\n", names[1]: "one\ntwo\nx %s y\n" % other})
        rows = [("own-word-1", "file", last, "(withheld)", "3", "-"),
                ("github-pat", "file", last, "(withheld)", "3", digest("github-pat", names[1], "x %s y" % other))]
        self.assert_found(self.look(head, last, words), *rows, commits=1, files=2)

    def test_a_wrong_file_of_own_words_is_refused(self):
        head = self.commit({"words": "Amber Lane\n"})
        inside = "the file of own words lies in the repository"
        self.assert_not_looked(self.look(self.base, head, self.tree / "words"), inside)
        for text in ("", "\n\n", "abc\n", "a" * 201):
            with self.subTest(text=text):
                self.assert_not_looked(self.look(self.base, head, self.own(text)),
                                       "the file of own words needs words of 4 to 200 signs, one on each line")
        self.assert_found(self.look(self.base, head, self.own("abcd\n" + "a" * 200)), commits=1, files=1)
        thousand = ["word%d" % number for number in range(1000)]
        self.assert_found(self.look(self.base, head, self.own("\n".join(thousand))), commits=1, files=1)
        for extra in ("\n".join([*thousand, "word1000"]), "\n".join([*thousand, "word1000"]) + "\n"):
            with self.subTest(extra_len=len(extra)):
                self.assert_not_looked(self.look(self.base, head, self.own(extra)), "the file of own words has over 1000 lines")


class Refusing(scankit.Place):
    def test_an_empty_answer_is_not_clean(self):
        head = self.commit({PATH: "one\n"})
        first = '[{"RuleID": "google-access-token", "StartLine": 1, "EndLine": 1}]'
        for script, reason in (("cat > /dev/null", "gitleaks gave no report"), ("cat > /dev/null; echo '[]'", "gitleaks did not read the whole text"),
                               ("cat > /dev/null; echo '%s'; exit 7" % first, "gitleaks did not read the whole text"),
                               ("cat > /dev/null; echo '{}'; exit 7", "gitleaks did not read the whole text"),
                               ("cat > /dev/null; echo '[7]'; exit 7", "gitleaks gave no report")):
            with self.subTest(script=script):
                self.use("#!/bin/sh\n%s\n" % script)
                self.assert_not_looked(self.look(self.base, head), reason)

    def test_the_right_report_with_a_wrong_exit_is_not_clean(self):
        head = self.commit({PATH: "one\n"})
        self.use(scankit.STAND_IN)
        self.assert_found(self.look(self.base, head), commits=1, files=1)
        self.use(scankit.STAND_IN.replace("sys.exit(7 if finds else 0)", "sys.exit(1)"))
        self.assert_not_looked(self.look(self.base, head), "gitleaks did not read the whole text")

    def test_a_look_that_takes_too_long_ends(self):
        head = self.commit({PATH: "one\n"})
        self.use("#!/bin/sh\nexec sleep 30\n")
        self.set_number("SECONDS", 2)
        self.assert_not_looked(self.look(self.base, head), "it took over 2 s")

    def test_only_the_pinned_program_is_used(self):
        head = self.commit({PATH: "one\n"})
        missing = "there is no gitleaks: LANDSCAN_GITLEAKS must name it"
        self.assert_not_looked(self.look(self.base, head, program=self.home / "none"), missing)
        other = self.home / "other"
        other.write_bytes(self.program.read_bytes() + b"\n")
        other.chmod(0o755)
        self.assert_not_looked(self.look(self.base, head, program=other), "this gitleaks is not the pinned one")

    def test_without_anything_to_look_at_it_is_not_clean(self):
        head = self.commit({PATH: "one\n"})
        nothing, unread = "there is nothing between the two commits", "git cannot read the repository or one of the two commits"
        self.assert_not_looked(self.look(head, head), nothing)
        self.assert_not_looked(self.look(head, self.base), nothing)
        self.assert_not_looked(self.look(self.base, "none"), unread)
        self.assert_not_looked(self.look("--all", head), unread)
        self.assert_not_looked(self.look(self.base, head, repository=self.home / "none"), unread)
        self.assert_not_looked(self.look(self.base, head, "one", "two"), "usage: landscan REPO OLD NEW [WORDS]")

    def test_a_repository_with_a_hole_is_refused(self):
        self.commit({PATH: "one\n"})
        head = self.commit({PATH: "two\n"})
        short = self.home / "short"
        self.git("clone", "-q", "--depth", "2", "file://%s" % self.tree, str(short))
        self.assert_not_looked(self.look(head + "^", head, repository=short), "the history is cut short: this is a shallow clone")
        name = self.git("rev-parse", "HEAD:" + PATH)
        (self.tree / ".git/objects" / name[:2] / name[2:]).unlink()
        self.assert_not_looked(self.look(self.base, head), "an object is missing")

    def test_what_is_too_large_is_refused(self):
        self.commit({PATH: "one\n"})
        head = self.commit({PATH: "two\n"})
        self.set_number("COMMITS_MOST", 2)
        self.assert_found(self.look(self.base, head), commits=2, files=2)
        self.set_number("COMMITS_MOST", 1)
        self.assert_not_looked(self.look(self.base, head), "over 1 commits")
        self.assert_found(self.look(head + "^", head), commits=1, files=1)
        for name, reason in (("COMMIT_MOST", "the files of one commit are over 0 MiB"), ("TEXT_MOST", "the change has over 0 MiB to look at"),
                             ("BLOB_MOST", "a file or message is over 0 MiB")):
            with self.subTest(name=name):
                self.set_number(name, 7)
                self.assert_not_looked(self.look(head + "^", head), reason)

    def test_a_fault_of_the_program_is_no_find(self):
        head = self.commit({PATH: "one\n"})
        (self.tools / "gitleaks.version").unlink()
        self.assert_not_looked(self.look(self.base, head), "it broke (FileNotFoundError)")


if __name__ == "__main__":
    unittest.main()
