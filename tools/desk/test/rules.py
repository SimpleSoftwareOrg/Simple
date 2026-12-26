#!/usr/bin/python3 -I
"""The reader's rules on made-up pages, without a guest: the moments that a real page shows too rarely."""
import contextlib
import importlib.util
import os
import re
import shutil
import sys
import tempfile
import threading
import time
from types import SimpleNamespace

sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location("reader", os.path.join(os.path.dirname(os.path.abspath(__file__)), "../guest/reader.py"))
reader = importlib.util.module_from_spec(spec)
spec.loader.exec_module(reader)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import desk  # noqa: E402
PAGE, FRAME, FIELD = ("app", "/1"), ("app", "/2"), ("app", "/3")
ACTING = {("app", "/26"), ("app", "/97")}  # these do something of their own when they are clicked
PARENTS = {("app", "/98"): ("app", "/24"), ("app", "/97"): ("app", "/24"), ("app", "/99"): ("app", "/96")}  # parts that the tree does not list
SHOWN = {"SHOWING", "VISIBLE", "ENABLED"}


def check(name, right):
    print(f"  {'ok ' if right else 'FAILED '} {name}")
    if not right:
        sys.exit(1)


def bus_with(parents):
    """Answers only the two questions of pages_above."""
    bus = reader.Bus.__new__(reader.Bus)
    bus.glib = SimpleNamespace(Variant=lambda *_: None)
    bus.atspi = SimpleNamespace(Role=SimpleNamespace(DOCUMENT_WEB=95))
    bus.ask = lambda calls: ((95 if calls[0][0] in (PAGE, FRAME) else 1,), (parents[calls[0][0]],))
    return bus


def node(ref, role, name="", parent=None, text=None, address=""):
    made = reader.Node.__new__(reader.Node)
    made.ref, made.role, made.name, made.parent, made.text, made.address = ref, role, name, parent, text, address
    made.target, made.hit = None, False
    made.states, made.box, made.children = set(SHOWN), [0, 0, 10, 10], []
    if parent:
        parent.children.append(made)
    return made


def answer(nodes, known, names=(), links=False, point=None, found=None, moved=False, opened=()):
    """What page() gives for these nodes when the pages in known held a password field."""
    memory = SimpleNamespace(known={"sign-in": set(known), "unwatched": set()}, look=lambda _: None)
    memory.add = lambda kind, refs: memory.known[kind].update(refs)
    bus = SimpleNamespace(hints=lambda nodes: ["" for _ in nodes], shown_values=lambda nodes: ["" for _ in nodes], texts=lambda nodes: [part.text or "" for part in nodes],
                          targets=lambda nodes: [reader.target("https://a.test.example/x?SECRET") for _ in nodes],
                          windows=lambda: [part.ref for part in nodes if not part.parent] + list(opened),
                          at=lambda document, where: found, above=PARENTS.get, acts=lambda refs: [ref in ACTING for ref in refs], boxes=lambda nodes: [[1, 1, 10, 10] if moved else part.box for part in nodes])
    reader.tree = lambda _: nodes
    return reader.page(bus, memory, set(names), links, point)


joined = {FIELD: FRAME, FRAME: PAGE, PAGE: ("app", "/org/a11y/atspi/accessible/root")}
check("a field in a frame: both pages are noted", bus_with(joined).pages_above(FIELD) == [FRAME, PAGE])
try:
    bus_with({FIELD: FRAME, FRAME: ("app", "/org/a11y/atspi/null")}).pages_above(FIELD)
    check("a frame that is not yet joined to its page is looked at again", False)
except reader.Unsure:
    check("a frame that is not yet joined to its page is looked at again", True)

top = node(PAGE, "document web", address="https://a.test.example/")
frame = node(FRAME, "document web", parent=top, address="https://b.test.example/")
plain = node(FIELD, "entry", "House word", parent=frame, text="SECRET")
address, rows, _ = answer([top, frame, plain], {FRAME}, ["House word"])
check("a frame that held a password field closes the whole page", [row["role"] for row in rows] == ["password"] and "SECRET" not in str(rows))
address, rows, _ = answer([top, frame, plain], set(), ["House word"])
check("the same page without that memory is read", any(row.get("text") == "SECRET" for row in rows))

box = node(("app", "/9"), "dialog", "Sign in")
user = node(("app", "/10"), "entry", "Username", parent=box, text="SECRET")
word = node(("app", "/11"), "password text", "Password", parent=box)
address, rows, _ = answer([box, user, word], set(), ["Username"])
check("Chrome's own sign-in box: only the password field", [row["role"] for row in rows] == ["password"] and "SECRET" not in str(rows))

check("the watch has no gap after a slow look", all(look + reader.pause_after(look) < reader.UNWATCHED_SECONDS for look in (0, 0.05, 0.7, 1.5, 2, 2.9)))
check("the watch takes at most a fifth of the time when looks are quick", reader.pause_after(0.2) >= 0.8)

given = {"https://a.test.example/x?SECRET#SECRET": "https://a.test.example/x", "https://a.test.example": "https://a.test.example",
         "https://a.test.example?SECRET": "https://a.test.example", "https://a.test.example/#SECRET": "https://a.test.example/"}
check("links: nothing after ? or # is given", all(reader.target(address) == want for address, want in given.items()))
kept = ("", "mailto:SECRET@a.test.example", "javascript:SECRET", "data:text/html,SECRET", "file:///config/start.html", "https://SECRET@a.test.example/",
        "https://b:SECRET@a.test.example/", "https://a.test.example:8443/", "https://a.test.example\\@b/", "https://a.test.example/" + "x" * 2001)
check("links: other kinds, a user, a port, a very long one are not given", not any(map(reader.target, kept)))
site = "https://a.test.example"
given = ("/" + "x" * 1999, "/@name", "/a@b/c")
check("links: a path of 2,000 bytes, and @ after the host", all(reader.target(site + path) == site + path for path in given))
check("links: a path of 2,001 bytes is not given", reader.target(site + "/" + "x" * 2000) is None)
check("links: @ after ? is cut with the rest", reader.target(site + "?x=@b") == site)
unstated = ("https://a@b/", site + "/a\\b", "https://a.test.example\\@b", "https://a..b/", "https://a.test.example./", "https://-a.example/", "https://a-.example/",
            "https://" + "a" * 64 + ".example/", "https://1.2.3/", "https://1.2.3.04/", "https://1.2.3.256/", "https://a.0x1f/")
check("links: what pagetree would refuse is left out", not any(map(reader.target, unstated)))
check("links: numbers as hosts, as pagetree takes them", all(map(reader.target, ("http://127.0.0.1/", "https://a.1b/", "https://0x/"))))
many = [node(PAGE, "document web", address=site + "/")]
many += [node(("app", f"/m{number}"), "link", "x" * 200, parent=many[0]) for number in range(1900)]


def sizes(length):
    """The whole answer for the page of many links, each leading to a path of this length."""
    bus = SimpleNamespace(hints=lambda nodes: ["" for _ in nodes], shown_values=lambda nodes: [], texts=lambda nodes: [],
                          targets=lambda nodes: [site + "/" + "x" * length for _ in nodes])
    reader.tree = lambda _: many
    memory = SimpleNamespace(known={"sign-in": set(), "unwatched": set()}, look=lambda _: None, add=lambda *_: None)
    return reader.answer(bus, memory, 1, set(), True)


for length in (20, 150, 1990):
    lines = sizes(length).splitlines()
    rows = [reader.json.loads(line) for line in lines[1:-1]]
    told = sum(len(row.get("to", "")) for row in rows)
    check(f"links of {length} bytes: every row stays, and the page stays within its limits ({sum('to' in row for row in rows)} of {len(rows)} told)",
          len(rows) == len(many) - 1 and told <= reader.TEXT_MAX and len(sizes(length)) <= reader.TOTAL_MAX and told > 0)
link, whole = node(("app", "/12"), "link", "Away"), node(PAGE, "document web", address="https://a.test.example/")
link.parent = whole
check("links: where they lead only when asked", "to" not in answer([whole, link], set())[1][0]
      and answer([whole, link], set(), links=True)[1][0]["to"] == "https://a.test.example/x")
check("links: nothing on a sign-in page", "to" not in str(answer([whole, link], {PAGE}, links=True)[1]))


def hits(found, known=(), point=(5, 5), moved=False, over=None, opened=()):
    """Does the page say, and which rows a click would reach, when Chrome names this object: a link in a box, with a word and a button inside,
    and a second box. over: something of Chrome's own in its window; "window": a second window, which holds nothing (an open list, a date picker)."""
    main = node(("app", "/19"), "frame", "a page")
    whole = node(PAGE, "document web", parent=main, address="https://a.test.example/")
    box = node(("app", "/20"), "section", "box", whole)
    away = node(("app", "/21"), "link", "away", box)
    word, cover = node(("app", "/22"), "static", "word", away), node(("app", "/23"), "section", "cover", whole)
    inner = node(("app", "/24"), "button", "inner", away)
    stop = node(("app", "/32"), "section", "stop", away)
    stop.states.add("FOCUSABLE")  # Chrome names no action for it when it listens only to the press of a pointer
    sign, plate = node(("app", "/25"), "image", "sign", inner), node(("app", "/26"), "section", "plate", away)
    sheet = node(("app", "/27"), "document web", "sheet", node(("app", "/28"), "internal frame", "pane", away))
    note = node(("app", "/29"), "static", "note", sheet)
    own = [node(("app", "/30"), "frame") if over == "window" else node(("app", "/30"), *over, main)] if over else []
    _, rows, says = answer([main, whole, box, away, word, cover, inner, stop, sign, plate, sheet, sheet.parent, note, *own], set(known), point=point, found=found, moved=moved, opened=opened)
    return says, {row["name"] for row in rows if "hit" in row}


SILENT = (False, set())
check("point: the link itself, and something inside it", hits(("app", "/21")) == (True, {"away"}) and hits(("app", "/22")) == (True, {"away", "word"}))
check("point: a cover, and the box around the link, do not count as the link", hits(("app", "/23")) == (True, {"cover"}) and hits(("app", "/20")) == (True, {"box"}))
check("point: a button inside a link is named, and the link is not", hits(("app", "/24")) == (True, {"inner"}) and hits(("app", "/25")) == (True, {"inner", "sign"}))
check("point: a part of a link with an action of its own is named, and the link is not", hits(("app", "/26")) == (True, {"plate"}))
check("point: a part of a link that can have the focus is named, and the link is not", hits(("app", "/32")) == (True, {"stop"}))
check("point: a word that the tree leaves out belongs to its button", hits(("app", "/98")) == (True, {"inner"}))
check("point: a part that the tree leaves out and that acts itself covers its button", hits(("app", "/97")) == (True, set()))


def labels(found, inside=True, name="Card tick me"):
    """The rows that a click would reach on a link that holds a word, the label of a field and a tick box, or the words of a tick box elsewhere."""
    whole = node(PAGE, "document web", address="https://a.test.example/")
    away = node(("app", "/50"), "link", name, whole)
    label, word = node(("app", "/51"), "label", "field", away), node(("app", "/52"), "static", "Card", away)
    tick = node(("app", "/53"), "check box", "tick me", away if inside else whole)
    _, rows, says = answer([whole, away, label, word, tick], set(), point=(5, 5), found=found)
    return says, {row["name"] for row in rows if "hit" in row}


check("point: the label of a field takes the click itself", labels(("app", "/51")) == (True, {"field"}))
check("point: the words of a tick box are not in the tree, so the link around them is not free", labels(("app", "/50"), name="Card") == labels(("app", "/50"), inside=False) == (True, set()))
check("point: the link's own word, the tick box, and a link without such words", labels(("app", "/52")) == (True, {"Card", "Card tick me"})
      and labels(("app", "/53")) == (True, {"tick me"}) and labels(("app", "/50"), inside=False, name="Card") == (True, {"Card"}))
check("point: a frame inside a link takes the click itself", hits(("app", "/29")) == (True, {"note", "sheet"}))
check("point: a second window of Chrome covers the page, although it says nothing", hits(("app", "/21"), over="window") == (True, set()))
for over in (("dialog", "Leave site?"), ("alert", "Save password?"), ("menu item", "Copy"), ("button", "Allow"), ("list item", "a suggestion"), ("tool tip", "tip")):
    check(f"point: Chrome's own {over[0]} covers the page", hits(("app", "/21"), over=over) == (True, set()))
check("point: the bare page is an answer too", hits(PAGE) == (True, set()))
check("point: not known when Chrome does not say, names something unknown, or was not asked",
      hits(None) == hits(("app", "/99")) == hits(("app", "/21"), point=None) == SILENT)
check("point: not known outside the screen", hits(("app", "/21"), point=(1280, 5)) == hits(("app", "/21"), point=(5, 800)) == SILENT)
check("point: not known on a sign-in page", hits(("app", "/21"), known={PAGE}) == SILENT)
try:
    hits(("app", "/21"), moved=True)
    check("point: a page that moved meanwhile is read again", False)
except reader.Unsure:
    check("point: a page that moved meanwhile is read again", True)

try:
    hits(("app", "/21"), opened=[("app", "/31")])
    check("point: a window that opens while Chrome is asked is noticed", False)
except reader.Unsure:
    check("point: a window that opens while Chrome is asked is noticed", True)

work = tempfile.mkdtemp()
reader.PERSON, reader.LEFT, reader.MEMORY, reader.READY = (os.path.join(work, name) for name in ("person", "left", "watched", "ready"))


GAPS = []


def slow_look(*there):
    """Is a page that stood 5 s without a look marked? there: the files that are there meanwhile."""
    for path in (reader.MEMORY, reader.LEFT, reader.READY):
        if os.path.exists(path):
            os.remove(path)
    memory = reader.Memory()
    for path in there:
        open(path, "w").close()
    os.utime(reader.MEMORY, (time.time() - 5,) * 2)
    memory.look(SimpleNamespace(atspi=SimpleNamespace(Role=SimpleNamespace(DOCUMENT_WEB=95, PASSWORD_TEXT=40)), windows=lambda: ["window"],
                                with_role=lambda _, role: [PAGE] if role == 95 else []))
    GAPS.append(memory.gap)
    return PAGE in memory.known["unwatched"]


check("start: a slow look before the desktop is ready does not mark its own start page", not slow_look())
check("watch: after that a page that stood too long without a look is marked", slow_look(reader.READY))
check("watch: the reason names the length of the gap", re.fullmatch(r"[5-9]\.[0-9] s without a look", GAPS[-1]))
check("watch: a person's visit during the start counts too", slow_look(reader.LEFT))
for path in (reader.MEMORY, reader.LEFT, reader.READY):
    if os.path.exists(path):
        os.remove(path)


def visited(address, unwatched=False, dialog=False):
    """What a page gives after a person's visit, with the reader's real memory."""
    memory = reader.Memory()
    whole = node(PAGE, "document web", address=address)
    nodes = [node(("app", "/40"), "dialog", "Leave site?")] if dialog else [whole, node(("app", "/41"), "text", "SECRET", whole)]
    memory.look = lambda _: None
    memory.known["unwatched"] = {PAGE} if unwatched else set()
    reader.tree = lambda _: nodes
    try:
        return len(reader.page(SimpleNamespace(hints=lambda _: [], targets=lambda _: [], shown_values=lambda _: [], texts=lambda _: []), memory, set(), False)[1])
    except reader.Unsure:
        return None


START, OTHER = reader.START_PAGE, "https://a.test.example/"
check("visit: before any visit a page is read", visited(OTHER) == 1)
check("watch: a page that was not watched all the time is not read, but our own start page is", visited(OTHER, unwatched=True) is None and visited(START, unwatched=True) == 1)
open(reader.PERSON, "w").close()
reader.note_person()
os.remove(reader.PERSON)
check("visit: afterwards no page is read, not even a new one", visited(OTHER) is None)
check("visit: a question of the browser is not read either", visited("", dialog=True) is None)
check("visit: the start page that the person left does not count", visited(START, unwatched=True) is None and visited(OTHER) is None)
check("visit: a page that only looks like the start page does not count", visited("https://a.test.example/start.html") is None and visited(OTHER) is None)
check("visit: the start page, loaded again, is read, and then other pages too", visited(START) == 1 and visited(OTHER) == 1)


def slow_answer(visit):
    """The first process waits 1 s for its worker; meanwhile a person comes and goes, or not. The answer, and is the visit noted?"""
    out, into = os.pipe()
    asked = reader.Worker()
    asked.process = SimpleNamespace(poll=lambda: None, stdin=SimpleNamespace(write=lambda _: None), stdout=os.fdopen(out, "rb", 0), kill=lambda: None, wait=lambda: None)

    def life():
        time.sleep(0.2)
        if visit:
            open(reader.PERSON, "w").close()
        time.sleep(0.6)
        if visit:
            os.remove(reader.PERSON)
        time.sleep(0.2)
        with contextlib.suppress(BrokenPipeError):  # the first process did not wait
            os.write(into, reader.struct.pack(">I", 7) + b"a page\n")
    beside = threading.Thread(target=life)
    beside.start()
    got = asked.ask(5)
    beside.join()
    os.close(into)
    return got, os.path.exists(reader.LEFT)


check("visit: a slow answer without a visit is given", slow_answer(False) == (b"a page\n", False))
check("visit: one that begins and ends inside a slow answer is noted, and the answer is dropped", slow_answer(True) == (reader.cut(5), True))
os.remove(reader.LEFT)


def pictured(answers, person=False, came=False, link=None):
    """Is there a picture, and what is said, when the reader answers like this before and after?"""
    for part in ("config", "shots"):
        os.makedirs(os.path.join(work, "run", part), exist_ok=True)
    path, mark = os.path.join(work, "shot.png"), os.path.join(work, "run/config/person")
    for old in (path, mark):
        if os.path.exists(old):
            os.remove(old)
    if person:
        open(mark, "w").close()
    waiting, hand = list(answers), desk.Input.__new__(desk.Input)
    hand.folder = os.path.join(work, "run")

    def command(name, filename, **_):
        os.symlink(link, filename) if link else open(filename, "w").close()
        if came:
            open(mark, "w").close()
    hand.command = command
    try:
        hand.picture(path, SimpleNamespace(ask=lambda: waiting.pop(0)))
        return os.path.exists(path), ""
    except (desk.Stop, OSError) as why:
        return os.path.exists(path), str(why)


READ, SIGN_IN = (OTHER, []), (OTHER, [{"role": "password", "name": "", "box": [0, 0, 0, 0]}])
check("picture: taken when the page is read before and after", pictured([READ, READ]) == (True, ""))
for name, made in (("while a person is there", pictured([READ, READ], person=True)), ("until the start page is loaded again", pictured([None, READ])),
                   ("when a person came meanwhile", pictured([READ, READ], came=True)), ("when the reader is silent afterwards", pictured([READ, None])),
                   ("on a sign-in page", pictured([SIGN_IN, SIGN_IN])), ("when a sign-in page came meanwhile", pictured([READ, SIGN_IN]))):
    check(f"picture: refused {name}, with the reason, and none is left", not made[0] and made[1].startswith("no picture: "))
told = pictured([READ, READ], link=os.path.abspath(__file__))
check("picture: a link in the place of QEMU's file is not followed", not told[0] and "symbolic links" in told[1] and os.listdir(os.path.join(work, "run/shots")) == [])
shutil.rmtree(work)


def not_taken(answers):
    """What a stop says when the effect of a click is not seen and the reader answers like this, again and again."""
    waiting = [answers[number % len(answers)] for number in range(100)]
    try:
        desk.taken(SimpleNamespace(wait=lambda *all: desk.Reader.wait(SimpleNamespace(ask=lambda: waiting.pop(0)), *all)), "the click", lambda _, rows: rows, 0.5)
    except desk.NotTaken as why:
        return re.sub("[0-9]+", lambda one: "0" if one[0] == "0" else "N", str(why))


for name, answers, silent in (("the page without the effect", [READ], "0"), ("no answer at all", [None], "N")):
    check(f"not taken: the stop tells {name} from the other", not_taken(answers) == f"not taken: the click; it was done once and is not done again; did not see: the click (the reader was asked N times and gave no answer {silent} times)")
