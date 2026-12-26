"""Headless browser tests for lib/view/doorpages."""

import base64
import fcntl
import http.client
import http.server
import json
import os
import pathlib
import re
import select
import shutil
import signal
import socket
import subprocess
import tempfile
import threading
import time
import unittest
import urllib.parse

HERE = pathlib.Path(__file__).resolve()
PACKAGE = HERE.parents[1]
PAGE_DIR = PACKAGE / "page"
SOURCE_C = PACKAGE / "src" / "doorpages.c"
BROWSER = os.environ.get("DOORPAGES_BROWSER", "/usr/bin/google-chrome")
PICTURES_DIR = os.environ.get("DOORPAGES_PICTURES", "")

CHALLENGE = "AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8"
USER_ID = "AQIDBAUGBwgJCgsMDQ4PEA"
OTHER_KEY_ID = "AQIDBAUGBwgJCgsMDQ4PEA"
INVITE_CODE = "A" * 43
BIG_ACT = "9223372036854775807"
UNTIL_SEC = 1798761600
ZONE = "America/New_York"
UNTIL_TEXT = "31/12/2026, 19:00:00"
HOUR_LATER_TEXT = "31/12/2026, 20:00:00"

WORDS = {
    "none": "This browser cannot use passkeys. Open this page in a current Safari, Chrome, Edge or Firefox.",
    "stopped": "You stopped, so nothing was done. You can try again.",
    "late": "That took too long, so nothing was done. Try again.",
    "known": "This device already has a passkey for you.",
    "other": "The passkey could not be used. Nothing was done.",
    "changed": "This question has changed. Read it again before you agree.",
    "agreed": "You agreed. There is nothing more to do here.",
    "refused": "You refused. It will not be done.",
    "nothing": "Nothing waits for you.",
    "badcode": "This invitation link is not complete. Ask for a new one.",
    "longname": "This is empty, or it has the wrong length.",
    "copied": "The link is copied.",
    "copy": "Copying did not work. The link is selected: copy it yourself.",
    "bad": "This was not accepted. It may be wrong, used or over. Nothing was done.",
    "signin": "Sign in first.",
    "forbidden": "You may not do this.",
    "gone": "This question is over, or it does not exist. Nothing more can be done here.",
    "many": "Too many tries. Wait 10 minutes, then try again.",
    "later": "The server cannot do this now. Wait a minute, then try again.",
    "noanswer": "No answer came. Check your connection and try again.",
    "afterfinish": "No answer came, so it is not known whether it counted. Load this page again and look.",
    "afteradd": (
        "No answer came, so it is not known whether the passkey was made. "
        "Try to sign in. If that does not work, open this page or your link again."
    ),
    "nolink": (
        "The invitation may have been made, but its link cannot be shown. "
        "If it is in the list of invitations, withdraw it. Then make a new one."
    ),
}

STATIC_FILES = {
    "/door": ("signin.html", "text/html; charset=utf-8"),
    "/door/add": ("add.html", "text/html; charset=utf-8"),
    "/door/waiting": ("waiting.html", "text/html; charset=utf-8"),
    "/door/invite": ("invite.html", "text/html; charset=utf-8"),
    "/door/door.js": ("door.js", "text/javascript; charset=utf-8"),
    "/door/door.css": ("door.css", "text/css; charset=utf-8"),
}


def load_headers():
    text = SOURCE_C.read_text(encoding="utf-8")
    match = re.search(r'const char doorpages_headers\[\]\s*=\s*((?:"(?:[^"\\]|\\.)*"\s*)+);', text)
    if not match:
        raise RuntimeError("doorpages_headers not found in src/doorpages.c")
    joined = "".join(re.findall(r'"((?:[^"\\]|\\.)*)"', match.group(1)))
    joined = joined.replace("\\r\\n", "\r\n")
    rows = []
    for line in joined.split("\r\n"):
        if not line:
            continue
        name, value = line.split(":", 1)
        rows.append((name.strip(), value.strip()))
    if len(rows) != 8:
        raise RuntimeError(f"expected 8 doorpages headers, got {len(rows)}")
    return rows


def b64url_decode(text):
    pad = "=" * ((4 - len(text) % 4) % 4)
    return base64.urlsafe_b64decode(text + pad)


def act_body(text="Approve key 3", beside=None, asker="Ada", until=UNTIL_SEC, allow=None, timeout=300000):
    return {
        "challenge": CHALLENGE,
        "rpId": "localhost",
        "timeout": timeout,
        "allow": [OTHER_KEY_ID] if allow is None else allow,
        "text": text,
        "beside": [] if beside is None else beside,
        "asker": asker,
        "until": until,
    }


def signin_body(timeout=300000):
    return {
        "challenge": CHALLENGE,
        "rpId": "localhost",
        "timeout": timeout,
        "allow": [],
    }


def add_body(exclude=None):
    return {
        "challenge": CHALLENGE,
        "rpId": "localhost",
        "user": {"id": USER_ID, "name": "ada@example.org"},
        "exclude": [] if exclude is None else exclude,
    }


class ScriptedServer(http.server.ThreadingHTTPServer):
    allow_reuse_address = True
    daemon_threads = True

    def __init__(self, headers):
        self.headers_list = headers
        self.lock = threading.Lock()
        self.reset()
        super().__init__(("127.0.0.1", 0), ScriptedHandler)
        self.origin = f"http://localhost:{self.server_address[1]}"

    def reset(self):
        with self.lock:
            self.gets = []
            self.posts = []
            self.queues = {}
            self.defaults = {}

    def queue(self, path, *answers):
        with self.lock:
            self.queues.setdefault(path, []).extend(answers)

    def set_default(self, path, answer):
        with self.lock:
            self.defaults[path] = answer

    def next_answer(self, method, path):
        with self.lock:
            items = self.queues.get((method, path))
            if items:
                return items.pop(0)
            items = self.queues.get(path)
            if items:
                return items.pop(0)
            if (method, path) in self.defaults:
                return self.defaults[(method, path)]
            return self.defaults.get(path)


class ScriptedHandler(http.server.BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        pass

    def send_security_headers(self):
        for name, value in self.server.headers_list:
            self.send_header(name, value)

    def reply_bytes(self, status, content_type, data):
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.send_security_headers()
        self.end_headers()
        self.wfile.write(data)

    def reply_scripted(self, answer):
        if answer is None:
            self.reply_bytes(404, "application/json", b"{}")
            return
        if callable(answer):
            answer = answer()
        if answer == "close":
            self.close_connection = True
            try:
                self.connection.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            self.connection.close()
            return
        if isinstance(answer, tuple) and len(answer) == 3:
            status, body, delay = answer
            time.sleep(delay)
        else:
            status, body = answer
        raw = json.dumps(body).encode("utf-8") if not isinstance(body, (bytes, bytearray)) else body
        self.reply_bytes(status, "application/json", raw)

    def do_GET(self):
        parsed = urllib.parse.urlsplit(self.path)
        with self.server.lock:
            self.server.gets.append(self.path)
        if parsed.path == "/":
            self.reply_bytes(200, "text/html; charset=utf-8", b"<!DOCTYPE html><title>Home</title><p id=home>Home</p>")
            return
        if parsed.path == "/door/waiting/list":
            self.reply_scripted(self.server.next_answer("GET", parsed.path))
            return
        if parsed.path in STATIC_FILES:
            filename, content_type = STATIC_FILES[parsed.path]
            self.reply_bytes(200, content_type, (PAGE_DIR / filename).read_bytes())
            return
        if parsed.path.startswith("/door/act/"):
            self.reply_bytes(200, "text/html; charset=utf-8", (PAGE_DIR / "act.html").read_bytes())
            return
        self.reply_bytes(404, "text/plain; charset=utf-8", b"missing")

    def do_POST(self):
        parsed = urllib.parse.urlsplit(self.path)
        length = int(self.headers.get("Content-Length", "0"))
        raw = self.rfile.read(length).decode("utf-8")
        origin = self.headers.get("Origin")
        with self.server.lock:
            self.server.posts.append({"path": parsed.path, "origin": origin, "raw": raw})
        self.reply_scripted(self.server.next_answer("POST", parsed.path))


class BrowserPipe:
    def __init__(self, browser_path, user_dir):
        ours, theirs = os.pipe(), os.pipe()
        reads, writes = (fcntl.fcntl(end, fcntl.F_DUPFD, 20) for end in (ours[0], theirs[1]))
        self.process = subprocess.Popen(
            [
                "/bin/bash",
                "-c",
                f'exec "$@" 3<&{reads} 4>&{writes}',
                "door",
                browser_path,
                "--headless=new",
                "--remote-debugging-pipe",
                "--no-first-run",
                "--disable-background-networking",
                "--disable-component-update",
                "--disable-sync",
                f"--user-data-dir={user_dir}",
                "about:blank",
            ],
            pass_fds=(reads, writes),
            start_new_session=True,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        os.close(ours[0])
        os.close(theirs[1])
        os.close(reads)
        os.close(writes)
        self.write_fd = ours[1]
        self.read_fd = theirs[0]
        self.buffer = bytearray()
        self.next_id = 1
        self.events = []

    def close(self):
        for fd in (self.write_fd, self.read_fd):
            try:
                os.close(fd)
            except OSError:
                pass
        try:
            os.killpg(self.process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        try:
            self.process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            pass

    def _read_message(self, deadline):
        while True:
            zero = self.buffer.find(b"\x00")
            if zero != -1:
                raw = bytes(self.buffer[:zero])
                del self.buffer[: zero + 1]
                return json.loads(raw.decode("utf-8"))
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TimeoutError("browser pipe timed out")
            ready, _, _ = select.select([self.read_fd], [], [], remaining)
            if not ready:
                raise TimeoutError("browser pipe timed out")
            chunk = os.read(self.read_fd, 65536)
            if not chunk:
                raise RuntimeError("browser pipe closed")
            self.buffer.extend(chunk)

    def send(self, method, params=None, session_id=None, timeout=20.0):
        call_id = self.next_id
        self.next_id += 1
        payload = {"id": call_id, "method": method}
        if params:
            payload["params"] = params
        if session_id:
            payload["sessionId"] = session_id
        os.write(self.write_fd, json.dumps(payload).encode("utf-8") + b"\x00")
        deadline = time.monotonic() + timeout
        while True:
            message = self._read_message(deadline)
            if message.get("id") == call_id:
                if "error" in message:
                    raise RuntimeError(f"CDP {method} failed: {message['error']}")
                return message.get("result", {})
            self.events.append(message)


class DoorpagesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not os.path.exists(BROWSER):
            raise unittest.SkipTest(f"browser missing: {BROWSER}")
        cls.server = ScriptedServer(load_headers())
        cls.thread = threading.Thread(target=cls.server.serve_forever, daemon=True)
        cls.thread.start()
        cls.profile_dir = tempfile.mkdtemp(dir=str(PACKAGE))
        try:
            cls.browser = BrowserPipe(BROWSER, cls.profile_dir)
        except Exception:
            cls.server.shutdown()
            cls.server.server_close()
            shutil.rmtree(cls.profile_dir, ignore_errors=True)
            raise

    @classmethod
    def tearDownClass(cls):
        if hasattr(cls, "browser"):
            cls.browser.close()
        if hasattr(cls, "server"):
            cls.server.shutdown()
            cls.server.server_close()
        if hasattr(cls, "profile_dir"):
            shutil.rmtree(cls.profile_dir, ignore_errors=True)

    def setUp(self):
        self.server.reset()
        created = self.browser.send("Target.createTarget", {"url": "about:blank"})
        self.target_id = created["targetId"]
        attached = self.browser.send("Target.attachToTarget", {"targetId": self.target_id, "flatten": True})
        self.session = attached["sessionId"]
        self.browser.send("Page.enable", session_id=self.session)
        self.browser.send("Runtime.enable", session_id=self.session)
        self.browser.send("WebAuthn.enable", session_id=self.session)
        self.browser.send(
            "WebAuthn.addVirtualAuthenticator",
            {
                "options": {
                    "protocol": "ctap2",
                    "transport": "internal",
                    "hasResidentKey": True,
                    "hasUserVerification": True,
                    "isUserVerified": True,
                    "automaticPresenceSimulation": True,
                }
            },
            session_id=self.session,
        )
        self.addCleanup(self.close_tab)

    def close_tab(self):
        try:
            self.browser.send("Target.closeTarget", {"targetId": self.target_id})
        except Exception:
            pass

    def tearDown(self):
        with self.server.lock:
            posts = list(self.server.posts)
        for post in posts:
            self.assertEqual(post["origin"], self.server.origin, f"bad Origin on {post['path']}: {post['origin']}")
            self.assertNotEqual(post["origin"], "null")

    def cdp(self, method, params=None):
        return self.browser.send(method, params, session_id=self.session)

    def add_script(self, source):
        return self.cdp("Page.addScriptToEvaluateOnNewDocument", {"source": source})["identifier"]

    def remove_script(self, identifier):
        self.cdp("Page.removeScriptToEvaluateOnNewDocument", {"identifier": identifier})

    def eval(self, expression):
        result = self.cdp(
            "Runtime.evaluate",
            {"expression": expression, "returnByValue": True, "awaitPromise": True},
        )
        if "exceptionDetails" in result:
            raise AssertionError(f"JS exception: {result['exceptionDetails']}")
        return result.get("result", {}).get("value")

    def wait_for(self, expression, timeout=10.0):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            try:
                if self.eval(expression):
                    return
            except Exception:
                pass
            time.sleep(0.05)
        raise AssertionError(f"timed out waiting for: {expression}")

    def navigate(self, url):
        self.cdp("Page.navigate", {"url": url})

    def open(self, path, ready="document.body && document.body.dataset.page"):
        self.navigate("about:blank")
        self.wait_for("location.href === 'about:blank'")
        self.navigate(self.server.origin + path)
        self.wait_for(f"document.readyState === 'complete' && Boolean({ready})")

    def set_value(self, elem_id, value):
        self.eval(f"document.getElementById({json.dumps(elem_id)}).value = {json.dumps(value)}")

    def click(self, elem_id):
        self.eval(f"document.getElementById({json.dumps(elem_id)}).click()")

    def text(self, elem_id):
        return self.eval(f"document.getElementById({json.dumps(elem_id)}).textContent")

    def disabled(self, elem_id):
        return self.eval(f"document.getElementById({json.dumps(elem_id)}).disabled")

    def posts(self, path=None):
        with self.server.lock:
            items = list(self.server.posts)
        if path is None:
            return items
        return [item for item in items if item["path"] == path]

    def wait_posts(self, count, path=None):
        def check():
            return len(self.posts(path)) >= count
        deadline = time.monotonic() + 10.0
        while time.monotonic() < deadline:
            if check():
                return self.posts(path)
            time.sleep(0.05)
        raise AssertionError(f"expected {count} posts to {path}, got {len(self.posts(path))}")

    def set_zone(self):
        self.cdp("Emulation.setTimezoneOverride", {"timezoneId": ZONE})
        self.addCleanup(self.cdp, "Emulation.setTimezoneOverride", {"timezoneId": ""})

    def wait_say(self, word):
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS[word])}")

    def assert_whole(self, selector, where):
        cut = self.eval(f"""(() => {{
          const cut = [];
          let node = document.querySelector({json.dumps(selector)});
          for (; node !== document.body; node = node.parentElement) {{
            const size = [node.scrollWidth, node.clientWidth, node.scrollHeight, node.clientHeight];
            if (size[0] !== size[1] || size[2] !== size[3] || size[0] === 0) cut.push([node.tagName, ...size]);
          }}
          return cut;
        }})()""")
        self.assertEqual(cut, [], f"text cut in {where}")

    def make_passkey(self, next_url="/", exclude=None):
        self.server.queue("/door/add/begin", (200, add_body(exclude=exclude)))
        self.server.queue("/door/add/finish", (200, {"next": next_url}))
        self.open("/door/add#" + INVITE_CODE, "!document.getElementById('go').disabled")
        self.set_value("name", "Laptop")
        self.click("go")
        self.wait_for(f"location.pathname === {json.dumps(next_url)}")
        finish = self.posts("/door/add/finish")[-1]
        return json.loads(finish["raw"])["id"]

    def test_a_new_passkey_then_a_sign_in(self):
        self.make_passkey(next_url="/door/waiting")
        add_begin = json.loads(self.posts("/door/add/begin")[0]["raw"])
        self.assertEqual(add_begin, {"way": "invite", "code": INVITE_CODE})
        add_finish = json.loads(self.posts("/door/add/finish")[0]["raw"])
        create_client = json.loads(b64url_decode(add_finish["clientData"]).decode("utf-8"))
        self.assertEqual(create_client["type"], "webauthn.create")
        self.assertEqual(create_client["challenge"], CHALLENGE)

        self.server.queue("/door/waiting/list", (200, {"acts": []}))
        self.server.queue("/door/begin", (200, signin_body()))
        self.server.queue("/door/finish", (200, {"next": "/door/waiting"}))
        self.open("/door", "!document.getElementById('go').disabled")
        self.click("go")
        self.wait_for("location.pathname === '/door/waiting'")
        signin_begin = json.loads(self.posts("/door/begin")[0]["raw"])
        self.assertEqual(signin_begin, {"for": "signin"})
        signin_finish = json.loads(self.posts("/door/finish")[0]["raw"])
        get_client = json.loads(b64url_decode(signin_finish["clientData"]).decode("utf-8"))
        self.assertEqual(get_client["type"], "webauthn.get")
        self.assertEqual(get_client["challenge"], CHALLENGE)
        self.assertEqual(signin_finish["user"], USER_ID)

    def test_an_act_text_with_html_in_it_is_shown_as_text(self):
        evil_text = '<img src=x onerror=alert(1)><b>no</b> & "x"\n'
        evil_beside = "Person 7: <b>Ada</b>"
        self.server.queue("/door/begin", (200, act_body(text=evil_text, beside=[evil_beside])))
        self.open("/door/act/1", "!document.getElementById('act').hidden")
        self.assertEqual(self.text("text"), evil_text)
        self.assertEqual(self.eval("document.getElementById('text').children.length"), 0)
        self.assertEqual(self.eval("document.querySelectorAll('#beside li').length"), 1)
        self.assertEqual(self.eval("document.querySelector('#beside li').textContent"), evil_beside)
        self.assertEqual(self.eval("document.querySelector('#beside li').children.length"), 0)

    def test_the_code_of_an_invitation_leaves_the_address_line(self):
        self.server.queue("/door/add/begin", (200, add_body()))
        self.server.queue("/door/add/finish", (200, {"next": "/"}))
        self.open("/door/add#" + INVITE_CODE, "!document.getElementById('go').disabled")
        self.assertTrue(self.eval("location.href").endswith("/door/add"))
        with self.server.lock:
            gets = list(self.server.gets)
        for path in gets:
            self.assertNotIn(INVITE_CODE, path)
        self.set_value("name", "Laptop")
        self.click("go")
        began = self.wait_posts(1, "/door/add/begin")[0]
        self.assertEqual(json.loads(began["raw"]), {"way": "invite", "code": INVITE_CODE})

    def test_an_agreed_act(self):
        key_id = self.make_passkey()
        self.server.reset()
        body = act_body(allow=[key_id])
        self.server.queue("/door/begin", (200, body), (200, body))
        self.server.queue("/door/finish", (200, {"next": "/door/waiting"}))
        self.open("/door/act/5", "!document.getElementById('go').disabled")
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['agreed'])}")
        self.assertTrue(self.disabled("go"))
        self.assertTrue(self.disabled("refuse"))
        self.assertEqual(len(self.posts("/door/finish")), 1)
        self.assertFalse(self.eval("document.getElementById('next').hidden"))
        self.assertTrue(self.eval("document.getElementById('next').getAttribute('href') === '/door/waiting'"))

    def test_a_touch_that_does_not_count_says_why(self):
        key_id = self.make_passkey()
        self.server.reset()
        body = act_body(allow=[key_id])
        self.server.queue("/door/begin", (200, body), (200, body), (200, body))
        self.server.queue("/door/finish", (403, {"text": "Add a second passkey first."}), (404, {}))
        self.open("/door/act/5", "!document.getElementById('go').disabled")
        self.click("go")
        self.wait_for("document.getElementById('say').textContent === 'Add a second passkey first.'")
        self.assertFalse(self.disabled("go"))
        self.assertFalse(self.disabled("refuse"))
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['gone'])}")
        self.assertTrue(self.disabled("go"))
        self.assertTrue(self.disabled("refuse"))

    def test_an_act_shows_text_asker_and_end(self):
        self.set_zone()
        self.server.queue("/door/begin", (200, act_body(text="Install key 3.", asker="an agent")))
        self.open("/door/act/5", "!document.getElementById('act').hidden")
        self.assertEqual(self.text("text"), "Install key 3.")
        self.assertEqual(self.text("asker"), "an agent")
        self.assertEqual(self.text("until"), UNTIL_TEXT)

    def test_a_changed_act_is_read_again(self):
        self.set_zone()
        key_id = self.make_passkey()
        first = {"text": "First", "beside": ["Person 7: Ada"], "asker": "Ada", "until": UNTIL_SEC}
        cases = [
            ("text", "Second", "First", "Second"),
            ("beside", ["Person 7: Bob"], "Person 7: Ada", "Person 7: Bob"),
            ("asker", "Bob", "Ada", "Bob"),
            ("until", UNTIL_SEC + 3600, UNTIL_TEXT, HOUR_LATER_TEXT),
        ]
        for field, value, before, after in cases:
            self.server.reset()
            old = act_body(allow=[key_id], **first)
            new = act_body(allow=[key_id], **{**first, field: value})
            self.server.queue("/door/begin", (200, old), (200, new))
            self.server.queue("/door/finish", (200, {}))
            self.open("/door/act/5", "!document.getElementById('go').disabled")
            self.assertEqual(self.text(field), before)
            self.click("go")
            self.wait_for("!document.getElementById('go').disabled")
            self.assertEqual(self.text("say"), WORDS["changed"], field)
            self.assertEqual(self.text(field), after)
            self.assertEqual(len(self.posts("/door/begin")), 2)
            self.assertEqual(self.posts("/door/finish"), [])

    def test_a_refused_act(self):
        self.server.queue("/door/begin", (200, act_body()))
        self.server.queue("/door/act/5/refuse", (200, {}))
        self.open("/door/act/5", "!document.getElementById('refuse').disabled")
        self.click("refuse")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['refused'])}")
        self.assertTrue(self.disabled("go"))
        self.assertTrue(self.disabled("refuse"))
        self.assertEqual(len(self.posts("/door/finish")), 0)

    def test_a_large_act_number_stays_exact(self):
        self.server.queue("/door/begin", (200, act_body()))
        self.open(f"/door/act/{BIG_ACT}", "!document.getElementById('act').hidden")
        began = self.wait_posts(1, "/door/begin")[0]
        self.assertEqual(began["raw"], '{"for":"act","act":' + BIG_ACT + "}")

    def test_an_address_without_an_act_number_says_so(self):
        for path in ("/door/act/abc", "/door/act/0"):
            self.server.reset()
            self.open(path, f"document.getElementById('say').textContent === {json.dumps(WORDS['gone'])}")
            self.assertEqual(self.posts(), [])
            self.assertTrue(self.disabled("go"))
            self.assertTrue(self.disabled("refuse"))

    def test_the_first_owner_sends_address_and_code(self):
        self.server.queue("/door/add/begin", (200, add_body()))
        self.server.queue("/door/add/finish", (200, {"next": "/"}))
        self.open("/door/add", "!document.getElementById('go').disabled")
        self.assertFalse(self.eval("document.getElementById('by-code').hidden"))
        self.set_value("address", "ada@example.org")
        self.set_value("code", "K7MP2Q9R")
        self.set_value("name", "Laptop")
        self.click("go")
        self.wait_for("location.pathname === '/'")
        began = json.loads(self.posts("/door/add/begin")[0]["raw"])
        self.assertEqual(began, {"way": "code", "address": "ada@example.org", "code": "K7MP2Q9R"})
        finished = json.loads(self.posts("/door/add/finish")[0]["raw"])
        self.assertEqual(finished["name"], "Laptop")

        self.server.reset()
        self.open("/door/add", "!document.getElementById('go').disabled")
        self.set_value("address", "ada@example.org")
        self.set_value("code", "1234567")
        self.set_value("name", "Laptop")
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['longname'])}")
        self.assertEqual(self.posts(), [])

    def test_a_second_passkey_begins_with_the_old_one(self):
        self.server.queue("/door/add/begin", (200, {"act": "7"}))
        self.server.queue("/door/begin", (200, act_body()))
        self.open("/door/add?for=second", "!document.getElementById('go').disabled")
        self.assertTrue(self.eval("document.getElementById('device').hidden"))
        self.click("go")
        self.wait_for("location.pathname === '/door/act/7'")
        self.assertEqual(self.posts("/door/add/begin")[0]["raw"], '{"way":"second"}')
        act_begin = self.wait_posts(1, "/door/begin")[0]
        self.assertEqual(act_begin["raw"], '{"for":"act","act":7}')

        self.server.reset()
        self.server.queue("/door/add/begin", (200, {"act": "../x"}))
        self.open("/door/add?for=second", "!document.getElementById('go').disabled")
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['later'])}")
        self.assertEqual(self.eval("location.pathname"), "/door/add")

    def test_a_touched_act_brings_the_second_passkey(self):
        self.server.queue("/door/add/begin", (200, add_body()))
        self.server.queue("/door/add/finish", (200, {"next": "/"}))
        self.open(f"/door/add?act={BIG_ACT}", "!document.getElementById('go').disabled")
        self.set_value("name", "Phone")
        self.click("go")
        self.wait_for("location.pathname === '/'")
        self.assertEqual(self.posts("/door/add/begin")[0]["raw"], '{"way":"second","act":' + BIG_ACT + "}")
        self.assertEqual(len(self.posts("/door/add/finish")), 1)

        for bad in ("0", "7x", "12345678901234567890", ""):
            self.server.reset()
            self.open(f"/door/add?act={bad}", f"document.getElementById('say').textContent === {json.dumps(WORDS['gone'])}")
            self.assertEqual(self.posts(), [])

    def test_a_known_device_says_so(self):
        key_id = self.make_passkey()
        self.server.reset()
        script = self.add_script("""
          window.passed = null;
          const realCreate = navigator.credentials.create.bind(navigator.credentials);
          navigator.credentials.create = (options) => {
            window.passed = options.publicKey.excludeCredentials.map((item) => ({
              type: item.type,
              id: Array.from(new Uint8Array(item.id)),
            }));
            return realCreate(options);
          };
        """)
        self.server.queue("/door/add/begin", (200, add_body(exclude=[key_id])))
        self.open("/door/add#" + INVITE_CODE, "!document.getElementById('go').disabled")
        self.set_value("name", "Laptop")
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['known'])}")
        passed = self.eval("window.passed")
        self.assertEqual(len(passed), 1)
        self.assertEqual(passed[0]["type"], "public-key")
        self.assertEqual(passed[0]["id"], list(b64url_decode(key_id)))
        self.assertEqual(len(self.posts("/door/add/finish")), 0)
        self.remove_script(script)

    def test_an_act_offers_the_listed_passkeys_only(self):
        key_id = self.make_passkey()
        self.server.reset()
        script = self.add_script("""
          window.getCalls = 0;
          window.passed = null;
          const realGet = navigator.credentials.get.bind(navigator.credentials);
          navigator.credentials.get = (options) => {
            window.getCalls += 1;
            window.verification = options.publicKey.userVerification;
            window.passed = options.publicKey.allowCredentials.map((item) => ({
              type: item.type,
              id: Array.from(new Uint8Array(item.id)),
            }));
            return realGet(options);
          };
        """)
        body = act_body(allow=[OTHER_KEY_ID, key_id])
        self.server.queue("/door/begin", (200, body), (200, body))
        self.server.queue("/door/finish", (200, {"next": "/"}))
        self.open("/door/act/5", "!document.getElementById('go').disabled")
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['agreed'])}")
        passed = self.eval("window.passed")
        self.assertEqual(len(passed), 2)
        self.assertEqual(passed[0], {"type": "public-key", "id": list(b64url_decode(OTHER_KEY_ID))})
        self.assertEqual(passed[1], {"type": "public-key", "id": list(b64url_decode(key_id))})
        self.assertEqual(self.eval("window.verification"), "required")
        self.assertEqual(json.loads(self.posts("/door/finish")[0]["raw"])["id"], key_id)

        self.server.reset()
        empty = act_body(allow=[])
        self.server.queue("/door/begin", (200, empty), (200, empty))
        self.open("/door/act/5", "!document.getElementById('go').disabled")
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['later'])}")
        self.assertEqual(self.eval("window.getCalls"), 0)
        self.remove_script(script)

    def test_another_fault_has_its_words(self):
        script = self.add_script("""
          navigator.credentials.create = () => Promise.reject(new DOMException("x", "SecurityError"));
        """)
        self.server.queue("/door/add/begin", (200, add_body()))
        self.open("/door/add#" + INVITE_CODE, "!document.getElementById('go').disabled")
        self.set_value("name", "Laptop")
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['other'])}")
        self.assertEqual(len(self.posts("/door/add/finish")), 0)
        self.remove_script(script)

    def test_missing_get_authenticator_data_says_so_and_retries(self):
        script = self.add_script("""
          window.dropAuthData = true;
          const realCreate = navigator.credentials.create.bind(navigator.credentials);
          navigator.credentials.create = async (options) => {
            const key = await realCreate(options);
            if (!window.dropAuthData) return key;
            return {
              id: key.id,
              response: { clientDataJSON: key.response.clientDataJSON },
            };
          };
        """)
        self.server.queue("/door/add/begin", (200, add_body()), (200, add_body()))
        self.server.queue("/door/add/finish", (200, {"next": "/"}))
        self.open("/door/add#" + INVITE_CODE, "!document.getElementById('go').disabled")
        self.set_value("name", "Laptop")
        self.click("go")
        self.wait_say("none")
        self.assertFalse(self.disabled("go"))
        self.assertEqual(len(self.posts("/door/add/finish")), 0)
        said = self.text("say")
        for leaked in ("getAuthenticatorData", "TypeError", "function"):
            self.assertNotIn(leaked, said)
        for post in self.posts():
            for leaked in ("getAuthenticatorData", "TypeError"):
                self.assertNotIn(leaked, post["raw"])
        self.eval("window.dropAuthData = false")
        self.click("go")
        self.wait_for("location.pathname === '/'")
        self.assertEqual(len(self.posts("/door/add/begin")), 2)
        self.assertEqual(len(self.posts("/door/add/finish")), 1)
        self.remove_script(script)

    def test_bad_challenge_says_so_and_retries(self):
        self.make_passkey()
        self.server.reset()
        bad_signin = signin_body()
        bad_signin["challenge"] = "A"
        self.server.queue("/door/begin", (200, bad_signin), (200, signin_body()))
        self.server.queue("/door/finish", (200, {"next": "/door/waiting"}))
        self.server.queue("/door/waiting/list", (200, {"acts": []}))
        self.open("/door", "!document.getElementById('go').disabled")
        self.click("go")
        self.wait_say("later")
        self.assertFalse(self.disabled("go"))
        self.assertEqual(len(self.posts("/door/finish")), 0)
        said = self.text("say")
        for leaked in ("InvalidCharacterError", "atob", "encoded"):
            self.assertNotIn(leaked, said)
        for post in self.posts():
            for leaked in ("InvalidCharacterError", "atob", "encoded"):
                self.assertNotIn(leaked, post["raw"])
        self.click("go")
        self.wait_for("location.pathname === '/door/waiting'")
        self.assertEqual(len(self.posts("/door/begin")), 2)
        self.assertEqual(len(self.posts("/door/finish")), 1)

    def test_an_incomplete_link_says_so(self):
        for size in (42, 44):
            self.server.reset()
            self.open("/door/add#" + ("A" * size), f"document.getElementById('say').textContent === {json.dumps(WORDS['badcode'])}")
            self.assertTrue(self.eval("location.href").endswith("/door/add"))
            self.assertTrue(self.disabled("go"))
            self.assertEqual(self.posts(), [])

    def test_a_name_has_1_to_40_bytes(self):
        self.server.queue("/door/add/begin", (200, add_body()))
        self.server.queue("/door/add/finish", (200, {"next": "/"}))
        self.open("/door/add#" + INVITE_CODE, "!document.getElementById('go').disabled")
        for bad_name in ("", "n" * 41, ("\u00e9" * 20) + "n"):
            self.set_value("name", bad_name)
            self.click("go")
            self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['longname'])}")
            self.assertEqual(self.posts(), [])
        self.set_value("name", "n" * 40)
        self.click("go")
        self.wait_for("location.pathname === '/'")
        self.assertEqual(json.loads(self.posts("/door/add/finish")[0]["raw"])["name"], "n" * 40)

    def test_the_link_can_be_copied(self):
        script = self.add_script("""
          window.clipFail = false;
          window.copiedText = "";
          Object.defineProperty(navigator, "clipboard", {
            configurable: true,
            value: {
              writeText: (value) => {
                if (window.clipFail) return Promise.reject(new Error("no"));
                window.copiedText = value;
                return Promise.resolve();
              },
            },
          });
        """)
        link = f"{self.server.origin}/door/add#{INVITE_CODE}"
        self.server.queue("/door/invite", (200, {"link": link}))
        self.open("/door/invite", "document.body.dataset.page === 'invite'")
        self.set_value("address", "ada@example.org")
        self.set_value("name", "Ada")
        self.click("go")
        self.wait_for("!document.getElementById('made').hidden")
        self.click("copy")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['copied'])}")
        self.assertEqual(self.eval("window.copiedText"), link)

        self.eval("window.clipFail = true")
        self.click("copy")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['copy'])}")
        self.assertTrue(self.eval("document.activeElement === document.getElementById('link')"))
        self.assertEqual(self.eval("document.getElementById('link').selectionStart"), 0)
        self.assertEqual(self.eval("document.getElementById('link').selectionEnd"), len(link))
        self.remove_script(script)

    def test_stopped_and_late_have_their_own_words(self):
        script = self.add_script("""
          window.rejectDelay = 0;
          navigator.credentials.get = () => new Promise((_, reject) => {
            const fail = () => reject(new DOMException("x", "NotAllowedError"));
            if (window.rejectDelay > 0) setTimeout(fail, window.rejectDelay);
            else fail();
          });
        """)
        self.server.queue("/door/begin", (200, signin_body(timeout=300000)))
        self.open("/door", "!document.getElementById('go').disabled")
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['stopped'])}")

        self.server.queue("/door/begin", (200, signin_body(timeout=200)))
        self.eval("window.rejectDelay = 400")
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['late'])}")
        self.remove_script(script)

    def test_a_browser_without_passkeys(self):
        script = self.add_script("delete window.PublicKeyCredential;")
        self.open("/door", f"document.getElementById('say').textContent === {json.dumps(WORDS['none'])}")
        self.assertTrue(self.disabled("go"))
        self.assertEqual(self.posts(), [])

        self.open("/door/add#" + INVITE_CODE, f"document.getElementById('say').textContent === {json.dumps(WORDS['none'])}")
        self.assertTrue(self.disabled("go"))
        self.assertTrue(self.eval("location.href").endswith("/door/add"))
        self.assertEqual(self.posts(), [])

        self.server.queue("/door/begin", (200, act_body(text="Please check")))
        self.server.queue("/door/act/7/refuse", (200, {}))
        self.open("/door/act/7", "!document.getElementById('act').hidden")
        self.assertEqual(self.text("say"), WORDS["none"])
        self.assertTrue(self.disabled("go"))
        self.assertFalse(self.disabled("refuse"))
        self.assertEqual(self.text("text"), "Please check")
        self.click("refuse")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['refused'])}")
        self.assertEqual(len(self.posts("/door/act/7/refuse")), 1)
        self.assertTrue(self.disabled("go"))
        self.remove_script(script)

    def test_each_status_has_its_words(self):
        cases = [
            (400, {}, WORDS["bad"], False),
            (401, {}, WORDS["signin"], True),
            (403, {}, WORDS["forbidden"], False),
            (403, {"text": "Custom refusal."}, "Custom refusal.", False),
            (404, {}, WORDS["gone"], False),
            (409, {}, WORDS["changed"], False),
            (429, {}, WORDS["many"], False),
            (503, {}, WORDS["later"], False),
            ("close", None, WORDS["noanswer"], False),
        ]
        for answer_status, answer_body, expected, has_next in cases:
            self.server.reset()
            if answer_status == "close":
                self.server.queue("/door/begin", "close")
            else:
                self.server.queue("/door/begin", (answer_status, answer_body))
            self.open("/door/act/7", f"document.getElementById('say').textContent === {json.dumps(expected)}")
            self.assertEqual(not self.eval("document.getElementById('next').hidden"), has_next, f"status {answer_status}")
            if has_next:
                self.assertEqual(self.eval("document.getElementById('next').getAttribute('href')"), "/door")

    def test_a_list_that_does_not_come_says_why(self):
        for answer, word, has_next in (((401, {}), "signin", True), ((503, {}), "later", False), ("close", "noanswer", False)):
            self.server.reset()
            self.server.queue("/door/waiting/list", answer)
            self.open("/door/waiting", "!document.getElementById('go').disabled")
            self.wait_say(word)
            self.assertEqual(not self.eval("document.getElementById('next').hidden"), has_next, word)

    def test_no_answer_after_the_touch(self):
        key_id = self.make_passkey()
        self.server.reset()
        body = act_body(allow=[key_id])
        self.server.queue("/door/begin", (200, body), (200, body))
        self.server.queue("/door/finish", "close")
        self.open("/door/act/5", "!document.getElementById('go').disabled")
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['afterfinish'])}")

        self.server.reset()
        self.server.queue("/door/add/begin", (200, add_body()))
        self.server.queue("/door/add/finish", "close")
        self.open("/door/add#" + INVITE_CODE, "!document.getElementById('go').disabled")
        self.set_value("name", "Phone")
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['afteradd'])}")
        self.assertFalse(self.eval("document.getElementById('next').hidden"))
        self.assertEqual(self.eval("document.getElementById('next').getAttribute('href')"), "/door")

        self.server.reset()
        self.server.queue("/door/invite", "close")
        self.open("/door/invite", "document.body.dataset.page === 'invite'")
        self.set_value("address", "ada@example.org")
        self.set_value("name", "Ada")
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['nolink'])}")

    def test_a_lost_yes_never_says_that_nothing_was_done(self):
        key_id = self.make_passkey()
        self.server.reset()
        body = act_body(allow=[key_id])
        self.server.queue("/door/begin", (200, body), (200, body), (404, {}))
        self.server.queue("/door/finish", "close")
        self.open("/door/act/5", "!document.getElementById('go').disabled")
        self.click("go")
        self.wait_say("afterfinish")
        self.assertEqual(len(self.posts("/door/finish")), 1)
        self.open("/door/act/5", "document.getElementById('say').textContent !== ''")
        self.assertNotIn("Nothing was done", self.text("say"))
        self.assertEqual(self.text("say"), WORDS["gone"])
        self.assertTrue(self.disabled("go"))
        self.assertTrue(self.disabled("refuse"))

    def test_a_button_opens_again_after_the_answer(self):
        self.server.set_default("/door/waiting/list", (200, {"acts": []}))
        self.open("/door/waiting", f"document.getElementById('say').textContent === {json.dumps(WORDS['nothing'])}")
        self.click("go")
        self.wait_for("!document.getElementById('go').disabled")
        self.click("go")
        self.wait_for("!document.getElementById('go').disabled")
        with self.server.lock:
            list_gets = [path for path in self.server.gets if path == "/door/waiting/list"]
        self.assertEqual(len(list_gets), 3)

        link = f"{self.server.origin}/door/add#{INVITE_CODE}"
        self.server.queue("/door/invite", (429, {}), (200, {"link": link}))
        self.open("/door/invite", "document.body.dataset.page === 'invite'")
        self.set_value("address", "ada@example.org")
        self.set_value("name", "Ada")
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['many'])}")
        self.click("go")
        self.wait_for("!document.getElementById('made').hidden")
        self.assertEqual(len(self.posts("/door/invite")), 2)
        self.assertEqual(self.eval("document.getElementById('link').value"), link)

    def test_the_newest_waits_last(self):
        acts = [
            {"act": "10", "text": "Ten", "asker": "Ada", "until": UNTIL_SEC},
            {"act": "9", "text": "Nine", "asker": "an agent", "until": UNTIL_SEC + 3600},
            {"act": "100", "text": "Hundred", "asker": "Bob", "until": UNTIL_SEC},
        ]
        self.set_zone()
        self.server.queue("/door/waiting/list", (200, {"acts": acts}), (200, {"acts": []}))
        self.open("/door/waiting", "document.querySelectorAll('#list li').length === 3")
        order = self.eval("Array.from(document.querySelectorAll('#list li a')).map((a) => a.getAttribute('href'))")
        self.assertEqual(order, ["/door/act/9", "/door/act/10", "/door/act/100"])
        shown = "Array.from(document.querySelectorAll('#list li')).map((li) => ['a', '.meta'].map((part) => li.querySelector(part).textContent))"
        self.assertEqual(
            self.eval(shown),
            [["Nine", f"an agent · {HOUR_LATER_TEXT}"], ["Ten", f"Ada · {UNTIL_TEXT}"], ["Hundred", f"Bob · {UNTIL_TEXT}"]],
        )
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['nothing'])}")
        self.assertEqual(self.eval("document.querySelectorAll('#list li').length"), 0)

    def test_the_link_is_shown_once(self):
        link = f"{self.server.origin}/door/add#{INVITE_CODE}"
        self.server.queue("/door/invite", (200, {"link": link}))
        self.open("/door/invite", "document.body.dataset.page === 'invite'")
        self.set_value("address", "ada@example.org")
        self.set_value("name", "Ada")
        self.click("go")
        self.wait_for("!document.getElementById('made').hidden")
        self.assertTrue(self.eval("document.getElementById('form').hidden"))
        self.assertIn("It is not shown again.", self.eval("document.getElementById('made').innerText"))
        self.assertEqual(self.eval("document.getElementById('link').value"), link)
        self.assertEqual(json.loads(self.posts("/door/invite")[0]["raw"]), {"address": "ada@example.org", "name": "Ada"})

        self.server.reset()
        self.server.queue("/door/invite", (200, {"link": "https://other.example/door/add#A"}))
        self.open("/door/invite", "document.body.dataset.page === 'invite'")
        self.set_value("address", "ada@example.org")
        self.set_value("name", "Ada")
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['nolink'])}")
        self.assertTrue(self.eval("document.getElementById('made').hidden"))

        self.server.reset()
        self.open("/door/invite", "document.body.dataset.page === 'invite'")
        long_address = ("a" * (255 - len("@example.org"))) + "@example.org"
        self.set_value("address", long_address)
        self.set_value("name", "Ada")
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['longname'])}")
        self.assertEqual(self.posts(), [])

        self.set_value("address", "ada@example.org")
        self.set_value("name", "a" * 129)
        self.click("go")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['longname'])}")
        self.assertEqual(self.posts(), [])

    def test_a_double_press_sends_once(self):
        self.server.queue("/door/begin", (429, {}, 0.15))
        self.open("/door", "!document.getElementById('go').disabled")
        self.eval("const btn = document.getElementById('go'); btn.click(); btn.click();")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['many'])}")
        self.assertEqual(len(self.posts("/door/begin")), 1)

    def test_another_address_is_never_followed(self):
        self.make_passkey()
        for bad_next in ("//other.example", "/\\other.example", "https://other.example"):
            self.server.reset()
            self.server.queue("/door/begin", (200, signin_body()))
            self.server.queue("/door/finish", (200, {"next": bad_next}))
            self.open("/door", "!document.getElementById('go').disabled")
            self.click("go")
            self.wait_for("location.pathname === '/'")
            self.assertEqual(self.eval("location.origin"), self.server.origin)

    def test_every_post_names_its_origin(self):
        self.server.queue("/door/begin", (200, act_body()))
        self.server.queue("/door/act/5/refuse", (200, {}))
        self.open("/door/act/5", "!document.getElementById('refuse').disabled")
        self.click("refuse")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['refused'])}")
        refuse_post = self.posts("/door/act/5/refuse")[0]
        self.assertEqual(refuse_post["origin"], self.server.origin)

    def test_nothing_is_cut_at_320_px(self):
        self.cdp(
            "Emulation.setDeviceMetricsOverride",
            {"width": 320, "height": 640, "deviceScaleFactor": 1, "mobile": False},
        )
        long_text = "x" * 2048
        pages = [
            ("/door", "!document.getElementById('go').disabled"),
            ("/door/add", "!document.getElementById('go').disabled"),
            ("/door/act/5", "!document.getElementById('act').hidden"),
            ("/door/waiting", "document.querySelectorAll('#list li').length === 1"),
            ("/door/invite", "document.body.dataset.page === 'invite'"),
        ]
        for path, ready in pages:
            self.server.reset()
            if path == "/door/act/5":
                self.server.queue("/door/begin", (200, act_body(text=long_text, beside=["Person 7: Ada"])))
            elif path == "/door/waiting":
                self.server.queue("/door/waiting/list", (200, {"acts": [{"act": "1", "text": long_text, "asker": "Ada", "until": UNTIL_SEC}]}))
            self.open(path, ready)
            for scale in ("100%", "200%"):
                self.eval(f"document.documentElement.style.fontSize = {json.dumps(scale)};")
                expected_px = 16.0 if scale == "100%" else 32.0
                actual_px = float(self.eval("parseFloat(getComputedStyle(document.documentElement).fontSize)"))
                self.assertAlmostEqual(actual_px, expected_px, delta=1.0, msg=f"{path} {scale}")
                fits = self.eval("document.documentElement.scrollWidth <= window.innerWidth")
                self.assertTrue(fits, f"horizontal overflow on {path} at {scale}")
                if path == "/door/act/5":
                    self.assert_whole("#text", f"{path} at {scale}")
                elif path == "/door/waiting":
                    self.assert_whole("#list li a", f"{path} at {scale}")

    def test_the_keyboard_reaches_every_button(self):
        self.server.queue("/door/begin", (200, act_body()))
        self.server.queue("/door/act/5/refuse", (200, {}))
        self.open("/door/act/5", "!document.getElementById('go').disabled")

        def press(key, vk, text=""):
            self.cdp("Input.dispatchKeyEvent", {"type": "keyDown", "key": key, "code": key, "windowsVirtualKeyCode": vk, "text": text})
            self.cdp("Input.dispatchKeyEvent", {"type": "keyUp", "key": key, "code": key, "windowsVirtualKeyCode": vk})

        press("Tab", 9)
        self.assertEqual(self.eval("document.activeElement.id"), "go")
        press("Tab", 9)
        self.assertEqual(self.eval("document.activeElement.id"), "refuse")
        press("Enter", 13, "\r")
        self.wait_for(f"document.getElementById('say').textContent === {json.dumps(WORDS['refused'])}")
        self.assertEqual(len(self.posts("/door/act/5/refuse")), 1)

    def test_responses_send_all_security_headers(self):
        expected = load_headers()
        self.assertEqual(len(expected), 8)
        conn = http.client.HTTPConnection("127.0.0.1", self.server.server_address[1], timeout=5)
        try:
            conn.request("GET", "/door/act/1")
            resp = conn.getresponse()
            resp.read()
            sent = resp.getheaders()
            for header in expected:
                self.assertIn(header, sent)
        finally:
            conn.close()

    def test_a_screen_reader_finds_its_way(self):
        pages = [
            ("/door", "!document.getElementById('go').disabled"),
            ("/door/add", "!document.getElementById('go').disabled"),
            ("/door/act/5", "!document.getElementById('act').hidden"),
            ("/door/waiting", "document.querySelectorAll('#list li').length === 1"),
            ("/door/invite", "document.body.dataset.page === 'invite'"),
        ]
        for path, ready in pages:
            self.server.reset()
            if path == "/door/act/5":
                self.server.queue("/door/begin", (200, act_body()))
            elif path == "/door/waiting":
                self.server.queue("/door/waiting/list", (200, {"acts": [{"act": "1", "text": "Approve key", "asker": "Ada", "until": UNTIL_SEC}]}))
            self.open(path, ready)
            nodes = self.cdp("Accessibility.getFullAXTree")["nodes"]
            live = [node for node in nodes if not node.get("ignored")]
            headings = [node for node in live if node.get("role", {}).get("value") == "heading"]
            self.assertEqual(len(headings), 1, f"{path} headings")
            self.assertTrue(headings[0].get("name", {}).get("value"), f"{path} heading name")
            controls = [node for node in live if node.get("role", {}).get("value") in ("button", "textbox", "searchbox")]
            for control in controls:
                self.assertTrue(control.get("name", {}).get("value"), f"{path} unnamed control: {control}")
            statuses = [node for node in live if node.get("role", {}).get("value") == "status"]
            self.assertTrue(len(statuses) >= 1, f"{path} missing status role")


if PICTURES_DIR:
    def _test_pictures_are_saved(self):
        os.makedirs(PICTURES_DIR, exist_ok=True)
        pages = [
            ("signin", "/door", "!document.getElementById('go').disabled"),
            ("add", "/door/add", "!document.getElementById('go').disabled"),
            ("act", "/door/act/5", "!document.getElementById('act').hidden"),
            ("waiting", "/door/waiting", "document.querySelectorAll('#list li').length === 2"),
            ("invite", "/door/invite", "document.body.dataset.page === 'invite'"),
        ]
        for name, path, ready in pages:
            for width in (320, 768, 1440):
                for scheme in ("light", "dark"):
                    self.server.reset()
                    if name == "act":
                        self.server.queue(
                            "/door/begin",
                            (200, act_body(text="Install key 3 for project 2.", beside=["Person 7: Ada", "Key 3: Deploy key"], asker="Ada")),
                        )
                    elif name == "waiting":
                        self.server.queue(
                            "/door/waiting/list",
                            (200, {"acts": [
                                {"act": "9", "text": "Install key 3 for project 2.", "asker": "Ada", "until": UNTIL_SEC},
                                {"act": "12", "text": "Add person 8 to team 1.", "asker": "an agent", "until": UNTIL_SEC + 3600},
                            ]}),
                        )
                    self.cdp(
                        "Emulation.setDeviceMetricsOverride",
                        {"width": width, "height": 800, "deviceScaleFactor": 1, "mobile": False},
                    )
                    self.cdp(
                        "Emulation.setEmulatedMedia",
                        {"features": [{"name": "prefers-color-scheme", "value": scheme}]},
                    )
                    self.open(path, ready)
                    shot = self.cdp("Page.captureScreenshot", {"format": "png", "captureBeyondViewport": True})
                    out_path = pathlib.Path(PICTURES_DIR) / f"{name}-{width}-{scheme}.png"
                    out_path.write_bytes(base64.b64decode(shot["data"]))
                    self.assertTrue(out_path.stat().st_size > 0)

    DoorpagesTest.test_pictures_are_saved = _test_pictures_are_saved


if __name__ == "__main__":
    unittest.main()
