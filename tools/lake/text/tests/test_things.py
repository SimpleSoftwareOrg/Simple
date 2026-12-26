import contextlib
import io
import json
import os
import pathlib
import re
import shutil
import sqlite3
import sys
import tempfile
import tomllib
import unittest
from unittest import mock

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import textkit

index = textkit.load("index")
search = textkit.load("search")
clean = index.clean
HOUR = 3600 * 1000
MINUTE = 60 * 1000
OLD_TABLES = """
CREATE TABLE about(name TEXT PRIMARY KEY, value);
CREATE TABLE sources(id INTEGER PRIMARY KEY, entry TEXT, name TEXT, project TEXT, path TEXT, inode TEXT, changed INTEGER,
                     place INTEGER, refused INTEGER, UNIQUE(entry, name));
CREATE TABLE places(passage INTEGER PRIMARY KEY, source INTEGER, number INTEGER, origin TEXT, time_ms INTEGER,
                    UNIQUE(source, number));
CREATE VIRTUAL TABLE passages USING fts5(text, tokenize = "unicode61 tokenchars '_'");
INSERT INTO passages(passages, rank) VALUES('secure-delete', 1);
"""


def thing_line(thing_id, project="amber", kind="ticket", title="a title", text="some words",
               author="agent", time_ms=1767323045678, state="open", link=None, replaced_by=None, **more):
    row = {"id": thing_id, "kind": kind, "project": project, "title": title, "author": author, "text": text, **more}
    if time_ms is not None:
        row["time_ms"] = time_ms
    if state is not None:
        row["state"] = state
    if link is not None:
        row["link"] = link
    if replaced_by is not None:
        row["replaced_by"] = replaced_by
    return json.dumps(row) + "\n"


class Home(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name)
        self.place = self.home / "index"
        self.config = self.home / "text.conf"
        self.things = self.home / "things"
        self.things.mkdir()
        self.configure("things HOME/things")
        for owner, name in ((index, "INDEX_MOST"), (index, "commit"), (clean, "RULES"), (clean, "BATCH_MOST")):
            self.addCleanup(setattr, owner, name, getattr(owner, name))

    def stub_clean(self):
        self.addCleanup(setattr, clean, "clean", clean.clean)
        self.addCleanup(setattr, clean, "version", clean.version)
        clean.clean = lambda program, texts: texts
        clean.version = lambda program: b"1"

    def configure(self, *lines):
        gitleaks = textkit.GITLEAKS or "/invented/stub"
        lines = ("# invented", "", "index HOME/index", "gitleaks " + gitleaks, *lines)
        self.config.write_text("".join(line.replace("HOME", str(self.home)) + "\n" for line in lines), encoding="utf-8")

    def put(self, name, content, root=None):
        path = (root or self.things) / name
        path.parent.mkdir(parents=True, exist_ok=True)
        if isinstance(content, bytes):
            path.write_bytes(content)
        else:
            path.write_text(content, encoding="utf-8")
        return path

    def about(self, source, read_ms, folder=None):
        self.put("about.json", json.dumps({"source": source, "read_ms": read_ms}) + "\n", root=folder)

    def run_index(self):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = index.main([str(self.config)])
        self.out, self.err = out.getvalue(), err.getvalue()
        return code

    def good(self):
        self.assertEqual(self.run_index(), index.DONE, self.err)

    def db(self):
        return contextlib.closing(sqlite3.connect(self.place / "text.db"))

    def ask(self, *arguments, now_ms=None):
        out, err = io.TextIOWrapper(io.BytesIO(), encoding="ascii"), io.StringIO()
        env = mock.patch.dict(os.environ, TEXT_INDEX=str(self.place))
        clock = mock.patch.object(search.time, "time_ns", lambda: now_ms * 1000000) if now_ms is not None else contextlib.nullcontext()
        with env, clock, contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = search.main(list(arguments))
        self.bytes, self.serr = out.buffer.getvalue(), err.getvalue()
        self.lines = self.bytes.decode("utf-8").splitlines()
        return code

    def stored(self, word):
        needle = word.encode("utf-8").lower()
        return any(needle in path.read_bytes().lower() for path in self.place.iterdir() if path.is_file())

    def passage_ids(self):
        with self.db() as database:
            return {row[0] for row in database.execute("SELECT passage FROM places")}

    def hits(self, words):
        with self.db() as database:
            return database.execute("SELECT count(*) FROM passages WHERE passages MATCH ?", (words,)).fetchone()[0]


class Cleaned(Home):
    def setUp(self):
        textkit.need_gitleaks()
        super().setUp()

    def test_no_secret_in_title_link_or_text_is_in_the_database(self):
        key = textkit.service_key("thing-key")
        mail = "invented.person@mail.example"
        bank = "BG11 ABCD 1234 5678 9012 34"
        secrets = [
            ("service-key", key, "secretkey"),
            ("mail", mail, "invented.person"),
            ("bank", bank, "BG11 ABCD"),
        ]
        lines = []
        for idx, (label, secret, needle) in enumerate(secrets):
            lines.append(thing_line(
                "amber-t-%d" % idx, title="titlebefore%d %s" % (idx, secret),
                text="titlebody%d" % idx, link="https://example.invalid/item/%d" % idx))
            lines.append(thing_line(
                "amber-l-%d" % idx, title="linktitle%d" % idx,
                text="linkbody%d" % idx, link="https://example.invalid/" + secret.replace(" ", "-")))
            lines.append(thing_line(
                "amber-p-%d" % idx, title="pathtitle%d" % idx,
                text="pathbody%d" % idx, link="/invented/my notes/%s/one.md:7" % secret))
            lines.append(thing_line(
                "amber-b-%d" % idx, title="bodytitle%d" % idx,
                text="bodybefore%d\n%s\nbodyafter%d" % (idx, secret, idx),
                link="https://example.invalid/body/%d" % idx))
        lines.append(thing_line(
            "amber-pem", title="pemtitle",
            text="pembefore\n" + "\n".join([textkit.BEGIN, *textkit.KEY, textkit.END]) + "\npemafter"))
        lines.append(thing_line(
            "amber-link-mail", title="mailinktitle", text="mailinkbody",
            link="https://example.invalid/" + mail))
        self.put("one.things.jsonl", "".join(lines))
        self.good()
        for value in (key, mail, "invented.person", bank, "BG11 ABCD", "BG11ABCD", "BG11-ABCD", *textkit.KEY):
            self.assertFalse(self.stored(value), value)
        for idx in range(len(secrets)):
            self.assertEqual(self.hits("titlebody%d" % idx), 1)
            self.assertEqual(self.hits("linkbody%d" % idx), 1)
            self.assertEqual(self.hits("bodybefore%d" % idx), 1)
            self.assertEqual(self.hits("bodyafter%d" % idx), 1)
        self.assertEqual(self.hits("pembefore"), 1)
        self.assertEqual(self.hits("pemafter"), 1)
        with self.db() as database:
            row = database.execute("SELECT title, link FROM things WHERE id = 'amber-link-mail'").fetchone()
            for idx in range(len(secrets)):
                link_val = database.execute("SELECT link FROM things WHERE id = ?", ("amber-l-%d" % idx,)).fetchone()[0]
                self.assertTrue(link_val.startswith("[removed: "), (idx, link_val))
                path_val = database.execute("SELECT link FROM things WHERE id = ?", ("amber-p-%d" % idx,)).fetchone()[0]
                self.assertTrue(path_val.startswith("[removed: "), (idx, path_val))
        self.assertEqual(row, ("mailinktitle", "[removed: mail-address]"))

    def test_two_adjacent_fields_with_the_same_rule_do_not_shift(self):
        self.put("one.things.jsonl", thing_line(
            "amber-1", title="ask invented.person@mail.example",
            link="https://example.invalid/other.person@mail.example",
            text="uniquebodyword stays whole"))
        self.good()
        self.assertFalse(self.stored("invented.person"))
        self.assertFalse(self.stored("other.person"))
        with self.db() as database:
            title, link = database.execute("SELECT title, link FROM things WHERE id = 'amber-1'").fetchone()
        self.assertEqual((title, link), ("[removed: mail-address]", "[removed: mail-address]"))
        self.assertEqual(self.hits("uniquebodyword"), 1)

    def test_private_key_without_end_does_not_span_between_things(self):
        first, second = clean.clean(textkit.GITLEAKS, [textkit.BEGIN.encode("ascii"), b"supercalifragilistic"])
        self.assertEqual((first, second), (b"[removed: private-key]", b"supercalifragilistic"))
        self.put("one.things.jsonl",
                 thing_line("t0", title="note " + textkit.BEGIN, text="mention " + textkit.BEGIN) +
                 thing_line("t1", title="supercalifragilistic", text="supercalifragilistic"))
        self.good()
        with self.db() as database:
            rows = database.execute("SELECT id, title FROM things ORDER BY id").fetchall()
            passages = database.execute("SELECT text FROM passages ORDER BY rowid").fetchall()
        self.assertEqual(rows, [("t0", "[removed: private-key]"), ("t1", "supercalifragilistic")])
        self.assertEqual(passages, [("[removed: private-key]\n[removed: private-key]",), ("supercalifragilistic\nsupercalifragilistic",)])

    def test_literal_wall_char_does_not_hide_private_key_body(self):
        short_key = textkit.key_lines("wallleak", 2)
        with_end = "\n".join([textkit.BEGIN, "some note", "\ue000", *short_key, textkit.END])
        no_end = "\n".join([textkit.BEGIN, "Proc-Type: 4,ENCRYPTED", "\ue000", *short_key])
        inline_wall = "before " + textkit.BEGIN + " a\ue000b " + textkit.END + " after"
        plain = "keep\ue000literal"
        cleaned = [part.decode("utf-8") for part in clean.clean(
            textkit.GITLEAKS, [item.encode("utf-8") for item in (with_end, no_end, inline_wall, plain)])]
        for line in short_key:
            self.assertNotIn(line, cleaned[0])
            self.assertNotIn(line, cleaned[1])
        self.assertEqual(cleaned[0], "[removed: private-key]")
        self.assertEqual(cleaned[1], "[removed: private-key]")
        self.assertEqual(cleaned[2], "[removed: private-key]")
        self.assertEqual(cleaned[3], plain)
        self.put("wall.things.jsonl", thing_line("amber-wall", title="wall title", text="beforewall\n" + with_end + "\nafterwall"))
        self.good()
        for line in short_key:
            self.assertFalse(self.stored(line), line)
        self.assertEqual(self.hits("beforewall"), 1)
        self.assertEqual(self.hits("afterwall"), 1)

    def test_about_json_path_is_cleaned_before_storage(self):
        mail = "invented.person@mail.example"
        bank = "BG11ABCD12345678901234"
        key = textkit.service_key("feedpath")
        self.about("feed-mail", 1000, folder=self.things / mail)
        self.about("feed-bank", 2000, folder=self.things / bank)
        self.about("feed-key", 3000, folder=self.things / key)
        self.good()
        for value in (mail, "invented.person", bank, key):
            self.assertFalse(self.stored(value), value)
        with self.db() as database:
            rows = database.execute("SELECT name, path FROM feeds ORDER BY name").fetchall()
        self.assertEqual(len(rows), 3)
        for name, path in rows:
            self.assertTrue(path.startswith("[removed: "), (name, path))


class Taken(Home):
    def setUp(self):
        super().setUp()
        self.stub_clean()

    def test_every_kind_is_searchable_with_from_and_shows_title_instead_of_path(self):
        kinds = ("ticket", "review", "commit", "decision", "document", "note", "message")
        lines = [
            thing_line("amber-%s" % kind, kind=kind, title="Title for %s item" % kind, text="beaconword of %s" % kind)
            for kind in kinds
        ]
        self.put("records/all.things.jsonl", "".join(lines))
        self.good()
        for kind in kinds:
            with self.subTest(kind):
                self.assertEqual(self.ask("beaconword", "--from", kind), search.FOUND, self.serr)
                headers = [line for line in self.lines if line.startswith("2026-01-02 amber %s " % kind)]
                self.assertEqual(headers, ["2026-01-02 amber %s Title for %s item" % (kind, kind)])
                self.assertNotIn("all.things.jsonl", "\n".join(self.lines))
        self.assertEqual(self.ask("beaconword", "--from", "idea"), search.USAGE)

    def test_later_line_with_same_id_in_same_folder_replaces_earlier_one(self):
        self.put("a.things.jsonl",
                 thing_line("amber-1", title="first title", text="firstword") +
                 thing_line("amber-1", title="second title", text="secondword"))
        self.put("b.things.jsonl", thing_line("amber-1", title="third title", text="thirdword"))
        self.good()
        self.assertFalse(self.stored("firstword"))
        self.assertFalse(self.stored("secondword"))
        self.assertEqual(self.hits("thirdword"), 1)
        with self.db() as database:
            rows = database.execute("SELECT id, title FROM things").fetchall()
        self.assertEqual(rows, [("amber-1", "third title")])

    def test_optional_fields_and_table_columns_are_stored(self):
        self.put("one.things.jsonl",
                 thing_line("amber-full", state="replaced", link="https://example.invalid/1",
                            replaced_by="amber-2", author="owner", time_ms=1767323045678, text="fullword") +
                 thing_line("amber-min", state=None, link=None, replaced_by=None,
                            author="outside", time_ms=None, text="minword"))
        self.about("tickets-amber", 1767323045000)
        self.good()
        with self.db() as database:
            rows = database.execute(
                "SELECT project, id, title, state, link, replaced_by, author, length(digest) FROM things ORDER BY id"
            ).fetchall()
            feeds = database.execute("SELECT path, name, read_ms FROM feeds").fetchall()
        self.assertEqual(rows, [
            ("amber", "amber-full", "a title", "replaced", "https://example.invalid/1", "amber-2", "owner", 64),
            ("amber", "amber-min", "a title", "", "", "", "outside", 64),
        ])
        self.assertEqual(feeds, [("about.json", "tickets-amber", 1767323045000)])

    def test_limits_at_the_exact_border_are_accepted(self):
        lines = [
            thing_line("a" * 128, project="P" * 64, title="t" * 200, state="a" * 16,
                       link="https://x.invalid/" + "b" * (300 - len("https://x.invalid/")),
                       replaced_by="r" * 128, time_ms=0, text="x" * (1024 * 1024)),
            thing_line("amber-utf8", title="\u00e9" * 100, time_ms=253402300799999, text=""),
        ]
        self.put("border.things.jsonl", "".join(lines))
        self.good()
        self.assertIn("2 things; 0 things refused", self.out)
        self.assertEqual(self.ask("\u00e9" * 100), search.FOUND)

    def test_links_dot_folders_and_other_files_are_left_out(self):
        outside = self.home / "outside"
        outside.mkdir()
        self.put("far.things.jsonl", thing_line("amber-far", text="farword"), root=outside)
        self.put("about.json", json.dumps({"source": "far", "read_ms": 1}) + "\n", root=outside)
        (self.things / "link.things.jsonl").symlink_to(outside / "far.things.jsonl")
        (self.things / "linked").symlink_to(outside)
        (self.things / "about.json").symlink_to(outside / "about.json")
        self.put(".hidden/one.things.jsonl", thing_line("amber-hid", text="hiddenword"))
        self.put(".hidden/about.json", json.dumps({"source": "hid", "read_ms": 1}) + "\n")
        self.put("one.jsonl", thing_line("amber-other", text="otherword"))
        self.put("sub/TWO.THINGS.JSONL", thing_line("amber-good", text="goodword"))
        self.put("sub/about.json", json.dumps({"source": "sub-src", "read_ms": 1000}) + "\n")
        self.good()
        self.assertEqual(self.hits("goodword"), 1)
        for absent in ("farword", "hiddenword", "otherword"):
            self.assertFalse(self.stored(absent), absent)
        with self.db() as database:
            feeds = database.execute("SELECT name FROM feeds").fetchall()
        self.assertEqual(feeds, [("sub-src",)])

    def test_title_link_and_text_are_cleaned_separately(self):
        seen = []

        def fake_clean(program, texts):
            seen.append(list(texts))
            return [b"[removed: mail-address]" if b"@" in part else part for part in texts]

        clean.clean = fake_clean
        self.put("one.things.jsonl", thing_line(
            "amber-sep", title="ask one@example.invalid",
            link="https://example.invalid/two@example.invalid",
            text="bodyword stays untouched"))
        self.good()
        self.assertEqual(seen, [
            [b"ask one@example.invalid"],
            [b"https://example.invalid/two@example.invalid"],
            [b"bodyword stays untouched"],
        ])
        with self.db() as database:
            row = database.execute("SELECT title, link FROM things WHERE id = 'amber-sep'").fetchone()
        self.assertEqual(row, ("[removed: mail-address]", "[removed: mail-address]"))
        self.assertEqual(self.hits("bodyword"), 1)

        toml = tomllib.loads(clean.RULES.read_text(encoding="utf-8"))
        rule = next(item["regex"] for item in toml["rules"] if item["id"] == "curl-auth-user").replace(r"\z", r"\Z")

        def curl_clean(program, texts):
            sent, places = clean.spread([text.split(b"\n") for text in texts])
            blob = b"\n".join(sent).decode("utf-8")
            removed = [set() for _ in texts]
            for match in re.finditer(rule, blob):
                start = blob[:match.start()].count("\n") + 1
                end = blob[:match.end()].count("\n") + 1
                for item in filter(None, places[start - 1:end]):
                    removed[item[0]].add(item[1])
            return [b"\n".join(b"[removed: curl-auth-user]" if pos in gone else line
                               for pos, line in enumerate(text.split(b"\n")))
                    for text, gone in zip(texts, removed)]

        clean.clean = curl_clean
        self.put("curl1.things.jsonl", thing_line(
            "amber-curl-fields", title="run curl",
            link="https://example.invalid",
            text="-u alice:secretpassword"))
        self.good()
        with self.db() as database:
            row = database.execute("SELECT title, link FROM things WHERE id = 'amber-curl-fields'").fetchone()
        self.assertEqual(row, ("run curl", "https://example.invalid"))
        self.assertEqual(self.hits("secretpassword"), 1)

        self.put("curl2.things.jsonl",
                 thing_line("amber-curl-a", title="first", link="https://example.invalid/1", text="see curl") +
                 thing_line("amber-curl-b", title="-u alice:otherpassword", link="https://example.invalid/2", text="second"))
        self.good()
        with self.db() as database:
            row = database.execute("SELECT title, link FROM things WHERE id = 'amber-curl-b'").fetchone()
        self.assertEqual(row, ("-u alice:otherpassword", "https://example.invalid/2"))
        self.assertEqual(self.hits("second"), 1)

    def test_places_number_counts_from_one_per_thing(self):
        long_text = "\n".join(["line%d " % number + ("w" * 1500) for number in range(2)])
        self.put("two.things.jsonl",
                 thing_line("amber-p1", title="one", text=long_text) +
                 thing_line("amber-p2", title="two", text=long_text))
        self.good()
        with self.db() as database:
            rows = database.execute("SELECT source, number FROM places ORDER BY source, number").fetchall()
        self.assertEqual(rows, [(1, 1), (1, 2), (2, 1), (2, 2)])

    def test_mixed_file_and_thing_counts_are_separate(self):
        notes = self.home / "notes"
        notes.mkdir()
        self.put("one.md", "document word", root=notes)
        self.put("one.things.jsonl", "".join(thing_line("amber-%d" % number, text="thingword%d" % number) for number in range(3)))
        self.configure("documents birch HOME/notes", "things HOME/things")
        self.good()
        self.assertIn("1 passages of 1 files; 0 messages or documents refused: too long or damaged", self.out)
        self.assertIn("3 things; 0 things refused: wrong form or duplicate folder", self.out)
        (notes / "one.md").unlink()
        self.good()
        self.assertIn("0 passages of 0 files; 0 messages or documents refused: too long or damaged", self.out)
        self.assertIn("3 things; 0 things refused: wrong form or duplicate folder", self.out)


class Incremental(Home):
    def setUp(self):
        super().setUp()
        self.stub_clean()

    def test_one_changed_thing_of_a_thousand_writes_one(self):
        lines = [thing_line("amber-%04d" % number, title="item %d" % number, text="bodyword%d" % number)
                 for number in range(1000)]
        self.put("many.things.jsonl", "".join(lines))
        self.good()
        before = self.passage_ids()
        self.assertEqual(len(before), 1000)

        cleaned = []
        clean.clean = lambda program, texts: cleaned.extend(texts) or texts
        self.good()
        self.assertEqual(cleaned, [])
        self.assertEqual(self.passage_ids(), before)

        lines[500] = thing_line("amber-0500", title="item 500", text="updatedword500")
        self.put("many.things.jsonl", "".join(lines))
        self.good()
        after = self.passage_ids()
        added = after - before
        removed = before - after
        self.assertEqual(len(added), 1, added)
        self.assertEqual(len(removed), 1, removed)
        self.assertEqual(len(before & after), 999)
        self.assertLessEqual(len(cleaned), 3)
        self.assertFalse(self.stored("bodyword500"))
        self.assertEqual(self.hits("updatedword500"), 1)

    def test_a_thing_that_is_gone_leaves_no_word(self):
        words = ["gonethingword%d" % number for number in range(500)]
        self.put("one.things.jsonl",
                 thing_line("amber-gone", title="gone title", text=" ".join(words)) +
                 thing_line("amber-kept", title="kept title", text="keptword"))
        self.good()
        self.assertTrue(self.stored(words[7]))
        self.put("one.things.jsonl", thing_line("amber-kept", title="kept title", text="keptword"))
        self.good()
        self.assertEqual([word for word in words if self.stored(word)], [])
        self.assertFalse(self.stored("gonethingwor"))
        self.assertEqual(self.hits("keptword"), 1)
        with self.db() as database:
            self.assertEqual(database.execute("SELECT id FROM things").fetchall(), [("amber-kept",)])

    def test_thing_state_change_updates_row(self):
        self.put("one.things.jsonl", thing_line("amber-1", state="open", text="stateword"))
        self.good()
        self.put("one.things.jsonl", thing_line("amber-1", state="closed", text="stateword"))
        self.good()
        with self.db() as database:
            self.assertEqual(database.execute("SELECT state FROM things WHERE id = 'amber-1'").fetchall(), [("closed",)])

    def test_unreadable_things_folder_keeps_its_things_and_feeds(self):
        one, two = self.home / "one", self.home / "two"
        one.mkdir()
        two.mkdir()
        self.put("one.things.jsonl", thing_line("amber-1", text="stayword"), root=one)
        self.about("tickets-amber", 1767323045000, folder=one)
        self.configure("things HOME/one", "things HOME/two")
        self.good()
        one.rename(self.home / "moved")
        self.put("two.things.jsonl", thing_line("amber-1", text="stealword"), root=two)
        self.assertEqual(self.run_index(), index.SOURCE)
        self.assertIn("1 things; 1 things refused", self.out)
        self.assertEqual(self.hits("stayword"), 1)
        self.assertFalse(self.stored("stealword"))
        with self.db() as database:
            self.assertEqual(database.execute("SELECT name FROM feeds").fetchall(), [("tickets-amber",)])

    def test_unreadable_things_file_keeps_folder_things_and_feeds(self):
        one, two = self.home / "one", self.home / "two"
        one.mkdir()
        two.mkdir()
        self.put("good.things.jsonl", thing_line("amber-1", text="stayfileword"), root=one)
        bad_file = self.put("bad.things.jsonl", thing_line("amber-2", text="otherword"), root=one)
        self.about("tickets-one", 1767323045000, folder=one)
        self.configure("things HOME/one", "things HOME/two")
        self.good()
        self.put("two.things.jsonl", thing_line("amber-1", text="stealfileword"), root=two)
        real_open = index.os.open

        def refuse_one(path, flags, *args):
            if path == str(bad_file):
                raise PermissionError("denied")
            return real_open(path, flags, *args)

        with mock.patch.object(index.os, "open", side_effect=refuse_one):
            self.assertEqual(self.run_index(), index.SOURCE)
        self.assertIn("2 things; 1 things refused", self.out)
        self.assertEqual(self.hits("stayfileword"), 1)
        self.assertEqual(self.hits("otherword"), 1)
        self.assertFalse(self.stored("stealfileword"))
        with self.db() as database:
            self.assertEqual(database.execute("SELECT name FROM feeds").fetchall(), [("tickets-one",)])

    def test_removed_things_config_drops_its_things_and_feeds(self):
        self.put("one.things.jsonl", thing_line("amber-1", text="dropword"))
        self.about("tickets-amber", 1767323045000)
        self.good()
        self.configure()
        self.good()
        self.assertFalse(self.stored("dropword"))
        with self.db() as database:
            self.assertEqual(database.execute("SELECT count(*) FROM things").fetchone()[0], 0)
            self.assertEqual(database.execute("SELECT count(*) FROM feeds").fetchone()[0], 0)

    def test_unreadable_about_json_keeps_feed_and_updates_things(self):
        self.put("one.things.jsonl", thing_line("amber-1", text="oldthingword"))
        about_path = self.put("about.json", json.dumps({"source": "src-one", "read_ms": 1000}) + "\n")
        self.good()
        self.put("one.things.jsonl", thing_line("amber-1", text="newthingword"))
        real_open = index.os.open

        def refuse_about(path, flags, *args):
            if path == str(about_path):
                raise PermissionError("denied")
            return real_open(path, flags, *args)

        with mock.patch.object(index.os, "open", side_effect=refuse_about):
            self.assertEqual(self.run_index(), index.SOURCE)
        self.assertEqual(self.hits("oldthingword"), 0)
        self.assertEqual(self.hits("newthingword"), 1)
        with self.db() as database:
            self.assertEqual(database.execute("SELECT name, read_ms FROM feeds").fetchall(), [("src-one", 1000)])

    def test_feed_paths_are_cleaned_and_keyed_by_digest(self):
        seen = []

        def fake_clean(program, texts):
            seen.extend(texts)
            return [b"[removed: mail-address]" if b"@" in part else part for part in texts]

        clean.clean = fake_clean
        first_dir = self.things / "first@mail.example" / "line\npart"
        second_dir = self.things / "second@mail.example"
        self.about("src-first", 1000, folder=first_dir)
        self.about("src-second", 2000, folder=second_dir)
        self.good()
        self.assertIn(b"first@mail.example/line?part/about.json", seen)
        self.assertIn(b"second@mail.example/about.json", seen)
        self.assertFalse(self.stored("first@mail.example"))
        self.assertFalse(self.stored("second@mail.example"))
        with self.db() as database:
            rows = database.execute("SELECT name, path, id FROM feeds ORDER BY name").fetchall()
        self.assertEqual([(name, path) for name, path, _ in rows], [
            ("src-first", "[removed: mail-address]"),
            ("src-second", "[removed: mail-address]"),
        ])
        self.assertNotEqual(rows[0][2], rows[1][2])
        self.assertEqual(rows[0][2], index.digest("first@mail.example/line\npart/about.json"))
        self.assertEqual(rows[1][2], index.digest("second@mail.example/about.json"))

        (first_dir / "about.json").write_text("{broken", encoding="utf-8")
        self.assertEqual(self.run_index(), index.SOURCE)
        with self.db() as database:
            self.assertEqual(database.execute("SELECT name, read_ms FROM feeds ORDER BY name").fetchall(),
                             [("src-first", 1000), ("src-second", 2000)])

        (first_dir / "about.json").unlink()
        self.good()
        with self.db() as database:
            self.assertEqual(database.execute("SELECT name, read_ms FROM feeds ORDER BY name").fetchall(),
                             [("src-second", 2000)])

        self.put("one.things.jsonl", thing_line("amber-fail", text="failfeedword"))
        self.about("src-second", 9999, folder=second_dir)
        clean.clean = mock.Mock(side_effect=clean.Unclean("incomplete report"))
        self.assertEqual(self.run_index(), index.CLEANER)
        self.assertFalse(self.stored("failfeedword"))
        with self.db() as database:
            self.assertEqual(database.execute("SELECT name, read_ms FROM feeds ORDER BY name").fetchall(),
                             [("src-second", 2000)])

    def test_earlier_folder_cannot_replace_existing_thing_from_later_folder(self):
        one, two = self.home / "one", self.home / "two"
        one.mkdir()
        two.mkdir()
        self.put("two.things.jsonl", thing_line("amber-1", title="from two", text="fromtwoword"), root=two)
        self.configure("things HOME/two")
        self.good()
        self.put("one.things.jsonl", thing_line("amber-1", title="from one", text="fromoneword"), root=one)
        self.configure("things HOME/one", "things HOME/two")
        self.good()
        self.assertIn("1 things; 1 things refused", self.out)
        self.assertEqual(self.hits("fromtwoword"), 1)
        self.assertEqual(self.hits("fromoneword"), 0)
        with self.db() as database:
            self.assertEqual(database.execute("SELECT project, id, title FROM things").fetchall(),
                             [("amber", "amber-1", "from two")])

    def test_gone_thing_stays_when_cleaner_fails(self):
        self.put("one.things.jsonl",
                 thing_line("amber-1", text="gonevictimword") + thing_line("amber-2", text="oldsecondword"))
        self.good()
        self.put("one.things.jsonl", thing_line("amber-2", text="newsecondword"))
        clean.clean = mock.Mock(side_effect=clean.Unclean("incomplete report"))
        self.assertEqual(self.run_index(), index.CLEANER)
        self.assertEqual(self.hits("gonevictimword"), 1)
        self.assertEqual(self.hits("oldsecondword"), 1)
        self.assertEqual(self.hits("newsecondword"), 0)

    def test_cross_folder_handoff_is_atomic_when_cleaner_fails(self):
        one, two = self.home / "one", self.home / "two"
        one.mkdir()
        two.mkdir()
        self.put("a.things.jsonl", thing_line("amber-1", title="from one", text="oldownerword"), root=one)
        self.configure("things HOME/one", "things HOME/two")
        self.good()
        self.put("a.things.jsonl", "", root=one)
        self.put("b.things.jsonl", thing_line("amber-1", title="from two", text="newownerword"), root=two)
        real_clean = clean.clean
        clean.clean = mock.Mock(side_effect=clean.Unclean("incomplete report"))
        self.assertEqual(self.run_index(), index.CLEANER)
        self.assertEqual(self.hits("oldownerword"), 1)
        self.assertEqual(self.hits("newownerword"), 0)
        clean.clean = real_clean
        self.good()
        self.assertIn("1 things; 0 things refused", self.out)
        self.assertEqual(self.hits("oldownerword"), 0)
        self.assertEqual(self.hits("newownerword"), 1)
        with self.db() as database:
            self.assertEqual(database.execute("SELECT title FROM things WHERE id = 'amber-1'").fetchall(), [("from two",)])

    def test_duplicate_lines_for_existing_other_folder_id_are_all_counted(self):
        one, two = self.home / "one", self.home / "two"
        one.mkdir()
        two.mkdir()
        self.put("two.things.jsonl", thing_line("amber-1", title="from two", text="fromtwoword"), root=two)
        self.configure("things HOME/two")
        self.good()
        self.put("one.things.jsonl",
                 thing_line("amber-1", title="steal one", text="stealoneword") +
                 thing_line("amber-1", title="steal two", text="stealtwoword"), root=one)
        self.configure("things HOME/one", "things HOME/two")
        self.good()
        self.assertIn("1 things; 2 things refused", self.out)
        self.assertEqual(self.hits("fromtwoword"), 1)
        self.assertEqual(self.hits("stealoneword"), 0)
        self.assertEqual(self.hits("stealtwoword"), 0)


class Refused(Home):
    def setUp(self):
        super().setUp()
        self.stub_clean()

    def test_twelve_bad_lines_are_counted_and_good_lines_behind_each_are_found(self):
        bad_lines = [
            json.dumps({"kind": "ticket", "project": "amber", "title": "t", "author": "agent", "text": "bad"}).encode(),
            b'{"id":"b2","kind":"ticket","project":"amber","title":"one","title":"two","author":"agent","text":"bad"}',
            thing_line("b3", text="x" * (1024 * 1024 + 1)).encode(),
            b'{"id": "half"',
            thing_line("b5", kind="idea").encode(),
            thing_line("b6", project="bad/project").encode(),
            thing_line("b7", title="line1\nline2").encode(),
            thing_line("b8", title="\u00e9" * 101).encode(),
            thing_line("b9", time_ms=1.5).encode(),
            thing_line("b10", state="very open").encode(),
            thing_line("b11", link="https://x.invalid/" + "a" * 300).encode(),
            thing_line("b12", author="me").encode(),
            thing_line("b" * 129).encode(),
            thing_line("b14", text="zero\x00byte").encode(),
            b'{"id":"b15","kind":"ticket","project":"amber","title":"t","author":"agent","text":"\xff"}',
            b"[]",
        ]
        self.assertGreaterEqual(len(bad_lines), 12)
        raw = bytearray()
        for number, bad in enumerate(bad_lines):
            raw += bad.rstrip(b"\n") + b"\n"
            raw += thing_line("good-%d" % number, text="goodafter%d" % number).encode()
        raw += b'{"id": "eof-half"'
        self.put("mixed.things.jsonl", bytes(raw))
        self.good()
        expected_refused = len(bad_lines) + 1
        self.assertIn("%d things; %d things refused" % (len(bad_lines), expected_refused), self.out)
        for number in range(len(bad_lines)):
            self.assertEqual(self.hits("goodafter%d" % number), 1, number)

    def test_the_same_id_in_two_folders_is_refused_the_second_time(self):
        one, two = self.home / "one", self.home / "two"
        one.mkdir()
        two.mkdir()
        self.put("a.things.jsonl", thing_line("amber-1", title="from one", text="firstfolderword"), root=one)
        self.put("b.things.jsonl", thing_line("amber-1", title="from two", text="secondfolderword"), root=two)
        self.configure("things HOME/one", "things HOME/two")
        self.good()
        self.assertIn("1 things; 1 things refused", self.out)
        self.assertEqual(self.hits("firstfolderword"), 1)
        self.assertFalse(self.stored("secondfolderword"))
        with self.db() as database:
            self.assertEqual(database.execute("SELECT title FROM things WHERE id = 'amber-1'").fetchall(), [("from one",)])

        self.put("a.things.jsonl", "", root=one)
        self.good()
        self.assertIn("1 things; 0 things refused", self.out)
        self.assertEqual(self.hits("secondfolderword"), 1)
        self.assertFalse(self.stored("firstfolderword"))

    def test_wrong_things_config_line_stops_with_line_number(self):
        self.configure("things")
        self.assertEqual(self.run_index(), index.CONFIG)
        self.assertIn("line 5", self.err)
        self.configure("things HOME/things", "things HOME/things/")
        self.assertEqual(self.run_index(), index.CONFIG)
        self.assertIn("line 6", self.err)
        self.assertFalse(self.place.exists())

    def test_damaged_about_json_keeps_old_index_and_marks_source_error(self):
        self.put("one.things.jsonl", thing_line("amber-1", text="okword"))
        self.about("tickets-amber", 1767323045000)
        self.good()
        for bad in ("{broken", '{"source": "tickets-amber"}', '{"source": "tickets-amber", "read_ms": true}',
                    '{"source": "", "read_ms": 100}'):
            self.put("about.json", bad)
            self.assertEqual(self.run_index(), index.SOURCE)
            self.assertIn("about.json", self.err)
            with self.db() as database:
                self.assertEqual(database.execute("SELECT name, read_ms FROM feeds").fetchall(),
                                 [("tickets-amber", 1767323045000)])

    def test_failed_batch_does_not_update_feeds(self):
        self.put("one.things.jsonl", thing_line("amber-1", text="firstword"))
        self.about("tickets-amber", 1000)
        self.good()
        self.put("one.things.jsonl", thing_line("amber-2", text="secondword"))
        self.about("tickets-amber", 9999999999999)
        clean.clean = mock.Mock(side_effect=clean.Unclean("incomplete report"))
        self.assertEqual(self.run_index(), index.CLEANER)
        with self.db() as database:
            self.assertEqual(database.execute("SELECT name, read_ms FROM feeds").fetchall(), [("tickets-amber", 1000)])

    def test_empty_link_is_refused_while_empty_title_and_text_are_accepted(self):
        self.put("empty.things.jsonl",
                 thing_line("bad-link", link="", text="badlinkword") +
                 thing_line("ok-empty", title="", link=None, text=""))
        self.good()
        self.assertIn("1 things; 1 things refused", self.out)
        self.assertEqual(self.hits("badlinkword"), 0)
        with self.db() as database:
            self.assertEqual(database.execute("SELECT id, title, link FROM things").fetchall(), [("ok-empty", "", "")])

    def test_surrogates_and_escaped_nul_are_refused_in_things_and_about(self):
        bad_lines = [
            b'{"id":"s1","kind":"ticket","project":"amber","title":"t","author":"agent","text":"sw1","extra":"\\ud800"}\n',
            b'{"id":"s2","kind":"ticket","project":"amber","title":"t","author":"agent","text":"sw2","extra":["\\udc00"]}\n',
            b'{"id":"s3","kind":"ticket","project":"amber","title":"t","author":"agent","text":"sw3","\\ud800":"v"}\n',
            b'{"id":"n1","kind":"ticket","project":"amber","title":"t","author":"agent","text":"nw1","extra":"a\\u0000b"}\n',
            b'{"id":"n2","kind":"ticket","project":"amber","title":"t","author":"agent","text":"nw2","extra":{"k\\u0000":1}}\n',
        ]
        good = thing_line("ok-json", text="okjsonword").encode("utf-8")
        self.put("strict.things.jsonl", b"".join(bad_lines) + good)
        self.about("strict-src", 1000)
        self.good()
        self.assertIn("1 things; 5 things refused", self.out)
        self.assertEqual(self.hits("okjsonword"), 1)
        for absent in ("sw1", "sw2", "sw3", "nw1", "nw2"):
            self.assertEqual(self.hits(absent), 0)
        for bad in (b'{"source":"a","read_ms":2000,"extra":"\\ud800"}\n',
                    b'{"source":"a","read_ms":2000,"extra":["\\u0000"]}\n',
                    b'{"source":"a","read_ms":2000,"\\udc00":1}\n',
                    b'{"source":"a","read_ms":2000,"k":"\\xff"}\n',
                    b'{"source":"a\xff","read_ms":2000}\n'):
            self.put("about.json", bad)
            self.assertEqual(self.run_index(), index.SOURCE)
            with self.db() as database:
                self.assertEqual(database.execute("SELECT name, read_ms FROM feeds").fetchall(), [("strict-src", 1000)])

    def test_line_signs_are_refused_and_other_c1_signs_taken_in_title_link_and_about_source(self):
        bad_signs = [*map(chr, range(0x20)), "\x7f", "\x85", "\u2028", "\u2029"]
        good_signs = [chr(code) for code in range(0x80, 0xa0) if code != 0x85]
        lines = []
        for kind, signs in (("bad", bad_signs), ("good", good_signs)):
            for idx, sign in enumerate(signs):
                lines.append(thing_line("%s-title-%d" % (kind, idx), title="t%sred" % sign, text="%stitleword%d" % (kind, idx)))
                lines.append(thing_line("%s-link-%d" % (kind, idx), link="/a%sb:1" % sign, text="%slinkword%d" % (kind, idx)))
        lines.append(thing_line("good-text", title="plain title", text="textword\x85\u2028end"))
        self.put("signs.things.jsonl", "".join(lines))
        self.about("src-good", 1000)
        self.good()
        self.assertIn("%d things; %d things refused" % (2 * len(good_signs) + 1, 2 * len(bad_signs)), self.out)
        self.assertEqual(self.hits("textword"), 1)
        for field in ("title", "link"):
            self.assertEqual([self.hits("bad%sword%d" % (field, idx)) for idx in range(len(bad_signs))], [0] * len(bad_signs))
            self.assertEqual([self.hits("good%sword%d" % (field, idx)) for idx in range(len(good_signs))], [1] * len(good_signs))
        for sign in bad_signs:
            self.about("src%sred" % sign, 2000)
            self.assertEqual(self.run_index(), index.SOURCE, repr(sign))
            with self.db() as database:
                self.assertEqual(database.execute("SELECT name, read_ms FROM feeds").fetchall(), [("src-good", 1000)])
        for sign in good_signs:
            self.about("src%sred" % sign, 2000)
            self.good()
            with self.db() as database:
                self.assertEqual(database.execute("SELECT name, read_ms FROM feeds").fetchall(), [("src%sred" % sign, 2000)])

    def test_a_wrongly_decoded_title_is_found_and_shown_without_its_c1_signs(self):
        self.put("one.things.jsonl", thing_line("amber-5", title="Don\u00e2\u0080\u0099t stop the lamp", text="ticketword"))
        self.good()
        self.assertIn("1 things; 0 things refused", self.out)
        self.assertEqual(self.ask("ticketword"), search.FOUND)
        self.assertIn("2026-01-02 amber ticket Don\u00e2  t stop the lamp", self.lines)

    def test_a_link_takes_blanks_and_any_letters_up_to_300_bytes(self):
        start, end = "/invented/my notes/\u00e9t\u00e9/", "/decisions.md:12"
        fill = 300 - len((start + end).encode("utf-8"))
        most, above = (start + "n" * size + end for size in (fill, fill + 1))
        self.assertEqual([len(link.encode("utf-8")) for link in (most, above)], [300, 301])
        self.put("one.things.jsonl", thing_line("amber-300", kind="decision", link=most, text="mostword") +
                 thing_line("amber-301", kind="decision", link=above, text="aboveword"))
        self.good()
        self.assertIn("1 things; 1 things refused", self.out)
        self.assertEqual((self.hits("mostword"), self.hits("aboveword")), (1, 0))
        with self.db() as database:
            self.assertEqual(database.execute("SELECT id, link FROM things").fetchall(), [("amber-300", most)])

    def test_path_and_line_feed_count_to_the_four_megabytes_of_a_document_and_a_message(self):
        self.configure("documents amber HOME/docs", "transcripts amber HOME/talks")
        for name, size in (("a.md", clean.BATCH_MOST - 5), ("b.md", clean.BATCH_MOST - 4)):
            self.put(name, self.long_text(name[0], size), root=self.home / "docs")
        for name, size in (("c.jsonl", clean.BATCH_MOST - 8), ("d.jsonl", clean.BATCH_MOST - 7)):
            row = {"type": "user", "message": {"content": self.long_text(name[0], size)}}
            self.put(name, json.dumps(row) + "\n", root=self.home / "talks")
        self.good()
        self.assertIn("2 messages or documents refused", self.out)
        self.assertEqual([self.hits(name + "startword") for name in "abcd"], [1, 0, 1, 0])
        self.assertEqual([self.hits(name + "endword") for name in "abcd"], [1, 0, 1, 0])

    def long_text(self, name, size):
        head, tail = name + "startword\n", "\n" + name + "endword"
        rest = size - len(head) - len(tail)
        text = head + ("lamp " * 20 + "\n") * (rest // 101) + "x" * (rest % 101) + tail
        self.assertEqual(len(text), size)
        return text

    def test_the_line_feed_counts_to_the_eight_megabytes_of_a_transcript_line(self):
        self.configure("transcripts amber HOME/talks")
        lines = []
        for word, size in (("fitword", index.LINE_MOST), ("longword", index.LINE_MOST + 1), ("behindword", 200)):
            row = json.dumps({"type": "user", "message": {"content": word}})
            lines.append(row + " " * (size - len(row) - 1) + "\n")
        self.assertEqual(len(lines[0]), 8 * 1024 * 1024)
        self.put("one.jsonl", "".join(lines), root=self.home / "talks")
        self.good()
        self.assertIn("1 messages or documents refused", self.out)
        self.assertEqual([self.hits(word) for word in ("fitword", "longword", "behindword")], [1, 0, 1])

    def test_about_json_above_four_megabytes_is_damaged(self):
        for name, size, code in (("fits", clean.BATCH_MOST, index.DONE), ("above", clean.BATCH_MOST + 1, index.SOURCE)):
            row = json.dumps({"source": name, "read_ms": 1000})
            self.put("about.json", row + " " * (size - len(row)))
            self.assertEqual(self.run_index(), code, name)
            with self.db() as database:
                self.assertEqual(database.execute("SELECT name FROM feeds").fetchall(), [("fits",)])

    def test_line_over_8mib_with_extra_cr_is_refused(self):
        base_lf = thing_line("lf-ok", text="lfokword").rstrip("\n").encode("utf-8")
        exact_lf = base_lf + b" " * (index.LINE_MOST - len(base_lf)) + b"\n"
        base_crlf = thing_line("crlf-ok", text="crlfokword").rstrip("\n").encode("utf-8")
        exact_crlf = base_crlf + b" " * (index.LINE_MOST - len(base_crlf)) + b"\r\n"
        base_cr = thing_line("cr-bad", text="crbadword").rstrip("\n").encode("utf-8")
        over_cr = base_cr + b" " * (index.LINE_MOST - len(base_cr)) + (b"\r" * 10) + b"\n"
        base_sp = thing_line("sp-bad", text="spbadword").rstrip("\n").encode("utf-8")
        over_sp = base_sp + b" " * (index.LINE_MOST - len(base_sp) + 1) + b"\n"
        good_after = thing_line("after-8m", text="after8mword").encode("utf-8")
        self.put("size.things.jsonl", exact_lf + exact_crlf + over_cr + over_sp + good_after)
        self.good()
        self.assertIn("3 things; 2 things refused", self.out)
        self.assertEqual(self.hits("lfokword"), 1)
        self.assertEqual(self.hits("crlfokword"), 1)
        self.assertEqual(self.hits("after8mword"), 1)
        self.assertEqual(self.hits("crbadword"), 0)
        self.assertEqual(self.hits("spbadword"), 0)

    def test_non_json_constants_are_refused_in_things_and_about(self):
        bad_lines = [
            b'{"id":"nan-1","kind":"ticket","project":"amber","title":"t","author":"agent","text":"nanword","time_ms":NaN}\n',
            b'{"id":"inf-1","kind":"ticket","project":"amber","title":"t","author":"agent","text":"infword","extra":Infinity}\n',
            b'{"id":"ninf-1","kind":"ticket","project":"amber","title":"t","author":"agent","text":"ninfword","extra":-Infinity}\n',
            b'{"id":"ovf-1","kind":"ticket","project":"amber","title":"t","author":"agent","text":"ovf1word","extra":1e309}\n',
            b'{"id":"ovf-2","kind":"ticket","project":"amber","title":"t","author":"agent","text":"ovf2word","extra":-1e309}\n',
            b'{"id":"ovf-3","kind":"ticket","project":"amber","title":"t","author":"agent","text":"ovf3word","extra":[1e999]}\n',
            b'{"id":"ovf-4","kind":"ticket","project":"amber","title":"t","author":"agent","text":"ovf4word","extra":{"n":-1e999}}\n',
        ]
        huge_int = str(10 ** 400).encode("ascii")
        good = (
            thing_line("ok-const", text="okconstword", extra=1.5, max_float=1e308).encode("utf-8") +
            b'{"id":"ok-big","kind":"ticket","project":"amber","title":"t","author":"agent","text":"okbigword","big":' +
            huge_int + b'}\n'
        )
        self.put("const.things.jsonl", b"".join(bad_lines) + good)
        self.about("const-src", 1000)
        self.good()
        self.assertIn("2 things; 7 things refused", self.out)
        self.assertEqual(self.hits("okconstword"), 1)
        self.assertEqual(self.hits("okbigword"), 1)
        for absent in ("nanword", "infword", "ninfword", "ovf1word", "ovf2word", "ovf3word", "ovf4word"):
            self.assertEqual(self.hits(absent), 0)
        for bad in ('{"source":"nan-src","read_ms":NaN}\n',
                    '{"source":"inf-src","read_ms":1000,"extra":Infinity}\n',
                    '{"source":"ninf-src","read_ms":1000,"extra":-Infinity}\n',
                    '{"source":"ovf-src","read_ms":1000,"extra":1e309}\n',
                    '{"source":"novf-src","read_ms":1000,"extra":-1e309}\n',
                    '{"source":"list-ovf","read_ms":1000,"extra":[1e999]}\n',
                    '{"source":"dict-ovf","read_ms":1000,"extra":{"n":-1e999}}\n'):
            self.put("about.json", bad)
            self.assertEqual(self.run_index(), index.SOURCE)
            with self.db() as database:
                self.assertEqual(database.execute("SELECT name, read_ms FROM feeds").fetchall(), [("const-src", 1000)])
        self.put("about.json", '{"source":"fin-src","read_ms":2000,"f":1e308,"big":' + huge_int.decode("ascii") + '}\n')
        self.good()
        with self.db() as database:
            self.assertEqual(database.execute("SELECT name, read_ms FROM feeds").fetchall(), [("fin-src", 2000)])


class Search(Home):
    def setUp(self):
        super().setUp()
        self.stub_clean()

    def test_a_source_that_stopped_is_named_in_the_head_of_the_answer(self):
        now = 1769904000000
        self.put("one.things.jsonl", thing_line("amber-1", title="Fresh ticket", text="lanternword"))
        self.about("tickets-amber", now - 47 * HOUR)
        self.good()
        with self.db() as database:
            database.execute("INSERT OR REPLACE INTO about VALUES('read_ms', ?)", (now,))
        self.assertEqual(self.ask("lanternword", now_ms=now), search.FOUND)
        self.assertEqual(self.lines[0], "index: last read 0 hours ago")
        self.assertNotIn("STALE source", "\n".join(self.lines))

        self.about("tickets-amber", now - 48 * HOUR)
        self.good()
        with self.db() as database:
            database.execute("INSERT OR REPLACE INTO about VALUES('read_ms', ?)", (now,))
        self.assertEqual(self.ask("lanternword", now_ms=now), search.FOUND)
        self.assertNotIn("STALE source", "\n".join(self.lines))

        self.about("tickets-amber", now - (48 * HOUR + MINUTE))
        self.good()
        with self.db() as database:
            database.execute("INSERT OR REPLACE INTO about VALUES('read_ms', ?)", (now,))
        self.assertEqual(self.ask("lanternword", now_ms=now), search.FOUND)
        self.assertEqual(self.lines[0], "index: last read 0 hours ago")
        self.assertEqual(self.lines[1], "STALE source tickets-amber: last read 48 hours ago")

    def test_multiple_stale_sources_are_all_named_oldest_first(self):
        now = 1769904000000
        for name, age in (("fresh", 10 * HOUR), ("older", 50 * HOUR), ("oldest", 90 * HOUR)):
            sub = self.things / name
            sub.mkdir()
            self.about(name, now - age, folder=sub)
        self.put("one.things.jsonl", thing_line("amber-1", text="lanternword"))
        self.good()
        with self.db() as database:
            database.execute("INSERT OR REPLACE INTO about VALUES('read_ms', ?)", (now,))
        self.assertEqual(self.ask("lanternword", now_ms=now), search.FOUND)
        self.assertEqual(self.lines[1:3], [
            "STALE source oldest: last read 90 hours ago",
            "STALE source older: last read 50 hours ago",
        ])
        self.assertNotIn("fresh", "\n".join(self.lines[:4]))
        (self.things / "oldest/about.json").unlink()
        self.good()
        with self.db() as database:
            database.execute("INSERT OR REPLACE INTO about VALUES('read_ms', ?)", (now,))
        self.assertEqual(self.ask("lanternword", now_ms=now), search.FOUND)
        self.assertNotIn("oldest", "\n".join(self.lines[:4]))

    def test_old_index_without_things_tables_still_answers(self):
        self.place.mkdir(mode=0o700)
        db_path = self.place / "text.db"
        with contextlib.closing(sqlite3.connect(db_path)) as database:
            for statement in filter(str.strip, OLD_TABLES.split(";\n")):
                database.execute(statement)
            database.execute("INSERT INTO about VALUES('rules', 'old')")
            database.execute("INSERT INTO about VALUES('read_ms', 1769904000000)")
            database.execute("INSERT INTO sources(id, entry, name, project, path) VALUES(1, 'e', 'n', 'amber', 'old/doc.md')")
            database.execute("INSERT INTO passages(rowid, text) VALUES(1, 'oldlantern')")
            database.execute("INSERT INTO places VALUES(1, 1, 1, 'document', 1767323045678)")
            database.commit()
        self.assertEqual(self.ask("oldlantern", now_ms=1769904000000), search.FOUND)
        self.assertIn("2026-01-02 amber document old/doc.md", self.lines)

    def test_many_stale_sources_are_capped_within_output_limit(self):
        now = 1769904000000
        self.put("one.things.jsonl", thing_line("amber-1", title="Fresh ticket", text="lanternword"))
        for count, width in ((40, 128), (150, 10)):
            with self.subTest(count=count, width=width):
                feeds_dir = self.things / "feeds"
                if feeds_dir.exists():
                    shutil.rmtree(feeds_dir)
                for number in range(count):
                    sub = feeds_dir / ("s%03d" % number)
                    sub.mkdir(parents=True)
                    prefix = "s%03d-" % number
                    name = prefix + ("x" * (width - len(prefix)))
                    self.about(name, now - (60 + count - number) * HOUR, folder=sub)
                self.good()
                with self.db() as database:
                    database.execute("INSERT OR REPLACE INTO about VALUES('read_ms', ?)", (now,))
                self.assertEqual(self.ask("lanternword", now_ms=now), search.FOUND)
                self.assertLessEqual(len(self.bytes), search.OUTPUT_MOST)
                self.assertTrue(self.lines[1].startswith("STALE source s000-"))
                stale_lines = [line for line in self.lines if line.startswith("STALE source")]
                self.assertLessEqual(sum(search.size(line) for line in stale_lines), search.STALE_BYTES_MOST)
                self.assertRegex(stale_lines[-1], r"^STALE sources: [1-9][0-9]* more not shown$")
                self.assertIn("    lanternword", self.lines)
                self.assertNotIn("……", "\n".join(self.lines))
        self.assertEqual(search.cut("abcdef", -5, 0), "")
        self.assertEqual(search.cut("abcdefg", 6, 0), "")


class Schema(Home):
    def setUp(self):
        super().setUp()
        self.stub_clean()

    def make_old_index(self, schema=None):
        self.place.mkdir(mode=0o700, exist_ok=True)
        db_path = self.place / "text.db"
        rules = index.digest(clean.version(textkit.GITLEAKS or "/invented/stub"), clean.RULES.read_bytes())
        with contextlib.closing(sqlite3.connect(db_path)) as database:
            for statement in filter(str.strip, OLD_TABLES.split(";\n")):
                database.execute(statement)
            database.execute("INSERT INTO about VALUES('rules', ?)", (rules,))
            if schema is not None:
                database.execute("INSERT INTO about VALUES('schema', ?)", (schema,))
            database.execute("INSERT INTO sources(id, entry, name, project, path) VALUES(1, 'e', 'n', 'amber', 'old.md')")
            database.execute("INSERT INTO passages(rowid, text) VALUES(1, 'oldschemaword')")
            database.execute("INSERT INTO places VALUES(1, 1, 1, 'document', 1767323045678)")
            database.commit()

    def test_an_index_of_the_older_form_is_replaced_only_after_the_new_one_is_whole(self):
        self.make_old_index(schema=None)
        self.put("one.things.jsonl", thing_line("amber-1", text="newschemaword"))
        self.things.rename(self.home / "elsewhere")
        self.assertEqual(self.run_index(), index.SOURCE)
        self.assertTrue((self.place / "text.db.new").exists())
        self.assertEqual(self.hits("oldschemaword"), 1)
        with self.db() as database:
            tables = {row[0] for row in database.execute("SELECT name FROM sqlite_schema WHERE type = 'table'")}
        self.assertNotIn("things", tables)

        (self.home / "elsewhere").rename(self.things)
        seen, real = [], index.commit

        def watching(database):
            real(database)
            with self.db() as old_db:
                seen.append(old_db.execute("SELECT count(*) FROM sqlite_schema WHERE name = 'things'").fetchone()[0])

        index.commit = watching
        self.good()
        self.assertGreaterEqual(len(seen), 1)
        self.assertEqual(set(seen), {0})
        self.assertEqual(sorted(path.name for path in self.place.iterdir()), ["lock", "text.db"])
        self.assertEqual(self.hits("newschemaword"), 1)
        with self.db() as database:
            self.assertEqual(database.execute("SELECT value FROM about WHERE name = 'schema'").fetchone()[0], index.SCHEMA)

    def test_another_schema_number_rebuilds_beside_old_index(self):
        self.make_old_index(schema="1")
        self.put("one.things.jsonl", thing_line("amber-1", text="v2word"))
        self.good()
        self.assertEqual(self.hits("v2word"), 1)
        with self.db() as database:
            self.assertEqual(database.execute("SELECT value FROM about WHERE name = 'schema'").fetchone()[0], index.SCHEMA)


if __name__ == "__main__":
    unittest.main()
