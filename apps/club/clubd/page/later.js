const AGAIN_MS = 60000;
const IDLE_MS = 200, LONG_MS = 10000, READ_MS = 20000, WATCH_SLACK_MS = 3000, PING_MS = 2000;
const RENEW_MS = 600, CALM_MS = 1000, FRESH_MS = 5000, MAX_RESTARTS = 2, TAPS_KEPT = 8, TAPS_SENT = 4;
const CHANGED = "The page has changed. Tap again.";
const TAP_MS = 3600000, TAP_MET = 100000, FRAMES = 60, STALE_MS = 300000;
const LIVE_MAX_AGE_MS = 1800000;
const AT_BYTES = 128, WAS_MOST = 8;
const TAP_END = { drawn: 1, failed: 2, left: 3, hidden: 4 };
const ageText = (t, s = "") => (t ? `From ${Math.floor(Math.max(0, Date.now() - t) / 60000)} minutes ago.${s}` : "");

let tries = 0;
let last = 0;

function colours() {
  try {
    const pen = new OffscreenCanvas(32, 24).getContext("2d", { willReadFrequently: true });
    pen.font = "16px emoji, sans-serif";
    pen.fillStyle = "#000";
    pen.textBaseline = "top";
    const tinted = (sign) => {
      pen.clearRect(0, 0, 32, 24);
      pen.fillText(sign, 0, 2);
      const data = pen.getImageData(0, 0, 32, 24).data;
      let count = 0;
      for (let index = 0; index < data.length; index += 4) {
        const spread = Math.max(data[index], data[index + 1], data[index + 2]) - Math.min(data[index], data[index + 1], data[index + 2]);
        if (data[index + 3] >= 128 && spread >= 64) count++;
      }
      return count;
    };
    const one = pen.measureText("\u{1F600}").width;
    const single = (sign) => {
      const wide = pen.measureText(sign).width;
      return wide > 0 && wide <= one * 1.25;
    };
    const signs = ["\u{1FAE0}", "\u{1F1E7}\u{1F1EC}", "\u{1FAF1}\u{1F3FB}\u200D\u{1FAF2}\u{1F3FC}"];
    return tinted("A") === 0 && signs.every((sign) => tinted(sign) >= 12 && single(sign));
  } catch {
    return false;
  }
}

function idle() { return new Promise((r) => (typeof requestIdleCallback === "function" ? requestIdleCallback(r) : setTimeout(r, IDLE_MS))); }
let byId = null;
function rolled(e) {
  const r = byId("screen").getBoundingClientRect(); if (!e.isTrusted || e.ctrlKey || byId("stage").contains(e.target)) return;
  const x = r.x + r.width / 2, y = r.y + r.height / 2;
  document.elementFromPoint(x, y)?.dispatchEvent(new WheelEvent("wheel", { deltaX: e.deltaX, deltaY: e.deltaY, deltaMode: e.deltaMode, clientX: x, clientY: y, bubbles: true, cancelable: true }));
}
const roll = (find) => { byId = find; addEventListener("wheel", rolled, { passive: true }); };
function tint(f) {
  const d = new OffscreenCanvas(1, 1).getContext("2d"); d.drawImage(byId("screen"), 0, 0, 1, 1, 0, 0, 1, 1);
  const [r, g, b, s] = d.getImageData(0, 0, 1, 1).data;
  if (s === 255) document.documentElement.style.setProperty("--colorBgLayout", `rgb(${r} ${g} ${b})`);
  else if (f > 0) requestAnimationFrame(() => tint(f - 1));
}

async function probe(request, base) {
  const now = performance.now();
  if (tries >= 3 || (tries > 0 && now - last < AGAIN_MS)) return null;
  tries++;
  last = now;
  const answer = await request(`${base}js/signs.js`, new AbortController(), true);
  if (!answer.ok || answer.text.length === 0) return null;
  await idle();
  return colours();
}

function tapWatch(num0) {
  const kept = [], waits = [], hands = [], begun = new Map();
  let tap = null, missed = 0, lifted = 0, text = "", linked, numbered = Boolean(num0), able = false;
  const now = () => performance.timeOrigin + performance.now();
  const end = (o, how, info) => {
    const { asks: [a, b], kind, began, broken, met = 0 } = o;
    if (o === tap) tap = null;
    if (!info && !a && how !== TAP_END.left && how !== TAP_END.failed) return;
    if (kept.length >= TAPS_KEPT) return void missed++;
    const s = (at, from = info?.up ?? began) => (at ? ms(at - from) : 0);
    const t = [a?.sent, a?.answered, b?.sent, b?.answered, info?.drawn ?? now()].map((at) => s(at));
    kept.push([a?.number ?? 0, b?.number ?? 0, s(info?.reacted, info?.down), ...t, broken ? TAP_END.failed : how, kind, missed + met * TAP_MET].join("."));
    missed = 0;
    const hand = info && hands.find(({ up }) => Math.abs(performance.timeOrigin + up - info.up) < 2), own = info ? [info.taken, info.given, began] : [0, 0, 0];
    waits.push([hand?.rest ?? 0, hand?.down ?? 0, hand?.heard ?? 0, ...own.map((at) => s(at))].join("."));
  };
  const turns = (tag) => { if (tap) end(tap, TAP_END.left); tap = begun.get(tag); begun.delete(tag); };
  const of = (tag) => tag && (tap?.tag === tag ? tap : begun.get(tag));
  const reqNum = (h) => { const n = +h.get("request-number"); return n > 0 && Number.isSafeInteger(n) ? n : 0; };
  const ms = (wait) => Math.min(Math.max(Math.round(wait), 1), TAP_MS);
  return {
    heard({ type, timeStamp, pointerId: id, isPrimary }) {
      const late = ms(performance.now() - timeStamp), still = hands.filter(({ up }) => !up), own = still.find((h) => h.id === id);
      if (type !== "pointerdown") return void (own && Object.assign(own, { up: lifted = timeStamp, heard: late }));
      if (isPrimary) for (const h of still) h.up = -1; // Their lifts were never heard.
      if (hands.push({ id, rest: still.length ? 0 : ms(timeStamp - lifted), down: late }) > TAPS_KEPT) hands.shift();
    },
    begin(kind, tag) {
      if (numbered && tag) begun.set(tag, { kind, tag, began: now(), asks: [] });
      if (begun.size > TAPS_SENT) begun.delete(begun.keys().next().value);
    },
    turns,
    newest: () => [...begun.keys()].at(-1),
    met(what, tag) { const o = of(tag); if (o) o.met = what; },
    sent(tag) {
      if (begun.has(tag)) turns(tag);
      if (!tag || tap?.tag !== tag) return null;
      if (tap.asks.length > 1) return (tap = null);
      const o = { sent: now() }; tap.asks.push(o); return o;
    },
    unasked(tag) { if (tag && tap?.tag === tag) tap.asks.splice(1); }, // The look that went out with the press was not used.
    answered(o, { headers }) { if (o) Object.assign(o, { answered: now(), number: reqNum(headers) }); },
    numbers(headers) { numbered = +headers.get("request-number") > 0; },
    broke(tag) { if (tag && tap?.tag === tag) tap.broken = 1; },
    ended(tag, how) {
      const o = of(tag);
      if (o) { begun.delete(tag); end(o, TAP_END[how]); }
    },
    drawn(info) {
      able = 1;
      const o = [tap, ...begun.values()].find((e) => +e?.tag.split("-")[1] === info.input);
      begun.delete(o?.tag); if (o) end(o, TAP_END.drawn, info);
    },
    hide() { begun.clear(); if (tap) end(tap, TAP_END.hidden); return able && numbered && kept.length > 0; },
    told() {
      if (!able || !numbered) return "";
      linked = { "Felt-Links": waits.splice(0, TAPS_SENT).join() }; return (text = kept.splice(0, TAPS_SENT).join());
    },
    links: (of) => (of && of === text ? linked : null),
  };
}

const sameVal = (a, b) => String(a ?? "") === String(b ?? "");
const unesc = (k) => k.replace(/~1/g, "/").replace(/~0/g, "~");
const ownKey = (o, k) => Object.hasOwn(o, k);
const readPtr = (o, p) => p.slice(1).split("/").reduce((c, k) => (c && typeof c === "object" && ownKey(c, (k = unesc(k))) ? c[k] : undefined), o);
function hasInModel(n, ks, cs, w) {
  if (!n || typeof n !== "object") return false;
  if (Array.isArray(n)) return n.some((x) => hasInModel(x, ks, cs, w));
  if (ks.length ? ks.every(([f, k]) => ownKey(n, k) && sameVal(n[k], w[f])) : cs.every((k) => ownKey(n, k)))
    return cs.every((k) => ownKey(n, k) && n[k] === true);
  return Object.values(n).some((c) => hasInModel(c, ks, cs, w));
}
function matchPress(c, w, ms) {
  const ctx = c?.action?.event?.context;
  if (c?.action?.event?.name !== "_press" || !ctx || typeof ctx !== "object") return false;
  const ks = [], rel = [], abs = [];
  for (const f of ["tap", "thing", "seen"]) {
    const p = ctx[f]?.["@path"];
    if (typeof p === "string") {
      if (p[0] === "/") { if (!ms.some((m) => sameVal(readPtr(m, p), w[f]))) return false; }
      else ks.push([f, p]);
    } else if (!sameVal(ctx[f], w[f])) return false;
  }
  for (const k of Array.isArray(c["@checks"]) ? c["@checks"] : []) {
    if (k?.condition === true) continue;
    const p = k?.condition?.["@path"];
    if (typeof p !== "string" || !p) return false;
    (p[0] === "/" ? abs : rel).push(p);
  }
  return abs.every((p) => ms.some((m) => readPtr(m, p) === true)) && ((!ks.length && !rel.length) || ms.some((m) => hasInModel(m, ks, rel, w)));
}

const tryHead = (text) => { try { return JSON.parse(text.split("\n", 1)[0]) ?? {}; } catch { return {}; } };
const pagesUrl = typeof import.meta?.url === "string" ? new URL("./pages.js", import.meta.url) : null;

const END = { cmd: "setState", args: { stopped: true } };

export function open(host) {
  if (!host) return void new globalThis.Worker(pagesUrl, { type: "module" }).postMessage(END); // The sign-in was over before there was a page.
  const pending = new Map(), judgeCache = new Map(), judgeInFlight = new Map(), ws = { aheadOk: true, blocked: new Set(), opened: new Map() };
  let worker = null, restarts = 0, dead = false, nextId = 1, emojiSettled = false, probing = false, pendingMenu = null, renewTimer = 0, lookWait = null, judgeGen = 0, presses = 0, doubts = 0, quietPage = null, calmAt = "", calmTimer = 0;
  const { snap: sn, rate: rt } = host;
  let taps = tapWatch(sn().numbered);
  const top = () => host.pages().at(-1), held = () => host.pages().map(({ at, surface, stamp, weight }) => ({ at, surface, stamp, weight }));
  const stateMsg = () => ({ ...ws, activeAt: top()?.at ?? "", shownLive: top()?.live, blocked: [...ws.blocked], opened: [...ws.opened] });
  const stopRenew = () => { clearTimeout(renewTimer); renewTimer = 0; };
  const settleLook = (r) => { const w = lookWait; lookWait = null; w?.res(r); }, knownAt = (page) => Math.max(page?.fetchedAt || 0, page?.knownAt || 0);
  const isLiveFresh = (page, now = Date.now()) => Boolean(ws.live && page?.fresh && now - page.fetchedAt <= LIVE_MAX_AGE_MS);
  const isOld = (page) => {
    if (isLiveFresh(page)) return false;
    const mark = sn().activeMark, markChanged = page?.mark !== undefined && mark !== undefined && page.mark !== mark;
    return Boolean(page?.old || markChanged || (page?.fetchedAt && Date.now() - knownAt(page) > STALE_MS));
  };
  function setLive(open) {
    const page = ws.live && !open && top();
    ws.live = Boolean(open);
    host.event("live", ws.live);
    if (page) loseFresh(page);
  }
  // The line held this page for true until now: from now on it ages as every page does.
  function loseFresh(page) {
    if (page.fresh) {
      Object.assign(page, { fresh: 0, stale: 1, knownAt: Date.now() });
      if (page.mark !== undefined) page.mark = sn().activeMark;
    }
    if (!renewTimer) scheduleRenew(quietPage = page, FRESH_MS);
  }

  function felt(step, ...given) { try { return taps?.[step](...given); } catch { taps = null; return null; } }
  const clearJudge = () => { judgeCache.clear(); judgeGen++; };
  const quiet = (st) => st === 429 || (sn().shown && (st === 503 || st === 409));
  function wipe(stop) {
    setLive(false);
    ws.me = null;
    ws.opened.clear();
    ws.blocked.clear();
    clearJudge();
    pendingMenu = null;
    stopRenew();
    if (stop) ws.stopped = true;
  }
  const fits = (r, x) => Boolean(x.here.me && r?.me === x.here.me && !r.notAllowed && !r.ended && r.how !== "over" && matchPress(r.comp, x.sent, r.mod ? [r.mod] : []));
  function scheduleRenew(p, ms = p?.old ? 0 : RENEW_MS) {
    stopRenew();
    const at = p?.at, m = sn().activeMark;
    if (!at || sn().stopped || (!ws.unsure && ms === RENEW_MS && p.mark !== undefined && m !== undefined && p.mark === m && Date.now() - (p.fetchedAt || 0) < FRESH_MS)) return;
    renewTimer = setTimeout(() => {
      renewTimer = 0;
      const snap = sn(), current = top();
      if (snap.userLook) return void (ws.unsure && scheduleRenew(current, RENEW_MS));
      if (!snap.stopped && !snap.hidden && current?.at === at && (ws.unsure || !ws.live || !current.fresh || current.stale)) host.renew(at, current === quietPage);
    }, ms);
  }
  async function judge(x) {
    stopRenew();
    const at = x.here.at, s = sn();
    if (s.stopped) return 401;
    let src, fg = 0, began = Date.now();
    if (top()?.at === at && s.goalAt === at) {
      fg = 1;
      const liveTop = isLiveFresh(top(), began);
      const markTop = top().mark === s.activeMark && began - top().fetchedAt < FRESH_MS;
      if (!s.userLook && !top().stale && (liveTop || markTop)) src = top();
      else {
        if (!s.userLook) {
          const ms = rt.waitMs(true, false);
          if (ms > 0) return { st: rt.lastStatus() || 429, ms };
          host.renew(at);
          if (!sn().userLook) return { st: 0 };
        }
        const w = await new Promise((res) => { lookWait = { at, res }; });
        if (!w.page) return quiet(w.status) ? { st: w.status, after: w.after, ms: rt.left() || LONG_MS } : w;
        src = w.page;
      }
      began = src.fetchedAt;
    } else {
      const layout = host.layout(), key = `${at}\n${layout}`, gen = judgeGen;
      src = judgeCache.get(key);
      if (src && (src.mark !== s.activeMark || src.me !== s.me || began - src.began >= AGAIN_MS)) { judgeCache.delete(key); src = null; }
      if (!src) {
        let job = judgeInFlight.get(key);
        if (!job) {
          const ms = rt.waitMs(false, false);
          if (ms > 0) return { st: rt.lastStatus() || 429, ms };
          rt.noteLook(false);
          job = wCall("judge", { at, layout, source: x.source }, null, READ_MS).finally(() => judgeInFlight.delete(key));
          judgeInFlight.set(key, job);
        }
        const r = await job;
        if (!r) return { st: 0 };
        if (sn().stopped || r.status === 401) return 401;
        if (r.status === 429 || r.status === 503 || r.status === 409 || r.after > 0) {
          rt.note(r.after, r.status);
          if (r.status !== 200) return { st: r.status, after: r.after, ms: rt.left() || LONG_MS };
        }
        if (r.status === 403 || r.status === 404) return { ok: false };
        if (r.status !== 200) return { st: r.status || 0 };
        src = { ...r, mark: s.activeMark, began: r.began > 0 ? r.began : began };
        if (gen === judgeGen) judgeCache.set(key, src);
      }
      began = src.began;
    }
    const ex = await wCall("extractPress", { lines: src.lines, source: x.source }, null, LONG_MS);
    return ex ? { ok: fits({ ...ex, me: src.me, ended: src.ended, how: src.how, notAllowed: src.notAllowed }, x), fg, began } : { st: 0 };
  }
  function handleLiveEvent(message) {
    if ("open" in message) return setLive(message.open);
    const current = top();
    if (current?.at !== message.at) return;
    if (message.fresh) return void (current.behind || current.old || Object.assign(current, { fresh: 1, stale: 0, old: 0 }));
    if (current.fresh) loseFresh(current);
    if (!message.renew) return;
    current.stale = 1;
    const snap = sn();
    if (snap.pressing || snap.userLook || snap.hidden || snap.down) wSend("setState", { due: message.at });
    else host.renew(message.at, true);
  }
  function onWorkerEvent(m) {
    if (m.event === "unauthorized") { wipe(true); host.event("unauthorized"); settleLook({ status: 401 }); host.press.dropChecks(); }
    else if (m.event === "person") host.event("person", m.me);
    else if (m.event === "blocked") ws.blocked.add(m.at);
    else if (m.event === "unblocked") ws.blocked.delete(m.at);
    else if (m.event === "aheadOff") ws.aheadOk = false;
    else if (m.event === "limited") rt.note(m.after, m.status);
    else if (m.event === "live") handleLiveEvent(m);
    else if (m.event === "sure") { if (m.press === presses) for (const page of host.pages()) if (m.list.some(([at, live]) => at === page.at && live === page.live)) page.past = 0; }
    else if (m.event === "met") felt("met", m.met, m.tap);
    else if (m.event === "doubt") { doubt(1); scheduleRenew(top()); }
  }

  const dropWorker = (isOver) => {
    setLive(false);
    const old = worker; worker = null; try { isOver ? old?.postMessage(END) : old?.terminate(); } catch {} // The end of a sign-in: it deletes what the phone keeps.
    const list = [...pending.values()]; pending.clear(); list.forEach((e) => { e.cleanup(); e.resolve(e.fallback); });
    if (++restarts > MAX_RESTARTS) dead = true; else if (!ws.stopped) spawnWorker();
  };
  function spawnWorker() {
    if (dead || worker) return worker;
    if (!pagesUrl) { dead = 1; return null; }
    try {
      const w = new globalThis.Worker(pagesUrl, { type: "module" });
      w.onmessage = ({ data: m }) => {
        if (worker !== w || !m) return; if (m.event) return onWorkerEvent(m);
        const e = pending.get(m.id); if (e) { pending.delete(m.id); e.cleanup(); e.resolve(m.result); }
      };
      w.onerror = w.onmessageerror = () => worker === w && dropWorker(); worker = w; w.postMessage({ cmd: "setState", args: stateMsg() }); return w;
    } catch { dead = 1; return null; }
  }
  const sendTo = (w, m) => { if (w && worker === w) try { w.postMessage(m); } catch { dropWorker(); } }, wSend = (cmd, args) => sendTo(worker, { cmd, args });
  function wCall(cmd, args, fallback, ms, stop) {
    const active = spawnWorker(); if (!active) return Promise.resolve(fallback);
    const id = nextId++, onAbort = () => wSend("abort", { id }), live = () => pending.has(id) && worker === active;
    stop?.signal?.addEventListener?.("abort", onAbort, { once: true });
    let pt = 0;
    const timer = setTimeout(() => { if (live()) { pt = setTimeout(() => live() && dropWorker(), PING_MS); sendTo(active, { id: nextId++, cmd: "ping" }); } }, (ms ?? LONG_MS) + WATCH_SLACK_MS);
    const cleanup = () => { clearTimeout(timer); clearTimeout(pt); stop?.signal?.removeEventListener?.("abort", onAbort); };
    return new Promise((resolve) => { pending.set(id, { resolve, fallback, cleanup }); sendTo(active, { id, cmd, args }); });
  }
  function offerMenu(i) {
    if (dead || !worker || (!i.addresses?.length && !i.lines?.length)) return;
    if (!emojiSettled || probing) return void (pendingMenu = i);
    pendingMenu = null; wSend("schedulePrefetch", i);
  }

  async function probeEmoji() {
    if (probing) return;
    if (host.emoji() !== null) { emojiSettled = true; return; }
    probing = true;
    try {
      const base = document.querySelector("meta[name=\"jui\"]").content;
      host.setEmoji(await probe(host.net, base));
    } finally {
      probing = false;
      emojiSettled = true;
      if (!host.snap().userLook && pendingMenu) offerMenu({ ...pendingMenu, layout: pendingMenu.sent ? pendingMenu.layout : host.layout() });
    }
  }

  async function kept(at) {
    if (dead || !spawnWorker() || sn().stopped) return null;
    let kt;
    const cached = await Promise.race([wCall("getPage", { at, layout: host.layout(), held: held(), tap: felt("newest") }, null, LONG_MS), new Promise((r) => (kt = setTimeout(r, 400, null)))]);
    clearTimeout(kt);
    if (!cached) return null;
    const { page, fetchedAt, mark, freshLive } = cached, fresh = Boolean(ws.live && freshLive && cached.ageMs <= LIVE_MAX_AGE_MS);
    const old = !fresh && Boolean(cached.stale || freshLive);
    clearTimeout(calmTimer); // No words when the answer comes within a second.
    calmAt = old && cached.ageMs <= STALE_MS ? at : "";
    if (calmAt) calmTimer = setTimeout(() => { calmAt = ""; host.showAge(); }, CALM_MS);
    return { page: { ...page, how: "other", stale: !fresh || !!ws.unsure, fetchedAt, old, mark, fresh }, age: old };
  }
  function ask(a, s) {
    if (dead || !spawnWorker()) return null;
    if (a.felt) a.links = felt("links", a.felt);
    const { unsure } = ws, sent = wCall("request", a.parse ? { ...a, held: held() } : a, false, a.timeoutMs, s);
    return !a.parse ? sent : sent.then((r) => { if (r?.status === 200 && ws.unsure === unsure) ws.unsure = 0; return r; });
  }
  // The look that will follow a press goes out with it: the server holds it until the press has ended, so its page is from after the press.
  let pair = null, vain = 0, refused = false;
  const pairs = {
    drop() {
      if (pair) { pair.stop.abort(); felt("unasked", pair.tag); }
      return (pair = null);
    },
    ask(id, tag, look, was, count) {
      const { at, stamp } = top() ?? {}, s = sn(), marked = `${at}${at?.includes("?") ? "," : "?"}with=press`;
      if (!stamp || (s.activeMark === undefined && !ws.live) || refused || vain > 1 || s.goalAt !== at || s.hidden || marked.length > AT_BYTES || rt.waitMs(false, false) > 0) return;
      const stop = new AbortController(), numbers = [id, ...was.split(".").filter((one) => one && one !== id)].slice(0, WAS_MOST);
      rt.noteLook(false);
      const target = `${look.replace(`&from=${at}&`, `&from=${marked}&`)}&was=${numbers.join(".")}`;
      pair = { id, tag, look, count, target, stop, mark: s.activeMark, began: Date.now(), answer: host.net(target, stop, 0, undefined, tag, { raw: 1 }) };
    },
    refused() { refused = true; pairs.drop(); }, // Each costs a look of the minute: no other until a press was done again.
    due(id) { // Only for the look of this very moment.
      const mine = pair;
      refused = false;
      if (mine) { mine.due = mine.id === id; queueMicrotask(() => pair === mine && pairs.drop()); }
    },
    take(look, count) {
      const mine = pair?.due && pair.look === look && pair.count === count ? pair : pairs.drop();
      pair = null;
      return mine;
    },
    // Drawn is only a page that says itself that the press was done before it was read. Without one the look follows.
    async read({ id, tag, target, stop, mark, began, answer }, extra) {
      const got = await answer;
      if (stop.signal.aborted) return got;
      if (got.status !== 200 || !tryHead(got.text).was?.some((one) => one.number === id && one.outcome === "done")) { vain++; felt("unasked", tag); return null; }
      vain = 0;
      return (await ask({ target, timeoutMs: READ_MS, ...extra, early: { ...got, mark, began } }, stop)) || got;
    },
  };
  // Another person may have signed in: a look tells.
  function doubt(quiet) {
    const page = top();
    ws.unsure = ++doubts; quietPage = !quiet && page?.stale ? null : page;
    if (page) page.stale = 1;
  }

  function state(kind, data) {
    if (kind === "flags") {
      if (data.activeMark !== undefined && data.activeMark !== ws.activeMark) clearJudge();
      if (ws.hidden && data.hidden === false) doubt();
      Object.assign(ws, data); wSend("setState", data.activeAt ? { ...data, shownLive: top()?.live } : data);
      if (data.forceMark) wSend("schedulePrefetch", { at: top()?.at ?? "", layout: host.layout(), mark: data.activeMark, force: true });
    } else if (kind === "woke" || kind === "doubt" || kind === "limited") wSend(kind, data);
    else if (kind === "opened") { ws.opened.set(data, Date.now()); wSend("noteOpened", { at: data, shownLive: top()?.live }); }
    else if (kind === "renew") scheduleRenew(data);
    else if (kind === "changed") { const [h, fg] = Array.isArray(data) ? data : [data]; if (!fg && h?.at && top()?.at === h.at && !sn().userLook) host.renew(h.at); host.noted("refused", CHANGED); }
    else if (kind === "behind") settleLook(lookWait?.at === data.at ? { page: data } : { retryNow: true });
    else if (kind === "age") return isOld(data) && data.at !== calmAt ? ageText(knownAt(data), " Updating.") : "";
    else if (kind === "remap") {
      const c = top(), { ls, h, s } = data;
      return c?.at === h.at && c.surface !== s ? ls.map((l) => l.replace(`"surfaceId":"${s}"`, `"surfaceId":"${c.surface}"`)) : ls;
    } else if (kind === "clearRows") return wCall("clearRows", { ...data, c: top() }, null, LONG_MS);
    else if (kind === "tint") tint(FRAMES);
    else if (kind === "taken") {
      const p = data.page; ws.opened.set(p.at, Date.now());
      if (p.at) wSend("setState", { activeAt: p.at, shownLive: p.live });
      for (const k of [...judgeCache.keys()]) if (k.startsWith(`${p.at}\n`)) judgeCache.delete(k);
      if (lookWait) settleLook(lookWait.at === p.at ? { page: p } : { retryNow: true });
      if (p.stamp && p.me && !p.ended) offerMenu({ next: p.next, at: p.at, layout: data.layout, mark: data.mark, sent: true, ...(data.menu ? { addresses: data.menu } : { lines: p.lines }) });
      probeEmoji();
    } else if (kind === "clear") {
      const [how, info] = Array.isArray(data) ? data : [data];
      if (how === "stop") { wipe(1); dead = 1; settleLook({ status: 401 }); host.press.dropChecks(); dropWorker(1); }
      else if (how === "over") { settleLook({ status: 401 }); host.press.dropChecks(); wipe(1); wSend("clear"); wSend("setState", { stopped: true }); }
      else if (how === "own" || how === "pressed") { // None of what stands under the page is from after the press.
        clearJudge(); presses++; for (const page of host.pages()) page.past = 1;
        wSend(how === "own" ? "dropStore" : "pressed", { press: presses });
      }
      else if (how === "nav") { stopRenew(); settleLook({ retryNow: true }); wSend("nav"); }
      else if (how === "failed") {
        const st = info?.status || 0;
        settleLook(st === 403 || st === 404 ? { ok: false } : st === 401 ? 401 : { status: st, st, after: info?.after || 0 });
        const p = top(); return sn().shown && isOld(p) ? ageText(knownAt(p)) : "";
      }
    } else if (kind === "menu" && !data) pendingMenu = null;
  }

  roll((n) => document.getElementById(n)); tint(FRAMES);
  for (const type of ["pointerdown", "pointerup", "pointercancel"]) document.addEventListener(type, (event) => felt("heard", event), { passive: true, capture: true });
  const cur = top(), { down, pressing, userLook, stopped, me, activeMark } = sn();
  Object.assign(ws, { jui: document.querySelector("meta[name=\"jui\"]")?.content, naps: globalThis.CSS?.supports("font:-apple-system-body"), hidden: document.hidden, saveData: !!navigator.connection?.saveData, down, pressing, userLook, stopped, me,
    layout: host.layout(), activeAt: cur?.at ?? "", activeMark });
  if (cur?.at) ws.opened.set(cur.at, Date.now()); if (!stopped) spawnWorker();
  if (!userLook && cur?.stamp && cur.me && !cur.ended) pendingMenu = { next: cur.next, lines: cur.lines, stamp: cur.stamp, at: cur.at, layout: ws.layout, mark: activeMark };
  probeEmoji(); return { kept, ask, state, felt, judge, pair: pairs, links: (told) => felt("links", told) };
}
