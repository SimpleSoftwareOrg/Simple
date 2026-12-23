#!/usr/bin/python3 -I
"""The self-test inside a running guest. Usage: run.py first|again FOLDER, where FOLDER is the throw-away folder of selftest.sh."""
import hashlib
import json
import os
import struct
import subprocess
import sys
import time
import zlib

here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, here)
sys.dont_write_bytecode = True
from desk import KNOWN, Input, NotTaken, Reader, Stop, centre, named, on_screen, pass_warning, reached, settled, start_page, taken  # noqa: E402

SITE = "https://form.test.example"
TITLE = "Дъжд над града: Чай & Мармалад"
BODY = ("Здравей, Пролет! „Чай и мармалад“ – час от 22:00 ч.\nPaint code: жёлтое, no brush 🌳 € 25\n"
        "Второ изречение с дълъг текст, за да видим скоростта.\n\n" * 6).strip()
RICH = "Бележка: вземи чадър ☂ – „да“\nвтори ред\n\nслед празен ред"
SECRETS = {(name, "SECRET-" + name) for name in ("number", "readonly", "dots", "area", "island", "around", "inner", "query", "hash", "recovery", "user")}
WANT = {"title": TITLE, "date": "2027-01-16", "cat": "Garden", "age": "on", "rich": RICH, "body": BODY}

mode, folder = sys.argv[1], sys.argv[2]
run = folder + "/run"
hand, reader = Input(run), Reader(run)
reader.secrets |= SECRETS
hand.move(640, 700)


def passed(name, note=""):
    print(f"  ok  {name}{'  ' + note if note else ''}", flush=True)


def follow_link(path):
    """Changes the start page's link, goes there, and follows it."""
    subprocess.run([here + "/../page.sh", SITE + path, run], check=True)
    hand.click(*centre(start_page(reader, hand, SITE + path)))


def follow_blind(path):
    """The same without the reader: the link has the same place on every start page."""
    subprocess.run([here + "/../page.sh", SITE + path, run], check=True)
    hand.keys("alt", "home")
    time.sleep(3)  # nobody can ask here whether the page stands still
    hand.click(60, 89)
    limit = time.monotonic() + 10
    while not any(row.get("get") == path for row in site_log()):
        if time.monotonic() > limit:
            raise Stop(f"the site was not asked for {path}")
        time.sleep(0.2)
    time.sleep(1)


def open_page(path, what, test):
    follow_link(path)
    taken(reader, f"the click on the link to {path}, {what}", test)
    settled(reader)
    return reader.wait(what, test)


def unknown_certificate():
    subprocess.run([here + "/../page.sh", SITE + "/other", run], check=True)
    pass_warning(reader, hand, SITE + "/other")
    passed("a certificate that nobody signed: Chrome warns")


def painted():
    """How often the page /login has said that its first picture was there."""
    return sum(row.get("get") == "/painted" for row in site_log())


def current(role, name):
    return reader.wait(f"{role} {name}", lambda _, rows: named(rows, role, name))


def fill(name, text):
    hand.click(*centre(current("entry", name)))
    taken(reader, f"the click into {name}, which must have the focus and be empty", lambda _, rows: (row := named(rows, "entry", name)) and row.get("focused") and row["text"].strip("\n") == "")
    began = time.monotonic()
    hand.type(text)
    try:
        taken(reader, f"the text in {name}", lambda _, rows: same(named(rows, "entry", name)["text"], text), 5)
    except NotTaken:
        got = current("entry", name)["text"]
        raise NotTaken(f"{name}: wrote {text!r}, read {got!r}") from None
    passed(f"{name}: exact", f"{len(text)} characters in {time.monotonic() - began:.1f} s")


def same(got, want):
    return got.replace("\r\n", "\n").replace("\xa0", " ").removesuffix("\n") == want


def picture():
    rows = b"".join(b"\0" + b"".join(bytes((x * 255 // 600, y * 255 // 450, 120)) for x in range(600)) for y in range(450))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    data = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 600, 450, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b"")
    with open(run + "/media/picture.png", "wb") as file:
        file.write(data)
    os.chmod(run + "/media/picture.png", 0o644)
    return hashlib.sha256(data).hexdigest()


def site_log():
    with open(folder + "/site.log", encoding="utf-8") as log:
        return [json.loads(text) for text in log]


def form():
    reader.fields = ["Title", "Date", "Category", "Description", "Notes (rich editor)"]
    open_page("/", "the form", lambda url, rows: url == SITE + "/" and named(rows, "button", "Publish"))
    if not reader.wait("the signed-in mark", lambda _, rows: named(rows, "text", "Signed in as test_user")):
        raise Stop("no mark")
    fill("Title", TITLE)
    fill("Date", WANT["date"])
    hand.click(*centre(current("combo", "Category")))
    time.sleep(0.4)
    hand.type("Ga")
    hand.keys("ret")
    taken(reader, "the choice in the drop-down", lambda _, rows: named(rows, "combo", "Category")["text"] == "Garden")
    passed("drop-down: value read back")
    hand.click(*centre(current("check", "From 12 years")))
    taken(reader, "the click on the check box", lambda _, rows: named(rows, "check", "From 12 years")["checked"])
    passed("check box: state read back")
    fill("Description", BODY)
    fill("Notes (rich editor)", RICH)


def choose_picture():
    def chooser(rows, name):
        return next((row for row in rows if row["role"] == "button" and row["name"].startswith("Picture") and name in row["name"]), None)
    left, _, _, _ = (button := reader.wait("the picture button", lambda _, rows: chooser(rows, "No file chosen")))["box"]
    hand.click(left + 40, centre(button)[1])
    time.sleep(1.5)
    hand.type("/media/picture.png")
    time.sleep(0.5)
    hand.keys("ret")
    taken(reader, "the choice of the picture", lambda _, rows: chooser(rows, "picture.png"))
    passed("picture: chosen in the file window")


def publish(sha256):
    if on_screen(current("button", "Publish")):
        raise Stop("the button was meant to be below the screen")
    turns = 0
    while not on_screen(current("button", "Publish")):
        hand.button("wheel-down")
        turns += 1
        if turns > 60:
            raise Stop("scrolling did not reach the button")
    time.sleep(0.4)
    passed("scrolling: button reached", f"{turns} turns of the wheel")
    hand.click(*centre(current("button", "Publish")))
    taken(reader, "the click on Publish", lambda url, rows: url == SITE + "/event/1" and named(rows, "heading", TITLE) and named(rows, "text", "Your event is live"))
    passed("live page: address and title")
    got = next(row["submitted"] for row in site_log() if "submitted" in row)
    for name, want in WANT.items():
        if not same(got.get(name, ""), want):
            raise Stop(f"the site got another {name}: {got.get(name)!r}")
    if got["pic"]["sha256"] != sha256:
        raise Stop("the site got another picture")
    passed("the site received the same texts and the same picture", "SHA-256 " + sha256[:16])


def noted(what, count):
    limit = time.monotonic() + 20
    while not any(row.get("get") == f"/{what}/{count}" for row in site_log()):
        if time.monotonic() > limit:
            raise Stop(f"the page did not note: {what} {count}; its last words: {[row['get'] for row in site_log() if 'get' in row][-3:]}")
        time.sleep(0.1)


def only_sign_in(why):
    """The answer holds password fields without text and nothing else, now and a little later."""
    for _ in range(3):
        address, rows = reader.ask() or (None, [])
        if not rows or any(row["role"] != "password" for row in rows) or "?" in address:
            raise Stop(f"{why}: the reader gave more than the password fields, or nothing")
        time.sleep(0.4)
    passed(f"sign-in page, {why}: only the password field, no value")


def sign_in_pages(password):
    # Places on the page /login, which the reader does not list.
    mail, field, show, swap = (200, 115), (200, 165), (500, 165), (500, 215)
    email = "someone-" + password[5:].lower()
    reader.secrets |= {("password", password), ("email", email), ("code", "4711"), ("email beside a code", "someone@form")}
    reader.fields = ["Email", "House word", "Verification code", "Inner", "Region"]  # naming them must not help

    def type_both():
        for place, text in ((mail, email), (field, password)):
            hand.click(*place)
            time.sleep(0.2)
            hand.type(text)
        noted("typed", len(password))
    open_page("/login", "the password field", lambda _, rows: named(rows, "password", "House word"))
    type_both()
    only_sign_in("as it opens")
    hand.click(*show)
    noted("shown", len(password))
    only_sign_in('after "show password"')

    # A person's turn: nobody asks the reader until the password stands there as plain text.
    for why, button in (('"show password" before the first question', show), ("a new plain field before the first question", swap)):
        before, limit = painted(), time.monotonic() + 30
        follow_link("/login")
        while painted() == before:
            if time.monotonic() > limit:
                raise Stop("the page /login did not show")
            time.sleep(0.1)
        type_both()
        shown = sum(row.get("get", "").startswith("/shown/") for row in site_log())
        hand.click(*button)
        limit = time.monotonic() + 10
        while sum(row.get("get", "").startswith("/shown/") for row in site_log()) != shown + 1:
            if time.monotonic() > limit:
                raise Stop("the button was not pressed")
            time.sleep(0.1)
        only_sign_in(why)

    code = open_page("/code", "the field for the code", lambda _, rows: named(rows, "password", "Verification code"))
    hand.click(*centre(code))
    time.sleep(0.2)
    hand.type("4711")
    noted("typed", 4)
    only_sign_in("a plain field for a code")
    open_page("/region", "the password field in the region", lambda _, rows: named(rows, "password", "Inner"))
    only_sign_in("a password field inside an editable region")
    reader.fields = []


def values():
    """Only a named field has a value. The secrets of the page are looked for in every answer."""
    reader.fields = ["Title"]
    open_page("/values", "the named value", lambda _, rows: (row := named(rows, "entry", "Title")) and row.get("text") == "A harmless title")
    names = {row["name"].strip() for row in reader.ask()[1] if row["role"] == "entry"}
    if not {"Number from the app", "Reference", "Dots", "Long", "Region"} <= names:
        raise Stop("a field is missing")
    reader.fields = []
    if any("text" in row for row in reader.ask()[1]):
        raise Stop("a value without a name in the question")
    passed("values: only for the named field; not a code, a read-only text or dots")
    address = open_page("/token", "the address without its token", lambda url, rows: named(rows, "heading", "Token") and url)
    if address != SITE + "/token":
        raise Stop("the address is not cut")
    passed("address: cut at ? and #")


def links():
    """Where a link leads, only when it is asked for. The secrets in these links are looked for in every answer."""
    rows = open_page("/links", "the links", lambda _, rows: named(rows, "link", "Fake") and rows)
    if any("to" in row for row in rows):
        raise Stop("the address of a link without a question for it")
    reader.links = True
    got = {row["name"].strip(): row.get("to") for row in current_rows() if row["role"] == "link"}
    reader.links = False
    if got != {"Ours": SITE + "/other", "Bare": "https://shop.test.example/", "User": None, "Mail": None, "Script": None, "Fake": None}:
        raise Stop(f"links: {got}")
    passed("links: host and path when asked; nothing after ? or #, no user, no mail address, no script")


def clicked():
    return {row["get"] for row in site_log() if row.get("get", "").startswith("/hit/")}


def cover():
    """The page says beforehand which control a click would reach. Then each one is clicked, to see that it was right."""
    free = {"Free": True, "Wrapped": True, "Around": True, "Through": True, "Parts": True, "Card": False, "Script": False, "Tick": False, "Label": False, "Switch": False, "Press": False, "Stop": False,
            "White": False, "Clear": False, "Earlier": False, "Button": False, "Cut": False, "Bar": False}
    for name, right in free.items():
        row = open_page("/cover", "the page of covers", lambda _, rows: next((row for row in rows if row["name"].strip() == name and row["role"] in ("link", "button")), None))
        if "hit" in row:
            raise Stop("an answer about a point without a question for it")
        said = reached(reader, row, centre(row))
        hand.click(*centre(row))
        limit = time.monotonic() + (10 if right else 1)
        while not (went := "/hit/" + name.lower() in clicked()) and time.monotonic() < limit:
            time.sleep(0.1)
        if said != ("yes" if right else "covered") or went != right:
            raise Stop(f"{name}: said {said}, the click went there: {went}")
    if clicked() != {"/hit/over", *("/hit/" + name.lower() for name, right in free.items() if right)}:  # the link over "Button" got that click
        raise Stop(f"a click arrived late: {clicked()}")
    passed("covers: what the page says about a point is what the click does", f"{len(free)} controls, {sum(free.values())} free")
    row = open_page("/cover", "the page of covers", lambda _, rows: named(rows, "link", "Free"))
    for name, inner in (("Card", ("button", "Delete")), ("Tick", ("check", "Choose"))):
        reader.point = centre(current("link", name))
        marked = reader.wait(name, lambda _, rows: KNOWN[reader.number] and [(one["role"], one["name"]) for one in rows if "hit" in one])
        reader.point = None
        if inner not in marked or any(role == "link" for role, _ in marked):
            raise Stop(f"{name}: marked are {marked}")
    passed("covers: a control inside a link is named, and the link is not")
    if [reached(reader, row, point) for point in ((1280, 20), (20, 800), (9999, 9999))] != ["not known"] * 3:
        raise Stop("an answer about a point outside the screen")
    passed("covers: outside the screen it is not known")


def own_windows():
    """An open list, a date picker and a tool tip lie over the page, but not in it."""
    def said():
        return reached(reader, row, centre(row))
    for name, role, opener in (("list", "combo", "Pick"), ("date picker", "button", "Show date picker Day"), ("tool tip", "link", "Hint")):
        row = open_page("/own", "the page with windows of the browser", lambda _, rows: named(rows, "link", "Under"))
        if said() != "yes":
            raise Stop(f"{name}: the link is not free before")
        place = centre(current(role, opener))
        hand.move(*place) if name == "tool tip" else hand.click(*place)
        limit = time.monotonic() + 8
        while said() != "covered":
            if time.monotonic() > limit:
                raise Stop(f"{name}: said {said()} while it is open")
            time.sleep(0.3)
        hand.move(700, 700)
        if name != "tool tip":
            hand.keys("esc")
        limit = time.monotonic() + 8
        while said() != "yes":
            if time.monotonic() > limit:
                raise Stop(f"{name}: said {said()} after it was closed")
            time.sleep(0.3)
    passed("windows of the browser cover the page while they are open", "list, date picker, tool tip")


def held():
    """A page whose first picture comes 5 s late: a click or a key before it is lost, so both must wait for it."""
    open_page("/held", "the page whose picture comes late", lambda _, rows: named(rows, "text", "0 clicks, 0 keys"))
    hand.click(640, 500)
    taken(reader, "the first click on the page", lambda _, rows: named(rows, "text", "1 clicks, 0 keys"))
    hand.keys("a")
    taken(reader, "the first key on the page", lambda _, rows: named(rows, "text", "1 clicks, 1 keys"))
    passed("a page whose first picture comes late: the first click and the first key arrive")


def current_rows():
    return reader.wait("the page", lambda _, rows: rows)


def silent(why):
    for _ in range(4):
        if reader.ask() is not None:
            raise Stop(f"the reader answered {why}")
        time.sleep(0.3)


def person():
    open_page("/other", "the other page", lambda _, rows: named(rows, "heading", "Other"))
    mark = run + "/config/person"
    open(mark, "w").close()
    silent("while a person is at the screen")
    follow_blind("/recovery")
    silent("while a person is at the screen")
    os.remove(mark)
    silent("about the page that the person left")
    passed("a person at the screen: no answer, also not about the page they leave")
    open_page("/other", "the page after a new load", lambda _, rows: named(rows, "heading", "Other"))
    passed("after a new load the page is read again")
    hand.keys("alt", "home")
    reader.wait("the start page", lambda url, rows: named(rows, "link", "Open the job page"))
    open(mark, "w").close()
    time.sleep(1.5)
    os.remove(mark)
    time.sleep(3)  # the reader's next look counts every page that is open then as the person's
    open_page("/other", "the page after a person left the start page", lambda _, rows: named(rows, "heading", "Other"))
    passed("a person who leaves the start page: read again after Alt+Home")


def sign_in_box():
    """The box that Chrome itself shows when a site answers 401."""
    reader.fields = ["Username"]
    follow_link("/box")
    reader.wait("the password field of the box", lambda _, rows: [row for row in rows if row["role"] == "password"])
    hand.type("SECRET-user")
    only_sign_in("Chrome's own box")
    reader.fields = []
    hand.keys("esc")
    reader.wait("the refused page", lambda _, rows: named(rows, "heading", "Refused"))


def stops():
    open_page("/challenge", "the challenge", lambda _, rows: named(rows, "heading", "Verify you are human") and [row for row in rows if row["role"] == "frame"])
    passed("challenge page: heading and frame reported")


def questions():
    def parts(rows):
        return [row["text"] for row in rows if row["role"] == "entry" and row["name"].endswith(" When")]
    reader.fields = ["Month When", "Day When", "Year When"]
    open_page("/questions", "an empty date", lambda _, rows: parts(rows) == ["", "", ""])
    current("link", "Logo")
    hand.click(*centre(current("button", "Fill")))
    taken(reader, "the click on Fill", lambda _, rows: parts(rows) == ["01", "16", "2027"])
    passed("date field: empty and filled")

    def asked(name):
        return reader.wait(name, lambda _, rows: named(rows, "dialog", name))
    hand.click(*centre(current("button", "Ask")))
    asked("form.test.example says")
    hand.keys("ret")
    hand.click(*centre(current("button", "Change")))
    current("button", "Changed")
    hand.keys("alt", "home")
    asked("Leave site?")
    hand.keys("ret")
    reader.wait("the start page", lambda url, rows: named(rows, "link", "Open the job page"))
    passed("questions of the browser: reported as a dialog")


def refused_host():
    link = open_page("/leave", "the link away", lambda _, rows: named(rows, "link", "Away"))
    hand.click(*centre(link))
    time.sleep(2)
    if any("refused.test.example" in str(row) for row in site_log()):
        raise Stop("a refused host reached the site")
    said = subprocess.run([here + "/../filter/filter.sh", "log", "selftest"], stdout=subprocess.PIPE, text=True, check=True).stdout
    lines = [text.split(" ") for text in said.split("\n") if text and text.split(" ")[1] != "-"]
    if not any(text[1] == "refused.test.example" and text[-1] == "not-listed" for text in lines):
        raise Stop("the filter did not refuse the other host")
    if any(text[-1] == "-" and text[1] != "form.test.example" for text in lines):
        raise Stop("the filter let another host through")
    passed("refused host: not reached", f"{sum(text[-1] != '-' for text in lines)} connections refused in all")


def filter_anew():
    """A new list of hosts starts the filter anew. A page that is not told waits for its answer, and Chrome sends the next click into the dead connection."""
    open_page("/waiting", "the page that waits", lambda _, rows: named(rows, "heading", "Waiting"))
    limit = time.monotonic() + 10
    while not any(row.get("get") == "/wait" for row in site_log()):
        if time.monotonic() > limit:
            raise Stop("the page did not ask for what it waits for")
        time.sleep(0.2)
    subprocess.run([here + "/../filter/filter.sh", "start", "selftest", folder + "/hosts"], check=True, stdout=subprocess.DEVNULL,
                   env={**os.environ, "DESK_FILTER_NETWORK": "container:desk-world-selftest"})
    reader.wait("the end of the connection", lambda _, rows: named(rows, "heading", "Ended"))
    open_page("/other", "the next page", lambda _, rows: named(rows, "heading", "Other"))
    passed("filter started anew: the page hears that its connection has ended, the next page loads")


def sizes():
    reader.slowest = 0
    open_page("/rows/900", "900 buttons", lambda _, rows: named(rows, "button", "Row 899"))
    rows = reader.ask()[1]
    passed("large page", f"{len(rows)} items, slowest answer {reader.slowest:.1f} s")
    follow_link("/rows/2100")
    time.sleep(3)
    began = time.monotonic()
    if reader.ask() is not None or time.monotonic() - began > 5:
        raise Stop("a page over the limit was not cut within 5 s")
    passed("page over 2,000 items: cut", f"{time.monotonic() - began:.1f} s")


def first():
    with open(folder + "/password") as file:
        password = file.read()
    unknown_certificate()
    form()
    sha256 = picture()
    choose_picture()
    publish(sha256)
    sign_in_pages(password)
    held()
    values()
    links()
    cover()
    own_windows()
    person()
    sign_in_box()
    stops()
    questions()
    refused_host()
    filter_anew()
    sizes()


def again():
    seen = len(site_log())
    open_page("/", "the form", lambda url, rows: named(rows, "button", "Publish"))
    if not any(row.get("get") == "/" and row["cookie"] for row in site_log()[seen:]):
        raise Stop("the sign-in was not kept")
    passed("second start: the sign-in is still there")


try:
    first() if mode == "first" else again()
except (Stop, OSError) as why:
    print(f"  FAILED  {why}", flush=True)
    keep = os.environ.get("DESK_FAILURE")
    if keep:
        try:
            hand.picture(keep + "/screen.png", reader)
        except (Stop, OSError) as none:
            print(f"  {none}", flush=True)
    sys.exit(1)
