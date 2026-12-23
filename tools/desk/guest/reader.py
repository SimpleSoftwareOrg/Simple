# Answers "what is on the page?" on the serial line desk.read, in the format of lib/fmt/pagetree. It cannot click or type.
# Question: "read N" or "read N ["Title","Date"]", and " links" after it when it should say where links lead. Answer: header, items, end; or header and {"cut":true} when it is not certain, too large,
# not done in time, or a person is at the screen or was and the start page has not been loaded since. The value of a field is given only when the question names the field.
# A page that holds a password field, or ever held one, is a sign-in page: the answer is its password fields and nothing else.
# The first process only speaks on the line and watches the clock. The second one, --worker, asks Chrome and may be killed at any moment.
import json
import os
import re
import select
import struct
import subprocess
import sys
import time

ANSWER_SECONDS = 4.5
WRITE_SECONDS = 5
ITEMS_MAX = 2000
NODES_MAX = 8000
LINE_MAX = 65536
TOTAL_MAX = 1048576
TEXT_MAX = 262144
IN_FLIGHT = 256
WATCH_SECONDS = 0.25  # how often the worker looks for password fields between questions
PAUSE_MAX = 1  # a look of 0.1 s makes the pause longer than a quick one does, so that the watch takes little of the processor
PERIOD = 2  # after a slow look the pause gets shorter, down to none: the look's own time and the pause together stay below UNWATCHED_SECONDS
UNWATCHED_SECONDS = 3  # a page that stood longer without a look may have hidden its password field: no answer until it is loaded again
PERSON = "/config/person"  # the viewer makes this file on the outside before a person sees the screen
QUESTION_MAX = 16384
NAMES_MAX = 32
SCREEN = 1280, 800
UNLISTED_MAX = 5
POINT_WAITS = (0, 0.1, 0.3)  # Chrome answers with a guess from the boxes first and with what it really found when it is asked again
MEMORY = "/run/user/1500/watched-pages"
READY = "/run/user/1500/ready"  # is there from the first answer that showed the start page
REASONS = "/tmp/reader.log"  # session.sh sends the standard error of this program there
LEFT = "/run/user/1500/person-left"  # is there from a person's visit until the start page has been loaded again
# The tree does not show the HTML attribute autocomplete, so fields for codes and new passwords are known only by what they are called.
SECRET_WORDS = re.compile(
    r"passw|passphrase|passcode|passkey|\bpwd\b|\bpin\b|kennwort|парол|\botp\b|\btotp\b|\b2fa\b|\bmfa\b|one[- _]?time"
    r"|(verification|security|authentication|authenticator|confirmation|login|log-in|sign-in|access|recovery|backup|sms|6-digit)[- _]?code"
    r"|(bestätigungs|sicherheits|einmal|anmelde|sms-?)code|код за (потвърждение|сигурност|достъп|вход|проверка)|еднократен код|sms[- ]?код"
    r"|^\s*(enter )?(the )?(code|код)\s*[:*]?\s*$", re.MULTILINE)
START_PAGE = "file:///config/start.html"
NO_PAGE = "about:blank"  # while the browser itself asks something ("Leave site?"), the page can be missing from the tree

ROLES = {
    "entry": "entry", "text": "entry", "spin button": "entry", "password text": "password",
    "button": "button", "push button": "button", "toggle button": "button", "push button menu": "button",
    "link": "link", "check box": "check", "switch": "check", "radio button": "radio", "combo box": "combo",
    "menu item": "option", "check menu item": "option", "radio menu item": "option",
    "heading": "heading", "static": "text", "label": "text", "caption": "text", "paragraph": "text",
    "image": "image", "icon": "image", "canvas": "image", "internal frame": "frame", "embedded": "frame",
    "alert": "alert", "notification": "alert", "dialog": "dialog", "file chooser": "dialog", "color chooser": "dialog",
}
# Chrome adds this to the name of a picture inside a link, and so to the link's name.
ADVICE = "To get missing image descriptions, open the context menu."
CONTROLS = {"entry", "password", "button", "link", "check", "radio", "combo", "option"}
LINE_ROLES = {"section", "paragraph", "heading", "list item", "block quote", "article", "form", "grouping"}
WINDOW_PARTS = {"frame", "window", "panel", "filler", "unknown"}


class Unsure(Exception):
    """The page cannot be read with certainty now. The message never holds page contents."""


# ---- the worker: asks the accessibility bus ----

class Bus:
    accessible = "org.a11y.atspi.Accessible"

    def __init__(self):
        import gi
        gi.require_version("Atspi", "2.0")
        from gi.repository import Atspi, Gio, GLib
        self.atspi, self.glib = Atspi, GLib
        session = Gio.bus_get_sync(Gio.BusType.SESSION)
        address = session.call_sync("org.a11y.Bus", "/org/a11y/bus", "org.a11y.Bus", "GetAddress", None, None, 0, 4000, None).unpack()[0]
        kind = Gio.DBusConnectionFlags.AUTHENTICATION_CLIENT | Gio.DBusConnectionFlags.MESSAGE_BUS_CONNECTION
        self.bus = Gio.DBusConnection.new_for_address_sync(address, kind, None, None)
        self.states = {name: int(getattr(Atspi.StateType, name)) for name in
                       ("SHOWING", "VISIBLE", "FOCUSED", "EDITABLE", "ENABLED", "CHECKED", "SELECTED", "SELECTABLE", "FOCUSABLE")}

    def ask(self, calls, may_fail=False):
        """Sends all calls, many at a time, and returns their answers in order. One refusal means the page changed: Unsure, or None in the
        place of that answer when it may fail."""
        answers, state = [None] * len(calls), {"next": 0, "open": 0, "error": False}
        loop = self.glib.MainLoop()

        def send():
            while state["open"] < IN_FLIGHT and state["next"] < len(calls) and not state["error"]:
                (name, path), interface, method, arguments = calls[state["next"]]
                self.bus.call(name, path, interface, method, arguments, None, 0, 4000, None, done, state["next"])
                state["next"] += 1
                state["open"] += 1
            if state["open"] == 0:
                loop.quit()
            return False

        def done(_, result, index):
            state["open"] -= 1
            try:
                answers[index] = self.bus.call_finish(result).unpack()
            except self.glib.Error:
                state["error"] = not may_fail
            send()

        self.glib.idle_add(send)
        loop.run()
        if state["error"]:
            raise Unsure("an object vanished")
        return answers

    def children(self, nodes):
        return [answer[0] for answer in self.ask([(node, self.accessible, "GetChildren", None) for node in nodes])]

    def below(self, window):
        """Every object below a window, in reading order."""
        everything = self.glib.Variant("((aiia{ss}iaiiasib)uib)", (([0, 0], 1, {}, 1, [0, 0, 0, 0], 1, [], 1, False), 1, NODES_MAX, True))
        found = self.ask([(window, "org.a11y.atspi.Collection", "GetMatches", everything)])[0][0]
        if len(found) >= NODES_MAX:
            raise Unsure("too many objects")
        return found

    def describe(self, nodes):
        about = self.glib.Variant("(s)", (self.accessible,))
        screen = self.glib.Variant("(u)", (0,))
        calls = []
        for node in nodes:
            calls += [(node, self.accessible, "GetRole", None), (node, self.accessible, "GetState", None),
                      (node, "org.freedesktop.DBus.Properties", "GetAll", about), (node, "org.a11y.atspi.Component", "GetExtents", screen)]
        answers = self.ask(calls)
        return [Node(self, node, *answers[4 * index:4 * index + 4]) for index, node in enumerate(nodes)]

    def texts(self, nodes):
        whole = self.glib.Variant("(ii)", (0, -1))
        return [answer[0] for answer in self.ask([(node.ref, "org.a11y.atspi.Text", "GetText", whole) for node in nodes])]

    def shown_values(self, nodes):
        """For the parts of a date or time field. Never ask for the interface Value: Chrome 159 ends itself on some fields."""
        found = [answer[0].get("valuetext", "") for answer in self.ask([(node.ref, self.accessible, "GetAttributes", None) for node in nodes])]
        return ["" if text == "0" else text for text in found]

    def hints(self, nodes):
        """What a field is called besides its name. Attributes never hold the value."""
        found = self.ask([(node.ref, self.accessible, "GetAttributes", None) for node in nodes])
        return [answer[0].get("id", "") + "\n" + answer[0].get("placeholder", "") for answer in found]

    def targets(self, nodes):
        """Where links lead. None for a link that does not say it, and for one that only looks like a link."""
        first = self.glib.Variant("(i)", (0,))
        return [answer and target(answer[0]) for answer in
                self.ask([(node.ref, "org.a11y.atspi.Hyperlink", "GetURI", first) for node in nodes], may_fail=True)]

    def at(self, document, point):
        """The object that a click at this point of the screen would reach. One point at a time: Chrome remembers what it found for one only."""
        for wait in POINT_WAITS:
            time.sleep(wait)
            answer = self.ask([(document.ref, "org.a11y.atspi.Component", "GetAccessibleAtPoint", self.glib.Variant("(iiu)", (*point, 0)))], may_fail=True)[0]
        return answer and tuple(answer[0])

    def boxes(self, nodes):
        screen = self.glib.Variant("(u)", (0,))
        return [tight(*answer[0]) for answer in self.ask([(node.ref, "org.a11y.atspi.Component", "GetExtents", screen) for node in nodes])]

    def above(self, ref):
        parent = self.glib.Variant("(ss)", (self.accessible, "Parent"))
        answer = self.ask([(ref, "org.freedesktop.DBus.Properties", "Get", parent)], may_fail=True)[0]
        return answer and tuple(answer[0])

    def acts(self, refs):
        """Which objects do something of their own when they are clicked, also when only a script of the page listens there. Chrome names it. An
        object that does not say counts as one that does."""
        first = self.glib.Variant("(i)", (0,))
        answers = self.ask([(ref, "org.a11y.atspi.Action", "GetName", first) for ref in refs], may_fail=True)
        return [not answer or answer[0] not in ("clickAncestor", "doDefault") for answer in answers]

    def windows(self):
        root = ("org.a11y.atspi.Registry", "/org/a11y/atspi/accessible/root")
        return [window for windows in self.children(self.children([root])[0]) for window in windows]

    def with_role(self, window, role):
        bits = [0, 0, 0, 0]
        bits[int(role) // 32] = 1 << (int(role) % 32)
        bits = [bit - (1 << 32) if bit >= 1 << 31 else bit for bit in bits]
        rule = self.glib.Variant("((aiia{ss}iaiiasib)uib)", (([0, 0], 1, {}, 1, bits, 2, [], 1, False), 1, NODES_MAX, True))
        return self.ask([(window, "org.a11y.atspi.Collection", "GetMatches", rule)])[0][0]

    def pages_above(self, ref):
        """The pages that hold an object: the frame's and the one around it."""
        parent = self.glib.Variant("(ss)", (self.accessible, "Parent"))
        pages = []
        for _ in range(200):
            role, above = self.ask([(ref, self.accessible, "GetRole", None), (ref, "org.freedesktop.DBus.Properties", "Get", parent)])
            if role[0] == int(self.atspi.Role.DOCUMENT_WEB):
                pages.append(ref)
            ref = above[0]
            if ref[1].endswith("/root"):
                return pages
            if ref[1].endswith("/null"):
                raise Unsure("a frame that is not yet joined to its page")
        raise Unsure("too deep")

    def addresses(self, nodes):
        return [answer[0].get("URI") or answer[0].get("DocURL") or "" for answer in
                self.ask([(node.ref, "org.a11y.atspi.Document", "GetAttributes", None) for node in nodes])]


def own_name(name):
    return name.removesuffix(ADVICE).rstrip(" ").removesuffix(".") if name.endswith(ADVICE) else name


def tight(left, top, width, height):
    """Chrome rounds boxes outwards, so neighbours share a pixel and would seem to cover each other. The last column and row are left out."""
    return [left, top, width - 1 if width > 1 else width, height - 1 if height > 1 else height]


class Node:
    def __init__(self, bus, ref, role, state, about, box):
        self.ref, self.role = ref, bus.atspi.role_get_name(role[0])
        words = state[0]
        self.states = {name for name, bit in bus.states.items() if words[bit // 32] >> (bit % 32) & 1}
        self.name, self.parent_ref = own_name(about[0]["Name"]), about[0]["Parent"]
        self.box = tight(*box[0])
        self.parent, self.children, self.address, self.text, self.target, self.hit = None, [], "", None, None, False

    def above(self):
        node = self.parent
        while node:
            yield node
            node = node.parent


def note_person():
    """What a person leaves behind can hold secrets in any window, also in a question of the browser: no answer until the start page is loaded again."""
    if os.path.exists(PERSON):
        open(LEFT, "a").close()


class Memory:
    """Which pages held a password field, by the object of the page, which lives as long as the page. Kept in a file of the guest's memory,
    because the worker can be killed. Holds no names, addresses or texts."""

    def __init__(self):
        self.known = {"sign-in": set(), "unwatched": set()}
        self.gap = "before this worker"
        self.fields = set()
        if os.path.exists(MEMORY):
            with open(MEMORY, encoding="utf-8") as file:
                for row in file.read().split("\n")[:-1]:
                    kind, name, path = row.split(" ")
                    self.known[kind].add((name, path))
        else:
            open(MEMORY, "x").close()

    def add(self, kind, pages):
        with open(MEMORY, "a", encoding="utf-8") as file:
            for ref in set(pages) - self.known[kind]:
                self.known[kind].add(ref)
                file.write(f"{kind} {ref[0]} {ref[1]}\n")

    def look(self, bus):
        """One look at every page, also while a person works: only for fields of the password role, never for names or texts."""
        began = time.time()
        note_person()
        person = os.path.exists(PERSON)
        # Until the desktop is ready it has shown nothing but its own start page. A slow start must not mark that page: nobody loads it again.
        fresh = not os.path.exists(READY) and not os.path.exists(LEFT)
        last = os.stat(MEMORY).st_mtime
        late = began - last > UNWATCHED_SECONDS and not fresh
        if late:
            self.gap = f"{began - last:.1f} s without a look" if last else "a person was here"
        for window in bus.windows():
            if late:
                self.add("unwatched", bus.with_role(window, bus.atspi.Role.DOCUMENT_WEB))
            for field in bus.with_role(window, bus.atspi.Role.PASSWORD_TEXT):
                if field not in self.fields:
                    self.add("sign-in", bus.pages_above(field))
                    self.fields.add(field)
        # What a person leaves on the screen can be a secret without a password field. The time 0 makes every open page unwatched at the
        # next look, also when the worker is new. The start page and the job page are then loaded anew.
        os.utime(MEMORY, (0, 0) if person else (began, began))


def left_behind(memory, documents):
    """True until a start page shows that was not there yet when the person left."""
    if not os.path.exists(LEFT):
        return False
    back = documents and documents[0].address == START_PAGE and documents[0].ref not in memory.known["unwatched"]
    if back and not os.path.exists(PERSON):
        os.remove(LEFT)
    return not back


def tree(bus):
    windows = bus.windows()
    refs = list(dict.fromkeys(ref for window in windows for ref in [window, *bus.below(window)]))
    nodes = bus.describe(refs)
    by_ref = {node.ref: node for node in nodes}
    for node in nodes:
        node.parent = by_ref.get(node.parent_ref)
        if node.parent:
            node.parent.children.append(node)
        elif node.ref not in windows:
            raise Unsure("an object without a parent")
    documents = [node for node in nodes if node.role == "document web"]
    for node, address in zip(documents, bus.addresses(documents)):
        node.address = address
    return nodes


def seen(node):
    """Is it part of what a person could see or scroll to? The browser's own parts count only when they show, with all that holds them."""
    chain = [node, *node.above()]
    if any(part.role == "password text" for part in chain[1:]):
        return False
    document = next((place for place, part in enumerate(chain) if part.role == "document web" and top_document(part)), None)
    if document is None:
        return all("SHOWING" in part.states for part in chain) and node.role not in WINDOW_PARTS
    return "VISIBLE" in node.states and all("SHOWING" in part.states for part in chain[document:])


def top_document(node):
    return not any(part.role == "document web" for part in node.above())


def flat(node):
    """The text of an editable field as a person sees it: each block on its own line. Chrome gives plain pieces as they are and one
    U+FFFC for each other child."""
    inner = [part for part in node.children if part.role != "static"]
    if not inner:
        return node.text
    if node.text.count("\ufffc") != len(inner):
        raise Unsure("a field with an unclear structure")
    kids, out, after_block = iter(inner), "", False
    for part in re.split("(\ufffc)", node.text):
        if not part:
            continue
        kid = next(kids) if part == "\ufffc" else None
        block = kid is not None and kid.role in LINE_ROLES
        if (block or after_block) and out and not out.endswith("\n"):
            out += "\n"
        out += flat(kid) if kid else part
        after_block = block
    return out


def subtree(node):
    found = [node]
    for part in found:
        found += [kid for kid in part.children if kid.role != "password text"]
    return found


def role_of(node):
    if node.role == "list item":
        in_list = node.parent is not None and node.parent.role == "list box"
        return "option" if in_list or "SELECTABLE" in node.states else "other"
    if node.role in ("text", "section", "paragraph") and "EDITABLE" in node.states:
        return "entry"
    return ROLES.get(node.role, "other")


def host_of(address):
    match = re.match(r"https?://([a-z0-9.-]{1,253})(?:/|$)", address)
    return match.group(1) if match else None


def numeric(label):
    return re.fullmatch(r"[0-9]+|0x[0-9a-f]+", label) is not None


def host_stated(host):
    """A host as lib/fmt/pagetree takes it. One that ends in a number has to be an IPv4 address."""
    labels = host.split(".")
    if not all(re.fullmatch(r"(?!-)[a-z0-9-]{1,63}(?<!-)", label) for label in labels):
        return False
    return not numeric(labels[-1]) or (len(labels) == 4 and all(re.fullmatch(r"0|[1-9][0-9]{0,2}", label) and int(label) < 256 for label in labels))


def target(address):
    """Host and path of a link. What follows ? or # can be a sign-in token. An address of another kind, with a user or with a port is not given,
    nor is any other that lib/fmt/pagetree would refuse: it refuses the whole page with it."""
    found = re.fullmatch(r"https?://([a-z0-9.-]{1,253})(?:/[!-\[\]-~]{0,1999})?", re.split("[?#]", address)[0])
    return found[0] if found and host_stated(found[1]) else None


def plain(name):
    return name.replace("\xa0", " ").strip(" ")


def item(node, role, wanted):
    row = {"role": role, "name": node.name, "box": node.box}
    for flag in ("focused", "editable", "enabled"):
        if flag.upper() in node.states:
            row[flag] = True
    if role in ("check", "radio") or "CHECKED" in node.states:
        row["checked"] = "CHECKED" in node.states
    if role == "option":
        row["selected"] = "SELECTED" in node.states
    if role == "frame":
        host = next((host_of(kid.address) for kid in node.children if kid.address), None)
        if host:
            row["host"] = host
    if node.target:
        row["to"] = node.target
    if node.hit:
        row["hit"] = True
    if node in wanted:
        row["text"] = value(node, role)
    return row


def date_part(node):
    return node.role == "spin button" and "EDITABLE" not in node.states


def value(node, role):
    if date_part(node):
        return node.text
    if role == "combo" and "EDITABLE" not in node.states:
        chosen = [part.name for part in subtree(node) if "SELECTED" in part.states and part is not node]
        return chosen[0] if len(chosen) == 1 else ""
    return flat(node)


def secret(node, hint):
    return SECRET_WORDS.search(f"{node.name}\n{hint}".casefold()) is not None


def sign_in(bus, memory, nodes, shown, documents):
    """The items of a sign-in page: its password fields without any text. None for every other page. Chrome's own sign-in box counts too."""
    fields = [node for node in shown if role_of(node) in ("entry", "password", "combo") and any(part in documents for part in node.above())]
    named = {node for node, hint in zip(fields, bus.hints(fields)) if secret(node, hint)}
    found = [node for node in shown if node.role == "password text" or node in named]
    memory.add("sign-in", [part.ref for node in found for part in node.above() if part.role == "document web"])
    if not found and not any(node.ref in memory.known["sign-in"] for node in nodes):
        return None
    rows = [{"role": "password", "name": node.name, "box": node.box, **({"focused": True} if "FOCUSED" in node.states else {})} for node in found]
    return rows or [{"role": "password", "name": "", "box": [0, 0, 0, 0]}]


def mark(bus, nodes, shown, document, point):
    """Marks what a click at this point reaches: from the innermost object up to the first one with an action of its own. What holds that one
    is not marked: a click on a button inside a link is not a click on the link. False when nobody knows."""
    if point[0] >= SCREEN[0] or point[1] >= SCREEN[1]:
        return False
    ref, by_ref, unlisted = bus.at(document, point), {node.ref: node for node in nodes}, []
    while ref and ref not in by_ref and len(unlisted) < UNLISTED_MAX:  # Chrome also names the words of a button, which the tree leaves out
        unlisted.append(ref)
        ref = bus.above(ref)
    found = by_ref.get(ref)
    chain = [found, *found.above()] if found else []
    if document not in chain:
        return False
    if bus.boxes(chain) != [node.box for node in chain]:
        raise Unsure("the page moved")
    if set(bus.windows()) != {node.ref for node in nodes if node.parent is None}:
        raise Unsure("a window opened or closed")
    # An open list, a date picker, a tool tip, a question: Chrome's own windows lie over the page, and Chrome does not count them when it is
    # asked about a point. So each of them covers the whole page. Some of them say nothing, they are only a second window.
    if sum(node.parent is None for node in nodes) > 1 or any(document not in [node, *node.above()] for node in shown):
        return True
    if any(bus.acts(unlisted)):
        return True
    reached = []
    for node, acts in zip(chain, bus.acts([node.ref for node in chain])):
        reached.append(node)
        if acts or "FOCUSABLE" in node.states or role_of(node) in CONTROLS or node.role in ("document web", "label"):
            break
    if unlisted or found.role == "static" or not words_of_a_tick_box(nodes, reached):
        for node in reached:
            node.hit = True
    return True


def words_of_a_tick_box(nodes, reached):
    """Can the point lie on the label of a tick box? Chrome leaves such a label out of the tree and names what holds it, but a click there ticks."""
    ticks = [node for node in nodes if role_of(node) in ("check", "radio") and node not in reached]
    return any(reached[0] in node.above() or plain(node.name) and plain(node.name) in plain(reached[-1].name) for node in ticks)


def page(bus, memory, names, links, point=None):
    memory.look(bus)
    nodes = tree(bus)
    shown = [node for node in nodes if seen(node)]
    documents = [node for node in shown if node.role == "document web" and top_document(node)]
    asking = [node for node in shown if role_of(node) in ("alert", "dialog")]
    if len(documents) > 1 or not documents and not asking:
        raise Unsure(f"{len(documents)} pages show")
    if left_behind(memory, documents):
        raise Unsure("the start page was not loaded since a person was here")
    fields = sign_in(bus, memory, nodes, shown, documents)
    if fields:
        return documents[0].address if documents else NO_PAGE, fields, False
    # The start page is our own file and has no field. A machine that stood still for some seconds must not make it unreadable.
    if any(node.ref in memory.known["unwatched"] and node.address != START_PAGE for node in documents):
        raise Unsure(f"the page was not watched all the time: {memory.gap}")
    chosen = []
    for node in shown:
        role = role_of(node)
        around = {role_of(part) for part in node.above()}
        if node not in documents and "entry" not in around and ("combo" not in around or role == "option"):
            chosen.append((node, role))
    leading = [node for node, role in chosen if links and role == "link"]
    for node, address in zip(leading, bus.targets(leading)):
        node.target = address
    known = bool(point and documents) and mark(bus, nodes, shown, documents[0], point)
    called = [plain(node.name) for node, role in chosen if role in ("entry", "combo")]
    wanted = {node for node, role in chosen if role in ("entry", "combo") and plain(node.name) in names - {""} and called.count(plain(node.name)) == 1}
    parts = [node for node in wanted if date_part(node)]
    for node, text in zip(parts, bus.shown_values(parts)):
        node.text = text
    fields = [part for node in wanted if not date_part(node) for part in subtree(node)]
    for node, text in zip(fields, bus.texts(fields)):
        node.text = text
    return documents[0].address if documents else NO_PAGE, [item(node, role, wanted) for node, role in chosen], known


def line(row):
    return json.dumps(row, ensure_ascii=False, separators=(",", ":")).encode() + b"\n"


def usable_address(address):
    return re.fullmatch(r"[^\x00-\x20\x7f]+", address) is not None


def add_links(rows, addresses, lines):
    """Puts "to" into the rows' lines while the page stays within its limits: a link never costs the page. lib/fmt/pagetree
    holds field text and addresses in one store."""
    store = TEXT_MAX - sum(len(row.get("text", "").encode()) for row in rows)
    spare = TOTAL_MAX - sum(map(len, lines))
    for number, (row, address) in enumerate(zip(rows, addresses), 1):
        if address is None:
            continue
        made = line({**row, "to": address})
        more = len(made) - len(lines[number])
        if len(made) <= LINE_MAX + 1 and len(address) <= store and more <= spare:
            lines[number], store, spare = made, store - len(address), spare - more


def answer(bus, memory, number, names, links, point=None):
    address, rows, known = page(bus, memory, names, links, point)
    address = re.split("[?#]", address)[0]  # what follows can be a sign-in token
    if not usable_address(address):
        raise Unsure("no usable address")
    addresses = [row.pop("to", None) for row in rows]
    head = {"page": 2, "ask": number, "url": address, "items": len(rows)}
    if known:
        head["at"] = list(point)
    lines = [line(head), *map(line, rows), line({"end": len(rows)})]
    add_links(rows, addresses, lines)
    if len(rows) > ITEMS_MAX or max(map(len, lines)) > LINE_MAX + 1 or sum(map(len, lines)) > TOTAL_MAX:
        raise Unsure("the page is too large")
    if sum(len(row.get("text", "").encode()) for row in rows) > TEXT_MAX:
        raise Unsure("the fields hold too much text")
    return b"".join(lines)


def cut(number):
    return line({"page": 2, "ask": number, "url": NO_PAGE, "items": 0}) + line({"cut": True})


def pause_after(seconds):
    return min(PAUSE_MAX, max(WATCH_SECONDS, 4 * seconds), max(0, PERIOD - seconds))


def worker():
    bus, memory, pause = Bus(), Memory(), 0
    while True:
        while not select.select([0], [], [], pause)[0]:
            began = time.monotonic()
            try:
                memory.look(bus)
            except Unsure:
                pass
            pause = pause_after(time.monotonic() - began)
        question = sys.stdin.buffer.readline()
        if not question:
            return
        (number, names, links, point), result = json.loads(question), None
        for _ in range(3):
            try:
                result = answer(bus, memory, number, {plain(name) for name in names}, links, point)
                break
            except Unsure as why:
                print(f"question {number}: {why}", file=sys.stderr, flush=True)
                time.sleep(0.15)
        result = result or cut(number)
        sys.stdout.buffer.write(struct.pack(">I", len(result)) + result)
        sys.stdout.buffer.flush()


# ---- the first process: the line and the clock ----

class Worker:
    def __init__(self):
        self.process = None

    def keep(self):
        """The worker also watches the pages, so it must always run."""
        note_person()
        if not self.process or self.process.poll() is not None:
            self.process = subprocess.Popen([sys.executable, "-I", __file__, "--worker"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0)

    def ask(self, number, names=(), links=False, point=None):
        limit = time.monotonic() + ANSWER_SECONDS
        self.keep()
        try:
            self.process.stdin.write(json.dumps([number, list(names), links, point]).encode() + b"\n")
            size = struct.unpack(">I", self.read(4, limit))[0]
            return self.read(size, limit)
        except (TimeoutError, OSError, EOFError):
            self.process.kill()
            self.process.wait()
            self.process = None
            return cut(number)

    def read(self, size, limit):
        data = b""
        while len(data) < size:
            note_person()  # a whole visit fits into one slow answer
            if os.path.exists(PERSON) or time.monotonic() > limit:
                raise TimeoutError
            if not select.select([self.process.stdout], [], [], 0.2)[0]:
                continue
            piece = os.read(self.process.stdout.fileno(), size - len(data))
            if not piece:
                raise EOFError
            data += piece
        return data


def field_names(text):
    """The names in a question, or None when they are not a list of texts."""
    try:
        names = json.loads(text or b"[]")
    except ValueError:
        return None
    return names if len(names) <= NAMES_MAX and all(isinstance(name, str) for name in names) else None


class Line:
    """The serial line. When nobody listens, an answer is dropped: it must not wait for the next listener."""

    def __init__(self, path):
        self.handle = os.open(path, os.O_RDWR | os.O_NONBLOCK)
        self.poll = select.poll()

    def gone(self, wanted, seconds):
        self.poll.register(self.handle, wanted)
        events = self.poll.poll(max(0, seconds) * 1000)
        return not events or events[0][1] & select.POLLHUP

    def questions(self, meanwhile):
        waiting = b""
        while True:
            meanwhile()
            self.poll.register(self.handle, select.POLLIN)
            events = self.poll.poll(200)
            if not events:
                continue
            if events[0][1] & select.POLLHUP:
                waiting = b""
                time.sleep(0.1)
                continue
            waiting += os.read(self.handle, 4096)
            *lines, waiting = waiting.split(b"\n")
            waiting = waiting if len(waiting) <= QUESTION_MAX else b""
            for text in lines:
                match = re.fullmatch(rb"read (0|[1-9][0-9]{0,9})(?: (\[.*\]))?( links)?(?: at ([0-9]{1,4}) ([0-9]{1,4}))?", text)
                if match and int(match.group(1)) <= 0xFFFFFFFF:
                    yield int(match.group(1)), field_names(match.group(2)), match.group(3) is not None, match.group(4) and (int(match.group(4)), int(match.group(5)))

    def write(self, data):
        limit = time.monotonic() + WRITE_SECONDS
        while data:
            if self.gone(select.POLLOUT, limit - time.monotonic()):
                return
            data = data[os.write(self.handle, data[:4096]):]


def last_reason(number=0):
    """Why this question had no answer. The reasons in this file never hold anything from a page."""
    start = f"question {number}: "
    with open(REASONS, encoding="utf-8", errors="replace") as file:
        rows = [row for row in file.read().split("\n") if row.startswith(start)]
    return rows[-1][len(start):] if rows else f"nothing from Chrome in {ANSWER_SECONDS} s"


def main():
    asked, port, said = Worker(), Line(sys.argv[1]), time.monotonic()
    while not os.path.exists(READY):
        if START_PAGE.encode() in asked.ask(0).split(b"\n", 1)[0]:
            open(READY, "w").close()
            print("desk: ready", flush=True)
        elif time.monotonic() - said > 10:
            said = time.monotonic()
            print(f"desk: not ready yet: {last_reason()}", flush=True)
    told = None
    for number, names, links, point in port.questions(asked.keep):
        silent = names is None or os.path.exists(PERSON)
        result = cut(number) if silent else asked.ask(number, names, links, point)
        if not silent and result == cut(number) and last_reason(number) != told:
            told = last_reason(number)
            print(f"desk: no answer: {told}", flush=True)
        port.write(cut(number) if os.path.exists(PERSON) else result)


if __name__ == "__main__":
    worker() if sys.argv[1] == "--worker" else main()
