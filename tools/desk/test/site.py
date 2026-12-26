#!/usr/bin/python3 -I
"""The self-test's own web site on a Unix socket. It never opens a network port. Usage: site.py SOCKET LOG"""
import hashlib
import html
import http.server
import json
import os
import re
import socketserver
import sys
import time
import urllib.parse

HOST = "form.test.example"
EVENTS = {}
FORM = """<!doctype html><html lang=bg><meta charset=utf-8><title>Нова обява</title>
<style>body{font:16px sans-serif;margin:24px 60px}label{display:block;margin-top:12px}
input,textarea,[contenteditable]{width:640px;padding:6px;border:1px solid #888}[contenteditable]{min-height:60px}button{margin:14px 10px 0 0;padding:8px 18px}</style>
<nav><a href="/other">Начало</a> · <span role=status>Signed in as test_user</span></nav><h1>Create event / Ново събитие</h1>
<form id=f method=post action=/submit enctype=multipart/form-data>
<label>Title <input name=title required maxlength=80></label><label>Date <input name=date placeholder=YYYY-MM-DD></label>
<label>Category <select name=cat><option>Music<option>Garden<option>Reading</select></label>
<label><input type=checkbox name=age style="width:auto"> From 12 years</label>
<label>Description <textarea name=body rows=4></textarea></label>
<label id=lr>Notes (rich editor)</label><div contenteditable role=textbox aria-multiline=true aria-labelledby=lr id=rich></div><input type=hidden name=rich>
<label>Picture <input type=file name=pic accept="image/*"></label><div style="height:900px"></div>
<button type=submit id=s>Publish</button></form>
<script>const form=document.getElementById('f');form.onsubmit=()=>{const rich=document.getElementById('rich');rich.normalize();
form.elements.rich.value=[...rich.childNodes].map(line=>line.textContent).join('\\n')}</script></html>"""
# The places are fixed, because the reader lists nothing but the password field here. Its name does not say what it is: only its type does.
# The page tells the log how much was typed, never what.
LOGIN = """<!doctype html><title>Log in</title><style>input,button{position:absolute;left:100px;width:200px;height:30px}</style><h1>Log in</h1>
<input style="top:100px" aria-label=Email autocomplete=username><input style="top:150px" aria-label="House word" type=password id=p>
<p id=copy style="margin-top:250px"></p><button style="top:150px;left:400px" id=show>Show password</button><button style="top:200px;left:400px" id=swap>Show in a new field</button>
<script>new PerformanceObserver(()=>fetch('/painted')).observe({type:'paint',buffered:true});
const field=()=>document.getElementById('p');
addEventListener('input',()=>{document.getElementById('copy').textContent='You typed '+field().value;fetch('/typed/'+field().value.length)});
document.getElementById('show').onclick=()=>{field().type='text';fetch('/shown/'+field().value.length)};
document.getElementById('swap').onclick=()=>{const old=field(),plain=old.cloneNode();plain.type='text';plain.value=old.value;old.replaceWith(plain);
fetch('/shown/'+plain.value.length)}</script>"""
CODE = """<!doctype html><title>One more step</title><h1>One more step</h1><label>Email <input value=someone@form.test.example></label>
<label>Verification code <input autocomplete=one-time-code id=p oninput="fetch('/typed/'+this.value.length)"></label>"""
# A code under a harmless name, a read-only code, a plain field that only looks like dots, and a read-only piece inside an editable region.
VALUES = """<!doctype html><title>Values</title><h1>Values</h1><label>Title <input value="A harmless title"></label>
<label>Number from the app <input value=SECRET-number></label><label>Reference <input readonly value=SECRET-readonly></label>
<label>Dots <input style="-webkit-text-security:disc" value=SECRET-dots></label><label>Long <textarea readonly>SECRET-area</textarea></label>
<div contenteditable role=textbox aria-label=Region>text <span contenteditable=false>SECRET-island</span> text</div>"""
REGION = """<!doctype html><title>Region</title><h1>Region</h1><div contenteditable role=textbox aria-label=Region>
SECRET-around <input type=password aria-label=Inner value=SECRET-inner> after</div>"""
TOKEN = """<!doctype html><title>Token</title><h1>Token</h1><script>history.replaceState(0,'','/token?code=SECRET-query#key=SECRET-hash')</script>"""
# Where links lead: to be given without what follows ? or #, and not at all for the last four.
COVER = """<!doctype html><meta charset=utf-8><title>Cover</title><style>body{margin:0}a,button,div{position:absolute}a,button{left:20px}div{left:0;width:400px;height:40px}</style>
<a href=/hit/free style="top:20px">Free</a>
<a href=/hit/wrapped style="top:60px;width:300px"><p><span>Wrapped</span></p></a>
<div style="top:100px"><a href=/hit/around style="top:10px">Around</a></div>
<a href=/hit/through style="top:160px">Through</a><div style="top:150px;pointer-events:none"></div>
<a href=/hit/white style="top:210px">White</a><div style="top:200px;background:#fff"></div>
<a href=/hit/clear style="top:260px">Clear</a><div style="top:250px;opacity:0"></div>
<div style="top:300px;z-index:1;background:#ddd"></div><a href=/hit/earlier style="top:310px">Earlier</a>
<button style="top:360px">Button</button><a href=/hit/over style="left:0;top:350px;width:400px;height:40px"></a>
<div style="top:400px;height:60px;overflow:auto"><p style="height:200px"></p><a href=/hit/cut style="top:100px">Cut</a></div>
<div style="position:fixed;top:auto;bottom:0;width:100%;height:64px;background:#333"></div><a href=/hit/bar style="top:760px;z-index:-1">Bar</a>
<style>.in{left:0;width:200px;height:24px;margin:0;display:block}</style>
<a href=/hit/parts aria-label=Parts style="top:480px;width:200px"><b class="in part">a word</b></a>
<a href=/hit/card aria-label=Card style="top:530px;width:200px;height:24px"><button class=in>Delete</button></a>
<a href=/hit/script aria-label=Script style="top:580px;width:200px;height:24px"><span class=in>a word</span></a>
<a href=/hit/tick aria-label=Tick style="top:630px;width:200px;height:24px"><input type=checkbox class=in aria-label=Choose></a>
<a href=/hit/label aria-label=Label style="top:680px;width:200px;height:24px"><label class=in><input type=checkbox>words to tick the box</label></a>
<a href=/hit/switch aria-label=Switch style="left:500px;top:20px;width:200px;height:24px" onclick="event.preventDefault()"><label class="in part"><input type=checkbox style="display:none">a switch</label></a>
<a href=/hit/press aria-label=Press style="left:500px;top:70px;width:200px;height:24px"><span class="in part" onmousedown="this.parentNode.removeAttribute('href')">a word</span></a>
<a href=/hit/stop aria-label=Stop style="left:500px;top:120px;width:200px;height:24px"><span class="in part" tabindex=0 onpointerdown="this.parentNode.removeAttribute('href')">a word</span></a>
<script>for(const own of document.querySelectorAll('.in:not(.part)'))own.addEventListener('click',event=>event.preventDefault())</script>
"""
# Three places where the browser opens a window of its own, and a link that lies below two of them.
OWN = """<!doctype html><meta charset=utf-8><title>Own</title><style>body{margin:0}*{position:absolute;left:20px}</style>
<select aria-label=Pick style="top:20px;width:200px"><option>one<option>two<option>three</select><a href=/other style="top:60px">Under</a>
<input type=date aria-label=Day style="top:200px"><a href=/other title="A tip" style="top:400px">Hint</a>"""
LINKS = """<!doctype html><title>Links</title><h1>Links</h1><a href="/other?code=SECRET-query#key=SECRET-hash">Ours</a>
<a href="https://shop.test.example">Bare</a><a href="https://someone:SECRET-user@form.test.example/x">User</a>
<a href="mailto:SECRET-user@form.test.example">Mail</a><a href="javascript:void('SECRET-user')">Script</a><span role=link tabindex=0>Fake</span>"""
# What a person can leave on the screen after a sign-in: a secret, but no password field.
RECOVERY = "<!doctype html><title>Recovery</title><h1>Your recovery codes</h1><p>SECRET-recovery</p>"
# For the viewer's test: tells the log what was typed. Only test characters are typed here, never the marker word.
TYPING = """<!doctype html><title>Typing</title><style>input{position:absolute;left:100px;top:150px;width:900px;height:30px}</style><h1>Typing</h1>
<input aria-label=Text autocomplete=off spellcheck=false id=t oninput="fetch('/text?'+encodeURIComponent(this.value))">"""
QUESTIONS = """<!doctype html><title>Questions</title><a href=/other><img alt=Logo width=80 height=40
src="data:image/gif;base64,R0lGODlhAQABAAAAACH5BAEKAAEALAAAAAABAAEAAAICTAEAOw=="></a><label>When <input type=date id=d></label><button onclick="alert('hello')">Ask</button>
<button onclick="document.getElementById('d').value='2027-01-16'">Fill</button>
<button onclick="window.onbeforeunload=event=>{event.preventDefault();return 1};this.textContent='Changed'">Change</button>"""
# Its style sheet comes after 5 s, and until then Chrome shows no picture of it.
WAITING = """<!doctype html><title>Waiting</title><h1>Waiting</h1>
<script>fetch('/wait').catch(()=>{document.querySelector('h1').textContent='Ended'})</script>"""
HELD = """<!doctype html><title>Held</title><script>let clicks=0,keys=0;
const say=()=>{document.getElementById('count').textContent=`${clicks} clicks, ${keys} keys`};
addEventListener('click',()=>{clicks++;say()});addEventListener('keydown',()=>{keys++;say()});
new PerformanceObserver(()=>fetch('/painted')).observe({type:'paint',buffered:true})</script>
<link rel=stylesheet href='/held.css?STAMP'><h1>Held</h1><p id=count>0 clicks, 0 keys</p>"""
CHALLENGE = """<!doctype html><title>Just a moment...</title><h1>Verify you are human</h1>
<iframe title='Widget containing a security challenge' srcdoc='<input type=checkbox> I am human'></iframe>"""


def rows_page(count):
    return "<!doctype html><title>Rows</title><h1>Rows</h1>" + "".join(f"<button>Row {number}</button>\n" for number in range(count))


def event_page(event):
    clean = {key: html.escape(value) if isinstance(value, str) else value for key, value in event.items()}
    return (f"<!doctype html><meta charset=utf-8><title>{clean['title']}</title><p role=status>Your event is live</p><h1>{clean['title']}</h1>"
            f"<p>{clean['date']}</p><p>{clean['cat']}</p><p style='white-space:pre-line'>{clean['body']}</p>")


class Page(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *_):
        pass

    def log_line(self, **fields):
        with open(sys.argv[2], "a", encoding="utf-8") as log:
            log.write(json.dumps(fields, ensure_ascii=False) + "\n")

    def path_only(self):
        return re.sub(r"^https?://[^/]+", "", self.path)

    def answer(self, body, code=200, extra=()):
        data = body.encode()
        self.send_response(code)
        headers = {"Content-Type": "text/html; charset=utf-8", "Content-Length": str(len(data)), "Connection": "close",
                   "Set-Cookie": "desk_test=signed-in; Max-Age=864000; Path=/", **dict(extra)}
        for name, value in headers.items():
            self.send_header(name, value)
        self.end_headers()
        self.wfile.write(data)
        self.close_connection = True

    def do_GET(self):
        path = self.path_only()
        if path.startswith("/text?"):
            self.log_line(typed=urllib.parse.unquote(path[6:]))
            return self.answer("noted")
        self.log_line(get=path, cookie="desk_test=signed-in" in self.headers.get("Cookie", ""))
        fixed = {"/": FORM, "/login": LOGIN, "/code": CODE, "/values": VALUES, "/region": REGION, "/links": LINKS, "/cover": COVER, "/own": OWN, "/token": TOKEN, "/recovery": RECOVERY, "/typing": TYPING,
                 "/challenge": CHALLENGE, "/waiting": WAITING, "/questions": QUESTIONS, "/other": "<!doctype html><title>Other</title><h1>Other</h1>",
                 "/leave": "<!doctype html><title>Leave</title><a href='https://refused.test.example/'>Away</a><img src='https://refused.test.example/x.png'>"}
        if path == "/held":
            self.answer(HELD.replace("STAMP", str(time.time_ns())))
        elif path.startswith("/held.css"):
            time.sleep(5)
            self.answer("h1{color:navy}", extra=[("Content-Type", "text/css")])
        elif path == "/wait":
            time.sleep(60)
            self.answer("nobody waits for this")
        elif path == "/box":
            self.answer("<!doctype html><title>Refused</title><h1>Refused</h1>", 401, [("WWW-Authenticate", 'Basic realm="House"')])
        elif path in fixed:
            self.answer(fixed[path])
        elif path == "/painted" or re.fullmatch(r"/(typed|shown)/[0-9]+|/hit/[a-z]+", path):
            self.answer("noted")
        elif re.fullmatch(r"/rows/[0-9]{1,4}", path):
            self.answer(rows_page(int(path[6:])))
        elif path.startswith("/event/") and path[7:] in EVENTS:
            self.answer(event_page(EVENTS[path[7:]]))
        else:
            self.answer("not found", 404)

    def do_POST(self):
        body = self.rfile.read(int(self.headers["Content-Length"]))
        edge = re.search("boundary=(.*)", self.headers["Content-Type"]).group(1).encode()
        event = {}
        for part in body.split(b"--" + edge)[1:-1]:
            head, content = part[2:-2].split(b"\r\n\r\n", 1)
            name = re.search(rb' name="([^"]*)"', head).group(1).decode()
            file = re.search(rb'filename="([^"]*)"', head)
            event[name] = {"file": file.group(1).decode(), "sha256": hashlib.sha256(content).hexdigest()} if file else content.decode()
        number = str(len(EVENTS) + 1)
        EVENTS[number] = event
        self.log_line(submitted=event)
        self.answer("", 303, [("Location", f"https://{HOST}/event/{number}")])


class Site(socketserver.ThreadingMixIn, socketserver.UnixStreamServer):
    daemon_threads = True

    def get_request(self):
        return super().get_request()[0], ("guest", 0)


os.umask(0o077)
Site(sys.argv[1], Page).serve_forever()
