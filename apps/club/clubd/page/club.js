const LINE_MS = 1000;
const SLOW_MS = 8000;
const LONG_MS = 10000;
const DRAW_MS = 45000;
const READ_MS = 20000;
const AWAY_MS = 20000;
const BACK_MS = 2000;
const DRAWN_MS = 500;
const MANY_MS = 10000;
const TRIES_MS = [2000, 5000, 10000, 30000];
const CHANCE_MS = 5000;
const NARROW = 599;
const FLAT = 500;
const SIGN_WIDTH = 11;
const FRAMES = 60;
const AT_BYTES = 128;
const ASK_MS = [5000, 15000, 30000, 60000, 125000];
const SURE_MS = 120000;
const KEPT_MS = 604800000;
const ADDRESS = /^\/(?!\/)[a-z\d._/-]*(?:\?(?:after|try)=[\w.,=-]+)?$/;

const LOADING = "Loading";
const SLOW = "Still loading. Keep this page open.";
const SLOWER = "This connection is very slow. Keep the page open, or try again later.";
const LONG = "Still reading";
const CANNOT = "The page could not be drawn. Load it again, or open it in a current Safari, Chrome, Edge or Firefox.";
const REFUSED = "This page could not be shown.";
const LEFT = "Some of this page could not be shown. Load it again. If it stays like this, ask Claude.";
const LOST = "The picture was lost. Tap the page to bring it back, or load it again.";
const OVER = "Your sign-in is over.";
const AWAY = "Connecting again.";
const OFFLINE = "No connection.";
const MANY = "One moment. Too many at once.";
const NO_BUTTON = "This button does not work now. Look at the page.";
const UNSURE = "Not known whether it was done. Look at the page.";
const UNSURE_HERE = "Not known whether it was done. If the button is still here, press it again.";
const ASKING = "Not known yet. Asking again.";
const THERE = "The page you had open";
const BUSY = "One moment. Your last press is still at work.";
const NO_NOTE = "Not sent: this browser cannot note it. Nothing was changed.";

const HARMLESS = "knowhow.read";
const ORDER = ["cannot", "over", "lost", "refused", "away", "was", "left", "wait"];
const TROUBLE = { signs: 1, unsent: 2, left: 3, other: 4, refused: 5, lost: 6, broken: 7, package: 8 };
const NOTED = [[/^Signs no font has/, "signs"], [/it is not sent$/, "unsent"], [/the rest is left out$/, "left"], [/are sorted or filtered$/, "signs"]];

const FIELDS = /^text_input\.js:/;

const TAP = { _press: 1, _go: 2, _back: 3, _next: 4, _first: 4 };
const TAP_END = { drawn: 1, failed: 2, left: 3, hidden: 4 };
const TAPS_KEPT = 8;
const TAPS_SENT = 4;
const TAP_MS = 3600000;

const notes = {};
const troubles = new Set();
const told = new Set();
const feeding = new Map();
const spare = new Map();
const things = new Map();
const drawn = new Set();
const vain = new Set();
const eased = new Set();
let ready = null;
let pages = [];
let goal = null;
let shown = false;
let asking = null;
let leaving = false;
let fresh = false;
let again = false;
let clock = "";
let slow = [];
let failed = 0;
let tries = 0;
let retry = 0;
let hidden = 0;
let tags = 0;
let busy = 0;
let me = null;
let older = false;
let nag = 0;
let mark;
let behind = null;
let trial = null;
let taps = tapWatch();

const byId = (name) => document.getElementById(name);
const coarse = () => matchMedia("(pointer:coarse)").matches;
const reload = () => location.reload();
const top = () => pages.at(-1);
const plain = (at) => at.split("?")[0];
const known = (at) => at.length <= AT_BYTES && ADDRESS.test(at);
const own = (at = location.pathname + location.search) => (known(at) ? at : location.pathname);
const place = (at) => history.replaceState(history.state, "", at);
const mode = (at) => /[?,](try=[\w.]+)/.exec(at)?.[1];
const untried = (at) => at.replace(/([?,])try=[\w.]+(,?)/, (all, sign, more) => (more ? sign : ""));
const seen = () => (clock ? ` You see how it was at ${clock}.` : "");

function tapWatch() {
  const kept = [];
  const begun = new Map();
  let tap = null;
  let missed = 0;
  let numbered = false;
  let able = false;
  const now = () => performance.timeOrigin + performance.now();
  const end = (one, how, seen) => {
    const { asks: [first, second], kind, began, broken } = one;
    if (one === tap) tap = null;
    if (!seen && !first) return;
    if (kept.length >= TAPS_KEPT) {
      missed++;
      return;
    }
    const since = (moment, from = seen?.up ?? began) => (moment ? Math.min(Math.max(Math.round(moment - from), 1), TAP_MS) : 0);
    const times = [first?.sent, first?.answered, second?.sent, second?.answered, seen?.drawn ?? now()].map((moment) => since(moment));
    kept.push([first?.number ?? 0, second?.number ?? 0, since(seen?.reacted, seen?.down), ...times, broken ? TAP_END.failed : how, kind, missed].join("."));
    missed = 0;
  };
  const turns = (tag) => {
    if (tap) end(tap, TAP_END.left);
    tap = begun.get(tag);
    begun.delete(tag);
  };
  return {
    begin(kind, tag) {
      if (numbered && tag) begun.set(tag, { kind, tag, began: now(), asks: [] });
      if (begun.size > TAPS_SENT) begun.delete(begun.keys().next().value);
    },
    turns,
    sent(tag) {
      if (begun.has(tag)) turns(tag);
      if (!tag || tap?.tag !== tag) return null;
      if (tap.asks.length > 1) return (tap = null);
      const one = { sent: now() };
      tap.asks.push(one);
      return one;
    },
    answered(one, { headers }) {
      const number = Number(headers.get("request-number"));
      if (one) Object.assign(one, { answered: now(), number: number > 0 && Number.isSafeInteger(number) ? number : 0 });
    },
    numbers(headers) {
      numbered = Number(headers.get("request-number")) > 0;
    },
    broke(tag) {
      if (tag && tap?.tag === tag) tap.broken = true;
    },
    ended(tag, how) {
      if (tag && tap?.tag === tag) end(tap, TAP_END[how]);
    },
    drawn(seen) {
      able = true;
      const one = [tap, ...begun.values()].find((each) => Number(each?.tag.split("-")[1]) === seen.input);
      begun.delete(one?.tag);
      if (one) end(one, TAP_END.drawn, seen);
    },
    hide() {
      begun.clear();
      if (tap) end(tap, TAP_END.hidden);
      return able && numbered && kept.length > 0;
    },
    told: () => (able && numbered ? kept.splice(0, TAPS_SENT).join() : ""),
  };
}

function felt(step, ...given) {
  try {
    return taps?.[step](...given);
  } catch {
    taps = null;
    return null;
  }
}

function paint() {
  const kind = ORDER.find((name) => notes[name]);
  const note = notes[kind];
  const alone = !shown || Boolean(notes.cannot);
  const stage = byId("stage");
  byId("notice").className = note ? (alone ? "alone" : `band ${note.low || ["away", "wait"].includes(kind) ? "under" : "over"}`) : "gone";
  byId("notice-text").textContent = note?.words ?? "";
  byId("notice-link").textContent = note?.label ?? "";
  byId("notice-link").hidden = !note?.label;
  byId("notice-ok").hidden = note?.label !== "Open";
  stage.inert = alone;
  stage.ariaHidden = alone ? "true" : null;
}

function say(kind, words, label, press, low) {
  notes[kind] = words && { words, label, press, low };
  paint();
}

const fail = (kind, words) => say(kind, words, "Load again", reload);
const noted = (kind, words) => say(kind, words, "OK", () => say(kind, ""));
const hush = (kind) => notes[kind]?.label === "OK" && say(kind, "");
const bar = (on) => byId("stage").classList.toggle("busy", on);
const pressed = (stay) => notes[ORDER.find((kind) => notes[kind])].press(stay);

function parsed(text) {
  try {
    return JSON.parse(text);
  } catch {
    return null;
  }
}

function trouble(kind) {
  if (!told.has(kind)) troubles.add(kind);
}

function stored() {
  const all = new Map(spare);
  try {
    for (let index = localStorage.length - 1; index >= 0; index--) {
      const key = localStorage.key(index);
      if (!key.startsWith("was.")) continue;
      const number = key.slice(4);
      const note = parsed(localStorage.getItem(key));
      if (/^[0-9a-f]{32}$/.test(number) && Number.isFinite(note?.t) && typeof note.m === "string" && typeof note.p === "string" && Date.now() - note.t < KEPT_MS) {
        if (note.t > Date.now()) keep(number, Object.assign(note, { t: Date.now() }));
        all.set(number, note);
      } else localStorage.removeItem(key);
    }
  } catch {
  }
  return all;
}

function keep(number, note) {
  const text = JSON.stringify(note);
  try {
    localStorage.setItem(`was.${number}`, text);
    if (localStorage.getItem(`was.${number}`) === text) {
      spare.delete(number);
      return true;
    }
  } catch {
  }
  spare.set(number, note);
  return false;
}

function forget(number) {
  spare.delete(number);
  try {
    localStorage.removeItem(`was.${number}`);
  } catch {
  }
}

const oldest = () => [...stored()].sort((one, other) => one[1].t - other[1].t);
const mine = () => oldest().filter(([, note]) => me !== "" && note.m === (me ?? ""));
const pending = (note) => !note.o || note.o === "waits";

function wanted() {
  if (older || me === "") return "";
  const all = me === null ? oldest() : mine();
  const due = all.filter(([number, note]) => pending(note) || !things.has(number));
  return due.sort((one, other) => pending(other[1]) - pending(one[1])).slice(0, 8).map(([number]) => number).join(".");
}

function learn(head) {
  if (typeof head.me === "string") me = head.me;
  if (me) stored().forEach((note, number) => note.m !== me && forget(number));
  const all = new Map(mine());
  for (const one of head.was ?? []) {
    const note = all.get(one.number);
    if (!note) continue;
    things.set(one.number, one);
    vain.delete(one.number);
    if (["done", "refused", "waits"].includes(one.outcome)) Object.assign(note, { o: one.outcome, w: String(one.words).slice(0, 200) });
    else if (one.outcome === "unknown" && !note.o && Date.now() - note.t > SURE_MS) Object.assign(note, { o: "unknown", w: UNSURE });
    else continue;
    keep(one.number, note);
  }
  if ([...all.values()].every((note) => note.o)) hush("refused");
}

function tell() {
  const due = [];
  const open = [];
  for (const [number, note] of mine()) {
    if (note.o === "done" && drawn.has(number)) {
      if (!document.hidden) forget(number);
    } else if (note.o || vain.has(number)) due.push([number, note]);
    else if (number !== busy && !eased.has(number)) open.push([number, note]);
  }
  const [number, note] = due[0] ?? open[0] ?? [];
  if (!note) return say("was", "");
  const thing = things.get(number) ?? {};
  const to = thing.address ?? plain(note.p);
  const there = to !== plain(top()?.at ?? "");
  const title = thing.title ?? (there && (note.n || THERE));
  const name = title ? `${title}: ` : "";
  if (!due.length) {
    return say("was", name + (thing.outcome === "open" ? thing.words : ASKING), "OK", () => {
      eased.add(number);
      tell();
    });
  }
  hush("refused");
  const here = !there && note.s && [undefined, "unknown"].includes(note.o);
  const words = `${name}${here ? UNSURE_HERE : note.w ?? UNSURE}${due.length > 1 ? ` (1 of ${due.length})` : ""}`;
  return say("was", words, there ? "Open" : ({ done: "Show", not_done: "Load again" }[note.o] ?? "OK"), (stay) => {
    forget(number);
    tell();
    if (stay) return;
    if (there) go(to);
    else if (note.o === "not_done") reload();
    else look(goal);
  }, here);
}

function plan() {
  clearTimeout(nag);
  const ages = mine().filter(([, note]) => pending(note)).map(([, note]) => Date.now() - note.t);
  const waits = ages.map((age) => ASK_MS.find((step) => step > age) - age).filter((wait) => wait > 0);
  if (waits.length) nag = setTimeout(ask, Math.min(...waits));
}

function settle(sent, began) {
  for (const [number, note] of mine()) {
    if (!note.o && (older || sent.includes(number)) && began - note.t > SURE_MS && things.get(number)?.outcome !== "open") vain.add(number);
  }
  tell();
  plan();
}

async function ask() {
  if (document.hidden || !goal) return;
  const began = Date.now();
  const sent = wanted() && address(true);
  const answer = sent ? await request(sent) : {};
  if (answer.status === 400) older = true;
  if (answer.status === 200) {
    learn(parsed(answer.text.split("\n")[0]) ?? {});
    if (me !== top()?.me) look();
  }
  settle(sent, began);
}

function holding() {
  if (!top()?.stamp || goal.turn) return "";
  return `&from=${top().at}&holds=${pages.map((page) => [page.surface, page.stamp, ...page.weight].join(".")).join(",")}`;
}

let emoji = null;
let charts = "&charts=1";
let emojiLost = 0;

const uiBase = () => document.querySelector("meta[name=\"jui\"]").content;

async function probeEmoji() {
  if (!shown || emoji !== null || emojiLost > 2) return;
  try {
    const { probe, roll } = await import("./emoji.js");
    roll(byId);
    const told = await probe(request, uiBase());
    if (emoji === null) emoji = told;
  } catch {
    emojiLost++;
  }
}

function address(quiet) {
  const letter = parseFloat(getComputedStyle(document.documentElement).fontSize) / 16;
  const room = Math.round(innerWidth / letter);
  const wide = Math.min(Math.max(coarse() && innerHeight < FLAT ? Math.min(room, NARROW) : room, 200), 9999);
  const line = Math.min(Math.max(Math.round(wide / SIGN_WIDTH), 6), 80);
  const report = quiet ? "" : [...troubles].map((kind) => TROUBLE[kind]).sort().join(",");
  const was = wanted();
  return `/look?at=${goal.at}${holding()}&wide=${wide}&line=${line}&ground=${+coarse()}${emoji ? "&emoji=1" : ""}${charts}${report ? `&trouble=${report}` : ""}${was ? `&was=${was}` : ""}`;
}

async function request(target, stop = new AbortController(), full, body, tag) {
  const receipt = target === "/receipt";
  const one = felt("sent", tag);
  const told = (receipt || target.startsWith("/look?at=")) && felt("told");
  const wait = setTimeout(() => stop.abort(), body ? LONG_MS : READ_MS);
  try {
    const answer = await fetch(target, {
      method: body || receipt ? "POST" : "GET", body, keepalive: receipt, credentials: "same-origin", redirect: "manual", cache: full ? "default" : "no-store",
      headers: { ...(body ? { "Content-Type": "application/json" } : { "X-Requested-With": "XMLHttpRequest" }), ...(told && { Felt: told }) }, signal: stop.signal,
    });
    if (answer.type === "opaqueredirect") return { status: 401, text: "" };
    if (!full) {
      const text = await answer.text();
      if (answer.ok && target.startsWith("/look?at=")) felt("numbers", answer.headers);
      felt("answered", one, answer);
      return { status: answer.status, text };
    }
    const type = answer.headers.get("content-type") ?? "";
    if (!answer.ok || answer.redirected || !/^(?:text|application)\/(?:x-)?(?:java|ecma)script(?:\s*;|$)/i.test(type)) return { ok: false, text: "" };
    return { ok: true, text: await answer.text() };
  } catch {
    return { status: 0, text: "" };
  } finally {
    clearTimeout(wait);
  }
}

async function feed(lines) {
  const jui = await ready;
  const tag = `f${++tags}`;
  const url = URL.createObjectURL(new Blob([`${lines.join("\n")}\n`]));
  await new Promise((resolve) => {
    feeding.set(tag, resolve);
    jui.protocol.postMessage({ type: "stream", url, tag });
  });
  URL.revokeObjectURL(url);
}

const answeredTo = (tag) => `{"version":"1.0","juiAnswered":{"press":"${tag}"}}`;
const drop = (page) => JSON.stringify({ version: "1.0", deleteSurface: { surfaceId: page.surface } });

function read(text) {
  const [head, ...lines] = text.split("\n").filter(Boolean);
  const first = JSON.parse(head);
  if (first.stamp) return { ...first, lines, clock: /"as_of":"[^"]*?(\d+:\d+)/.exec(text)?.[1] ?? "" };
  const messages = lines.map((line) => JSON.parse(line));
  const place = messages.findIndex((message) => message.updateDataModel);
  return { title: first.title, surface: first.surface, me: first.me, was: first.was, lines, place, clock: /\d+:\d+/.exec(messages[place].updateDataModel.value._.read_at)?.[0] ?? "" };
}

function parted(page) {
  const held = top();
  if (!held) return page.lines;
  const same = page.lines.map((line, index) => line === held.lines[index]);
  if (held.stamp || page.lines.length !== held.lines.length || same.some((equal, index) => !equal && index !== page.place)) return [...pages.map(drop), ...page.lines];
  return same[page.place] ? [] : [page.lines[page.place]];
}

function laid(page) {
  if (goal.turn) return trial.turned(page, pages, drop);
  const same = page.how === "stay" && page.lines.join() === top().lines.join();
  const old = page.how === "new" ? pages.filter((one) => !one.stamp) : [];
  if (page.how === "stay") pages.pop();
  if (page.how === "new") pages = pages.filter((one) => one.stamp && !page.drop.includes(one.surface));
  pages.push(page);
  return [...(same ? [] : page.lines), ...(trial?.fitted(page) ?? []), ...old.map(drop)];
}

function written(page, from) {
  if (!page.stamp || page.at === own()) return;
  if (goal.push) history.pushState({ from }, "", page.at);
  else place(page.at);
}

function named(page) {
  document.title = page.title || document.title;
  clock = page.clock;
  goal = { at: page.at };
}

function untry(words) {
  for (const page of [goal, ...pages]) page.at = untried(page.at);
  noted("left", words);
}

async function take(text, sent, began, tag) {
  const page = read(text);
  if (page.ended) untry(page.ended);
  page.at = goal.at;
  const from = top()?.at;
  const lines = [...(page.stamp ? laid(page) : parted(page))];
  if (!page.stamp) pages = [page];
  written(page, from);
  named(page);
  learn(page);
  const ended = mine().filter(([number, note]) => note.o === "done" && (note.p === page.at || things.get(number)?.address === plain(page.at)));
  if (tag) lines.push(answeredTo(tag));
  if (lines.length > 0) await feed(lines);
  for (const [number] of ended) drawn.add(number);
  settle(sent, began);
}

function later(wait) {
  clearTimeout(retry);
  retry = setTimeout(() => document.hidden || look(), wait);
}

function away(words) {
  say("away", words, "Try now", look);
  if (tries < TRIES_MS.length) later(TRIES_MS[tries++] + Math.random() * CHANCE_MS);
}

function refused(status) {
  if (status === 401) {
    stored().forEach((note, number) => keep(number, Object.assign(note, { n: "" })));
    return say("over", OVER, "Sign in again", reload);
  }
  if (status === 429) return many();
  if (status === 0 && !navigator.onLine) return away(`${OFFLINE}${seen()}`);
  if (status === 0 || status >= 500) return away(`${AWAY}${seen()}`);
  goal = { at: top()?.at ?? goal.at };
  return fail("refused", REFUSED);
}

function many() {
  say("away", MANY, "Try now", look);
  if (tries++ === 0) later(MANY_MS);
}

function answered(asked) {
  tries = 0;
  for (const kind of asked) {
    troubles.delete(kind);
    told.add(kind);
  }
  for (const kind of ["away", "over", "refused"]) notes[kind] = null;
  paint();
}

function settled() {
  asking?.abort();
  asking = null;
  clearTimeout(retry);
  slow.forEach(clearTimeout);
  bar(false);
  if (shown) say("wait", "");
}

async function look(next, tag) {
  if (notes.cannot || (asking && !next)) return;
  goal = next ?? goal;
  settled();
  const stop = asking = new AbortController();
  const asked = [...troubles];
  const claimed = emoji === true;
  goal.turn &&= trial;
  const tools = mode(goal.at) && import("./try.js").then((all) => all.begin(top, feed), () => null);
  const sent = address();
  const began = Date.now();
  slow = [setTimeout(bar, LINE_MS, true), setTimeout(() => shown && say("wait", LONG), LONG_MS)];
  const answer = await request(sent, stop, 0, undefined, tag);
  trial = await tools;
  if (stop !== asking) return felt("ended", tag, "left");
  settled();
  const asks = claimed || sent.includes("&was=");
  if (answer.status === 400 && (asks || charts)) {
    if (claimed) emoji = false;
    older ||= sent.includes("&was=");
    if (!asks) charts = "";
    return look(goal, tag);
  }
  if (answer.status !== 200) {
    felt("ended", tag, "failed");
    refused(answer.status);
    return settle(sent, began);
  }
  answered(asked);
  try {
    await take(answer.text, sent, began, tag);
    probeEmoji();
    return Boolean(tag);
  } catch {
    felt("ended", tag, "failed");
    refused(200);
  }
}

function reveal(push, tag) {
  const gone = pages.pop();
  felt("turns", tag);
  settled();
  if (push) history.pushState({ from: gone.at }, "", top().at);
  named(top());
  feed(tag ? [drop(gone), answeredTo(tag)] : [drop(gone)]);
  look();
}

function carried(at) {
  const now = mode(goal.at);
  const full = at + (at.includes("?") ? "," : "?") + now;
  return now && !mode(at) && known(full) ? full : at;
}

function go(text, tag, turn) {
  const at = carried(String(text).split("#")[0]);
  hush("left");
  if (!known(at) || (asking && goal.at === at)) return;
  if (top() && !top().stamp) location.assign(at);
  else if (top()?.at === at) look({ at }, tag);
  else if (pages.at(-2)?.at === at) reveal(true, tag);
  else look({ at, push: !turn, turn }, tag);
}

function goBack(to, tag) {
  hush("left");
  const from = history.state?.from;
  const below = pages.at(-2);
  if (leaving) return;
  leaving = Boolean(from) && (!to || plain(from) === to);
  if (leaving) {
    behind = tag;
    history.back();
  } else if (below && plain(below.at) === to) reveal(true, tag);
  else go(to || "/", tag);
}

function came() {
  const at = carried(untried(own()));
  const tag = behind;
  leaving = false;
  behind = null;
  hush("left");
  if (top() && !top().stamp) return;
  place(at);
  if (top()?.at !== at && pages.at(-2)?.at === at) reveal(false, tag);
  else if (top()?.at !== at || goal.at !== at) look({ at }, tag);
}

function listed(name, { list, source, after }, tag) {
  const at = carried(plain(top().at) + (name === "_next" ? `?after=${list ?? source}.${after}` : ""));
  if (known(at)) look({ at }, tag);
}

async function watched() {
  if (document.hidden || busy || notes.over || notes.cannot) return;
  const now = /\d+/.exec((await request("/look?mark")).text)?.[0];
  mark ??= now;
  if (!now || now === mark || asking) return;
  mark = now;
  look();
}

async function anew() {
  if (again) return fail("left", LEFT);
  const gone = pages;
  settled();
  again = true;
  pages = [];
  fresh = true;
  await feed(gone.map(drop));
  fresh = false;
  look(goal);
}

function cannot() {
  trouble("broken");
  fail("cannot", CANNOT);
}

function lost() {
  if (!shown) return cannot();
  trouble("lost");
  fail("lost", LOST);
}

function back() {
  if (!notes.lost) return;
  setTimeout(() => {
    say("lost", "");
    look();
  }, BACK_MS);
}

function judged(error) {
  if (error.code !== "VALIDATION_FAILED") return "other";
  return NOTED.find(([form]) => form.test(error.message))?.[1] ?? "other";
}

const hex = () => [...crypto.getRandomValues(new Uint8Array(16))].map((val) => val.toString(16).padStart(2, 0)).join("");

function release(here, tag, done) {
  if (asking || notes.cannot || top()?.at !== here.at) return felt("ended", tag, "left");
  const out = done ? [] : [`{"version":"1.0","updateDataModel":{"surfaceId":"${here.surface}","path":"/answers","value":[]}}`];
  if (tag) out.push(answeredTo(tag));
  if (out.length) feed(out);
}

async function press(sent, tag, { named, kind }) {
  if (notes.cannot) return;
  const here = top();
  if (busy) {
    noted("refused", BUSY);
    return release(here, tag);
  }
  const note = { t: Date.now(), m: here.me ?? me ?? "", p: here.at, n: String((named === true ? here.title : kind) ?? "").slice(0, 80), s: sent.tap === HARMLESS ? sent.thing : "" };
  if (!keep(sent.number, note) && !note.s) {
    forget(sent.number);
    fail("refused", NO_NOTE);
    return release(here, tag);
  }
  const late = setTimeout(bar, LINE_MS, true);
  busy = sent.number;
  const { status, text } = await request("/press", undefined, 0, JSON.stringify({ ...sent, who: here.me || undefined }), tag);
  if (status !== 200) felt("broke", tag);
  clearTimeout(late);
  busy = 0;
  if (!asking) bar(false);
  const data = parsed(text);
  const shut = [403, 404].includes(status);
  const end = status === 200 ? data?.outcome : shut && "not_done";
  const words = shut ? NO_BUTTON : String(data?.words ?? "").slice(0, 200);
  if (["done", "refused", "waits", "not_done"].includes(end)) keep(sent.number, Object.assign(note, { o: end, w: words }));
  else if ([401, 429].includes(status)) refused(status);
  else if (!end && words) noted("refused", words);
  let told = false;
  if (end === "done") {
    for (const [number, old] of mine()) if (note.s && old.s === note.s && (!old.o || old.o === "unknown")) forget(number);
    told = await look(goal, top()?.at === here.at ? tag : null);
  }
  tell();
  plan();
  return release(here, told ? null : tag, end === "done");
}

async function filled(action) {
  const { fill } = await import("./form.js");
  fill(action, { request, feed, noted, hex, over: refused, here: top(), look: (at = goal.at) => look({ at }) });
}

function acted({ action, error }) {
  const { name = "", context } = action ?? {};
  const raw = action?.metadata?.extensions?.org_simplesoftware_jui_press;
  const hit = /^([0-9a-f]{16})-([1-9]\d{0,9})$/.exec(typeof raw === "string" ? raw : "");
  const num = hit && hit[2] < 2 ** 32 && hit[1] + (+hit[2]).toString(16).padStart(16, 0);
  const tag = num ? raw : null;
  const kind = TAP[/^_[a-z]+/.exec(name)?.[0]];
  if (kind) felt("begin", kind, tag);
  if (/^[a-z]+\./.test(name)) filled(action);
  if (name === "_again") look();
  if (/^_(next|first)$/.test(name)) listed(name, context, tag);
  if (name === "_signin") reload();
  if (name.startsWith("_go")) go(name.slice(4) || context.to, tag, context?.turn);
  if (name === "_try") trial?.listed(context.open);
  if (name.startsWith("_back")) goBack(name.slice(6), tag);
  if (name === "_press") {
    const { tap, thing, seen } = context;
    press({ tap, thing, seen, number: num || hex() }, tag, context);
  }
  if (!error || error.code === "INVALID_ACTION") return;
  const fault = judged(error);
  trouble(fault);
  if (fault === "left") anew();
}

function streamed({ tag, failures }) {
  const more = failures > failed;
  failed = failures;
  feeding.get(tag)?.();
  feeding.delete(tag);
  if (!more || fresh) return;
  trouble("refused");
  anew();
}

function tint(frames) {
  const dot = new OffscreenCanvas(1, 1).getContext("2d");
  dot.drawImage(byId("screen"), 0, 0, 1, 1, 0, 0, 1, 1);
  const [red, green, blue, solid] = dot.getImageData(0, 0, 1, 1).data;
  if (solid === 255) document.documentElement.style.setProperty("--colorBgLayout", `rgb(${red} ${green} ${blue})`);
  else if (frames > 0) requestAnimationFrame(() => tint(frames - 1));
}

function pictured() {
  const stage = byId("stage");
  if (shown || !top() || !stage.querySelector("[data-id]") || stage.querySelector("[aria-busy=\"true\"]")) return;
  shown = true;
  say("wait", "");
  tint(FRAMES);
  probeEmoji();
}

function failing(message) {
  if (message.lost) lost();
  else if (shown && FIELDS.test(message.error)) trouble("package");
  else cannot();
}

function heard(source, message) {
  const { type } = message;
  if (type === "a11y") pictured();
  if (type === "streamed") streamed(message);
  if (type === "error") failing(message);
  if (type === "felt") felt("drawn", message);
  if (type === "action") message.json.split("\n").filter(Boolean).forEach((line) => acted(JSON.parse(line)));
  if (type === "package" && message.loaded === false) {
    trouble("package");
    if (/chart/.test(message.catalog)) {
      charts = "";
      look(goal);
    } else fail("left", LEFT);
  }
}

async function start() {
  const base = uiBase();
  const { startJui } = await import(`${base}js/main.js`);
  return startJui(byId("screen"), {
    core: `${base}jui.wasm`, protocol: `${base}protocol.wasm`, packages: `${base}catalogs/site.json`, layout: `${base}catalogs/site.json`,
    shader: `${base}quad.wgsl`, fonts: `${base}fonts/fonts.json`, theme: "work", scheme: "dark", page: true, felt: true,
    density: coarse() ? "touch" : "comfortable", onMessage: heard,
  });
}

function turned() {
  if (document.hidden) {
    hidden = Date.now();
    while (felt("hide")) request("/receipt");
    return;
  }
  back();
  if (notes.away || Date.now() - hidden > AWAY_MS) look();
  else ask();
}

function waits(words, wait) {
  setTimeout(() => (shown ? null : say("wait", words)), wait);
}

goal = { at: own() };
place(`${location.origin}${goal.at}`);
byId("notice-link").addEventListener("click", () => pressed());
byId("notice-ok").addEventListener("click", () => pressed(true));
byId("screen").addEventListener("pointerdown", back);
matchMedia("(forced-colors: active)").addEventListener("change", () => setTimeout(tint, DRAWN_MS, FRAMES));
document.addEventListener("visibilitychange", turned);
addEventListener("popstate", came);
addEventListener("online", () => (notes.away ? look() : null));
addEventListener("pageshow", (event) => (event.persisted ? look() : null));
say("wait", LOADING);
waits(SLOW, SLOW_MS);
setInterval(watched, MANY_MS);
waits(SLOWER, DRAW_MS);
ready = start();
ready.catch(cannot);
watched();
look();
