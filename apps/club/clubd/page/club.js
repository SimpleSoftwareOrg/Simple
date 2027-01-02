import { makeNotes, makeRate } from "./notes.js";
import { makePressLine } from "./press.js";

const LINE_MS = 1000, SLOW_MS = 8000, LONG_MS = 10000, DRAW_MS = 45000, READ_MS = 20000;
const AWAY_MS = 20000, BACK_MS = 2000, DRAWN_MS = 500, CHANCE_MS = 5000;
const TRIES_MS = [2000, 5000, 10000, 30000], ASK_MS = [5000, 15000, 30000, 60000, 125000];
const NARROW = 599, FLAT = 500, SIGN_WIDTH = 11, AT_BYTES = 128, SURE_MS = 120000;
const ADDRESS = /^\/(?!\/)[a-z\d._/-]*(?:\?(?:after|try)=[\w.,=-]+)?$/;
const SCRIPT_TYPE = /^(?:text|application)\/(?:x-)?(?:java|ecma)script(?:\s*;|$)/i;

const LOADING = "Loading", SLOW = "Still loading. Keep this page open.", LONG = "Still reading", REFUSED = "This page could not be shown.";
const SLOWER = "This connection is very slow. Keep the page open, or try again later.", OVER = "Your sign-in is over.", AWAY = "Connecting again.";
const CANNOT = "The page could not be drawn. Load it again, or open it in a current Safari, Chrome, Edge or Firefox.";
const LEFT = "Some of this page could not be shown. Load it again. If it stays like this, ask Claude.";
const LOST = "The picture was lost. Tap the page to bring it back, or load it again.", OFFLINE = "No connection.";
const NO_BUTTON = "This button does not work now. Look at the page.";
const ASKING = "Not known yet. Asking again.", THERE = "The page you had open";
const UNSURE = "Not known whether it was done. Look at the page.", BUSY = "One moment. Your last press is still at work.";
const UNSURE_HERE = "Not known whether it was done. If the button is still here, press it again.";
const NO_NOTE = "Not sent: this browser cannot note it. Nothing was changed.";
const UNSENT = "Not sent. It waited too long.";
const HARMLESS = "knowhow.read";
const ORDER = ["cannot", "over", "lost", "refused", "away", "was", "left", "wait"];
const TROUBLE = { signs: 1, unsent: 2, left: 3, other: 4, refused: 5, lost: 6, broken: 7, package: 8 };
const NOTED = [
  [/^Signs no font has/, "signs"], [/it is not sent$/, "unsent"], [/the rest is left out$/, "left"], [/are sorted or filtered$/, "signs"],
];
const FIELDS = /^text_input\.js:/;
const TAP = { _press: 1, _go: 2, _back: 3, _next: 4, _first: 4 };

const notes = {}, troubles = new Set(), told = new Set(), feeding = new Map(), things = new Map(), drawn = new Set(), vain = new Set(), eased = new Set();
const defer = [], stuck = new Set();
let ready, pages = [], goal, shown, asking, leaving, fresh, again, clock = "", slow = [], failed = 0, tries = 0, retry = 0, hidden = 0, tags = 0, busy = 0, me = null;
let emoji = null, quietSince = 0, quietTimer = 0;
const drawnAt = {}; // By surface: the page that stood there last.
let older, nag = 0, mark, behind, trial, navSeq = 0, keptSeq = 0, down, numbered, gone = 0, charts = "&charts=1", later, askTag, pressTag, pressFrom = "", live = 0, markAt = 0, filling = 0, ownPresses = 0, agreed, laterLost = 0, counted;

const byId = (n) => document.getElementById(n), coarse = () => matchMedia("(pointer:coarse)").matches, reload = () => location.reload();
const top = () => pages.at(-1), pressing = () => !!(busy || filling), under = () => (pressing() || pages.at(-2)?.past ? null : pages.at(-2)), plain = (at) => at.split("?")[0], known = (at) => at.length <= AT_BYTES && ADDRESS.test(at);
const own = (at = location.pathname + location.search) => (known(at) ? at : location.pathname), place = (at) => history.replaceState(history.state, "", at);
const mode = (at) => /[?,](try=[\w.]+)/.exec(at)?.[1], untried = (at) => at.replace(/([?,])try=[\w.]+(,?)/, (_, s, m) => (m ? s : ""));
const seen = () => (clock ? ` You see how it was at ${clock}.` : ""), felt = (step, ...given) => (gone ? null : later?.felt(step, ...given) ?? null);
const drop = (p) => `{"version":"1.0","deleteSurface":{"surfaceId":"${p.surface}"}}`;
const answeredTo = (tag) => `{"version":"1.0","juiAnswered":{"press":"${tag}"}}`;
const uiBase = () => document.querySelector("meta[name=\"jui\"]").content, ls = (k, d) => later?.state(k, d), flags = (d) => !gone && ls("flags", d);
const after = setTimeout, stopT = clearTimeout, nowMs = Date.now, hid = () => document.hidden;
const showAge = (w = ls("age", top())) => (shown || w) && say("wait", w || "", "", null, true);
const answerTag = (t, h) => (h && felt("ended", t, h), t && !notes.cannot && feed([answeredTo(t)]));
const stopNav = () => (settled(), clear("nav")), first = (t) => parsed(t.split("\n")[0]), clamp = (v, lo, hi) => Math.min(Math.max(v, lo), hi);
const bad = () => gone || notes.over || notes.cannot, otherWho = (m, k) => me !== null && (typeof m === "string" ? m !== me : !!(k && me));
const rate = makeRate(LONG_MS, after, stopT, (g) => (g ? look(g, askTag) : !bad() && !hid()));
const quiet = (st) => st === 429 || (shown && (st === 503 || st === 409));
const dropAskTag = (how) => { const old = askTag; askTag = null; if (old) answerTag(old, how); };
const stopQuiet = () => { stopT(quietTimer); quietTimer = 0; quietSince = 0; };
const showQuietAway = () => { quietTimer = 0; if (!bad() && shown && quietSince && rate.waiting()) say("away", AWAY + seen(), "Try now", look); };
function leave() { if (!gone) { gone = 1; navSeq++; settled(); rate.stop(); stopQuiet(); stopT(nag); ls("clear", "stop"); reload(); } }
function clear(how, info) {
  const w = ls("clear", [how, info]);
  if (how === "failed" || how === "over") {
    if (how === "over") { rate.clearGoal(); stopQuiet(); }
    if (!quiet(info?.status) || !shown || goal?.at === top()?.at) dropAskTag("failed");
    if (w !== undefined) showAge(w);
  } else if (how === "nav") dropAskTag("left");
}
const hdr = (n) => ({ get: (k) => (k === "request-number" && n ? String(n) : null) });
const empty = (f) => (f ? { ok: false, text: "" } : { status: 0, text: "", after: 0, requestNumber: 0 });

function paint() {
  if (gone) return;
  const k = ORDER.find((n) => notes[n]), n = notes[k], alone = !shown || !!notes.cannot, st = byId("stage"), lk = byId("notice-link");
  byId("notice").className = n ? (alone ? "alone" : `band ${n.low || k === "away" || k === "wait" ? "under" : "over"}`) : "gone";
  byId("notice-text").textContent = n?.words ?? "";
  lk.textContent = n?.label ?? ""; lk.hidden = !n?.label;
  byId("notice-ok").hidden = n?.label !== "Open";
  st.inert = alone; st.ariaHidden = alone || null;
}

function say(kind, words, label, press, low) { notes[kind] = words && { words, label, press, low }; paint(); }
const fail = (kind, words) => say(kind, words, "Load again", reload);
const noted = (kind, words) => say(kind, words, "OK", () => say(kind, ""));
const hush = (kind) => notes[kind]?.label === "OK" && say(kind, "");
const bar = (on) => !gone && byId("stage").classList.toggle("busy", on), pressed = (s) => !gone && notes[ORDER.find((k) => notes[k])].press(s), trouble = (k) => told.has(k) || troubles.add(k);

const { parsed, stored, read, keep, forget, mine: mineOf, pending, wanted: wantedOf, renew } = makeNotes();
const mine = () => mineOf(me), wanted = () => wantedOf(me, older, things), isLook = (t) => t.startsWith("/look?at=");

function learn(head) {
  if (me === null && typeof head.me === "string") { me = head.me; flags({ me: me || null }); }
  if (me) stored().forEach((n, k) => n.m !== me && forget(k));
  const all = new Map(mine());
  for (const w of head.was ?? []) {
    const n = all.get(w.number), o = w.outcome;
    if (!n) continue;
    things.set(w.number, w); vain.delete(w.number);
    if (["done", "refused", "waits"].includes(o)) {
      if (o === "done" && n.o !== "done") w.number === busy ? pressDone(busy) : afterPress("own");
      keep(w.number, { ...n, o, w: String(w.words).slice(0, 200) });
    } else if (o === "unknown" && !n.o && nowMs() - n.t > SURE_MS) keep(w.number, { ...n, o, w: UNSURE });
  }
  if ([...all.values()].every((n) => n.o)) hush("refused");
}

function tell() {
  const d = [], o = [];
  for (const [k, n] of mine()) {
    if (n.q) continue;
    if (n.o === "done" && drawn.has(k)) hid() || forget(k);
    else if (n.o === "done" && pressLine.holds(k)) continue;
    else if (n.o || vain.has(k)) d.push([k, n]);
    else if (k !== busy && !eased.has(k)) o.push([k, n]);
  }
  const [k, n] = d[0] ?? o[0] ?? [];
  if (!n) return say("was", "");
  const th = things.get(k) ?? {}, to = th.address ?? plain(n.p), tr = to !== plain(top()?.at ?? "");
  const nm = th.title ?? (tr && (n.n || THERE)), pr = nm ? `${nm}: ` : "";
  if (!d.length) return say("was", pr + (th.outcome === "open" ? th.words : ASKING), "OK", () => (eased.add(k), tell()));
  hush("refused");
  const hr = !tr && n.s && [undefined, "unknown"].includes(n.o);
  const w = `${pr}${hr ? UNSURE_HERE : n.w || (n.o === "done" ? "Done." : UNSURE)}${d.length > 1 ? ` (1 of ${d.length})` : ""}`;
  return say("was", w, tr ? "Open" : ({ done: "Show", not_done: "Load again" }[n.o] ?? "OK"), (stay) => {
    forget(k); tell(); stay || (tr ? go(to) : n.o === "not_done" ? reload() : look(goal));
  }, hr);
}

function plan() {
  stopT(nag);
  const t = nowMs(), w = mine().filter(([, n]) => pending(n)).map(([, n]) => ASK_MS.find((s) => s > t - n.t) - (t - n.t)).filter((x) => x > 0);
  if (w.length) nag = after(ask, Math.min(...w));
}

function settle(sent, began) {
  for (const [k, n] of mine()) if (!n.q && !n.o && (older || sent.includes(k)) && began - n.t > SURE_MS && things.get(k)?.outcome !== "open") vain.add(k);
  tell(); plan();
}

async function ask() {
  if (gone || hid() || !goal) return;
  const began = nowMs(), sent = wanted() && address(true), w = sent && rate.waitMs(false, false);
  if (w > 0) { stopT(nag); nag = after(ask, w); return; }
  if (sent) rate.noteLook(false);
  const ans = sent ? await request(sent) : {};
  if (gone) return;
  if (ans.status === 400) older = true;
  if (ans.status === 200) { learn(first(ans.text) ?? {}); if (me !== top()?.me) look(); }
  settle(sent, began);
}

const holding = () => (!top()?.stamp || goal.turn ? "" : `&from=${top().at}&holds=${pages.map((p) => [p.surface, p.stamp, ...p.weight].join(".")).join(",")}`);
function layoutQuery() {
  const room = Math.round(innerWidth / (parseFloat(getComputedStyle(document.documentElement).fontSize) / 16));
  const w = clamp(coarse() && innerHeight < FLAT ? Math.min(room, NARROW) : room, 200, 9999);
  return `wide=${w}&line=${clamp(Math.round(w / SIGN_WIDTH), 6, 80)}&ground=${+coarse()}${emoji ? "&emoji=1" : ""}${charts}`;
}
const plainLook = () => `/look?at=${goal.at}${holding()}&${layoutQuery()}`;
function address(quiet) {
  const report = quiet ? "" : [...troubles].map((k) => TROUBLE[k]).sort().join(","), was = wanted();
  return `${plainLook()}${report ? `&trouble=${report}` : ""}${was ? `&was=${was}` : ""}`;
}

async function request(target, stop = new AbortController(), full, body, tag, extra, preFelt) {
  if (gone) return empty(full);
  const rec = target === "/receipt", lq = isLook(target), one = rec ? null : felt("sent", tag);
  let said = preFelt ?? ((rec || lq) && felt("told")), ms = body ? LONG_MS : READ_MS;
  let ans = !full && !body && lq && later && !extra?.raw ? await later.ask({ target, felt: said || undefined, timeoutMs: ms, ...extra }, stop) : null;
  if (gone) return empty(full);
  if (ans === false) said = "";
  if (lq && ans === false && rate.left() > 0) return empty();
  if (!ans && !stop.signal.aborted) {
    const wait = after(() => stop.abort(), ms);
    try {
      const res = await fetch(target, {
        method: body || rec ? "POST" : "GET", body, keepalive: rec, credentials: "same-origin", redirect: "manual",
        cache: full ? "default" : "no-store", signal: stop.signal,
        headers: { ...(body ? { "Content-Type": "application/json" } : { "X-Requested-With": "XMLHttpRequest" }), ...(said ? { Felt: said, ...later.links?.(said) } : {}) },
      });
      const g = (k) => res.headers?.get?.(k);
      if (res.type === "opaqueredirect") ans = { ...empty(), status: 401 };
      else if (full) {
        const type = res.headers?.get?.("content-type") ?? "";
        ans = !res.ok || res.redirected || !SCRIPT_TYPE.test(type) ? empty(1) : { ok: true, text: await res.text() };
      } else {
        const text = await res.text(), n = +g("request-number");
        ans = { status: res.status, text, after: +g("retry-after") || 0, requestNumber: n > 0 && Number.isSafeInteger(n) ? n : 0 };
      }
    } catch { ans = empty(full); }
    finally { stopT(wait); }
  } else ans ||= empty(full);
  if (gone) return empty(full);
  if (!full) {
    const hd = ans.page ?? first(ans.text ?? "");
    if (ans.status !== 401 && otherWho(hd?.me, lq && ans.status === 200)) { leave(); return empty(); }
    if (lq && ans.status !== 401 && (ans.status === 429 || ans.after > 0)) { rate.note(ans.after, ans.status); if (extra?.raw) ls("limited", { status: ans.status, after: ans.after }); }
    const h = hdr(ans.requestNumber);
    if (ans.status >= 200 && ans.status < 300 && lq) { numbered = ans.requestNumber > 0; felt("numbers", h); }
    felt("answered", one, { headers: h });
  }
  return ans;
}

async function feed(lines) {
  if (gone) return;
  const jui = await ready, tag = `f${++tags}`, url = URL.createObjectURL(new Blob([`${lines.join("\n")}\n`]));
  await new Promise((r) => {
    const t = after(() => (feeding.delete(tag), r()), LONG_MS);
    feeding.set(tag, () => (stopT(t), r()));
    jui.protocol.postMessage({ type: "stream", url, tag });
  });
  URL.revokeObjectURL(url);
}
function readText(text) {
  const [h, ...ls] = text.split("\n").filter(Boolean), f = JSON.parse(h);
  if (f.stamp) return { ...f, lines: ls, clock: /"as_of":"[^"]*?(\d+:\d+)/.exec(text)?.[1] ?? "" };
  const ms = ls.map(JSON.parse), i = ms.findIndex((m) => m.updateDataModel);
  return { ...f, lines: ls, place: i, clock: /\d+:\d+/.exec(ms[i].updateDataModel.value._.read_at)?.[0] ?? "" };
}

function laid(p) {
  if (goal.turn) return trial.turned(p, pages, drop);
  const c = top();
  if (p.how === "stay" && c) {
    const base = c.base ?? c.lines, nx = p.merged ?? [...base, ...p.lines], eq = nx.join() === c.lines.join();
    pages = [...pages.slice(0, -1), { ...c, ...p, surface: c.surface, clock: p.clock || c.clock, lines: nx, base: p.merged ? undefined : base, stale: !!p.stale, old: false, live: p.live, behind: 0, past: 0 }];
    return eq ? [] : p.lines;
  }
  if (p.put) {
    const has = (x) => p.keep.includes(x.surface), old = pages.slice(0, -1);
    pages = [...old.filter(has), { ...p, put: 0, touched: c.touched }];
    return [...old.filter((x) => !has(x)).map(drop), ...p.put];
  }
  const rep = p.how === "new" && (goal.revalidate || c?.at === p.at), ids = p.drop ?? [], kp = pages.filter((x) =>
    p.keep ? p.keep.includes(x.surface) : x.stamp && !ids.includes(x.surface) && !(rep && x === c));
  if (!p.keep) while (kp.length >= 2) kp.shift();
  const out = pages.filter((x) => !kp.includes(x) && !(p.del ? p.del.includes(x.surface) : p.lines.some((l) => l.includes('"deleteSurface"') && l.includes(`"${x.surface}"`)))).map(drop);
  const fit = trial?.fitted(p) ?? []; pages = [...kp, p];
  return p.dropFirst ? [...out, ...p.lines, ...fit] : [...p.lines, ...out, ...fit];
}
function parted(p) {
  const h = top(), sm = h && p.lines.map((l, i) => l === h.lines[i]);
  if (!h) return p.lines;
  if (h.stamp || p.lines.length !== h.lines.length || sm.some((eq, i) => !eq && i !== p.place)) return [...pages.map(drop), ...p.lines];
  return sm[p.place] ? [] : [p.lines[p.place]];
}
const named = (p) => { document.title = p.title || document.title; clock = p.clock; goal = { at: p.at }; };
const untry = (w) => { for (const p of [goal, ...pages]) p.at = untried(p.at); noted("left", w); };

const open = () => { const { at, stamp, surface, lines, left } = top() ?? {}; return stamp && at === goal.at && !goal.turn && !trial && !mode(at) && { surface, lines, left }; };
const holdsBack = (p, ans, tag) => goal.auto && !p.put && !tag && p.stamp && p.how !== "stay" && !p.ended && !ans.notAllowed && top()?.at === goal.at && top().touched;
function stayBehind(p, sent, began) {
  Object.assign(top(), { behind: 1, fresh: 0, stale: 1 }); goal = { at: goal.at }; learn(p); flushDeferred(); ls("behind", { ...p, at: goal.at, mark }); pressLine.resume(true); settle(sent, began);
}

async function take(ans, sent, began, tag, layout, seq) {
  if (gone || seq !== navSeq || notes.cannot) return;
  const p = ans.page ?? readText(ans.text), from = top()?.at;
  if (p.ended) untry(p.ended);
  p.fetchedAt ??= ans.began ?? (began || nowMs());
  if (holdsBack(p, ans, tag)) return stayBehind(p, sent, began);
  p.at = goal.at;
  if (ans.age === undefined) p.mark = mark;
  const lines = p.stamp ? laid(p) : parted(p);
  if (!p.stamp) pages = [p];
  drawnAt[top().surface] = top();
  if (p.stamp && p.at !== own()) goal.push ? history.pushState({ from }, "", p.at) : place(p.at);
  named(top());
  if (tag) { lines.push(answeredTo(tag)); if (askTag === tag) askTag = null; }
  if (lines.length) await feed(lines);
  if (gone || seq !== navSeq || notes.cannot) return;
  showAge();
  if (ans.age !== undefined) return ls("opened", p.at);
  learn(p);
  for (const [n, note] of mine()) if (note.o === "done" && (note.p === p.at || things.get(n)?.address === plain(p.at))) drawn.add(n);
  flushDeferred(); ls("taken", { page: top(), layout, mark, menu: ans.menu }); pressLine.resume(true); settle(sent, began);
}

const againAt = (w) => { stopT(retry); retry = after(() => hid() || look(), w); };
const away = (w, sec) => { hush("refused"); if (sec > 0) rate.note(sec); say("away", w + seen(), "Try now", look); if (tries < TRIES_MS.length) againAt(TRIES_MS[tries++] + Math.random() * CHANCE_MS); };

const hold429 = (sec, st) => (
  rate.hold(goal, top()), sec !== undefined && rate.note(sec, st), !shown || goal.at !== top()?.at ? bar(!!shown) : 0
);
const waitQuiet = (sec, st) => {
  hush("refused");
  if (!quietSince) { quietSince = nowMs(); quietTimer = after(showQuietAway, 30000); }
  hold429(sec, st);
  if (nowMs() - quietSince >= 30000) showQuietAway();
};
function refused(st, sec) {
  if (gone) return;
  if (st === 401) {
    navSeq++; settled(); rate.clearGoal(); stopQuiet(); clear("over"); loadLater(1);
    stored().forEach((n, k) => keep(k, { ...n, n: "" }));
    return say("over", OVER, "Sign in again", reload);
  }
  if (st === 429) { hush("refused"); return hold429(sec, 429); }
  if (st === 503 || st === 409) return shown ? waitQuiet(sec, st) : st === 503 ? away(AWAY, sec) : fail("refused", REFUSED);
  if (goal.auto && shown && (!st || st >= 500)) return waitQuiet(sec, st);
  if (!st && !navigator.onLine) return away(OFFLINE);
  if (!st || st >= 500) return away(AWAY, sec);
  goal = { at: top()?.at ?? goal.at }; loadLater(1); return fail("refused", REFUSED);
}
function answered(asked) {
  tries = 0; rate.clearGoal(); stopQuiet(); asked.forEach((k) => { troubles.delete(k); told.add(k); });
  notes.away = notes.over = null; if (notes.refused?.label !== "OK") notes.refused = null; paint();
}
function settled() {
  asking?.abort();
  asking = null;
  stopT(retry);
  slow.forEach(stopT); bar(false);
  flags({ userLook: false }); showAge();
}

async function look(next, tag) {
  if (gone || notes.cannot) return;
  if (asking && !next) return void (goal.auto = 0);
  if (!next?.revalidate) {
    const fromKept = keptSeq === navSeq;
    keptSeq = 0; navSeq++; settled();
    const keepAsk = (!next && !tag && !fromKept) || Boolean(tag && tag === askTag), prev = keepAsk ? askTag : null;
    if (keepAsk) askTag = null;
    clear("nav");
    askTag = prev || (tag && tag !== pressTag ? tag : null);
    pressTag = null;
  } else if (tag && tag !== askTag) dropAskTag("left");
  const seq = navSeq;
  goal = next ?? { ...goal, auto: 0 };
  const renew = Boolean(goal.revalidate), joined = withPair((pair) => pair.take(plainLook(), ownPresses));
  if (!joined) {
    if (rate.waitMs(renew, goal.at !== top()?.at, goal.auto) > 0) return hold429();
    rate.noteLook(renew);
  }
  settled();
  const stop = asking = joined?.stop ?? new AbortController();
  ls("menu", null); flags({ userLook: true });
  const asked = joined ? [] : [...troubles], claimed = emoji === true, sentLayout = layoutQuery();
  goal.turn &&= trial;
  const tools = mode(goal.at) && import("./try.js").then((all) => all.begin(top, feed), () => null);
  const sent = joined?.target ?? address(), began = nowMs();
  slow = goal.auto ? [] : [after(bar, LINE_MS, true), after(() => shown && say("wait", LONG), LONG_MS)];
  const before = ownPresses;
  const extra = { parse: true, at: goal.at, layout: sentLayout, trial: Boolean(goal.turn), open: open() };
  const answer = await (joined ? withPair((pair) => pair.read(joined, extra).catch(() => null)) : request(sent, stop, 0, undefined, tag, extra));
  trial = await tools;
  if (seq !== navSeq || stop !== asking) return felt("ended", tag, "left");
  settled();
  if (!answer || (answer.status === 200 && before !== ownPresses)) return look({ ...goal, revalidate: true }, tag);
  const asks = claimed || sent.includes("&was=");
  if (answer.status === 400 && (asks || charts)) {
    if (claimed) emoji = false;
    older ||= sent.includes("&was=");
    if (!asks) charts = "";
    return look({ ...goal, revalidate: true }, tag);
  }
  if (answer.status !== 200) {
    felt("ended", tag, "failed"); refused(answer.status, answer.after); flushDeferred(); clear("failed", answer); return settle(sent, began);
  }
  answered(asked);
  if (!tag) tag = askTag;
  try { await take(answer, sent, began, tag, sentLayout, seq); if (!later) loadLater(); return !!tag; }
  catch { felt("ended", tag, "failed"); refused(200); flushDeferred(); clear("failed", { status: 0 }); }
}

function reveal(push, tag) {
  ls("doubt"); navSeq++; stopNav();
  const gone = pages.pop();
  felt("turns", tag);
  if (push) history.pushState({ from: gone.at }, "", top().at);
  named(top()); flags({ activeAt: top().at });
  showAge(); rate.drop();
  feed(tag ? [drop(gone), answeredTo(tag)] : [drop(gone)]);
  flushDeferred();
  later ? (top().stale = true, ls("renew", top())) : look();
}

const carried = (at) => { const now = mode(goal.at), full = at + (at.includes("?") ? "," : "?") + now; return now && !mode(at) && known(full) ? full : at; };

async function go(text, tag, turn, noPush) {
  const at = carried(String(text).split("#")[0]);
  hush("left");
  if (!known(at) || bad() || (goal.at === at && asking)) return void (goal.auto = 0, answerTag(tag));
  if (top() && !top().stamp) return void location.assign(at);
  ls("doubt");
  if (top()?.at === at) return look({ at }, tag);
  if (under()?.at === at) return reveal(true, tag);
  if (later && !turn && !pressing()) {
    const seq = ++navSeq, before = ownPresses;
    goal = { at, push: !noPush }; rate.drop(); stopNav(); askTag = tag || null; keptSeq = seq;
    const c = await later.kept(at);
    if (gone) return;
    if (seq === navSeq) keptSeq = 0;
    if (bad()) return dropAskTag("left");
    if (seq !== navSeq) return felt("ended", tag, "left");
    if (c && before === ownPresses) {
      felt("turns", tag); settled(); rate.drop(); await take(c, "", 0, tag, "", seq);
      return !bad() && seq === navSeq && top()?.stale && !asking && ls("renew", top());
    }
  }
  return look({ at, push: !turn && !noPush, turn }, tag);
}

function goBack(to, tag) {
  hush("left");
  const from = history.state?.from, below = under();
  if (leaving) return answerTag(tag);
  if ((leaving = !!(from && (!to || plain(from) === to)))) { behind = tag; history.back(); }
  else if (below && plain(below.at) === to) reveal(true, tag);
  else go(to || "/", tag);
}

function came() {
  if (gone) return;
  navSeq++; stopNav();
  const at = carried(untried(own())), tag = behind;
  leaving = false; behind = null; hush("left");
  if (top() && !top().stamp) return;
  place(at);
  if (top()?.at !== at && under()?.at === at) reveal(false, tag);
  else if (top()?.at !== at || goal.at !== at) go(at, tag, false, true);
  else answerTag(tag);
}

function listed(name, { list, source, after }, tag) {
  const at = carried(plain(top().at) + (name === "_next" ? `?after=${list ?? source}.${after}` : ""));
  if (known(at)) look({ at }, tag); else answerTag(tag);
}

async function watched() {
  if (hid() || busy || bad() || (live && top()?.fresh && nowMs() - markAt < 3e5)) return;
  markAt = nowMs();
  const now = /\d+/.exec((await request("/look?mark")).text)?.[0];
  if (mark === undefined && now) { mark = now; flags({ activeMark: mark }); return; }
  if (!now || now === mark || asking) return;
  mark = now; live || look(); flags({ activeMark: mark, forceMark: !live });
}

async function anew() {
  if (again) return fail("left", LEFT);
  const gone = pages;
  navSeq++; stopNav(); again = true; pages = []; fresh = true; showAge();
  await feed(gone.map(drop)); fresh = false; look(goal);
}

const cannot = () => { trouble("broken"); fail("cannot", CANNOT); clear("failed"); };
const lost = () => (shown ? (trouble("lost"), fail("lost", LOST), clear("failed")) : cannot());
const back = () => notes.lost && after(() => (say("lost", ""), look()), BACK_MS);
const judged = ({ code, message }) => (code === "VALIDATION_FAILED" && NOTED.find(([f]) => f.test(message))?.[1]) || "other";
const hex = () => [...crypto.getRandomValues(new Uint8Array(16))].map((v) => v.toString(16).padStart(2, 0)).join("");
const resetLine = (s) => `{"version":"1.0","updateDataModel":{"surfaceId":"${s}","path":"/answers","value":[]}}`;
function flushDeferred() {
  const h = top(), s = h?.surface, list = defer.splice(0);
  if (notes.cannot || !h) return stuck.clear();
  const out = [];
  if (!pressLine.hasOn(s) && (stuck.has(s) || list.some((e) => e.here.at === h.at && e.here.surface === s && !e.done))) { stuck.delete(s); out.push(resetLine(s)); }
  for (const s2 of stuck) if (!pages.some((p) => p.surface === s2)) stuck.delete(s2);
  for (const e of list) {
    if (e.here.at === h.at && e.here.surface === s) { if (e.tag) out.push(answeredTo(e.tag)); }
    else if (pages.some((p) => p.at === e.here.at && p.surface === e.here.surface)) defer.push(e);
  }
  if (out.length) feed(out);
}

function release(h, tag, done, held) {
  const s = h.surface;
  if (gone) return;
  if (notes.cannot) return felt("ended", tag, "left");
  if (held && !done) stuck.add(s);
  if (asking || top()?.at !== h.at) { defer.push({ here: h, tag, done }); return felt("ended", tag, "left"); }
  const reset = !held && (!done || stuck.has(s)) && top()?.surface === s;
  if (reset) stuck.delete(s);
  const out = [...(reset ? [resetLine(s)] : []), ...(tag ? [answeredTo(tag)] : [])];
  if (out.length) feed(out);
}

const pressLine = makePressLine({
  keep, forget, hush, read, cached: (n) => stored().get(n) ?? null, mine, parsed, noted, fail, refused, tell, plan, release, bar, felt,
  look: (n, g) => ((pressTag = g), look(n, g)), top, goal: () => goal, me: () => me, asking: () => asking, cannot: () => gone || !!notes.cannot, signedOut: () => gone || !!notes.over,
  hidden: hid, unsure: (n) => things.get(n)?.outcome !== "open" && vain.add(n),
  setBusy: (n) => { busy = n; tellPressing(); }, lost: () => afterPress("own"),
  send: async ({ id, sent, here, tag }, last) => {
    const going = request("/press", undefined, 0, JSON.stringify({ ...sent, who: here.me || undefined }), tag);
    if (last) goWith(id, tag);
    const answer = await going;
    if (parsed(answer.text)?.outcome !== "done") withPair((pair) => (answer.status ? pair.refused() : pair.drop()));
    return answer;
  },
  onDone: (note, id) => {
    pressDone(id);
    withPair((pair) => pair.due(id));
    if (note.s) for (const [n, old] of mine()) if (old.s === note.s && !old.q && (!old.o || old.o === "unknown")) forget(n);
  },
  judge: (x) => (later ? later.judge(x) : Promise.resolve({ st: 0 })), changed: (h, fg) => ls("changed", [h, fg]),
  lineMs: LINE_MS, longMs: LONG_MS, sureMs: SURE_MS, busyWords: BUSY, noNote: NO_NOTE, noButton: NO_BUTTON, unsent: UNSENT,
});

function press(sent, tag, { named, kind }) {
  if (notes.cannot) return;
  const h = top(), s = sent.tap === HARMLESS ? sent.thing : "", at = { at: h.at, me: h.me, surface: h.surface, title: h.title };
  const note = { t: Date.now(), m: h.me ?? me ?? "", p: h.at, n: String((named === true ? h.title : kind) ?? "").slice(0, 80), s };
  pressLine.add(sent, tag, at, note, pressFrom, Boolean(h?.stale && later));
}

// An extra: no fault of it, or of an older later.js, touches a press or a look.
function withPair(use) { try { return later?.pair ? use(later.pair) : null; } catch { return null; } }
// Its own answer and a look may both tell it: it counts once.
const pressDone = (id) => { if (!id || counted !== id) { counted = id; afterPress("pressed"); } };
const afterPress = (how) => { ownPresses++; clear(how); }; // What was asked for before is not drawn.
const goWith = (id, tag) => withPair((pair) => !(asking || older || goal.turn || trial || mode(goal.at)) && pair.ask(id, tag, plainLook(), wanted(), ownPresses + 1));
const isSaving = () => !!(busy || agreed), tellPressing = () => flags({ pressing: isSaving() }), agree = (id) => { agreed = id; tellPressing(); };
const over = (mine) => { if (agreed && agreed === mine.id) agree(0); };
// Each form asks first: only a yes has a page that follows. Until it is asked for nothing is renewed.
async function sendForm(mine, ...given) {
  filling++;
  try {
    const going = request(...given), id = parsed(given[3])?.yes;
    if (id) { agree(mine.id = mine.sent = id); goWith(id); }
    const answer = await going, { status } = answer, end = parsed(answer.text)?.outcome, isLost = end === "unknown" || (!end && (status < 400 || status >= 500));
    if (end === "done" || isLost) { mine.sent = 1; afterPress(end === "done" ? "pressed" : "own"); }
    if (id && end !== "done") { over(mine); withPair((pair) => (end && end !== "early" ? pair.refused() : pair.drop())); }
    return answer;
  } finally { filling--; }
}
// The look takes the page of the yes at once. What fails before it leaves no page to wait for: then the server is asked.
// `here` is the page of the form, also when another has come since: no fault and no emptied field goes to that one.
async function filled(action) {
  const from = action.surfaceId, here = drawnAt[from] ?? top(), mine = { id: 0 };
  const put = (given) => { const now = pages.findLast((page) => page.at === here.at); return now && feed(given.map((line) => line.replace(`"surfaceId":"${from}"`, `"surfaceId":"${now.surface}"`))); };
  const show = (at = goal.at) => { mine.shown = 1; withPair((pair) => pair.due(mine.id)); const going = look({ at }); over(mine); return going; };
  try {
    const { fill } = await import("./form.js");
    if (!gone) await fill(action, { request: (...given) => sendForm(mine, ...given), feed: put, noted, hex, over: refused, here, clear: (a) => ls("clearRows", { a, here }), look: show });
  } catch {
    over(mine);
    if (!mine.shown) await look({ at: goal.at });
    if (!mine.sent) noted("refused", "Nothing was sent. Try again.");
  } finally { over(mine); }
}

function acted({ action, error }) {
  if (gone) return;
  const { name = "", context } = action ?? {}, raw = action?.metadata?.extensions?.org_simplesoftware_jui_press;
  const hit = /^([0-9a-f]{16})-([1-9]\d{0,9})$/.exec(typeof raw === "string" ? raw : "");
  const num = hit && hit[2] < 2 ** 32 && hit[1] + (+hit[2]).toString(16).padStart(16, 0), tag = num ? raw : null;
  const kind = TAP[/^_[a-z]+/.exec(name)?.[0]];
  if (kind) felt("begin", kind, tag);
  if (/^[a-z]+\./.test(name)) filled(action);
  if (name === "_again") look();
  if (/^_(next|first)$/.test(name)) listed(name, context, tag);
  if (name === "_signin") reload();
  if (name.startsWith("_go")) go(name.slice(4) || context.to, tag, context?.turn);
  if (name === "_try") trial?.listed(context.open);
  if (name.startsWith("_back")) goBack(name.slice(6), tag);
  if (name === "_press") { pressFrom = action.sourceComponentId ?? ""; const { tap, thing, seen } = context; press({ tap, thing, seen, number: num || hex() }, tag, context); }
  if (!error || error.code === "INVALID_ACTION") return;
  const fault = judged(error);
  trouble(fault);
  if (fault === "left") anew();
}

function streamed({ tag, failures: f }) {
  const more = f > failed; failed = f; feeding.get(tag)?.(); feeding.delete(tag);
  if (more && !fresh) { trouble("refused"); anew(); }
}

async function loadLater(isOver) {
  if (!(shown || isOver) || later || laterLost > 2) return;
  try {
    const mod = await import("./later.js");
    if (isOver) return mod.open();
    if (later) return;
    later = mod.open({
      net: request, rate, layout: layoutQuery, pages: () => pages, showAge, release, noted, keep, forget, press: pressLine,
      renew: (at, auto) => { if (keptSeq === navSeq) return; if (goal?.at !== at) { navSeq++; dropAskTag("left"); } look({ at, revalidate: true, auto }); },
      emoji: () => emoji, setEmoji: (told) => { if (emoji === null) emoji = told; },
      snap: () => ({ down, hidden: hid(), pressing: isSaving(), userLook: !!asking, goalAt: goal?.at, stopped: !!(notes.over || notes.cannot),
        me: me || null, activeMark: mark, numbered, shown }),
      event: (n, v) => {
        if (n === "unauthorized") notes.over || refused(401);
        else if (n === "person" && otherWho(v, true)) leave();
        else if (n === "live") live = v;
      },
    });
  } catch { laterLost++; }
}

function pictured() {
  const stage = byId("stage");
  if (shown || !top() || !stage.querySelector("[data-id]") || stage.querySelector("[aria-busy=\"true\"]")) return;
  shown = true; showAge(); loadLater();
}

function failing(message) {
  if (message.lost) lost();
  else if (shown && FIELDS.test(message.error)) trouble("package");
  else cannot();
}

function heard(s, m) {
  const { type: t } = m;
  if (t === "a11y") pictured();
  if (t === "streamed") streamed(m);
  if (t === "error") failing(m);
  if (t === "felt") felt("drawn", m);
  if (t === "action") m.json.split("\n").filter(Boolean).forEach((l) => acted(parsed(l)));
  if (t === "package" && m.loaded === false) { trouble("package"); if (/chart/.test(m.catalog)) { charts = ""; look(goal); } else fail("left", LEFT); }
}

async function start() {
  const base = uiBase(), { startJui } = await import(`${base}js/main.js`);
  return startJui(byId("screen"), {
    core: `${base}jui.wasm`, protocol: `${base}protocol.wasm`, packages: `${base}catalogs/site.json`, layout: `${base}catalogs/site.json`,
    shader: `${base}quad.wgsl`, fonts: `${base}fonts/fonts.json`, theme: "work", scheme: "dark", page: true, felt: true,
    density: coarse() ? "touch" : "comfortable", onMessage: heard,
  });
}

function flushReceipts() {
  while (felt("hide")) { const told = felt("told"); if (told) request("/receipt", undefined, 0, undefined, 0, 0, told); }
}

function turned() {
  flags({ hidden: hid() });
  if (hid()) return (hidden = nowMs(), flushReceipts());
  ls("woke"); back(); pressLine.resume(); rate.ready();
  return notes.away || nowMs() - hidden > AWAY_MS ? look() : ((top()?.stale || ls("age", top())) && ls("renew", top()), ask());
}

const on = (el, ev, fn) => el.addEventListener(ev, fn), ptr = (v) => (down = v, flags({ down })), waits = (w, t) => after(() => shown || say("wait", w), t);
goal = { at: own() }; place(`${location.origin}${goal.at}`);
on(byId("notice-link"), "click", () => pressed());
on(byId("notice-ok"), "click", () => pressed(true));
on(byId("screen"), "pointerdown", () => (ptr(true), back()));
on(byId("screen"), "pointerup", () => ptr(false));
on(byId("screen"), "pointercancel", () => ptr(false));
on(matchMedia("(forced-colors: active)"), "change", () => after(() => ls("tint"), DRAWN_MS));
on(document, "visibilitychange", turned);
for (const ev of ["pointerdown", "wheel", "keydown"]) addEventListener(ev, () => { if (top()) top().touched = 1; }, { passive: true, capture: true });
addEventListener("pagehide", flushReceipts);
addEventListener("popstate", came);
addEventListener("storage", renew);
addEventListener("online", () => { ls("woke"); if (notes.away) look(); pressLine.resume(); });
addEventListener("pageshow", ({ persisted }) => { ls("woke"); persisted && look(); });
say("wait", LOADING); waits(SLOW, SLOW_MS); setInterval(watched, LONG_MS); waits(SLOWER, DRAW_MS);
ready = start(); ready.catch(cannot); watched(); look();
