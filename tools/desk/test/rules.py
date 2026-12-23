#!/usr/bin/python3 -I
"""The reader's rules on made-up pages, without a guest: the moments that a real page shows too rarely."""
import importlib.util
import os
import sys
from types import SimpleNamespace

sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location("reader", os.path.join(os.path.dirname(os.path.abspath(__file__)), "../guest/reader.py"))
reader = importlib.util.module_from_spec(spec)
spec.loader.exec_module(reader)
PAGE, FRAME, FIELD = ("app", "/1"), ("app", "/2"), ("app", "/3")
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
    made.states, made.box, made.children = set(SHOWN), [0, 0, 10, 10], []
    if parent:
        parent.children.append(made)
    return made


def answer(nodes, known, names=()):
    """What page() gives for these nodes when the pages in known held a password field."""
    memory = SimpleNamespace(known={"sign-in": set(known), "unwatched": set()}, look=lambda _: None)
    memory.add = lambda kind, refs: memory.known[kind].update(refs)
    bus = SimpleNamespace(hints=lambda nodes: ["" for _ in nodes], shown_values=lambda nodes: ["" for _ in nodes], texts=lambda nodes: [part.text or "" for part in nodes])
    reader.tree = lambda _: nodes
    return reader.page(bus, memory, set(names))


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
address, rows = answer([top, frame, plain], {FRAME}, ["House word"])
check("a frame that held a password field closes the whole page", [row["role"] for row in rows] == ["password"] and "SECRET" not in str(rows))
address, rows = answer([top, frame, plain], set(), ["House word"])
check("the same page without that memory is read", any(row.get("text") == "SECRET" for row in rows))

box = node(("app", "/9"), "dialog", "Sign in")
user = node(("app", "/10"), "entry", "Username", parent=box, text="SECRET")
word = node(("app", "/11"), "password text", "Password", parent=box)
address, rows = answer([box, user, word], set(), ["Username"])
check("Chrome's own sign-in box: only the password field", [row["role"] for row in rows] == ["password"] and "SECRET" not in str(rows))

check("the watch has no gap after a slow look", all(look + reader.pause_after(look) < reader.UNWATCHED_SECONDS for look in (0, 0.05, 0.7, 1.5)))
check("the watch takes at most a fifth of the time when looks are quick", reader.pause_after(0.2) >= 0.8)
