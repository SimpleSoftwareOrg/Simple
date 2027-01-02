import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import vm from "node:vm";

const pageDir = path.resolve(process.cwd(), "apps/club/clubd/page");
const clubSource = fs.readFileSync(path.join(pageDir, "club.js"), "utf8");
const pressSource = fs.readFileSync(path.join(pageDir, "press.js"), "utf8");
const notesSource = fs.readFileSync(path.join(pageDir, "notes.js"), "utf8");
const laterSource = fs.readFileSync(path.join(pageDir, "later.js"), "utf8");
const pagesSource = fs.readFileSync(path.join(pageDir, "pages.js"), "utf8");
const lineSource = fs.readFileSync(path.join(pageDir, "line.js"), "utf8");
const typedSource = fs.readFileSync(path.join(pageDir, "typed.js"), "utf8");
const formSource = fs.readFileSync(path.join(pageDir, "form.js"), "utf8");

function patchPages(pSrc = pagesSource, lSrc = lineSource) {
  const lineMod = `const { makeLine } = (() => {\n${lSrc.replace("export function makeLine", "function makeLine")}\nreturn { makeLine };\n})();\nconst { makeTyped, withLeft, withValue } = (() => {\n${typedSource.replace(/^export /gm, "")}\nreturn { makeTyped, withLeft, withValue };\n})();`;
  return pSrc.replace('import { makeLine } from "./line.js";\nimport { makeTyped, withLeft, withValue } from "./typed.js";', lineMod);
}

function makeRng(seed) {
  let state = (seed >>> 0) || 1;
  return {
    next() { state ^= state << 13; state ^= state >>> 17; state ^= state << 5; return state >>> 0; },
    unit() { return this.next() / 4294967296; },
    range(lo, hi) { return lo + (this.next() % (hi - lo + 1)); },
    pick(list) { return list[this.next() % list.length]; },
    chance(prob) { return this.unit() < prob; },
  };
}

function makeClock(start = 1000000) {
  let now = start, nextId = 1;
  const timers = new Map();
  const clock = {
    get now() { return now; },
    dateNow: () => now,
    setTimeout(fn, ms = 0, ...args) {
      const id = nextId++;
      const delay = Number.isFinite(Number(ms)) ? Math.max(0, Number(ms)) : 0;
      timers.set(id, { id, at: now + delay, fn, args, every: 0 });
      return id;
    },
    setInterval(fn, ms = 0, ...args) {
      const id = nextId++;
      const delay = Number.isFinite(Number(ms)) ? Math.max(1, Number(ms)) : 1;
      timers.set(id, { id, at: now + delay, fn, args, every: delay });
      return id;
    },
    clearTimeout(id) { timers.delete(id); },
    clearInterval(id) { timers.delete(id); },
    async flush(limit = 40) { for (let i = 0; i < limit; i++) await Promise.resolve(); },
    async advance(ms, maxSteps = 20000) {
      const end = now + ms;
      let steps = 0;
      await this.flush();
      while (steps < maxSteps) {
        let best = null;
        for (const item of timers.values()) {
          if (!best || item.at < best.at || (item.at === best.at && item.id < best.id)) best = item;
        }
        if (!best || best.at > end) break;
        now = Math.max(now, best.at);
        if (best.every) best.at = now + best.every;
        else timers.delete(best.id);
        best.fn(...best.args);
        await this.flush();
        steps++;
      }
      if (steps >= maxSteps) return { spin: true };
      now = Math.max(now, end);
      await this.flush();
      return { spin: false };
    },
    jump(ms) { now += ms; },
  };
  return clock;
}

function checkCloseCode(code) {
  if (code !== undefined && code !== 1000 && !(code >= 3000 && code <= 4999)) {
    throw new Error(`InvalidAccessError: close(${code})`);
  }
}

function makeBrowserWebSocketClass(onCreate) {
  return class FakeWebSocket {
    constructor(url) {
      this.url = url;
      this.readyState = 0;
      this.sent = [];
      this.closed = false;
      this.closeCodes = [];
      this.onopen = null;
      this.onmessage = null;
      this.onclose = null;
      this.onerror = null;
      onCreate(this);
    }
    send(text) {
      if (this.readyState !== 1) throw new Error(`InvalidStateError: send in state ${this.readyState}`);
      this.sent.push(text);
      this._onClientSend?.(text);
    }
    close(code) {
      checkCloseCode(code);
      if (this.readyState === 3) return;
      this.readyState = 3;
      this.closed = true;
      this.closeCodes.push(code);
      this._onClientClose?.(code);
    }
    serverOpen() {
      if (this.readyState !== 0) return;
      this.readyState = 1;
      this.onopen?.({});
    }
    serverJson(obj) {
      if (this.readyState !== 1) return;
      this.onmessage?.({ data: JSON.stringify(obj) });
    }
    serverClose(code = 1000) {
      if (this.readyState === 3) return;
      this.readyState = 3;
      this.closed = true;
      this.onclose?.({ code });
    }
  };
}

function makeStorage() {
  const data = new Map();
  return {
    data,
    get length() { return data.size; },
    key: (i) => [...data.keys()][i] ?? null,
    getItem: (k) => (data.has(k) ? data.get(k) : null),
    setItem: (k, v) => data.set(String(k), String(v)),
    removeItem: (k) => data.delete(String(k)),
  };
}

function responseOf(status, text, after = 0) {
  return {
    status, ok: status >= 200 && status < 300, type: "basic", redirected: false,
    headers: {
      get(name) {
        const lower = String(name).toLowerCase();
        if (lower === "retry-after") return after > 0 ? String(after) : null;
        if (lower === "request-number") return "1";
        if (lower === "content-type") return "text/plain";
        return null;
      },
    },
    text: async () => text,
  };
}

function delayResponse(clock, ms, signal, build) {
  return new Promise((resolve, reject) => {
    let done = false;
    const finish = (fn) => { if (done) return; done = true; clock.clearTimeout(timer); signal?.removeEventListener?.("abort", onAbort); fn(); };
    const onAbort = () => finish(() => reject(new Error("aborted")));
    if (signal?.aborted) return onAbort();
    signal?.addEventListener?.("abort", onAbort, { once: true });
    const timer = clock.setTimeout(() => finish(() => { try { resolve(build()); } catch (err) { reject(err); } }), ms);
  });
}

function withEnds(text, was) {
  const [head, ...lines] = text.split("\n");
  return [JSON.stringify({ ...JSON.parse(head), was }), ...lines].join("\n");
}

function makeLiveServer(clock, rng, opts = {}) {
  const addrs = opts.addrs ?? ["/a", "/b", "/c", "/d", "/f", "/u1", "/u2"];
  const pages = {};
  for (const at of addrs) {
    pages[at] = {
      version: 1, liveMark: 1, stamp: "1111111111111111", seen: "1", ok: true, btn: true,
      mode: "normal", allowed: true, form: at === "/f",
      nav: at.startsWith("/u") ? ["/a"] : ["/a", "/b", "/c", "/d", "/f"],
    };
  }
  const slots = [];
  const knownLog = [];
  const server = {
    mark: 1, liveMark: 1, who: "alice", signedIn: true, healthy: true, sendLive: opts.sendLive ?? true,
    liveValue: opts.liveValue, forceLook: null, forcePress: null, pages, slots, sockets: [], knownLog,
    looks: [], aheads: [], markAsks: [], presses: [], visited: new Set(),
    blackhole: false, autoServer: opts.autoServer ?? true, stays: false, lookMs: 0, running: 0, mostRunning: 0,
    hasLists: opts.hasLists ?? true, checkMs: opts.checkMs ?? 20, pressMs: 0, onPress: opts.onPress, pressText: null, floors: [], pairs: opts.pairs ?? true, pairMs: 0, wordMs: 0, waiting: [], lists: 0,
    change(at, kind = "seen") {
      const p = pages[at];
      p.version++;
      server.liveMark++;
      p.liveMark = server.liveMark;
      if (kind === "seen") { server.mark++; p.seen = String(Number(p.seen) + 1); }
      else if (kind === "ok") { server.mark++; p.ok = !p.ok; }
      else if (kind === "btn") { server.mark++; p.btn = !p.btn; }
      else if (kind === "stamp") { server.mark++; p.stamp = String(p.version).padStart(16, "0"); }
      else if (kind === "ended") { server.mark++; p.mode = p.mode === "ended" ? "normal" : "ended"; }
      else if (kind === "allow") { server.mark++; p.allowed = !p.allowed; }
      else if (kind === "liveOnly") { }
      if (server.autoServer) server.scanSockets();
    },
    buildLook(at, me, from, holds, stay) {
      const p = pages[at] ?? pages["/a"];
      const liveVal = server.liveValue !== undefined ? server.liveValue : (server.sendLive ? String(server.liveMark) : undefined);
      const liveField = liveVal !== undefined ? { live: liveVal, late: false } : {};
      if (!p.allowed) {
        const head = { at, title: "None", how: "new", surface: "p1", stamp: "2222222222222222", weight: [10, 10, 10, 10], drop: [], me, ...liveField };
        const body = { version: "1.0", createSurface: { surfaceId: "p1", components: [{ id: "n", name: "no_page", text: "There is no such page for you." }], dataModel: { _: { as_of: "10:00" } } } };
        return { status: 200, text: `${JSON.stringify(head)}\n${JSON.stringify(body)}\n`, snap: { at, me, version: p.version, allowed: false, seen: p.seen, ok: p.ok, btn: p.btn, ended: false, live: liveVal } };
      }
      const own = p.custom;
      if (own) {
        const same = stay && holds?.includes(`.${p.stamp}.`) && from === at;
        const head = { at, title: `Page ${at} v${p.version}`, how: same ? "stay" : "new", surface: same ? /^p\d+/.exec(holds)[0] : holds && !holds.startsWith("p2.") ? "p2" : "p1", stamp: p.stamp, weight: [10, 10, 100, 100], drop: same || !holds ? [] : [/^p\d+/.exec(holds)[0]], me, ...liveField, ...own.head };
        const values = own.stayUpdates ? own.stayUpdates(head.surface) : Object.entries(own.dataModel).filter(([key]) => !["nav", "answers"].includes(key)).map(([key, value]) => ({ version: "1.0", updateDataModel: { surfaceId: head.surface, path: `/${key}`, value } }));
        const body = same ? values : [{ version: "1.0", createSurface: { surfaceId: head.surface, ...own.settings, components: own.components, dataModel: own.dataModel } }, ...head.drop.map((surfaceId) => ({ version: "1.0", deleteSurface: { surfaceId } }))];
        return { status: 200, text: `${[head, ...body].map((one) => JSON.stringify(one)).join("\n")}\n`, snap: { at, me, version: p.version, allowed: true, seen: p.seen, ok: p.ok, btn: p.btn, ended: false, live: liveVal } };
      }
      const model = { items: [{ id: `${at}:item`, s: p.seen, can: p.ok, v: p.version }], ...(p.rows ? { rows: p.rows.map((to_row) => ({ to_row })) } : {}), as_of: "10:00" };
      const useStay = stay && holds && holds.includes(`.${p.stamp}.`) && from === at && !p.form;
      const ended = p.mode === "ended" ? { ended: "Ended." } : {};
      const head = { at, title: `Page ${at} v${p.version}`, how: useStay ? "stay" : "new", surface: "p1", stamp: p.stamp, weight: [10, 10, 100, 100], drop: [], me, ...ended, ...liveField, ...(opts.next && ["/a", "/b"].includes(at) ? { next: opts.next } : {}), ...(opts.names?.[at] ? { next: opts.names[at] } : {}) };
      const btns = p.btn ? [{ id: "btn1", component: "Button", "@checks": [{ condition: { "@path": "can" } }], action: { event: { name: "_press", context: { tap: "act", thing: { "@path": "id" }, seen: { "@path": "s" } } } } }] : [];
      const parent = opts.parents?.[at], formComp = [...(p.form ? [{ id: "fld", component: "TextField" }] : []), ...(parent ? [{ id: "back", component: "Button", action: { event: { name: `_back.${parent}` } } }] : [])];
      const comps = [{ id: "root", component: "Column", children: [...btns.map((b) => b.id), ...formComp.map((f) => f.id), ...p.nav.map((n) => `nav_${n}`)] }, ...btns, ...formComp, ...p.nav.map((n) => ({ id: `nav_${n}`, component: "NavItem", action: { event: { name: `_go.${n}` } } }))];
      const body = useStay ? { version: "1.0", updateDataModel: { surfaceId: "p1", path: "/", value: model } } : { version: "1.0", createSurface: { surfaceId: "p1", components: comps, dataModel: model } };
      return { status: 200, text: `${JSON.stringify(head)}\n${JSON.stringify(body)}\n`, snap: { at, me, version: p.version, allowed: true, seen: p.seen, ok: p.ok, btn: p.btn, ended: p.mode === "ended", live: liveVal } };
    },
    attachSocket(sock) {
      const slot = { sock, n: 0, greeted: false, held: new Map(), closed: false, lastHeard: clock.now, lastSent: clock.now, knownVersion: new Map(), goneSent: new Set() };
      slots.push(slot);
      server.sockets.push(sock);
      sock._onClientSend = (raw) => {
        if (slot.closed || slot.dead) return;
        if (server.blackhole) { slot.dead = true; return; }
        const m = JSON.parse(raw), answerMs = server.answerMs?.() ?? (rng ? rng.range(5, 30) : 5);
        slot.lastHeard = clock.now;
        if (m.list) server.lists++;
        if (!slot.greeted && m.v === 1 && m.hello) {
          slot.greeted = true;
          slot.held = new Map((m.hello.held ?? []).map((e) => [e.at, e.mark]));
          const reply = () => {
            if (slot.closed || server.blackhole) return;
            slot.lastSent = clock.now;
            sock.serverJson({ n: ++slot.n, hello: { v: 1, mark: String(server.liveMark), every: 20, me: server.greets ?? server.who } });
            clock.setTimeout(() => server.scanSlot(slot), 250);
            server.makeRoom();
          };
          if (server.autoServer) clock.setTimeout(reply, rng ? rng.range(5, 30) : 5);
          return;
        }
        if (Array.isArray(m.held)) {
          slot.held = new Map(m.held.map((e) => [e.at, e.mark]));
          slot.list = server.hasLists ? m.list : undefined;
          if (slot.list) return void clock.setTimeout(() => server.checkList(slot, m.list), server.checkMs);
          if (server.autoServer) clock.setTimeout(() => server.scanSlot(slot), 250);
        }
        if (m.ask) {
          clock.setTimeout(() => {
            if (slot.closed || server.blackhole) return;
            slot.lastSent = clock.now;
            sock.serverJson({ n: ++slot.n, alive: true, mark: String(server.liveMark) });
          }, answerMs);
        }
      };
      sock._onClientClose = () => { slot.closed = true; };
      if (server.autoServer) {
        clock.setTimeout(() => {
          if (!slot.closed && !server.blackhole) sock.serverOpen();
        }, rng ? rng.range(5, 40) : 5);
      }
      return slot;
    },
    // A person has four lines: a fifth takes the place of the oldest.
    makeRoom() {
      const open = slots.filter((slot) => slot.greeted && !slot.closed && slot.sock.readyState === 1);
      for (const oldest of open.slice(0, Math.max(0, open.length - 4))) { oldest.closed = true; oldest.sock.serverClose(4001); }
    },
    scanSlot(slot) {
      if (slot.closed || slot.dead || slot.sock.readyState !== 1 || !slot.greeted || server.blackhole || !server.autoServer) return;
      const gone = [], changed = [];
      for (const [at, mark] of slot.held) {
        const p = pages[at];
        if (!p || !p.allowed) { gone.push(at); continue; }
        if (BigInt(p.liveMark) > BigInt(mark)) changed.push(at);
      }
      if (gone.length) {
        for (const a of gone) { slot.held.delete(a); slot.goneSent.add(a); }
        slot.lastSent = clock.now;
        slot.sock.serverJson({ n: ++slot.n, gone });
      } else if (changed.length) {
        const cur = String(server.liveMark);
        for (const a of changed) { slot.held.set(a, cur); slot.knownVersion.set(a, pages[a].version); knownLog.push({ t: clock.now, at: a, v: pages[a].version }); }
        slot.lastSent = clock.now;
        slot.sock.serverJson({ n: ++slot.n, changed, mark: server.isBlind ? "0" : cur });
      }
    },
    // What changed leaves before the word. A newer list takes the place of the older one.
    checkList(slot, list) {
      if (slot.closed || slot.dead || server.blackhole || slot.list !== list) return;
      server.scanSlot(slot); server.scanSlot(slot);
      slot.list = undefined; slot.lastSent = clock.now;
      slot.sock.serverJson({ n: ++slot.n, alive: true, mark: String(server.liveMark), checked: true, list });
    },
    scanSockets() { for (const slot of slots) server.scanSlot(slot); },
    beatSockets() {
      for (const slot of slots) {
        if (slot.closed || slot.dead || slot.sock.readyState !== 1 || !slot.greeted || server.blackhole) continue;
        if (clock.now - slot.lastSent >= 20000) {
          slot.lastSent = clock.now;
          slot.sock.serverJson({ n: ++slot.n, alive: true, mark: String(server.liveMark) });
        }
      }
    },
    // As the club does it: a look that went out with a press waits for its end, at most 70 ms.
    holdLook(number) {
      return new Promise((resolve) => { server.waiting.push({ number, resolve }); clock.setTimeout(resolve, 70); });
    },
    letGo(number) { for (const one of server.waiting.filter((each) => each.number === number)) one.resolve(); },
    handleFetch(target, init = {}) {
      const started = clock.now;
      if (target === "/receipt") return Promise.resolve(responseOf(200, ""));
      if (target === "/look?mark") {
        server.markAsks.push({ t: started });
        if (!server.signedIn) return Promise.resolve(responseOf(401, ""));
        return delayResponse(clock, rng ? rng.range(5, 25) : 5, init.signal, () => responseOf(200, JSON.stringify({ mark: server.mark })));
      }
      if (target.startsWith("/look?at=")) {
        const query = new URLSearchParams(target.slice(6));
        const at = query.get("at") ?? "/";
        const ahead = query.get("ahead") === "1";
        const firstUnkept = at.startsWith("/u") && !server.visited.has(at);
        if (at.startsWith("/u") && !ahead) server.visited.add(at);
        let status = 200, after = 0;
        if (!server.signedIn) status = 401;
        else if (server.forceLook) ({ status, after } = server.forceLook);
        else if (ahead && server.failAhead) ({ status, after = 0 } = server.failAhead(at, query.get("holds")) ?? { status });
        else if (opts.enforceRate) {
          const bucket = ahead ? server.aheads : server.looks;
          const recent = bucket.filter((r) => started - r.t < 60000 && !r.firstUnkept && r.status !== 429);
          const cap = 30;
          if (recent.length >= cap) { status = 429; after = 10; }
        }
        if (status === 200 && !server.healthy && rng) {
          const roll = rng.unit();
          if (roll < 0.16) { status = 429; after = rng.pick([1, 2, 10]); }
          else if (roll < 0.24) { status = 503; after = rng.pick([0, 2]); }
          else if (roll < 0.29) status = 500;
          else if (roll < 0.34) status = 0;
        }
        const withPress = server.pairs && /[?,]with=press$/.test(query.get("from") ?? ""), from = server.pairs ? query.get("from")?.replace(/[?,]with=press$/, "") ?? null : query.get("from");
        const isStay = ahead || server.stays || (!server.healthy && rng && rng.chance(0.3)), numbers = query.get("was")?.split(".") ?? [];
        const rec = { t: started, finishedAt: started, delivered: false, target, at, ahead, firstUnkept, status, after, me: server.who, withPress };
        let built;
        const buildNow = () => {
          built = server.buildLook(at, server.who, from, query.get("holds"), isStay);
          rec.snap = built.snap;
          if (server.pairs && numbers.length) built.text = withEnds(built.text, numbers.map((number) => ({ number, outcome: server.presses.findLast((one) => one.number === number)?.end ?? "unknown", words: "" })));
          if (ahead) Object.assign(rec, { holds: query.get("holds"), how: JSON.parse(built.text.split("\n")[0]).how });
          if (ahead && server.spoil) built.text = server.spoil(at, built.text, rec) ?? built.text;
        };
        buildNow();
        (ahead ? server.aheads : server.looks).push(rec);
        server.running++;
        server.mostRunning = Math.max(server.mostRunning, server.running);
        const lookMs = server.lookMs || (rng ? (server.healthy ? rng.range(5, 20) : rng.pick([5, 20, 80, 300])) : 5);
        const held = withPress && status === 200 && !server.presses.findLast((one) => one.number === numbers[0])?.end ? server.holdLook(numbers[0]) : null;
        const reply = () => delayResponse(clock, held ? server.pairMs || lookMs : lookMs, init.signal, () => {
          rec.finishedAt = clock.now;
          rec.delivered = true;
          if (status === 0) throw new TypeError("offline");
          return responseOf(status, status === 200 ? built.text : "", after);
        });
        return (held ? held.then(() => (buildNow(), reply())) : reply()).finally(() => server.running--);
      }
      if (target === "/press") {
        const body = JSON.parse(init.body || "{}");
        let status = 200, after = 0, text = server.pressText ?? '{"outcome":"done","words":""}';
        if (!server.signedIn) status = 401;
        else if (server.forcePress) ({ status, after } = server.forcePress);
        else if (!server.healthy && rng) {
          const roll = rng.unit();
          if (roll < 0.18) { status = 429; after = rng.pick([1, 2, 10]); }
          else if (roll < 0.25) { status = 503; after = 1; }
          else if (roll < 0.31) status = 0;
        }
        const at = String(body.thing ?? "").split(":")[0];
        const p = pages[at];
        const serverOk = Boolean(p && p.allowed && p.mode !== "ended" && p.btn && p.ok && p.seen === body.seen && server.signedIn && (!body.who || body.who === server.who));
        const pressRec = { t: started, number: body.number, seen: body.seen, at, who: body.who, status, serverOk };
        server.presses.push(pressRec);
        const floors = status === 200 && server.onPress ? server.onPress(body).map((one) => ({ at: one, v: pages[one].version })) : [];
        return delayResponse(clock, server.pressMs || (rng ? rng.range(5, 25) : 5), init.signal, () => {
          if (status === 200 || server.isLost) { pressRec.end = /"outcome":"(\w+)"/.exec(text)?.[1]; server.letGo(body.number); }
          if (status === 0) throw new TypeError("offline");
          for (const floor of floors) server.floors.push({ ...floor, t: clock.now });
          return responseOf(status, status === 200 ? text : "", after);
        }).then((answer) => (server.wordMs ? delayResponse(clock, server.wordMs, undefined, () => answer) : answer)); // The end is known before the answer is there.
      }
      return Promise.resolve(responseOf(404, ""));
    },
  };
  if (opts.autoServer !== false) {
    clock.setInterval(() => server.beatSockets(), 5000);
    clock.setInterval(() => server.scanSockets(), 250);
  }
  return server;
}

function spawnLiveTab(startAt, clock, rng, server, opts = {}) {
  const storage = makeStorage();
  const sources = {
    club: opts.clubSource ?? clubSource,
    press: opts.pressSource ?? pressSource,
    notes: opts.notesSource ?? notesSource,
    later: opts.laterSource ?? laterSource,
    pages: opts.pagesSource ?? pagesSource,
    line: opts.lineSource ?? lineSource,
  };
  const events = { answered: new Map(), activeTags: new Map(), notices: [], consoles: [], fed: [], busy: false, tapped: [], drawn: [], seen: [], reloads: 0 };
  const winListeners = new Map(), docListeners = new Map(), elements = new Map(), blobs = new Map(), workers = [];
  let currentPath = startAt, hidden = false, online = true, onJui = null, tapSeq = 0, blobSeq = 0, hexSeq = 0, lastNotice = "";
  const hist = [{ at: startAt, state: null }];
  let histIdx = 0;
  const noteNotice = () => {
    const cls = elements.get("notice")?.className, txt = elements.get("notice-text")?.textContent ?? "";
    const key = `${cls}|${txt}`;
    if (key === lastNotice) return;
    lastNotice = key;
    if (cls !== "gone" && txt) events.notices.push(txt);
  };
  const getEl = (id) => {
    if (!elements.has(id)) {
      const el = {
        id, hidden: false, inert: false, ariaHidden: null, style: { setProperty() {} },
        classList: { set: new Set(), toggle(name, on) { if (on) this.set.add(name); else this.set.delete(name); if (id === "stage" && name === "busy") events.busy = Boolean(on); } },
        addEventListener() {}, querySelector: (sel) => (id === "stage" && sel === "[data-id]" ? {} : null),
        getBoundingClientRect: () => ({ x: 0, y: 0, width: 400, height: 800 }), contains: () => true,
      };
      let txt = "", cls = "alone";
      Object.defineProperty(el, "textContent", { get: () => txt, set: (v) => { txt = String(v); } });
      Object.defineProperty(el, "className", { get: () => cls, set: (v) => { cls = String(v); noteNotice(); } });
      elements.set(id, el);
    }
    return elements.get(id);
  };
  const WsClass = opts.noWebSocket ? undefined : opts.throwingWebSocket
    ? class ThrowWs { constructor() { throw new Error("SecurityError"); } }
    : makeBrowserWebSocketClass((sock) => server.attachSocket(sock));
  const loc = {
    protocol: "https:", host: "club.example.org", origin: "https://club.example.org",
    get pathname() { return currentPath.split("?")[0]; },
    get search() { const i = currentPath.indexOf("?"); return i < 0 ? "" : currentPath.slice(i); },
    reload() { events.reloads++; }, assign() {},
  };
  class FakeWorker {
    constructor() {
      this.terminated = false;
      function WorkerGlobalScope() {}
      const workerSelf = Object.create(WorkerGlobalScope.prototype);
      workerSelf.location = { protocol: loc.protocol, host: loc.host };
      workerSelf.postMessage = (sent) => {
        if (this.terminated) return;
        const msg = structuredClone(sent); // As a browser does: it throws for what cannot be sent.
        clock.setTimeout(() => { if (!this.terminated) this.onmessage?.({ data: msg }); }, (rng ? rng.range(1, 3) : 1) + (msg.event === "sure" ? opts.sureMs ?? 0 : 0));
      };
      this.workerSelf = workerSelf;
      const wCtx = vm.createContext({
        Date: { now: clock.dateNow }, setTimeout: clock.setTimeout, clearTimeout: clock.clearTimeout,
        URL, URLSearchParams, TextEncoder, AbortController, Map, Set, Array, Object, Number, String, Boolean, JSON,
        Math: Object.assign(Object.create(Math), { random: () => (rng ? rng.unit() : 0) }), Promise, RegExp, Error,
        WorkerGlobalScope, self: workerSelf, fetch: (u, init) => server.handleFetch(u, init),
        console: { log: (...a) => events.consoles.push(a), warn: (...a) => events.consoles.push(a), error: (...a) => events.consoles.push(a) },
        ...(WsClass ? { WebSocket: WsClass } : {}),
      });
      vm.runInContext(patchPages(sources.pages, sources.line), wCtx, { filename: "pages.js" });
      this.wCtx = wCtx;
      workers.push(this);
    }
    postMessage(msg) {
      if (this.terminated) return;
      clock.setTimeout(() => { if (!this.terminated) this.workerSelf.onmessage?.({ data: msg }); }, rng ? rng.range(1, 3) : 1);
    }
    terminate() {
      if (this.terminated) return;
      this.terminated = true;
      this.workerSelf.onmessage?.({ data: { cmd: "clear" } });
    }
  }
  let laterFn = null;
  const ctx = vm.createContext({
    Date: { now: clock.dateNow }, performance: { timeOrigin: 0, now: () => clock.now },
    setTimeout: clock.setTimeout, clearTimeout: clock.clearTimeout, setInterval: clock.setInterval, clearInterval: clock.clearInterval,
    URL: class FakeURL extends URL {
      static createObjectURL(b) { const u = `blob:${++blobSeq}`; blobs.set(u, b.text); return u; }
      static revokeObjectURL(u) { blobs.delete(u); }
    },
    Blob: class FakeBlob { constructor(parts) { this.text = parts.join(""); } },
    URLSearchParams, AbortController, queueMicrotask, Map, Set, Array, Object, Number, String, Boolean, JSON,
    Math: Object.assign(Object.create(Math), { random: () => (rng ? rng.unit() : 0) }), Promise, RegExp, Error, Uint8Array,
    crypto: { getRandomValues(arr) { const v = ++hexSeq + (rng ? rng.next() : 1); for (let i = 0; i < arr.length; i++) arr[i] = (v >>> ((i % 4) * 8)) & 255; return arr; } },
    navigator: { get onLine() { return online; }, connection: { saveData: Boolean(opts.saveData) } },
    innerWidth: 400, innerHeight: 800, getComputedStyle: () => ({ fontSize: "16px" }),
    matchMedia: () => ({ matches: false, addEventListener() {} }),
    requestAnimationFrame: (fn) => clock.setTimeout(fn, 16), requestIdleCallback: (fn) => clock.setTimeout(fn, 16),
    OffscreenCanvas: class { getContext() { return { drawImage() {}, getImageData: () => ({ data: [0, 0, 0, 255] }) }; } },
    Worker: FakeWorker, localStorage: storage, location: loc,
    console: { log: (...a) => events.consoles.push(a), warn: (...a) => events.consoles.push(a), error: (...a) => events.consoles.push(a) },
    history: {
      get state() { return hist[histIdx]?.state ?? null; },
      replaceState(st, _t, u) { currentPath = String(u).replace(/^https:\/\/club\.example\.org/, ""); hist[histIdx] = { at: currentPath, state: st }; },
      pushState(st, _t, u) { currentPath = String(u).replace(/^https:\/\/club\.example\.org/, ""); hist.splice(histIdx + 1); hist.push({ at: currentPath, state: st }); histIdx++; },
      back() { if (histIdx > 0) { histIdx--; currentPath = hist[histIdx].at; clock.setTimeout(() => (winListeners.get("popstate") ?? []).forEach((fn) => fn({})), 1); } },
    },
    document: { get hidden() { return hidden; }, title: "Club", documentElement: { style: { setProperty() {} } }, getElementById: getEl, querySelector: () => ({ content: "/ui/0/" }), elementFromPoint: () => null, addEventListener: (e, fn) => (docListeners.get(e) ?? docListeners.set(e, []).get(e)).push(fn) },
    addEventListener: (e, fn) => (winListeners.get(e) ?? winListeners.set(e, []).get(e)).push(fn),
    fetch: (u, init) => server.handleFetch(u, init),
    loadLaterMod: () => opts.laterWait ? opts.laterWait.then(() => laterFn()) : laterFn(),
    loadFormMod: async () => { if (opts.formMs) await new Promise((go) => clock.setTimeout(go, opts.formMs)); return opts.loadForm ? opts.loadForm() : loadForm(); },
    startJui: async (_el, cfg) => {
      onJui = cfg.onMessage;
      return {
        protocol: {
          postMessage(msg) {
            if (msg.type !== "stream") return;
            const lines = (blobs.get(msg.url) ?? "").split("\n").filter(Boolean);
            for (const line of lines) {
              const parsed = JSON.parse(line);
              if (parsed.juiAnswered) events.answered.set(parsed.juiAnswered.press, (events.answered.get(parsed.juiAnswered.press) ?? 0) + 1);
            }
            events.fed.push(lines);
            opts.onFeed?.(lines);
            const drawsPage = lines.some((l) => { const p = JSON.parse(l); return Boolean(p.createSurface || (p.updateDataModel && p.updateDataModel.path !== "/answers")); });
            const top = ctx.dbg?.()?.pages?.at(-1);
            if (drawsPage && top) events.drawn.push({ t: clock.now, at: top.at, title: top.title, stale: Boolean(top.stale), old: Boolean(top.old), fresh: Boolean(top.fresh), ended: Boolean(top.ended), lines: top.lines });
            if (top && (drawsPage || events.seen.at(-1)?.at !== top.at)) events.seen.push({ t: clock.now, at: top.at, lines: top.lines });
            clock.setTimeout(() => { onJui(null, { type: "streamed", tag: msg.tag, failures: 0 }); onJui(null, { type: "a11y" }); }, 1);
          },
        },
      };
    },
  });
  const notesCode = sources.notes.replace(/export function /g, "function ");
  const pressCode = (opts.patchPress?.(sources.press) ?? sources.press).replace("export function makePressLine", "function makePressLine")
    .replace("return { add, resume, dropChecks, hasOn, holds: (n) => waited.has(n) };", "globalThis.dbgPress = () => ({ qLen: q.length, active: Boolean(active) }); return { add, resume, dropChecks, hasOn, holds: (n) => waited.has(n) };");
  const laterCode = (opts.patchLater?.(sources.later) ?? sources.later).replace('const pagesUrl = typeof import.meta?.url === "string" ? new URL("./pages.js", import.meta.url) : null;', 'const pagesUrl = "/app/0/pages.js";').replace("export function open(", "function open(");
  laterFn = () => vm.runInContext(`(() => {\n${laterCode}\nreturn { open };\n})()`, ctx, { filename: "later.js" });
  let cachedForm = null;
  const loadForm = () => {
    const fCode = (opts.formSource ?? formSource).replace("export async function fill(", "async function fill(");
    ctx.formAsks = opts.formAsks;
    return (cachedForm ??= vm.runInContext(`(() => {\nconst document = { createElement: () => ({ children: [], heard: {}, append(...c) { this.children.push(...c); }, addEventListener(n, f) { this.heard[n] = f; }, remove() {}, showModal() { globalThis.formAsks?.(this); } }), body: { append() {} } };\n${fCode}\nreturn { fill };\n})()`, ctx, { filename: "form.js" }));
  };
  const clubCode = sources.club
    .replace('import { makeNotes, makeRate } from "./notes.js";', `const { makeNotes, makeRate } = (() => {\n${notesCode}\nreturn { makeNotes, makeRate };\n})();`)
    .replace('import { makePressLine } from "./press.js";', `const { makePressLine } = (() => {\n${pressCode}\nreturn { makePressLine };\n})();`)
    .replace('import("./later.js")', "Promise.resolve(globalThis.loadLaterMod())")
    .replace('import("./form.js")', "Promise.resolve(globalThis.loadFormMod())")
    .replace("import(`${base}js/main.js`)", "Promise.resolve({ startJui: globalThis.startJui })")
    .replace("ready = start();", "globalThis.dbg = () => ({ pages, goal, busy, notes, live, press: globalThis.dbgPress?.(), top: pages.at(-1), asking: Boolean(asking) }); ready = start();");
  vm.runInContext(clubCode, ctx, { filename: "club.js" });
  const send = (action) => onJui?.(null, { type: "action", json: JSON.stringify({ action }) });
  return {
    events, workers, storage, dbg: () => ctx.dbg?.(),
    setHidden(v) { if (hidden !== v) { hidden = v; (docListeners.get("visibilitychange") ?? []).forEach((fn) => fn({})); } },
    turn(wide, high = ctx.innerHeight) { ctx.innerWidth = wide; ctx.innerHeight = high; },
    setOnline(v) { online = v; if (v) (winListeners.get("online") ?? []).forEach((fn) => fn({})); },
    pageshow(persisted = false) { (winListeners.get("pageshow") ?? []).forEach((fn) => fn({ persisted })); },
    sendAction: send,
    tapGo(at) { const tag = `0123456789abcdef-${++tapSeq}`; events.activeTags.set(tag, { name: `_go.${at}`, at }); send({ name: `_go.${at}`, metadata: { extensions: { org_simplesoftware_jui_press: tag } } }); },
    tapNext(list, after) { const tag = `0123456789abcdef-${++tapSeq}`; events.activeTags.set(tag, { name: "_next", at: currentPath }); send({ name: "_next", context: { list, after }, metadata: { extensions: { org_simplesoftware_jui_press: tag } } }); },
    tapBack() { const tag = `0123456789abcdef-${++tapSeq}`; events.activeTags.set(tag, { name: "_back", at: currentPath }); send({ name: "_back", metadata: { extensions: { org_simplesoftware_jui_press: tag } } }); },
    tapPress() {
      const top = ctx.dbg?.()?.pages?.at(-1);
      if (!top || !server.pages[top.at]?.allowed) return;
      this.touch();
      const tag = `0123456789abcdef-${++tapSeq}`;
      const num = "0123456789abcdef" + tapSeq.toString(16).padStart(16, "0");
      let seen = server.pages[top.at]?.seen ?? "1";
      for (const line of top.lines ?? []) {
        const msg = JSON.parse(line);
        const model = msg.createSurface?.dataModel ?? msg.updateDataModel?.value;
        if (model?.items?.[0]?.s) seen = model.items[0].s;
      }
      events.activeTags.set(tag, { name: "_press", at: top.at, surface: top.surface });
      events.tapped.push({ t: clock.now, number: num, staleAtTap: Boolean(top.stale) });
      send({ name: "_press", sourceComponentId: "btn1", surfaceId: top.surface, context: { tap: "act", thing: `${top.at}:item`, seen, named: true, kind: "Act" }, metadata: { extensions: { org_simplesoftware_jui_press: tag } } });
    },
    words: () => elements.get("notice-text")?.textContent ?? "",
    touch() { (winListeners.get("pointerdown") ?? []).forEach((fn) => fn({})); },
    workerSays(data) { workers.at(-1).onmessage({ data }); },
    async workerAsk(cmd, args) {
      let done = false, out;
      const w = workers.at(-1);
      const id = 900000 + Math.floor(Math.random() * 99999);
      const prev = w.onmessage;
      w.onmessage = (ev) => {
        if (ev.data?.id === id) { w.onmessage = prev; done = true; out = ev.data.result; return; }
        prev?.(ev);
      };
      w.postMessage({ id, cmd, args });
      for (let i = 0; i < 20 && !done; i++) await clock.advance(2);
      if (!done) throw new Error(`workerAsk timeout: ${cmd}`);
      return out;
    },
    close() { for (const w of workers) w.terminate(); },
  };
}

function versionOfPage(page) {
  let out = null;
  for (const line of page?.lines ?? []) {
    const m = JSON.parse(line);
    const v = m.createSurface?.dataModel?.items?.[0]?.v ?? m.updateDataModel?.value?.items?.[0]?.v;
    if (v !== undefined) out = v;
  }
  return out;
}

async function check0_noLiveIdenticalAndInvalidIgnored() {
  const run = async (opts) => {
    const clock = makeClock();
    const server = makeLiveServer(clock, null, { sendLive: false, ...opts });
    const tab = spawnLiveTab("/a", clock, null, server, opts);
    await clock.advance(2000);
    tab.tapGo("/b"); await clock.advance(1000);
    tab.tapGo("/c"); await clock.advance(1000);
    server.mark++;
    await clock.advance(60000);
    tab.tapGo("/b"); await clock.advance(2000);
    tab.close();
    return { sockets: server.sockets.length, looks: server.looks.map((l) => l.target), aheads: server.aheads.map((l) => l.target), marks: server.markAsks.length };
  };
  const base = await run({ noWebSocket: true });
  const withWs = await run({ sendLive: false });
  assert.equal(withWs.sockets, 0, "no live means no socket");
  assert.deepEqual(withWs, base, "no live behaves identically byte for byte");
  for (const bad of [123, "01", "-1", "", "18446744073709551616", null]) {
    const res = await run({ liveValue: bad });
    assert.equal(res.sockets, 0, `invalid live ${JSON.stringify(bad)} must not open socket`);
  }
}

async function check1_missingOrThrowingWebSocket() {
  for (const mode of [{ noWebSocket: true }, { throwingWebSocket: true }]) {
    const clock = makeClock();
    const server = makeLiveServer(clock, null, { sendLive: true });
    const tab = spawnLiveTab("/a", clock, null, server, mode);
    await clock.advance(2000);
    tab.tapGo("/b"); await clock.advance(1000);
    server.change("/b", "seen");
    await clock.advance(11000);
    assert.equal(tab.dbg().notes.cannot, undefined);
    assert.equal(tab.events.consoles.length, 0);
    tab.close();
  }
}

async function check2_holdKeepsScreenFirstAndTracksChanges() {
  const addrs = ["/f", ...Array.from({ length: 12 }, (_, i) => `/p${i}`)];
  const clock = makeClock();
  const server = makeLiveServer(clock, null, { addrs, sendLive: true });
  for (const a of addrs) server.pages[a].nav = [];
  const tab = spawnLiveTab("/p0", clock, null, server);
  await clock.advance(1000);
  tab.tapGo("/p0"); await clock.advance(400);
  for (let i = 1; i <= 11; i++) { tab.tapGo(`/p${i}`); await clock.advance(400); }
  tab.tapGo("/f"); await clock.advance(600);
  const slot = server.slots.at(-1);
  assert.ok(slot && slot.greeted, "line greeted");
  const heldKeys = [...slot.held.keys()];
  assert.equal(heldKeys[0], "/f", "form page on screen must be first in held");
  assert.equal(heldKeys.length, 12, "at most 12 pages held");
  assert.ok(!heldKeys.includes("/p0"), "oldest kept page dropped instead of screen page");
  server.liveMark = 42;
  tab.tapGo("/p1"); await clock.advance(600);
  assert.equal([...slot.held.keys()][0], "/p1", "shown page moves to first in held");
  server.liveValue = undefined; server.sendLive = false;
  tab.tapGo("/f"); await clock.advance(600);
  assert.ok(!slot.held.has("/f"), "page without live is not held");
  tab.workers[0].postMessage({ cmd: "dropStore" }); await clock.advance(600);
  assert.equal(slot.held.size, 0, "dropped store clears held");
  assert.equal(tab.events.consoles.length, 0);
  tab.close();
}

async function check3_changedRefetchesOnceAndRenewsScreenRespectingFlags() {
  const clock = makeClock();
  const server = makeLiveServer(clock, null, { sendLive: true });
  const tab = spawnLiveTab("/a", clock, null, server);
  await clock.advance(2500);
  tab.tapGo("/b"); await clock.advance(1000);
  tab.tapGo("/a"); await clock.advance(1000);
  const before = server.aheads.filter((r) => r.at === "/b").length;
  tab.workers[0].postMessage({ cmd: "setState", args: { down: true } });
  await clock.advance(50);
  server.change("/b", "seen"); await clock.advance(400);
  server.change("/b", "seen"); await clock.advance(400);
  server.change("/b", "seen"); await clock.advance(400);
  assert.equal(server.aheads.filter((r) => r.at === "/b").length, before, "no refetch while finger down");
  tab.workers[0].postMessage({ cmd: "setState", args: { down: false } });
  await clock.advance(600);
  assert.equal(server.aheads.filter((r) => r.at === "/b").length, before + 1, "several changed cause one fetch");
  const keptB = await tab.workerAsk("getPage", { at: "/b", layout: "wide=400&line=36&ground=0&charts=1" });
  assert.equal(versionOfPage(keptB.page), 4, "kept /b updated to newest version");

  server.forceLook = { status: 500, after: 0 };
  server.change("/b", "seen"); await clock.advance(1000);
  const staleB = await tab.workerAsk("getPage", { at: "/b", layout: "wide=400&line=36&ground=0&charts=1" });
  assert.equal(staleB.stale, true, "failed fetch leaves /b marked old");
  server.forceLook = null;
  await clock.advance(6000);
  const healedB = await tab.workerAsk("getPage", { at: "/b", layout: "wide=400&line=36&ground=0&charts=1" });
  assert.equal(healedB.stale, false, "retried fetch succeeds after pause");
  assert.equal(versionOfPage(healedB.page), 5);

  const looksBefore = server.looks.filter((r) => r.at === "/a").length;
  tab.workers[0].postMessage({ cmd: "setState", args: { pressing: true } });
  await clock.advance(50);
  server.change("/a", "seen"); await clock.advance(600);
  assert.equal(server.looks.filter((r) => r.at === "/a").length, looksBefore, "no screen renew while pressing");
  tab.workers[0].postMessage({ cmd: "setState", args: { pressing: false } });
  await clock.advance(600);
  assert.equal(server.looks.filter((r) => r.at === "/a").length, looksBefore + 1, "screen renewed when pressing ends");
  assert.equal(versionOfPage(tab.dbg().top), 2);
  tab.close();
}

async function check4_goneDropsLike403AndComesBackWhenAllowed() {
  const clock = makeClock();
  const server = makeLiveServer(clock, null, { sendLive: true });
  const tab = spawnLiveTab("/a", clock, null, server);
  await clock.advance(2500);
  tab.tapGo("/b"); await clock.advance(1000);
  tab.tapGo("/a"); await clock.advance(1000);
  assert.ok(await tab.workerAsk("getPage", { at: "/b", layout: "wide=400&line=36&ground=0&charts=1" }));
  server.change("/b", "allow");
  await clock.advance(600);
  assert.equal(await tab.workerAsk("getPage", { at: "/b", layout: "wide=400&line=36&ground=0&charts=1" }), null, "gone drops /b");
  assert.ok(!server.slots.at(-1).held.has("/b"), "gone removed from held");
  server.change("/b", "allow");
  tab.tapGo("/b"); await clock.advance(1000);
  assert.equal(versionOfPage(tab.dbg().top), 3, "allowed again comes back");
  assert.ok(await tab.workerAsk("getPage", { at: "/b", layout: "wide=400&line=36&ground=0&charts=1" }), "re-kept after allowed");
  tab.close();
}

async function check5_liveFreshIgnoresMarkAndAgeAndDropsOnClose() {
  const clock = makeClock();
  const server = makeLiveServer(clock, null, { sendLive: true });
  const tab = spawnLiveTab("/a", clock, null, server);
  await clock.advance(2500);
  tab.tapGo("/b"); await clock.advance(1000);
  tab.tapGo("/a"); await clock.advance(1000);
  server.mark = 9;
  await clock.advance(20 * 60000);
  const looksBefore = server.looks.length;
  tab.events.notices.length = 0;
  tab.tapGo("/b"); await clock.advance(1000);
  assert.equal(Boolean(tab.dbg().top.stale), false, "live-fresh page stays new past 5 min and mark move");
  assert.equal(Boolean(tab.dbg().top.old), false, "live-fresh page not marked old");
  assert.equal(server.looks.length, looksBefore, "no renewal requested for live-fresh page");
  assert.equal(tab.events.notices.length, 0);

  server.slots.at(-1).sock.serverClose(1000);
  await clock.advance(100);
  assert.equal(Boolean(tab.dbg().live), false, "line closed");
  assert.equal(Boolean(tab.dbg().top.stale), true, "today's rules hold immediately on close");
  assert.equal(Boolean(tab.dbg().top.old), false, "a page that was true until the close ages from the close");
  assert.equal(tab.events.notices.length, 0, "no words when the line closes");

  const clock2 = makeClock();
  const server2 = makeLiveServer(clock2, null, { sendLive: true });
  const tab2 = spawnLiveTab("/a", clock2, null, server2);
  await clock2.advance(2500);
  tab2.tapGo("/b"); await clock2.advance(1000);
  tab2.tapGo("/a"); await clock2.advance(1000);
  await clock2.advance(30 * 60000 + 100);
  assert.equal(await tab2.workerAsk("getPage", { at: "/b", layout: "wide=400&line=36&ground=0&charts=1" }), null, "dropped past 30 min");
  tab.close(); tab2.close();
}

async function check6_watchedRunsEvery5MinWhileOpen() {
  const clock = makeClock();
  const server = makeLiveServer(clock, null, { sendLive: true });
  const tab = spawnLiveTab("/a", clock, null, server);
  await clock.advance(2500);
  assert.equal(tab.dbg().live, true);
  const before = server.markAsks.length;
  await clock.advance(290000);
  assert.equal(server.markAsks.length, before, "no /look?mark before 5 min while open");
  await clock.advance(15000);
  assert.equal(server.markAsks.length, before + 1, "one guard /look?mark at 5 min");
  server.slots.at(-1).sock.serverClose(1000);
  server.blackhole = true;
  await clock.advance(50);
  const closedCount = server.markAsks.length;
  await clock.advance(11000);
  assert.ok(server.markAsks.length >= closedCount + 1, "10 s polling resumes immediately on close");
  tab.close();
}

async function check7_overEndsLineOnlyAndAgainOnNextLive() {
  const clock = makeClock();
  const server = makeLiveServer(clock, null, { sendLive: true });
  const tab = spawnLiveTab("/a", clock, null, server);
  await clock.advance(2500);
  const slot1 = server.slots.at(-1);
  slot1.sock.serverJson({ n: ++slot1.n, over: "sign-in" });
  slot1.sock.serverClose(1008);
  await clock.advance(100);
  assert.ok(!tab.dbg().notes.over, "over alone never signs out");
  assert.equal(tab.dbg().live, false);
  assert.equal(server.sockets.length, 1, "over stops reconnect until next live look");
  tab.tapGo("/f"); await clock.advance(1000);
  assert.equal(server.sockets.length, 2, "again() opens new line after next live answer");
  server.signedIn = false;
  tab.tapGo("/c"); await clock.advance(1000);
  await clock.advance(6000);
  tab.tapGo("/f"); await clock.advance(1000);
  assert.ok(tab.dbg().notes.over, "401 from ordinary look ends sign-in");
  tab.close();
}

async function check8_wokeAndDoubtPassThrough() {
  const clock = makeClock();
  const server = makeLiveServer(clock, null, { sendLive: true });
  const tab = spawnLiveTab("/a", clock, null, server);
  await clock.advance(2500);
  const sock = server.sockets.at(-1);
  const countAsk = () => sock.sent.filter((s) => JSON.parse(s).ask === true).length;
  const before = countAsk();
  tab.setHidden(true); tab.setHidden(false); await clock.advance(100);
  assert.ok(countAsk() > before, "visibilitychange calls woke()");
  const b2 = countAsk();
  tab.pageshow(false); await clock.advance(100);
  assert.ok(countAsk() > b2, "pageshow calls woke()");
  const b3 = countAsk();
  tab.setOnline(false); tab.setOnline(true); await clock.advance(100);
  assert.ok(countAsk() > b3, "online calls woke()");
  const b4 = countAsk();
  server.blackhole = true;
  clock.jump(21000);
  tab.tapGo("/b"); await clock.advance(50);
  assert.ok(countAsk() > b4, "tap opening page calls doubt() when silent > 20s");
  tab.close();
}

async function check9_stopClearsOnSignOutPersonSwitchAndTerminate() {
  const clock1 = makeClock();
  const server1 = makeLiveServer(clock1, null, { sendLive: true });
  const tab1 = spawnLiveTab("/a", clock1, null, server1);
  await clock1.advance(2500);
  const s1 = server1.sockets.at(-1);
  server1.signedIn = false;
  tab1.tapGo("/f"); await clock1.advance(500);
  assert.equal(s1.closed, true, "401 closes socket");
  tab1.close();

  const clock2 = makeClock();
  const server2 = makeLiveServer(clock2, null, { sendLive: true });
  const tab2 = spawnLiveTab("/a", clock2, null, server2);
  await clock2.advance(2500);
  const s2 = server2.sockets.at(-1);
  server2.who = "bob";
  tab2.tapGo("/f"); await clock2.advance(500);
  assert.equal(s2.closed, true, "person switch closes socket");
  assert.equal(tab2.events.reloads, 1);
  tab2.close();

  const clock3 = makeClock();
  const server3 = makeLiveServer(clock3, null, { sendLive: true });
  const tab3 = spawnLiveTab("/a", clock3, null, server3);
  await clock3.advance(2500);
  const s3 = server3.sockets.at(-1);
  tab3.workers[0].terminate();
  await clock3.advance(100);
  assert.equal(s3.closed, true, "worker end closes socket");
}

const LAYOUT = "wide=400&line=36&ground=0&charts=1";

async function openLiveTab(opts = {}) {
  const clock = makeClock();
  const server = makeLiveServer(clock, null, { sendLive: true, ...opts });
  const tab = spawnLiveTab("/a", clock, null, server, opts);
  await clock.advance(5000);
  return { clock, server, tab, held: () => [...server.slots.at(-1).held.entries()], looksOf: (at) => server.looks.filter((one) => one.at === at).length };
}

async function check10_answerWithoutMarkDoesNotForgetTheNews() {
  const { clock, server, tab } = await openLiveTab();
  tab.tapGo("/b"); await clock.advance(1000);
  tab.tapGo("/a"); await clock.advance(1000);
  tab.workers[0].postMessage({ cmd: "setState", args: { pressing: true } });
  await clock.advance(50);
  server.change("/a", "liveOnly");
  await clock.advance(400);
  server.sendLive = false; server.stays = true;
  tab.tapGo("/a");
  await clock.advance(300);
  assert.equal(tab.dbg().top.stale, true, "a page as before and without a mark leaves the news standing");
  assert.equal((await tab.workerAsk("getPage", { at: "/a", layout: LAYOUT })).stale, true, "the kept copy stays marked too");
  server.stays = false;
  tab.tapGo("/a");
  await clock.advance(300);
  assert.equal(Boolean(tab.dbg().top.stale), false, "a whole page asked for after the news settles it, as today");
  tab.close();
}

async function check11_answerOnItsWayWhenTheNewsCameIsNotTheNewPage() {
  const { clock, server, tab } = await openLiveTab();
  server.sendLive = false; server.lookMs = 600;
  tab.tapGo("/a");
  await clock.advance(100);
  server.change("/a", "liveOnly");
  await clock.advance(3000);
  assert.equal(versionOfPage(tab.dbg().top), 2, "the page is asked for again");
  tab.close();
}

async function check12_theFirstPageIsHeldFromTheStart() {
  const { clock, server, tab, held } = await openLiveTab();
  assert.equal(held()[0][0], "/a", "the page that stood before the worker is on the line");
  server.change("/a", "liveOnly");
  await clock.advance(400);
  assert.equal(versionOfPage(tab.dbg().top), 2, "its change is shown");
  assert.equal(Boolean(tab.dbg().top.fresh), true, "the page knows that the line watches it");
  tab.close();
}

async function check13_aNewLayoutCountsBeforeThePageIsLookedUp() {
  const { clock, server, tab, held } = await openLiveTab({ addrs: ["/a", "/b"] });
  const wide = "wide=800&line=73&ground=0&charts=1";
  server.liveMark = 7;
  await tab.workerAsk("request", { target: `/look?at=/b&${wide}`, parse: true, at: "/b", layout: wide, bg: true });
  tab.workers[0].postMessage({ cmd: "schedulePrefetch", args: { at: "/b", layout: wide, addresses: ["/a"] } });
  await clock.advance(400);
  assert.deepEqual(held()[0], ["/b", "7"], "the page in the new layout is held as the one on the screen");
  tab.close();
}

async function check14_aPageThatIsNoLongerFreshIsStale() {
  const { tab } = await openLiveTab();
  assert.equal(Boolean(tab.dbg().top.fresh), true);
  tab.workerSays({ event: "live", at: "/a", fresh: false });
  assert.deepEqual([Boolean(tab.dbg().top.fresh), Boolean(tab.dbg().top.stale)], [false, true], "no renewal named: stale all the same");
  tab.close();
}

async function check15_newsOfAPageThatIsBeingOpenedReachTheScreen() {
  const { clock, server, tab } = await openLiveTab();
  tab.workers[0].postMessage({ cmd: "setState", args: { down: true } });
  await clock.advance(20);
  server.change("/b", "liveOnly");
  await clock.advance(300);
  tab.tapGo("/b");
  await clock.advance(60);
  tab.workers[0].postMessage({ cmd: "setState", args: { down: false } });
  await clock.advance(60);
  assert.equal(versionOfPage(tab.dbg().top), 2, "asked for at once, not when the server tells it again");
  tab.close();
}

async function check16_manyChangesBecomeFewFetchesTheScreenFirst() {
  const { clock, server, tab } = await openLiveTab();
  const from = clock.now, since = (list) => list.filter((one) => one.t >= from);
  server.lookMs = 40; server.mostRunning = 0;
  for (let round = 0; round < 10; round++) {
    for (const at of ["/a", "/b", "/c", "/d"]) server.change(at, "liveOnly");
    await clock.advance(100);
  }
  await clock.advance(6000);
  const [first] = [...since(server.looks), ...since(server.aheads)].sort((one, other) => one.t - other.t);
  assert.equal(first.at, "/a", "the page on the screen goes first");
  assert.equal(server.mostRunning, 1, "one fetch at a time");
  assert.ok(since(server.looks).length <= 2, `forty changes in a second ask for the screen at most twice: ${since(server.looks).length}`);
  for (const at of ["/b", "/c", "/d"]) {
    const count = since(server.aheads).filter((one) => one.at === at).length;
    assert.ok(count >= 1 && count <= 3, `${at} fetched ${count} times`);
    assert.equal(versionOfPage((await tab.workerAsk("getPage", { at, layout: LAYOUT })).page), 11, `${at} is the newest`);
  }
  assert.equal(versionOfPage(tab.dbg().top), 11);
  tab.close();
}

async function check17_looksAheadStayInTheirRoomAndNeverHoldATap() {
  const { clock, server, tab } = await openLiveTab();
  for (let round = 0; round < 60; round++) { server.change("/b", "liveOnly"); server.change("/c", "liveOnly"); await clock.advance(1000); }
  for (const one of server.aheads) {
    const count = server.aheads.filter((other) => other.t >= one.t && other.t - one.t < 60000).length;
    assert.ok(count <= 14, `${count} looks ahead in a minute: four of the opening and ten for news`);
  }
  await clock.advance(61000);
  server.forceLook = { status: 429, after: 10 };
  server.change("/b", "liveOnly");
  await clock.advance(600);
  assert.equal(server.aheads.at(-1).status, 429);
  server.forceLook = null;
  const count = server.aheads.length;
  tab.tapGo("/f");
  await clock.advance(200);
  assert.equal(tab.dbg().top.at, "/f", "a refused look ahead holds back no tap");
  await clock.advance(9000);
  assert.equal(server.aheads.length, count, "and no look ahead goes before its time");
  await clock.advance(3000);
  assert.equal(versionOfPage((await tab.workerAsk("getPage", { at: "/b", layout: LAYOUT })).page), 62, "then the copy is renewed");
  tab.close();
}

const labelled = (id, text) => ({ id, component: "Text", text });
const blockPage = ({ parts = [], b3 = {}, more = {}, settings = {} } = {}) => ({
  settings, dataModel: { _: { title: "Page" }, nav: { route: "/a" }, answers: [], b3, ...more },
  components: [{ id: "root", component: "Column", children: [...parts, "field"] }, ...parts.map((id) => labelled(id, `Words of ${id}`)), { id: "field", component: "TextField", value: { "@path": "/b3/form/words" } }],
});
const paths = (lines) => lines.map((line) => JSON.parse(line).updateDataModel).filter(Boolean).map((one) => one.path);
const updated = (lines) => lines.map((line) => JSON.parse(line).updateComponents).filter(Boolean).flatMap((one) => one.components.map((part) => part.id));

async function openBlockPage(first) {
  const all = await openLiveTab();
  const show = async (page, kind) => { all.server.pages["/a"].custom = page; all.tab.events.fed.length = 0; all.server.change("/a", kind); await all.clock.advance(9000); return all.tab.events.fed.flat(); };
  all.server.stays = true;
  await show(first, "stamp");
  all.tab.touch(); all.tab.events.notices.length = 0;
  return { ...all, show };
}

async function check18_aPageBuiltAnewGoesIntoTheOpenSurface() {
  const { tab, server, show } = await openBlockPage(blockPage({ parts: ["one", "two"], more: { b4: { rows: [1] } } }));
  const { surface, left } = tab.dbg().top;
  assert.ok(left.length > 0 && left.length < 10, "the first page of the test left some");
  const fed = await show(blockPage({ parts: ["new", "one"] }), "stamp"), page = tab.dbg().top;
  assert.deepEqual([page.surface, page.stamp, Boolean(page.stale)], [surface, server.pages["/a"].stamp, false], "the same surface is the new page");
  assert.ok(!fed.join().includes("createSurface") && !fed.join().includes("deleteSurface"), "nothing is made or thrown away");
  assert.deepEqual(updated(fed), ["root", "new", "two"], "only what differs is sent, and what is left over becomes empty");
  assert.ok(paths(fed).includes("/b4") && fed.join().includes('"path":"/b4","value":null'), "a block that went takes its values along");
  assert.ok(!paths(fed).includes("/nav") && !paths(fed).includes("/answers"), "what is the phone's own is not written");
  assert.deepEqual([page.weight[0], page.weight[3]], [11 + left.length, 100 + 64 * (left.length + 1)], "the server is told of what is left over");
  assert.ok(page.lines[0].includes(`"surfaceId":"${surface}"`) && page.lines.length === 1, "the page holds its own whole text");
  const again = await show(blockPage({ parts: ["new", "one"] }), "liveOnly");
  assert.deepEqual([updated(again).length, tab.dbg().top.weight[0]], [0, 11 + left.length], "values only, and what is left over still counts");
  assert.deepEqual(tab.events.notices, []);
  tab.tapPress();
  server.change("/a", "allow");
  await show(undefined, "liveOnly");
  assert.ok(tab.dbg().top.lines.join().includes("no_page"), "a page that is no longer allowed goes, touched or not");
  tab.close();
}

async function check22_typedWordsAreNeverWrittenOver() {
  const { tab, show } = await openBlockPage(blockPage({ b3: { _state: [], rows: [1], old: [2] } }));
  for (const kind of ["liveOnly", "stamp"]) {
    const fed = await show(blockPage({ parts: kind === "stamp" ? ["one"] : [], b3: { _state: ["x"], rows: [1, 2], form: { words: "from the server" } } }), kind);
    assert.ok(!paths(fed).some((path) => path === "/" || path === "/b3" || path.startsWith("/b3/form")), `${kind}: ${paths(fed)}`);
    assert.ok(paths(fed).includes("/b3/rows") && paths(fed).includes("/b3/_state"), `${kind}: the other values are new`);
    assert.ok(fed.join().includes('"path":"/b3/old","value":null'), `${kind}: what is gone goes`);
  }
  const fed = await show({ components: [labelled("root", "This block could not be read.")], dataModel: { _: {} } }, "stamp");
  assert.ok(fed.join().includes('"path":"/b3/rows","value":null') && !paths(fed).includes("/b3"), "a block that fails for a while leaves the typed words where they are");
  tab.close();
}

async function check23_whatCannotGoIntoTheOpenSurfaceWaitsForTheReader() {
  const many = Array.from({ length: 65 }, (_, index) => `part${index}`);
  for (const [first, then] of [[blockPage(), blockPage({ settings: { theme: "other" } })], [blockPage({ parts: many }), blockPage()]]) {
    const { clock, server, tab, looksOf, show } = await openBlockPage(first);
    const before = versionOfPage(tab.dbg().top), { stamp } = tab.dbg().top;
    await show(then, "stamp");
    assert.deepEqual([tab.dbg().top.stamp, Boolean(tab.dbg().top.stale)], [stamp, true], "touched: not drawn, known to be old");
    const asked = looksOf("/a");
    tab.workerSays({ event: "live", at: "/a", fresh: true });
    assert.equal(Boolean(tab.dbg().top.stale), true, "the line is up to date, the picture is not");
    await clock.advance(30000);
    assert.equal(looksOf("/a"), asked, "and not asked for over and over");
    assert.deepEqual([versionOfPage(tab.dbg().top), tab.events.notices], [before, []]);
    tab.tapGo("/a");
    await clock.advance(3000);
    assert.equal(tab.dbg().top.stamp, server.pages["/a"].stamp, "the reader's next step shows it");
    tab.close();
  }
}


async function check19_aRenewalThatFailsSaysNothingAtFirst() {
  for (const status of [0, 500, 503]) {
    const { clock, server, tab } = await openLiveTab();
    tab.events.notices.length = 0;
    await clock.advance(400000);
    server.forceLook = { status, after: 0 };
    server.change("/a", "liveOnly");
    await clock.advance(20000);
    assert.deepEqual(tab.events.notices, [], `status ${status}`);
    server.forceLook = null;
    await clock.advance(15000);
    assert.deepEqual([versionOfPage(tab.dbg().top), tab.events.notices.length], [2, 0], `status ${status}: shown when it can be`);
    tab.close();
  }
}

async function check20_aPhoneAsleepAsksForNothingAndCatchesUp() {
  const { clock, server, tab } = await openLiveTab();
  tab.setHidden(true);
  await clock.advance(100);
  const before = server.looks.length + server.aheads.length;
  for (const at of ["/a", "/b", "/a"]) { server.change(at, "liveOnly"); await clock.advance(1000); }
  assert.equal(server.looks.length + server.aheads.length, before, "nothing while nobody looks");
  tab.setHidden(false);
  await clock.advance(1500);
  assert.equal(versionOfPage(tab.dbg().top), 3);
  assert.equal(versionOfPage((await tab.workerAsk("getPage", { at: "/b", layout: LAYOUT })).page), 2);
  assert.equal(server.looks.length + server.aheads.length, before + 2, "one look for each of the two pages");
  tab.close();
}

async function check21_aPageThatChangesAllTheTimeLeavesRoomForTaps() {
  const { clock, server, tab } = await openLiveTab({ enforceRate: true });
  for (let second = 0; second < 58; second++) { server.change("/f", "liveOnly"); server.change("/a", "liveOnly"); await clock.advance(1000); }
  assert.ok(server.looks.length >= 15 && server.looks.length <= 25, `${server.looks.length} looks`);
  for (const at of ["/f", "/a", "/f", "/a"]) { tab.workers[0].postMessage({ cmd: "dropStore" }); tab.tapGo(at); await clock.advance(200); assert.equal(tab.dbg().top.at, at); }
  assert.ok(server.looks.every((one) => one.status === 200), "no look is refused");
  tab.close();
}

function makeFaulted(law) {
  if (law === "a") return { pagesSource: pagesSource.replace("changedQueue.push(address);", "") };
  if (law === "b") return { pagesSource: pagesSource.replace("&& !changedSince.has(address)", "").replace("changedSince.has(entry.at) || ", "") };
  if (law === "c") return { pagesSource: pagesSource.replace("startLine(page.live);", 'startLine(page.live ?? "0");') };
  if (law === "d") return {
    notesSource: notesSource.replace("return Math.max(left(), gap, opens || room >= need ? 0 : Math.ceil((need - room) * eachMs));", "return 0;"),
    pagesSource: pagesSource.replace("if (waitMs > 0) return", "if (false) return"),
  };
  if (law === "e") return {
    laterSource: laterSource.replace(
      'if ("open" in message) return setLive(message.open);',
      'if ("open" in message) {\n      setLive(message.open);\n      if (!message.open) host.noted("refused", "Live line lost.");\n      return;\n    }',
    ),
  };
  if (law === "f") return { clubSource: clubSource.replace("if (tag) { lines.push(answeredTo(tag)); if (askTag === tag) askTag = null; }", "if (tag) { if (askTag === tag) askTag = null; }") };
  if (law === "g") return { laterSource: laterSource.replace("page.past = 1", "page.past = 0") };
  return {};
}

async function runSeed(seed, overrides = {}) {
  const sendLive = overrides.forceNoLive ? false : (seed % 10 !== 0);
  const rng = makeRng(seed);
  const clock = makeClock();
  const server = makeLiveServer(clock, rng, { sendLive, enforceRate: true, hasLists: seed % 3 !== 0 });
  const quick = makeRng(seed + 1000);
  server.onPress = ({ thing }) => {
    const all = [String(thing).split(":")[0], quick.pick(["/a", "/b", "/c", "/d", "/f"])].filter((at) => server.pages[at]);
    for (const at of all) server.change(at, quick.pick(["seen", "liveOnly"]));
    return all;
  };
  server.healthy = true;
  const tab = spawnLiveTab("/a", clock, rng, server, { sureMs: (seed % 4) * 20, ...overrides });
  await clock.advance(1500);
  tab.tapGo("/b"); await clock.advance(1000);
  tab.tapGo("/c"); await clock.advance(1000);
  tab.tapGo("/a"); await clock.advance(1000);

  server.healthy = false;
  server.isBlind = seed % 7 === 0;
  const steps = 28;
  for (let i = 0; i < steps; i++) {
    const r = rng.unit();
    if (r < 0.22) tab.tapGo(rng.pick(["/a", "/b", "/c", "/d", "/f", "/u1", "/u2"]));
    else if (r < 0.34) tab.tapBack();
    else if (r < 0.50) tab.tapPress();
    else if (r < 0.66) server.change(rng.pick(["/a", "/b", "/c", "/d", "/f"]), rng.pick(["seen", "ok", "btn", "stamp", "ended", "allow"]));
    else if (r < 0.72) tab.setHidden(rng.chance(0.5));
    else if (r < 0.76) { const on = rng.chance(0.5); server.blackhole = !on; tab.setOnline(on); }
    else if (r < 0.80) {
      const slot = server.slots.at(-1);
      if (slot && !slot.closed) {
        if (rng.chance(0.25)) { slot.sock.serverJson({ n: ++slot.n, over: "sign-in" }); slot.closed = true; slot.sock.serverClose(1008); }
        else { slot.closed = true; slot.sock.serverClose(rng.pick([1000, 1001, 1013, 4001])); }
      }
    } else if (r < 0.84) tab.pageshow(rng.chance(0.5));
    else if (r < 0.87) clock.jump(rng.range(2000, 60000));
    const res = await clock.advance(rng.range(50, 2500));
    assert.equal(res.spin, false, `seed=${seed} spin`);
  }

  server.healthy = true; server.blackhole = false; server.forceLook = null; server.forcePress = null; server.signedIn = true;
  for (const at of ["/a", "/b", "/c", "/d", "/f"]) server.pages[at].allowed = true;
  tab.setHidden(false); tab.setOnline(true);
  const lastChangeAt = clock.now;
  server.scanSockets();
  assert.equal((await clock.advance(60000)).spin, false, `seed=${seed} settle spin`);

  // Law (e): never a notice about the line, no console output
  assert.equal(tab.events.consoles.length, 0, `seed=${seed} LAW_E console`);
  for (const n of tab.events.notices) {
    assert.ok(!/\blive\b|\bline\b|socket/i.test(n), `seed=${seed} LAW_E notice=${n}`);
  }

  // Law (c): no answer with live -> zero sockets
  if (!sendLive) assert.equal(server.sockets.length, 0, `seed=${seed} LAW_C socket opened without live`);

  // Law (d): never more than 30 looks/min (excluding first visits of unkept pages) and 429 respected
  const nonAhead = server.looks.filter((l) => !l.ahead && !l.firstUnkept);
  for (let i = 0, j = 0; i < nonAhead.length; i++) {
    while (nonAhead[i].t - nonAhead[j].t >= 60000) j++;
    assert.ok(i - j + 1 <= 30, `seed=${seed} LAW_D rate ${i - j + 1}`);
  }
  // The server counts looks ahead apart: its answer to one of them holds back only looks ahead.
  const until = { ahead: 0, all: 0 };
  const timeline = [...server.looks, ...server.aheads].flatMap((l) => [...(l.delivered ? [{ end: true, t: l.finishedAt, l }] : []), { end: false, t: l.t, l }])
    .sort((a, b) => a.t - b.t || (a.end ? -1 : 1));
  for (const { end, l } of timeline) {
    const early = (l.ahead ? Math.max(until.all, until.ahead) : until.all) - l.t;
    if (!end) assert.ok(early <= 8, `seed=${seed} LAW_D 429 early=${early}`);
    else if (l.status === 429 && l.after > 0) {
      const which = l.ahead ? "ahead" : "all";
      until[which] = Math.max(until[which], l.finishedAt + Math.min(Math.max(l.after * 1000, 1000), 60000));
    }
  }

  // Law (b): a page shown as new was never older than the last thing the line could know at that moment
  const maxKnown = new Map();
  for (const slot of server.slots) {
    for (const [at, v] of slot.knownVersion) maxKnown.set(at, Math.max(maxKnown.get(at) ?? 0, v));
  }
  if (sendLive) {
    for (const d of tab.events.drawn) {
      if (!d.stale && !d.old && !d.ended) { // A try that is over is neither kept nor watched.
        let knew = 0;
        for (const ev of server.knownLog) if (ev.at === d.at && ev.t < d.t) knew = Math.max(knew, ev.v);
        const dv = versionOfPage(d);
        if (knew && dv !== null) assert.ok(dv >= knew, `seed=${seed} LAW_B drawn ${d.at} v=${dv} < ${knew}`);
      }
    }
  }
  if (sendLive) {
    const curSlot = server.slots.filter((s) => !s.closed && s.greeted).at(-1);
    for (const at of ["/a", "/b", "/c", "/d", "/f"]) {
      const k = await tab.workerAsk("getPage", { at, layout: "wide=400&line=36&ground=0&charts=1" });
      if (k && !k.stale && maxKnown.has(at)) {
        assert.ok(versionOfPage(k.page) >= maxKnown.get(at), `seed=${seed} LAW_B kept ${at} v=${versionOfPage(k.page)} < ${maxKnown.get(at)}`);
      }
      // Law (a): after 60 s good network, every kept page and screen page show server's state
      if (k && curSlot?.held.has(at) && lastChangeAt <= clock.now - 60000) {
        assert.equal(versionOfPage(k.page), server.pages[at].version, `seed=${seed} LAW_A kept ${at} v=${versionOfPage(k.page)} != ${server.pages[at].version}`);
      }
    }
    const dbg = tab.dbg();
    if (dbg?.top && !dbg.notes?.over && !dbg.notes?.cannot && server.pages[dbg.top.at] && curSlot?.held.has(dbg.top.at) && !(dbg.top.behind && dbg.top.stale)) {
      assert.equal(versionOfPage(dbg.top), server.pages[dbg.top.at].version, `seed=${seed} LAW_A screen ${dbg.top.at} v=${versionOfPage(dbg.top)} != ${server.pages[dbg.top.at].version}`);
    }
  }

  // Law (g): after the answer to an own press nobody sees a page from before it
  for (const { t: at, at: page, v } of server.floors) {
    for (const one of tab.events.seen) {
      const drawn = one.t > at && one.at === page ? versionOfPage(one) : null;
      if (drawn !== null) assert.ok(drawn >= v, `seed=${seed} LAW_G drawn ${page} v=${drawn} < ${v}, ${one.t - at} ms after the answer`);
    }
  }

  // Law (f): calm_test invariants (press order/no double/queue drained/tags answered/busy cleared)
  const seenPress = new Map();
  for (const p of server.presses) {
    const prev = seenPress.get(p.number);
    if (prev) assert.ok([0, 401, 409, 429, 503].includes(prev.status), `seed=${seed} LAW_F double press`);
    seenPress.set(p.number, p);
  }
  const dbg = tab.dbg();
  if (dbg && !dbg.notes?.over && !dbg.notes?.cannot) {
    assert.equal(dbg.press.qLen, 0, `seed=${seed} LAW_F queue stuck`);
    assert.equal(dbg.press.active, false, `seed=${seed} LAW_F press active`);
    assert.equal(dbg.busy, 0, `seed=${seed} LAW_F busy`);
    for (const [tag, info] of tab.events.activeTags) {
      const count = tab.events.answered.get(tag) ?? 0;
      if (info.name.startsWith("_go.")) assert.equal(count, 1, `seed=${seed} LAW_F go tag ${tag} count=${count}`);
    }
  }
  tab.close();
}

async function check24_aPhoneThatSavesDataStillRenewsTheScreen() {
  const { clock, server, tab, looksOf } = await openLiveTab({ saveData: true });
  tab.tapGo("/b"); await clock.advance(1000);
  tab.tapGo("/a"); await clock.advance(3000);
  const before = looksOf("/a");
  server.change("/a", "liveOnly"); server.change("/b", "liveOnly");
  await clock.advance(3000);
  assert.deepEqual([versionOfPage(tab.dbg().top), Boolean(tab.dbg().top.stale), looksOf("/a") - before], [2, false, 1], "one look, as without the setting");
  await clock.advance(600000);
  assert.equal(server.aheads.length, 0, "nothing is fetched that nobody looks at");
  tab.tapGo("/b"); await clock.advance(3000);
  assert.equal(versionOfPage(tab.dbg().top), 2, "the kept page is renewed when it is opened");
  tab.close();
}

async function check25_aTabThatLostItsPlaceWaitsForTheReader() {
  const clock = makeClock(), server = makeLiveServer(clock, null, { sendLive: true }), tabs = [];
  for (let index = 0; index < 5; index++) { tabs.push(spawnLiveTab("/a", clock, null, server)); await clock.advance(1000); }
  await clock.advance(600000);
  assert.deepEqual([server.sockets.length, ...tabs.map((tab) => Boolean(tab.dbg().live))], [5, false, true, true, true, true], "five tabs in sight, no fight");
  server.change("/a", "seen");
  await clock.advance(30000);
  assert.deepEqual(tabs.map((tab) => versionOfPage(tab.dbg().top)), [2, 2, 2, 2, 2], "the one without a line looks as it did before there was one");
  tabs[0].tapGo("/b"); await clock.advance(5000);
  assert.equal(server.sockets.length, 5, "an answer with a mark does not take the place back");
  tabs[0].setHidden(true); await clock.advance(1000); tabs[0].setHidden(false);
  await clock.advance(600000);
  assert.deepEqual([server.sockets.length, ...tabs.map((tab) => Boolean(tab.dbg().live))], [6, true, false, true, true, true], "back in sight: one try");
  assert.deepEqual(tabs.flatMap((tab) => tab.events.consoles), []);
  tabs.forEach((tab) => tab.close());
}

async function check26_newsWithoutAMarkIsAlwaysNews() {
  for (const answerMark of [undefined, "0"]) {
    const { clock, server, tab, looksOf } = await openLiveTab();
    tab.tapGo("/b"); await clock.advance(1000);
    tab.tapGo("/a"); await clock.advance(3000);
    server.autoServer = false; server.liveValue = answerMark;
    const slot = server.slots.at(-1), beat = clock.setInterval(() => slot.sock.serverJson({ n: ++slot.n, alive: true, mark: "0" }), 20000);
    const before = looksOf("/a"), ahead = server.aheads.length;
    for (let round = 1; round <= 4; round++) {
      server.stays = round % 2 === 0;
      server.change("/a", "liveOnly"); server.change("/b", "liveOnly");
      slot.sock.serverJson({ n: ++slot.n, changed: ["/a", "/b"], mark: "0" });
      await clock.advance(9000);
      assert.deepEqual([versionOfPage(tab.dbg().top), looksOf("/a") - before, server.aheads.length - ahead], [round + 1, round, round], "one look for each news");
      assert.equal(Boolean(tab.dbg().top.fresh), true, "and it is settled");
    }
    await clock.advance(600000);
    assert.deepEqual([looksOf("/a") - before, server.aheads.length - ahead], [4, 4], "no look without news");
    for (const isBlind of [true, false]) {
      const count = server.aheads.length;
      server.change("/b", "liveOnly");
      slot.sock.serverJson({ n: ++slot.n, changed: ["/b"], mark: isBlind ? "0" : String(server.liveMark) });
      await clock.advance(20000);
      assert.equal(server.aheads.length - count, 1, "one look ahead for a kept page alone");
    }
    server.lookMs = 700;
    tab.tapGo("/a"); await clock.advance(100);
    server.change("/a", "liveOnly");
    slot.sock.serverJson({ n: ++slot.n, changed: ["/a"], mark: "0" });
    await clock.advance(9000);
    assert.equal(versionOfPage(tab.dbg().top), 6, "an answer on its way when the news came does not settle it");
    clock.clearInterval(beat); tab.close();
  }
}

async function check27_theLineTellsOfAnotherPerson() {
  const { clock, server, tab } = await openLiveTab();
  tab.tapGo("/b"); await clock.advance(1000);
  tab.tapGo("/a"); await clock.advance(1000);
  server.slots.at(-1).sock.serverClose(1001);
  await clock.advance(5000);
  assert.deepEqual([server.sockets.length, tab.events.reloads, Boolean(tab.dbg().live)], [2, 0, true], "the same person: nothing happens");
  server.who = "bob";
  server.slots.at(-1).sock.serverClose(1001);
  await clock.advance(1000);
  assert.deepEqual([server.sockets.length, tab.events.reloads], [3, 1], "another person: one look finds it");
  assert.equal(server.sockets.at(-1).closed, true);
  const drawn = tab.events.drawn.length;
  tab.tapGo("/b"); await clock.advance(5000);
  assert.deepEqual([tab.dbg().top.at, tab.events.drawn.length, tab.events.reloads], ["/a", drawn, 1], "a page kept for the one before is not opened");
  tab.close();
}

async function check28_aTabThatComesIntoSightLooksOnce() {
  for (const awayMs of [500, 8000, 60000]) {
    const { clock, server, tab, looksOf } = await openLiveTab();
    tab.tapGo("/b"); await clock.advance(1000);
    tab.tapGo("/a"); await clock.advance(1000);
    const back = async (waitMs) => { tab.setHidden(true); await clock.advance(awayMs); tab.setHidden(false); await clock.advance(waitMs); };
    const before = looksOf("/a"), said = tab.events.notices.length;
    await back(5000);
    assert.equal(looksOf("/a") - before, 1, `one look after ${awayMs} ms`);
    assert.deepEqual([Boolean(tab.dbg().top.fresh), Boolean(tab.dbg().top.stale), tab.events.reloads], [true, false, 0]);
    assert.equal(tab.events.notices.length, said, "and no word about it");
    const all = server.looks.length;
    tab.tapGo("/c"); await clock.advance(3000);
    assert.deepEqual([tab.dbg().top.at, server.looks.length - all], ["/c", 0], "a kept page needs no look after it");
    server.who = "bob";
    await back(5000);
    assert.equal(tab.events.reloads, 1, `another person is found after ${awayMs} ms`);
    tab.close();
  }
}

async function check29_aTapBeforeThatLookDoesNotLoseIt() {
  for (const at of ["/b", "/c"]) {
    const { clock, server, tab, looksOf } = await openLiveTab();
    tab.tapGo("/b"); await clock.advance(1000);
    tab.tapGo("/a"); await clock.advance(5000);
    assert.equal(server.aheads.some((one) => one.at === "/c"), true, "kept, and never opened");
    tab.setHidden(true); await clock.advance(1000);
    server.who = "bob";
    const before = looksOf(at);
    tab.setHidden(false); await clock.advance(100);
    tab.tapGo(at); await clock.advance(3000);
    assert.deepEqual([looksOf(at) - before, tab.events.reloads], [1, 1], "the look goes with the page that was opened");
    tab.close();
  }
}

async function check31_anAnswerFromBeforeTheTabWasAwayTellsNothing() {
  const { clock, server, tab } = await openLiveTab();
  server.lookMs = 3000;
  tab.tapGo("/a"); await clock.advance(500);
  tab.setHidden(true); await clock.advance(500);
  server.who = "bob";
  tab.setHidden(false); await clock.advance(8000);
  assert.equal(tab.events.reloads, 1, "a second look goes after it");
  tab.close();
}

async function check32_aGreetingAloneNeverLoadsThePageAgain() {
  const { clock, server, tab } = await openLiveTab({ enforceRate: true });
  tab.tapGo("/b"); await clock.advance(1000);
  tab.tapGo("/a"); await clock.advance(3000);
  const counts = () => [server.sockets.length, server.looks.length], since = ([lines, looks]) => [server.sockets.length - lines, server.looks.length - looks];
  let said = tab.events.notices.length, from = counts();
  server.greets = "carol"; server.lookMs = 3000;
  server.slots.at(-1).sock.serverClose(1001);
  await clock.advance(3000);
  assert.deepEqual([tab.dbg().asking, tab.events.busy], [true, false], "one look, and it is silent");
  await clock.advance(5000);
  server.lookMs = 0;
  assert.deepEqual([...since(from), Boolean(tab.dbg().live), Boolean(tab.dbg().top.stale), tab.events.reloads], [1, 1, false, false, 0], "the look says the same person");
  await clock.advance(3600000);
  assert.deepEqual([...since(from), tab.events.notices.length], [1, 1, said], "nothing more in an hour");
  server.change("/a", "seen"); await clock.advance(30000);
  assert.equal(versionOfPage(tab.dbg().top), 2, "ordinary looks go on");
  tab.tapGo("/c"); await clock.advance(3000);
  tab.tapGo("/a"); await clock.advance(3000);
  assert.equal(since(from)[0], 1, "and none of them asks for a line");
  from = counts(); said = tab.events.notices.length;
  for (let round = 0; round < 20; round++) { tab.setHidden(true); await clock.advance(5000); tab.setHidden(false); await clock.advance(5000); }
  await clock.advance(3600000);
  const [lines, looks] = since(from);
  assert.equal(lines, 20, "one try each time it comes into sight");
  assert.ok(looks >= 20 && looks <= 40, `${looks} looks for 20 returns`);
  assert.deepEqual([tab.events.reloads, tab.events.notices.length, tab.events.consoles.length], [0, said, 0]);
  assert.ok(server.looks.every((one) => one.status === 200), "none refused");
  server.greets = undefined;
  tab.setHidden(true); await clock.advance(1000); tab.setHidden(false); await clock.advance(5000);
  assert.deepEqual([Boolean(tab.dbg().live), Boolean(tab.dbg().top.fresh)], [true, true], "the line is back when the signs agree");
  tab.close();
}

async function check30_nobodyAskedForThatLookSoItIsSilent() {
  const { clock, server, tab } = await openLiveTab();
  const said = tab.events.notices.length;
  server.lookMs = 12000;
  tab.setHidden(true); await clock.advance(1000); tab.setHidden(false);
  await clock.advance(11500);
  assert.deepEqual([tab.dbg().asking, tab.events.busy, tab.events.notices.length], [true, false, said], "a slow answer is not waited for in sight");
  tab.close();
}

async function check33_aPageThatNobodyOpenedIsRenewedSeldom() {
  const named = ["/n1", "/n2"], { clock, server, tab } = await openLiveTab({ addrs: ["/a", "/b", "/c", "/d", "/f", ...named], next: named });
  await clock.advance(3000);
  const aheadsOf = (at) => server.aheads.filter((one) => one.at === at).length, sale = () => { for (const at of ["/b", ...named]) server.change(at, "liveOnly"); };
  assert.deepEqual(named.map(aheadsOf), [1, 1], "fetched ahead");
  const before = aheadsOf("/b");
  for (let round = 0; round < 45; round++) { sale(); await clock.advance(20000); }
  assert.equal(aheadsOf("/b") - before, 45, "a page of the menu follows each sale");
  for (const at of named) assert.ok(aheadsOf(at) >= 3 && aheadsOf(at) <= 4, `${at}: ${aheadsOf(at)} looks in fifteen minutes`);
  sale(); await clock.advance(1000);
  const looks = server.looks.length;
  tab.tapGo("/n1"); await clock.advance(5000);
  assert.deepEqual([tab.dbg().top.at, versionOfPage(tab.dbg().top), server.looks.length - looks], ["/n1", server.pages["/n1"].version, 1], "a tap shows it and renews it");
  tab.tapGo("/a"); await clock.advance(5000);
  const opened = aheadsOf("/n1");
  sale(); await clock.advance(5000);
  assert.equal(aheadsOf("/n1") - opened, 1, "an opened page follows each sale");
  tab.close();
}

async function check34_aTurnedPhoneRenewsAnUnopenedPageSeldomToo() {
  const wide = "wide=800&line=73&ground=0&charts=1", { clock, server, tab } = await openLiveTab({ addrs: ["/a", "/n1"], next: ["/n1"] });
  await clock.advance(3000);
  await tab.workerAsk("request", { target: `/look?at=/a&${wide}`, parse: true, at: "/a", layout: wide, bg: true });
  tab.workers[0].postMessage({ cmd: "setState", args: { pressing: true } });
  tab.workers[0].postMessage({ cmd: "schedulePrefetch", args: { at: "/a", layout: wide } });
  await clock.advance(50);
  server.change("/n1", "liveOnly");
  await clock.advance(50);
  tab.workers[0].postMessage({ cmd: "setState", args: { pressing: false } });
  const before = server.aheads.length;
  for (let round = 0; round < 12; round++) { await clock.advance(20000); server.change("/n1", "liveOnly"); }
  assert.equal(server.aheads.length - before, 1, "once for the new layout, not once for each sale");
  tab.close();
}

async function check35_newsOfUnopenedPagesAloneRenewThemToo() {
  for (const lookMs of [0, 15000]) {
    const { clock, server, tab } = await openLiveTab({ addrs: ["/a", "/n1"], next: ["/n1"] });
    await clock.advance(3000);
    server.lookMs = lookMs;
    for (let round = 0; round < 90; round++) { server.change("/n1", "liveOnly"); await clock.advance(10000); }
    const many = server.aheads.filter((one) => one.at === "/n1").length;
    assert.ok(many >= 3 && many <= 4, `${many} looks in fifteen minutes, ${lookMs ? "news during each" : "no other news"}`);
    tab.close();
  }
}

// What JUI would hold after these lines: the components by name and the data.
function heldBy(lines) {
  const components = new Map();
  let model = {};
  for (const line of lines) {
    const { createSurface: made, updateComponents: more, updateDataModel: data } = JSON.parse(line);
    for (const one of [...(made?.components ?? []), ...(more?.components ?? [])]) components.set(one.id, one);
    if (made) model = structuredClone(made.dataModel);
    if (data) model = data.path === "/" ? data.value : { ...model, [data.path.slice(1)]: data.value };
  }
  return { components: [...components.values()].sort((one, other) => (one.id < other.id ? -1 : 1)), model };
}

function pageAsWhole(server, at) {
  const [head, ...lines] = server.buildLook(at, server.who).text.split("\n").filter(Boolean), { title, stamp, weight, next, me } = JSON.parse(head);
  return { title, stamp, weight, next, me, ...heldBy(lines) };
}

async function pageAsKept(tab, at, layout = LAYOUT) {
  const got = await tab.workerAsk("getPage", { at, layout });
  if (!got) return null;
  const { title, stamp, weight, next, me, lines, drop, how } = JSON.parse(JSON.stringify(got.page));
  assert.deepEqual([drop, how], [[], "new"]);
  return { title, stamp, weight, next, me, ...heldBy(lines) };
}

const ODD_WORDS = ["", "plain", 'quoted "path":"/list"', "back\\slash", "two\nlines", "ж ☂ 👩‍🎤", "</script>", '{"version":"1.0","createSurface":{}}'];

function randomPage(rng, before) {
  const words = () => rng.pick(ODD_WORDS) + rng.range(0, 99), rows = () => Array.from({ length: rng.range(0, 6) }, (_, id) => ({ id: `r${id}`, name: words(), sum: rng.range(0, 9999), on: rng.chance(0.5) }));
  const isNew = !before || rng.chance(0.15), keys = isNew ? ["pages", "money", "note", "page"].filter((key) => key === "page" || rng.chance(0.7)) : Object.keys(before.dataModel).filter((key) => !["nav", "answers", "_"].includes(key));
  const values = { pages: rows, money: () => ({ bar: rng.range(0, 999), door: null, by: { card: rng.range(0, 99), cash: words() } }), note: () => (rng.chance(0.3) ? null : words()), page: () => ({ about: words(), rows: rows() }) };
  const components = isNew ? [{ id: "root", component: "Column", children: keys }, ...keys.map((id) => ({ id, component: "Text", text: { "@path": `/${id}` }, hint: words() }))] : before.components;
  const dataModel = { nav: { route: "/b" }, answers: [], _: { as_of: `10:${rng.range(10, 59)}` } };
  for (const key of keys) dataModel[key] = before && !isNew && rng.chance(0.5) ? before.dataModel[key] : values[key]();
  return { isNew, settings: {}, components, dataModel, head: { weight: [components.length, rng.range(1, 99), rng.range(100, 999), 100], ...(!before || rng.chance(0.3) ? { next: ["/n1"] } : {}) } };
}

// The same random evening for a phone that merges and for one that fetches whole.
async function randomEvening(seed, source) {
  const rng = makeRng(seed), addrs = ["/a", "/b", "/c", "/n1"], clock = makeClock(), server = makeLiveServer(clock, null, { sendLive: true, addrs, next: ["/n1"] });
  const put = (at, kind) => { const page = randomPage(rng, server.pages[at].custom); server.pages[at].custom = page; server.change(at, page.isNew ? "stamp" : kind); };
  for (const at of addrs.slice(1)) put(at, "stamp");
  const tab = spawnLiveTab("/a", clock, null, server, { pagesSource: source });
  await clock.advance(70000);
  for (const at of addrs.slice(1)) assert.ok(await pageAsKept(tab, at), `${at} is kept`);
  for (let round = 0; round < 12; round++) {
    server.lookMs = rng.pick([5, 5, 200, 700]);
    for (const at of addrs.slice(1)) if (rng.chance(0.7)) put(at, "liveOnly");
    await clock.advance(rng.range(1, 900));
    if (rng.chance(0.3)) put(rng.pick(addrs.slice(1)), "liveOnly");
    await clock.advance(60000);
    for (const at of addrs.slice(1)) assert.deepEqual(await pageAsKept(tab, at), pageAsWhole(server, at), `seed ${seed}, round ${round}, ${at}: as a whole page`);
  }
  tab.close();
  return server.aheads;
}

async function check36_aPageThatWasMergedIsAsAWholeOne() {
  const count = { stay: 0, new: 0, asked: 0, whole: 0 };
  for (let seed = 1; seed <= 60; seed++) {
    const merged = await randomEvening(seed), whole = await randomEvening(seed, pagesSource.replace("const DATA_ONLY = true;", "const DATA_ONLY = false;"));
    for (const one of merged) count[one.how]++;
    count.asked += merged.length; count.whole += whole.length;
    assert.ok(whole.every((one) => one.how === "new" && !one.holds), "one constant brings back the whole pages");
  }
  assert.ok(count.stay > 2 * count.new, `most are data alone: ${JSON.stringify(count)}`);
  assert.equal(count.asked, count.whole, "and no request more");
}

async function check37_whatDoesNotFitIsFetchedWhole() {
  const asHead = (text, more) => { const [head, ...rest] = text.split("\n"); return [JSON.stringify({ ...JSON.parse(head), ...more }), ...rest].join("\n"); };
  const spoils = {
    cutInALine: (text) => text.slice(0, -20), noEnd: (text) => text.slice(0, -1), noData: (text) => text.slice(0, text.indexOf("\n") + 1),
    oneBadLine: (text) => text.replace('"path":"/page","value":{', '"path":"/page","value":'), otherStamp: (text) => asHead(text, { stamp: "9999999999999999" }),
    otherSurface: (text) => asHead(text, { surface: "p7" }), lineOfAnother: (text) => text.replace(/"surfaceId":"p\d+","path":"\/page"/, '"surfaceId":"p7","path":"/page"'),
    olderMark: (text) => asHead(text, { live: "1" }), noMark: (text) => asHead(text, { live: undefined }), badMark: (text) => asHead(text, { live: "x12345678" }), over: (text) => asHead(text, { how: "over" }),
  };
  for (const [name, spoil] of Object.entries(spoils)) {
    const rng = makeRng(7), { clock, server, tab } = await openLiveTab({ addrs: ["/a", "/b"] });
    const put = () => { let page = randomPage(rng, server.pages["/b"].custom); while (server.pages["/b"].custom && page.isNew) page = randomPage(rng, server.pages["/b"].custom); server.pages["/b"].custom = page; server.change("/b", "liveOnly"); };
    server.pages["/b"].stamp = "3333333333333333"; put(); await clock.advance(5000);
    const before = pageAsWhole(server, "/b"), from = server.aheads.length, asked = () => server.aheads.slice(from).map((one) => Boolean(one.holds));
    server.lookMs = 400; server.spoil = (at, text, rec) => (rec.holds ? spoil(text) : text);
    put(); await clock.advance(650);
    assert.deepEqual(await pageAsKept(tab, "/b"), before, `${name}: the kept page is whole and as it was`);
    await clock.advance(5000);
    assert.deepEqual(asked(), [true, false], `${name}: asked for whole, once`);
    assert.deepEqual(await pageAsKept(tab, "/b"), pageAsWhole(server, "/b"), name);
    server.spoil = null; put(); await clock.advance(5000);
    assert.deepEqual(asked(), [true, false, true], `${name}: then as data again`);
    assert.deepEqual(await pageAsKept(tab, "/b"), pageAsWhole(server, "/b"));
    tab.close();
  }
}

async function check38_withoutAMarkEveryPageIsFetchedWhole() {
  const { clock, server, tab } = await openLiveTab({ addrs: ["/a", "/b"], sendLive: false });
  for (const at of ["/b", "/a"]) { tab.tapGo(at); await clock.advance(2000); }
  const from = server.aheads.length;
  tab.workers[0].postMessage({ cmd: "schedulePrefetch", args: { at: "/a", layout: LAYOUT, addresses: ["/b"], mark: "2", force: true } });
  await clock.advance(5000);
  assert.deepEqual(server.aheads.slice(from).map((one) => [one.at, Boolean(one.holds)]), [["/b", false]]);
  tab.close();
}

async function check39_aTurnedPhoneTellsOfNoPageOfTheOtherLayout() {
  const wide = "wide=800&line=73&ground=0&charts=1", { clock, server, tab } = await openLiveTab({ addrs: ["/a", "/b"] });
  await tab.workerAsk("request", { target: `/look?at=/a&${wide}`, parse: true, at: "/a", layout: wide, bg: true });
  const from = server.aheads.length;
  tab.workers[0].postMessage({ cmd: "schedulePrefetch", args: { at: "/a", layout: wide, addresses: ["/b"] } });
  await clock.advance(2000);
  server.change("/b", "liveOnly"); await clock.advance(5000);
  assert.deepEqual(server.aheads.slice(from).map((one) => [one.target.includes("wide=800"), Boolean(one.holds)]), [[true, false], [true, true]], "first whole, then the data");
  assert.deepEqual((await pageAsKept(tab, "/b", wide)).model, pageAsWhole(server, "/b").model);
  tab.close();
}

async function check40_aPageReplacedMeanwhileIsNotMergedInto() {
  for (const isBlind of [false, true]) await replacedMeanwhile(isBlind);
}

async function replacedMeanwhile(isBlind) {
  const { clock, server, tab } = await openLiveTab({ addrs: ["/a", "/b"] }), from = server.aheads.length;
  server.isBlind = isBlind; server.lookMs = 2000; server.change("/b", "liveOnly"); await clock.advance(700);
  assert.deepEqual(server.aheads.slice(from).map((one) => one.holds !== null), [true], "the data is on its way");
  server.lookMs = 5; server.change("/b", "liveOnly");
  tab.workers[0].postMessage({ id: 1, cmd: "request", args: { target: `/look?at=/b&${LAYOUT}`, parse: true, at: "/b", layout: LAYOUT, bg: true } });
  await clock.advance(100);
  const newer = pageAsWhole(server, "/b");
  assert.deepEqual(await pageAsKept(tab, "/b"), newer);
  for (let step = 0; step < 50; step++) { await clock.advance(100); assert.deepEqual(await pageAsKept(tab, "/b"), newer, "the older data does not take its place"); }
  tab.close();
}

async function check41_dataAloneAsksForALineAgainAsAWholePageDoes() {
  for (const source of [pagesSource, pagesSource.replace("const DATA_ONLY = true;", "const DATA_ONLY = false;")]) {
    const { clock, server, tab } = await openLiveTab({ addrs: ["/a", "/b"] }, { pagesSource: source });
    for (const at of ["/b", "/a"]) { tab.tapGo(at); await clock.advance(2000); }
    const slot = server.slots.at(-1), from = server.aheads.length, lines = server.sockets.length;
    slot.closed = true; slot.sock.serverClose(1008); await clock.advance(3000);
    assert.equal(server.sockets.length, lines, "the line was refused: none by itself");
    tab.workers[0].postMessage({ cmd: "schedulePrefetch", args: { at: "/a", layout: LAYOUT, mark: "2", force: true } });
    await clock.advance(3000);
    assert.deepEqual([server.aheads.length - from, server.sockets.length], [1, lines + 1]);
    tab.close();
  }
}

// No data answer ever fits: the second in a row ends the asking for it, so each change costs one look and not two.
async function check42_dataThatNeverFitsCostsOneLookMoreAndNotOneEachTime() {
  const { clock, server, tab } = await openLiveTab({ addrs: ["/a", "/b"] }), from = server.aheads.length;
  const asked = () => server.aheads.slice(from).map((one) => (one.holds ? "data" : "whole")).join(" "), sale = async () => { server.change("/b", "liveOnly"); await clock.advance(20000); };
  server.spoil = (at, text, rec) => (rec.holds ? text.slice(0, -1) : text);
  for (let round = 0; round < 6; round++) await sale();
  assert.equal(asked(), "data whole data whole whole whole whole whole");
  assert.deepEqual(await pageAsKept(tab, "/b"), pageAsWhole(server, "/b"));
  tab.close();
}

async function check43_oneThatFitsForgetsTheOneThatDidNot() {
  const { clock, server, tab } = await openLiveTab({ addrs: ["/a", "/b"] }), from = server.aheads.length;
  for (let round = 0; round < 6; round++) {
    server.spoil = round % 2 ? null : (at, text, rec) => (rec.holds ? text.slice(0, -1) : text);
    server.change("/b", "liveOnly"); await clock.advance(20000);
  }
  assert.equal(server.aheads.slice(from).map((one) => (one.holds ? "data" : "whole")).join(" "), Array(3).fill("data whole data").join(" "));
  tab.close();
}

async function check44_aMergedPageCountsWithAllItsBytes() {
  const { clock, server, tab } = await openLiveTab({ addrs: ["/a", "/b"] }), rng = makeRng(3), from = server.aheads.length;
  server.pages["/b"].custom = randomPage(rng, null); server.change("/b", "stamp"); await clock.advance(5000);
  const room = async () => (await tab.workerAsk("stats", {})).bytes, before = await room();
  server.pages["/b"].custom = { ...server.pages["/b"].custom, isNew: false, dataModel: { ...server.pages["/b"].custom.dataModel, page: { about: "x".repeat(20000), rows: [] } } };
  server.change("/b", "liveOnly"); await clock.advance(5000);
  assert.equal(server.aheads.at(-1).how, "stay");
  assert.ok(server.aheads.length - from >= 2);
  const lines = (await tab.workerAsk("getPage", { at: "/b", layout: LAYOUT })).page.lines, bytes = lines.reduce((sum, line) => sum + Buffer.byteLength(line), 0);
  assert.ok(bytes > 20000 && (await room()) - before >= 19000 && (await room()) >= bytes, "the head, the old page and the new data");
  tab.close();
}

async function check45_aNamedPageWhoseDataDoesNotFitIsFetchedWholeAtOnce() {
  const { clock, server, tab } = await openLiveTab({ addrs: ["/a", "/n1"], next: ["/n1"] });
  await clock.advance(3000);
  const from = server.aheads.length, asked = () => server.aheads.slice(from).map((one) => Boolean(one.holds));
  server.spoil = (at, text, rec) => (rec.holds ? text.slice(0, -1) : text);
  for (let round = 0; round < 90 && asked().length === 0; round++) { server.change("/n1", "liveOnly"); await clock.advance(10000); }
  assert.deepEqual(asked(), [true, false]);
  assert.deepEqual(await pageAsKept(tab, "/n1"), pageAsWhole(server, "/n1"));
  tab.close();
}

// The first page is fetched before there is a worker: its names must reach the worker all the same.
async function check46_theFirstPageNamesItsOwnPages() {
  const { clock, server, tab } = await openLiveTab({ addrs: ["/a", "/b", "/a/1", "/a/2", "/n1"], names: { "/a": ["/a/1", "/a/2"], "/b": ["/n1"] } });
  await clock.advance(10000);
  const asked = server.aheads.map((one) => one.at);
  for (const at of ["/a/1", "/a/2", "/n1"]) assert.equal(asked.filter((one) => one === at).length, 1, `${at} is asked for once: ${asked}`);
  tab.close();
}

// A data answer that does not fit, a refusal and a broken answer: each has a way of its own.
async function check47_aMisfitARefusalAndABrokenAnswerEachGoTheirWay() {
  const ways = [["misfit", 200, 0, "data whole", 1000], ["refused", 429, 10, "data data", 12000], ["broken", 503, 0, "data data", 120000]];
  for (const [name, status, after, wanted, ms] of ways) {
    const { clock, server, tab } = await openLiveTab({ addrs: ["/a", "/b"] }), from = server.aheads.length;
    let fails = 1;
    if (status === 200) server.spoil = (at, text, rec) => (rec.holds && fails-- > 0 ? text.slice(0, -1) : text);
    else server.failAhead = (at, holds) => (holds && fails-- > 0 ? { status, after } : null);
    server.change("/b", "liveOnly");
    await clock.advance(ms);
    assert.equal(server.aheads.slice(from).map((one) => (one.holds ? "data" : "whole")).join(" "), wanted, name);
    assert.deepEqual(await pageAsKept(tab, "/b"), pageAsWhole(server, "/b"), name);
    server.change("/b", "liveOnly");
    await clock.advance(20000);
    assert.equal(Boolean(server.aheads.at(-1).holds), true, `${name}: and data alone again after it`);
    tab.close();
  }
}

// Two open pages of one person share the thirty: each keeps a share, and few looks are refused.
async function check48_twoOpenPagesShareTheThirtyWithFewRefusals() {
  const { clock, server, tab } = await openLiveTab({ enforceRate: true });
  const other = spawnLiveTab("/a", clock, null, server), pages = ["/b", "/c", "/d"];
  await clock.advance(60000);
  const from = server.aheads.length;
  for (let turn = 0; turn < 120; turn++) {
    for (const at of pages) server.change(at, "liveOnly");
    await clock.advance(15000);
  }
  const asked = server.aheads.slice(from), refused = asked.filter((one) => one.status === 429).length;
  assert.ok(asked.length - refused >= 225, `of 300 in half an hour ${asked.length - refused} are answered`);
  assert.ok(refused <= 45, `${refused} refused`);
  await clock.advance(180000);
  for (const one of [tab, other]) for (const at of pages) assert.deepEqual(await pageAsKept(one, at), pageAsWhole(server, at), `${at} is current in both pages`);
  other.close();
  const alone = server.aheads.length;
  for (let turn = 0; turn < 60; turn++) {
    for (const at of pages) server.change(at, "liveOnly");
    await clock.advance(15000);
  }
  const last = server.aheads.slice(alone).filter((one) => clock.now - one.t <= 300000);
  assert.deepEqual([last.length, last.filter((one) => one.status === 429).length], [50, 0], "left alone it has all ten for news again");
  tab.close();
}

// A busy night: the pages that the person opened change all the time. News leave room to what is not held yet.
async function check49_newsLeaveRoomForThePagesThatAreNotHeld() {
  const names = ["/r1", "/r2", "/r3", "/r4"], { clock, server, tab } = await openLiveTab({ addrs: ["/a", "/b", "/c", "/d", "/e", ...names], names: { "/e": names }, enforceRate: true });
  const busy = async (turns) => { for (let turn = 0; turn < turns; turn++) { for (const at of ["/a", "/b", "/c", "/d"]) server.change(at, "liveOnly"); await clock.advance(5000); } };
  for (const at of names) server.pages[at].nav = ["/a"];
  await busy(36);
  tab.tapGo("/e");
  await busy(1);
  for (const at of names) assert.ok(await pageAsKept(tab, at), `${at} is held five seconds later`);
  assert.equal(server.aheads.filter((one) => one.status === 429).length, 0, "and nothing was refused");
  tab.close();
}

// The line holds twelve pages, the store more: those that the person opened are among the twelve, however many came ahead after them.
async function check50_theLineHoldsTheOpenedPagesFirst() {
  const rows = Array.from({ length: 12 }, (_, i) => `/r${i}`), { clock, server, tab } = await openLiveTab({ addrs: ["/a", "/b", "/c", "/d", "/e", ...rows] });
  server.pages["/e"].rows = rows;
  for (const at of ["/b", "/c", "/d", "/e"]) { tab.tapGo(at); await clock.advance(500); }
  await clock.advance(61000);
  for (const at of rows) assert.ok(server.aheads.some((one) => one.at === at), `${at} was asked for`);
  const held = [...server.slots.at(-1).held.keys()];
  assert.equal(held.length, 12);
  for (const at of ["/a", "/b", "/c", "/d", "/e"]) assert.ok(held.includes(at), `${at} is on the line: ${held}`);
  tab.close();
}

// Lists of twelve rows, and a page that the person has opened: news of it do not wait behind the rows, with one open page or two.
const listsOf = (count, more = {}) => {
  const lists = Array.from({ length: count }, (_, i) => `/l${i}`), rows = lists.flatMap((at) => Array.from({ length: 12 }, (_, i) => `${at}/${i}`));
  return { lists, rows, opts: { addrs: ["/a", "/b", "/c", "/d", ...lists, ...rows], enforceRate: true, ...more } };
};
function giveRows(server, lists) {
  for (const at of lists) server.pages[at].rows = Array.from({ length: 12 }, (_, i) => `${at}/${i}`);
}
const waitOf = (server, at, from) => (server.aheads.find((one) => one.at === at && one.t >= from && one.status === 200)?.t ?? Infinity) - from;

async function check51_rowsLeaveRoomForNews() {
  for (const [pages, wait] of [[1, 0], [1, 61000], [2, 0], [2, 61000]]) {
    const { lists, rows, opts } = listsOf(3), { clock, server, tab } = await openLiveTab(opts), tabs = [tab], name = `${pages} open, ${wait} ms after the opening`;
    giveRows(server, lists);
    if (pages === 2) tabs.push(spawnLiveTab("/a", clock, null, server));
    await clock.advance(1000);
    for (const one of tabs) one.tapGo("/b");
    await clock.advance(1000 + wait);
    for (const at of lists) { for (const one of tabs) one.tapGo(at); await clock.advance(4000); }
    const from = clock.now, looks = server.aheads.filter((one) => from - one.t < 60000);
    assert.equal(looks.filter((one) => rows.includes(one.at)).length, 8 * pages, `${name}: each has its share of rows`);
    server.change("/b", "liveOnly");
    await clock.advance(2000);
    assert.ok(waitOf(server, "/b", from) <= 1000, `${name}: news of an opened page waited ${waitOf(server, "/b", from)} after ${looks.length} looks`);
    for (const one of tabs) assert.deepEqual(await pageAsKept(one, "/b"), pageAsWhole(server, "/b"));
    assert.equal(server.aheads.filter((one) => one.status === 429).length, 0, `${name}: and none is refused`);
    for (const one of tabs) one.close();
  }
}

// All pages change all the time: a row that nobody opened is not fetched again for that.
async function check52_aChangedRowThatNobodyOpenedIsLeftAlone() {
  const { lists, rows, opts } = listsOf(1), { clock, server, tab } = await openLiveTab(opts);
  giveRows(server, lists);
  tab.tapGo("/l0");
  for (let turn = 0; turn < 120; turn++) { for (const at of opts.addrs) server.change(at, "liveOnly"); await clock.advance(5000); }
  for (const at of rows) assert.equal(server.aheads.filter((one) => one.at === at).length, 1, `${at} is fetched once in ten minutes`);
  tab.tapGo(rows[3]);
  await clock.advance(1000);
  assert.equal(versionOfPage(tab.dbg().top), server.pages[rows[3]].version, "and is new when it comes on the screen");
  tab.close();
}

// A held page that the line does not watch, or has not confirmed since it was read, is an old one: shown at once and renewed at once.
// Words say so only when the answer takes longer than a second.
async function openedRow(way, lookMs) {
  const { lists, rows, opts } = listsOf(1), { clock, server, tab } = await openLiveTab(opts);
  giveRows(server, lists);
  tab.tapGo(lists[0]);
  await clock.advance(61000);
  const held = [...server.slots.at(-1).held.keys()], isHeld = way !== "beside the line";
  const row = rows.find((at) => held.includes(at) === isHeld && server.aheads.some((one) => one.at === at));
  assert.ok(row, `${way}: there is such a row`);
  if (way === "dead line") server.blackhole = true;
  if (way === "dead line") await clock.advance(26000);
  server.change(row, "liveOnly");
  if (way === "dead line") await clock.advance(1000);
  const from = clock.now, drawn = tab.events.drawn.length, notices = tab.events.notices.length;
  server.lookMs = lookMs;
  tab.tapGo(row);
  await clock.advance(250);
  const first = tab.events.drawn[drawn], look = server.looks.find((one) => one.at === row);
  assert.deepEqual([first?.at, first?.old, versionOfPage(first)], [row, true, 1], `${way}: the held one is shown at once, as an old one`);
  assert.ok(first.t - from <= 10 && !look?.delivered, `${way}: before any answer`);
  assert.ok(look && look.t - from <= 20, `${way}: the person's own look goes at once`);
  assert.ok(tab.dbg().top.old && tab.dbg().top.stale, `${way}: nothing takes it for current`);
  await clock.advance(from + 980 - clock.now);
  assert.equal(tab.events.notices.length, notices, `${way}: no word in the first second`);
  if (lookMs > 1000) {
    await clock.advance(50);
    assert.equal(tab.words(), "From 1 minutes ago. Updating.");
    await clock.advance(from + lookMs - 50 - clock.now);
    assert.match(tab.words(), /Updating\./, `${way}: the words stay until the answer`);
    await clock.advance(150);
  }
  assert.equal(versionOfPage(tab.dbg().top), 2, `${way}: the answer brings the new one`);
  assert.equal(tab.words(), "", `${way}: no word with it`);
  await clock.advance(3000);
  assert.equal(tab.events.notices.length, notices + Number(lookMs > 1000), `${way}: and none after it`);
  tab.close();
}

async function check53_aRowBesideTheLineIsAnOldOne() {
  for (const lookMs of [300, 3000]) await openedRow("beside the line", lookMs);
}

async function check54_aRowOnASilentLineIsAnOldOne() {
  for (const lookMs of [300, 3000]) await openedRow("dead line", lookMs);
}

// The line says nothing any more, and does not close either.
async function check55_thePageOnTheScreenIsRenewedWhenTheLineIsDead() {
  for (const isJustOpened of [true, false]) {
    const { clock, server, tab } = await openLiveTab({ enforceRate: true });
    await clock.advance(30000);
    server.blackhole = true;
    if (isJustOpened) tab.tapGo("/u1");
    await clock.advance(500);
    const at = tab.dbg().top.at, from = clock.now, count = server.looks.length;
    server.change(at, "liveOnly");
    await clock.advance(isJustOpened ? 12000 : 55000);
    assert.equal(versionOfPage(tab.dbg().top), 2, `${at} is renewed while the person looks at it`);
    assert.ok(server.looks.length - count <= 2, "with few looks");
    assert.equal(tab.words(), "", "in silence");
    await clock.advance(120000);
    assert.ok(server.looks.length - count <= 2, `and not again and again: ${server.looks.length - count} since ${from}`);
    tab.close();
  }
}

// What was read a moment ago and is on a line that lives is current: no mark, and no look.
async function check56_aWatchedPageStaysCurrent() {
  const { clock, server, tab } = await openLiveTab();
  for (const at of ["/b", "/c", "/a"]) { tab.tapGo(at); await clock.advance(1000); }
  const count = server.looks.length;
  for (const at of ["/b", "/c", "/a"]) {
    const drawn = tab.events.drawn.length;
    tab.tapGo(at);
    await clock.advance(1000);
    assert.deepEqual([tab.dbg().top.at, tab.events.drawn.slice(drawn).some((one) => one.old), tab.words()], [at, false, ""]);
  }
  assert.equal(server.looks.length, count, "no look for any");
  tab.close();
}

// The greeting is fast and the answers are slow: the line stays. One that is dead is found all the same.
async function browse({ clock, server, tab }, taps) {
  for (let tap = 0; tap < taps; tap++) {
    const at = ["/b", "/c", "/u1", "/a", "/d", "/u2"][tap % 6];
    server.change(at, "liveOnly");
    tab.tapGo(at);
    await clock.advance(10000);
  }
}

async function check57_aSlowLineIsNotClosedAgainAndAgain() {
  const chances = Array.from({ length: 30 }, (_, seed) => makeRng(seed + 1));
  for (const answerMs of [() => 6000, ...chances.map((rng) => () => rng.range(0, 7000))]) {
    const live = await openLiveTab({ enforceRate: true }), { clock, server, tab } = live, before = server.sockets.length;
    server.answerMs = answerMs;
    await browse(live, 60);
    assert.ok(server.sockets.length - before <= 3, `${server.sockets.length - before} new lines in ten minutes`);
    server.blackhole = true;
    tab.tapGo("/b");
    await clock.advance(1000);
    server.change("/b", "liveOnly");
    await clock.advance(55000);
    assert.equal(versionOfPage(tab.dbg().top), server.pages["/b"].version, "the dead line is found, and the page on the screen renewed");
    tab.close();
  }
}

// What the phone has only sent makes no page on the screen current: a press would not look first.
async function check58_thePageOnTheScreenIsCurrentOnlyWhenConfirmed() {
  const { clock, server, tab } = await openLiveTab();
  tab.tapGo("/u1");
  await clock.advance(1000);
  assert.equal(tab.dbg().top.fresh, 1, "confirmed");
  server.blackhole = true;
  tab.tapGo("/u2");
  await clock.advance(1000);
  assert.deepEqual([tab.dbg().top.at, Boolean(tab.dbg().top.fresh)], ["/u2", false], "sent, and not confirmed");
  tab.close();
}

// A phone in a pocket: the socket is dead, and the network is not slow.
async function check59_wakingWithADeadSocketOpensANewLineAtOnce() {
  for (const sleepMs of [21000, 27000, 34000]) {
    const live = await openLiveTab({ enforceRate: true }), { clock, server, tab } = live;
    for (let time = 1; time <= 5; time++) {
      await browse(live, 1);
      tab.setHidden(true);
      server.slots.at(-1).dead = true;
      await clock.advance(sleepMs);
      const before = server.sockets.length;
      tab.setHidden(false);
      await clock.advance(200);
      tab.tapGo(["/b", "/c", "/u1", "/a", "/d"][time - 1]);
      await clock.advance(2800);
      assert.deepEqual([server.sockets.length - before, server.slots.at(-1).greeted, tab.dbg().live], [1, true, true], `${time}: a new line in three seconds after ${sleepMs}`);
    }
    tab.close();
  }
}

async function check63_wakingIsNotPatient() {
  const live = await openLiveTab({ enforceRate: true }), { clock, server, tab } = live, first = server.sockets.length;
  server.answerMs = () => 6000;
  await browse(live, 12);
  assert.equal(server.sockets.length - first, 1, "one miss: patience is on");
  tab.setHidden(true);
  server.slots.at(-1).dead = true;
  await clock.advance(15000);
  const before = server.sockets.length;
  tab.setHidden(false);
  await clock.advance(3000);
  assert.deepEqual([server.sockets.length - before, tab.dbg().live], [1, true], "a new line in three seconds");
  tab.close();
}

async function check60_aLineThatIsFastAgainIsTrustedAsBefore() {
  const live = await openLiveTab({ enforceRate: true }), { clock, server, tab } = live;
  server.answerMs = () => 6000;
  await browse(live, 30);
  server.answerMs = null;
  await browse(live, 6);
  const before = server.sockets.length;
  server.slots.at(-1).dead = true;
  server.change("/b", "liveOnly");
  tab.tapGo("/f");
  await clock.advance(5600);
  assert.equal(server.sockets.length - before, 1, "a dead line is found in five seconds again");
  tab.close();
}

// Two old pages one after the other: the second does not wait for the gap between looks that nobody asked for.
async function check61_theSecondOldPageIsAskedForAtOnce() {
  const { clock, server, tab } = await openLiveTab({ enforceRate: true });
  for (const at of ["/b", "/c", "/a"]) { tab.tapGo(at); await clock.advance(5000); }
  server.blackhole = true;
  await clock.advance(80000);
  for (const at of ["/b", "/c"]) {
    const from = clock.now;
    tab.tapGo(at);
    await clock.advance(300);
    assert.ok(server.looks.some((one) => one.at === at && one.t >= from && one.t - from <= 20), `${at} is asked for at once`);
  }
  tab.close();
}

// Somebody who taps as fast as they can, and every page is an old one.
async function check62_theMostLooksInAMinuteStay() {
  const { clock, server, tab } = await openLiveTab({ enforceRate: true }), all = ["/b", "/c", "/u1", "/d", "/a"];
  for (const at of all) { tab.tapGo(at); await clock.advance(5000); }
  server.blackhole = true;
  await clock.advance(80000);
  const count = server.looks.length;
  for (let tap = 0; tap < 1500; tap++) { tab.tapGo(all[tap % 5]); await clock.advance(100); }
  const times = server.looks.slice(count).map(({ t }) => t), most = Math.max(...times.map((from) => times.filter((t) => t >= from && t - from < 60000).length));
  assert.ok(most <= 28 && times.length >= 20, `${most} looks in a minute, ${times.length} in all`);
  tab.close();
}

function applyTestPtr(root, p, v) {
  if (!p || p === "/") return structuredClone(v);
  const ks = p.slice(1).split("/").map((k) => k.replace(/~1/g, "/").replace(/~0/g, "~"));
  const out = root && typeof root === "object" ? root : {};
  let cur = out;
  for (let i = 0; i < ks.length - 1; i++) {
    const k = ks[i];
    if (!cur[k] || typeof cur[k] !== "object") cur[k] = {};
    cur = cur[k];
  }
  cur[ks.at(-1)] = structuredClone(v);
  return out;
}

function makeModelTracker() {
  const surfaces = new Map();
  return {
    surfaces,
    model: () => [...surfaces.values()].at(-1)?.model,
    comps: () => [...surfaces.values()].at(-1)?.comps,
    surfaceId: () => [...surfaces.keys()].at(-1),
    onFeed(lines) {
      for (const raw of lines) {
        const msg = JSON.parse(raw);
        if (msg.createSurface) {
          const cs = msg.createSurface;
          surfaces.set(cs.surfaceId, { model: structuredClone(cs.dataModel ?? {}), comps: new Map((cs.components ?? []).map((c) => [c.id, structuredClone(c)])) });
        } else if (msg.updateDataModel) {
          const u = msg.updateDataModel, s = surfaces.get(u.surfaceId);
          if (s) s.model = applyTestPtr(s.model, u.path, u.value);
        } else if (msg.updateComponents) {
          const u = msg.updateComponents, s = surfaces.get(u.surfaceId);
          if (s) for (const c of u.components ?? []) s.comps.set(c.id, structuredClone(c));
        } else if (msg.deleteSurface) {
          surfaces.delete(msg.deleteSurface.surfaceId);
        }
      }
    },
  };
}

const NIGHTS_ROW_COMPS = [
  { id: "root", component: "Column", children: ["b3__list", "b3__save", "b3__form_in", "b4__list", "b4__save", "btn1"] },
  { id: "b3__list", component: "Column", children: { path: "/b3/nights/rows", componentId: "b3__row" } },
  { id: "b3__row", component: "Row", children: ["b3__num", "b3__amt", "b3__sel", "b3__chk"] },
  { id: "b3__num", component: "TextField", variant: "number", value: { "@path": "number_1" } },
  { id: "b3__amt", component: "MoneyInput", value: { "@path": "amount" } },
  { id: "b3__sel", component: "Select", value: { "@path": "choice" } },
  { id: "b3__chk", component: "CheckBox", value: { "@path": "paid" } },
  { id: "b3__form_in", component: "TextField", value: { "@path": "/b3/form/words" } },
  { id: "b3__save", component: "Button", action: { event: { name: "money.save_nights", context: { rows: { "@path": "/b3/nights/rows" } } } } },
  { id: "b4__list", component: "Column", children: { path: "/b4/bills/rows", componentId: "b4__row" } },
  { id: "b4__row", component: "Row", children: ["b4__amt"] },
  { id: "b4__amt", component: "MoneyInput", value: { "@path": "amount" } },
  { id: "b4__save", component: "Button", action: { event: { name: "money.save_bills", context: { rows: { "@path": "/b4/bills/rows" } } } } },
  { id: "btn1", component: "Button", action: { event: { name: "_press", context: { tap: "act", thing: "/a:item", seen: "1" } } } },
];

const nightRow = (id, extra = {}) => ({ id, day: "2027-01-01", known_1: false, cost_1_cents: null, number_1: "", amount: null, choice: "", paid: false, ...extra });
const nightsPage = (rows, more = {}, extraComps = []) => ({
  dataModel: {
    _: { title: "Table" }, nav: { route: "/a" }, answers: [],
    b3: { _state: [], form: { words: "server" }, nights: { rows, none: [], may: [{}] } },
    b4: { bills: { rows: [{ id: "bill-1", amount: null }] } },
    ...more,
  },
  components: [...NIGHTS_ROW_COMPS, ...extraComps],
});

const GAP_ROW_COMPS = [
  { id: "root", component: "Column", children: ["b3__gaps"] },
  { id: "b3__gaps", component: "Column", children: { path: "/b3/gaps/rows", componentId: "b3__card" } },
  { id: "b3__card", component: "Card", child: "b3__all" },
  { id: "b3__all", component: "Column", children: ["b3__fields", "b3__save", "b3__later"] },
  { id: "b3__fields", component: "Column", children: { path: "fields", componentId: "b3__fld" } },
  { id: "b3__fld", component: "Row", children: ["b3__num", "b3__amt"] },
  { id: "b3__num", component: "TextField", variant: "number", value: { "@path": "number" } },
  { id: "b3__amt", component: "MoneyInput", value: { "@path": "amount" } },
  { id: "b3__save", component: "Button", action: { event: { name: "money.answer_cost_gap", context: { gap: { "@path": "id" }, answers: { "@path": "fields" } } } } },
  { id: "b3__later", component: "Button", action: { event: { name: "_next" } } },
];
const gapRow = (id, fields, extra = {}) => ({ id, kind: "crew", name: `Gap ${id}`, fields, ...extra });
const fieldRow = (id, label, extra = {}) => ({ id, label, unit: "people", number: "", amount: null, ...extra });
const gapsPage = (rows) => ({ dataModel: { _: { title: "Gaps" }, nav: { route: "/a" }, answers: [], b3: { gaps: { rows, none: [], may: [{}] } } }, components: GAP_ROW_COMPS });
const byIdRow = (rows, id) => (rows ?? []).find((r) => r?.id === id);

async function check64_rowTypedValuesStayAcrossRedraws() {
  for (const kind of ["liveOnly", "stamp"]) {
    const tracker = makeModelTracker();
    const { clock, server, tab } = await openLiveTab({ onFeed: tracker.onFeed });
    server.stays = true;
    const show = async (custom, changeKind = kind, stayUpdates) => {
      server.pages["/a"].custom = stayUpdates ? { ...custom, stayUpdates } : custom;
      server.change("/a", changeKind);
      await clock.advance(9000);
    };
    await show(nightsPage([nightRow("n1"), nightRow("n2")]), "stamp");
    tab.touch();
    tracker.model().b3.form = { words: "typed form" };
    const r0 = tracker.model().b3.nights.rows[0], r1 = tracker.model().b3.nights.rows[1];
    Object.assign(r0, { number_1: "11", amount: 1100, choice: "cash", paid: true });
    Object.assign(r1, { number_1: "22", amount: 2200, choice: "card", paid: false });

    await show(nightsPage([nightRow("n1", { known_1: true, cost_1_cents: 500 }), nightRow("n2")]));
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n1").known_1, true, `${kind}: fact updated`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n1").cost_1_cents, 500, `${kind}: cost updated`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n1").number_1, "11", `${kind}: typed number kept`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n1").amount, 1100, `${kind}: typed amount kept`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n1").choice, "cash", `${kind}: typed choice kept`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n1").paid, true, `${kind}: typed checkbox kept`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n2").number_1, "22", `${kind}: n2 typed kept`);
    assert.equal(tracker.model().b3.form.words, "typed form", `${kind}: form words kept`);

    await show(nightsPage([nightRow("n0"), nightRow("n1", { known_1: true, cost_1_cents: 500 }), nightRow("n2")]));
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n0").number_1, "", `${kind}: added row starts empty`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n1").number_1, "11", `${kind}: n1 kept after prepend`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n2").number_1, "22", `${kind}: n2 kept after prepend`);
    byIdRow(tracker.model().b3.nights.rows, "n0").number_1 = "33";

    await show(nightsPage([nightRow("n2"), nightRow("n0", { day: "2027-01-09" }), nightRow("n1", { known_1: true, cost_1_cents: 500 })]));
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n0").day, "2027-01-09", `${kind}: second stay keeps added row fact`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n0").number_1, "33", `${kind}: second stay keeps added row typed value`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n1").number_1, "11", `${kind}: reorder keeps n1`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n2").number_1, "22", `${kind}: reorder keeps n2`);

    await show(nightsPage([nightRow("n2"), nightRow("n0", { day: "2027-01-09" })]));
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n1"), undefined, `${kind}: deleted n1 is gone`);
    assert.ok(!tracker.model().b3.nights.rows.some((r) => r?.number_1 === "11"), `${kind}: deleted n1 typed value gone`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n2").number_1, "22", `${kind}: n2 kept after n1 delete`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n0").number_1, "33", `${kind}: n0 kept after n1 delete`);
    assert.ok(tracker.comps().get("b3__row")?.juiShown, `${kind}: tombstone row template guarded with juiShown`);

    await show(nightsPage([nightRow("n3"), nightRow("n2"), nightRow("n0", { day: "2027-01-09" })]));
    assert.equal(tracker.model().b3.nights.rows.length, 3, `${kind}: added row reuses tombstone slot`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n3").number_1, "", `${kind}: reused slot starts empty`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n2").number_1, "22", `${kind}: n2 still kept`);

    await show(nightsPage([nightRow("n3"), nightRow("n2"), nightRow("n0")]), "liveOnly", (s) => [{ version: "1.0", updateDataModel: { surfaceId: s, path: "/", value: nightsPage([nightRow("n3", { day: "2027-02-02" }), nightRow("n2"), nightRow("n0")]).dataModel } }]);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n3").day, "2027-02-02", `${kind}: root stay updates facts`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n2").number_1, "22", `${kind}: root stay keeps typed`);

    await show(nightsPage([nightRow("n3"), nightRow("n2"), nightRow("n0")]), "liveOnly", (s) => [{ version: "1.0", updateDataModel: { surfaceId: s, path: "/b3/nights", value: { rows: [nightRow("n3"), nightRow("n2", { day: "2027-03-03" }), nightRow("n0")], none: [], may: [{}] } } }]);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n2").day, "2027-03-03", `${kind}: source stay updates facts`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n2").number_1, "22", `${kind}: source stay keeps typed`);

    await show(nightsPage([nightRow("n3"), nightRow("n2"), nightRow("n0")]), "liveOnly", (s) => [{ version: "1.0", updateDataModel: { surfaceId: s, path: "/b3/nights/rows", value: [nightRow("n3"), nightRow("n2", { day: "2027-04-04" }), nightRow("n0")] } }]);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n2").day, "2027-04-04", `${kind}: rows stay updates facts`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n2").number_1, "22", `${kind}: rows stay keeps typed`);

    await show({ components: [{ id: "root", component: "Text", text: "Failed" }], dataModel: { _: {} } }, "stamp");
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "n2").number_1, "22", `${kind}: failed block keeps typed rows`);

    await show(nightsPage([]));
    assert.deepEqual(tracker.model().b3.nights.rows, [], `${kind}: empty list clears all rows`);
    tab.close();
  }

  const tracker = makeModelTracker();
  const { clock, server, tab } = await openLiveTab({ onFeed: tracker.onFeed });
  server.stays = true;
  const show = async (custom, kind = "stamp") => {
    server.pages["/a"].custom = custom;
    server.change("/a", kind);
    await clock.advance(9000);
  };
  await show(gapsPage([gapRow("g1", [fieldRow("1", "Bar"), fieldRow("2", "Door")]), gapRow("g2", [fieldRow("1", "Clean")])]));
  tab.touch();
  byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g1").fields, "1").number = "5";
  byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g1").fields, "2").amount = 900;
  byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g2").fields, "1").number = "8";

  await show(gapsPage([gapRow("g2", [fieldRow("1", "Clean")]), gapRow("g1", [fieldRow("0", "Sound"), fieldRow("2", "Door 2"), fieldRow("1", "Bar 2")])]), "liveOnly");
  assert.equal(byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g1").fields, "1").number, "5", "nested: outer swap + inner reorder keeps g1.1");
  assert.equal(byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g1").fields, "1").label, "Bar 2", "nested: inner fact updated");
  assert.equal(byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g1").fields, "2").amount, 900, "nested: inner amount kept");
  assert.equal(byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g1").fields, "0").number, "", "nested: added inner row empty");
  assert.equal(byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g2").fields, "1").number, "8", "nested: g2.1 kept");

  await show(gapsPage([gapRow("g3", [fieldRow("1", "Other")])]), "stamp");
  assert.equal(byIdRow(tracker.model().b3.gaps.rows, "g1"), undefined, "replaced outer row gone");
  assert.equal(byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g3").fields, "1").number, "", "same inner id on new outer row never leaks typed value");

  await show(gapsPage([gapRow("g3", [fieldRow("1", "A"), fieldRow("1", "B")])]), "liveOnly");
  await show(gapsPage([gapRow("g3", [fieldRow("1", "B2")])]), "liveOnly");
  assert.equal(byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g3").fields, "1").number, "", "duplicate id never leaks typed value");
  tab.close();
}

async function check65_laterNextNeverMovesTypedValueToAnotherRow() {
  const tracker = makeModelTracker();
  const { clock, server, tab } = await openLiveTab({ onFeed: tracker.onFeed });
  server.stays = true;
  server.pages["/a"].custom = gapsPage([gapRow("g1", [fieldRow("1", "Bar")])]);
  server.change("/a", "stamp");
  await clock.advance(9000);
  byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g1").fields, "1").number = "6";
  server.pages["/a"].custom = gapsPage([gapRow("g2", [fieldRow("1", "Door")])]);
  tab.tapNext("b3", "g1");
  await clock.advance(2000);
  assert.equal(byIdRow(tracker.model().b3.gaps.rows, "g1"), undefined, "_next leaves old row behind");
  assert.equal(byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g2").fields, "1").number, "", "_next never carries typed value to g2");

  const tracker2 = makeModelTracker();
  const all2 = await openLiveTab({ onFeed: tracker2.onFeed });
  all2.server.stays = true;
  all2.server.pages["/a"].custom = gapsPage([gapRow("g1", [fieldRow("1", "Bar")])]);
  all2.server.change("/a", "stamp");
  await all2.clock.advance(9000);
  byIdRow(byIdRow(tracker2.model().b3.gaps.rows, "g1").fields, "1").number = "6";
  all2.server.pages["/a"].custom = gapsPage([gapRow("g2", [fieldRow("1", "Door")])]);
  all2.server.change("/a", "liveOnly");
  await all2.clock.advance(9000);
  assert.equal(byIdRow(byIdRow(tracker2.model().b3.gaps.rows, "g2").fields, "1").number, "", "same-url replacement never carries typed value to g2");
  tab.close();
  all2.tab.close();
}

async function check66_rowPressClearsOnlySentListAndTwoPressesBackground() {
  const tracker = makeModelTracker();
  const clock = makeClock();
  const server = makeLiveServer(clock, null, { sendLive: true });
  server.stays = true;
  const origFetch = server.handleFetch.bind(server);
  let pressMode = "refused", formCalls = 0, pressGate = null;
  server.handleFetch = (target, init) => {
    if (target === "/press") {
      const body = JSON.parse(init.body || "{}");
      if (body.tap?.startsWith("money.")) {
        formCalls++;
        const reply = () => (pressMode === "done"
          ? responseOf(200, '{"outcome":"done","words":"Done."}')
          : pressMode === "faults"
            ? responseOf(200, '{"outcome":"faults","words":"Fix.","faults":{}}')
            : responseOf(200, '{"outcome":"refused","words":"No."}'));
        if (pressGate) return pressGate.promise.then(reply);
        return Promise.resolve(reply());
      }
    }
    return origFetch(target, init);
  };
  const tab = spawnLiveTab("/a", clock, null, server, { onFeed: tracker.onFeed });
  await clock.advance(5000);
  server.pages["/a"].custom = nightsPage([nightRow("n1"), nightRow("n2")]);
  server.change("/a", "stamp");
  await clock.advance(9000);
  tab.touch();
  tracker.model().b3.form = { words: "keep form" };
  tracker.model().b4.bills.rows[0].amount = 777;
  byIdRow(tracker.model().b3.nights.rows, "n1").number_1 = "4";
  byIdRow(tracker.model().b3.nights.rows, "n2").number_1 = "9";

  const sendSave = (rows) => tab.sendAction({
    name: "money.save_nights", surfaceId: tracker.surfaceId(), sourceComponentId: "b3__save", context: { rows },
  });
  pressMode = "refused";
  sendSave(structuredClone(tracker.model().b3.nights.rows));
  await clock.advance(500);
  assert.equal(byIdRow(tracker.model().b3.nights.rows, "n1").number_1, "4", "refused keeps n1");
  assert.equal(byIdRow(tracker.model().b3.nights.rows, "n2").number_1, "9", "refused keeps n2");
  assert.equal(tracker.model().b4.bills.rows[0].amount, 777, "refused keeps b4");

  pressMode = "faults";
  sendSave(structuredClone(tracker.model().b3.nights.rows));
  await clock.advance(500);
  assert.equal(byIdRow(tracker.model().b3.nights.rows, "n1").number_1, "4", "faults keeps n1");

  tab.tapPress();
  tab.tapPress();
  await clock.advance(2000);
  assert.equal(byIdRow(tracker.model().b3.nights.rows, "n1").number_1, "4", "two _press keep typed rows");
  assert.equal(byIdRow(tracker.model().b3.nights.rows, "n2").number_1, "9", "two _press keep n2");

  let releasePress;
  pressGate = { promise: new Promise((r) => { releasePress = r; }) };
  pressMode = "done";
  sendSave([{ id: "n1", number_1: "4" }]);
  sendSave([{ id: "n1", number_1: "4" }]);
  await clock.advance(200);
  assert.equal(formCalls, 3, "double save while in flight sends only once");

  tab.setHidden(true);
  server.pages["/a"].custom = nightsPage([nightRow("n3"), nightRow("n1", { known_1: true, cost_1_cents: 500 }), nightRow("n2")]);
  server.change("/a", "liveOnly");
  await clock.advance(25000);
  tab.setHidden(false);
  await clock.advance(2000);
  assert.equal(byIdRow(tracker.model().b3.nights.rows, "n1").number_1, "4", "bg return keeps n1 while press waits");
  assert.equal(byIdRow(tracker.model().b3.nights.rows, "n2").number_1, "9", "bg return keeps n2");
  assert.equal(byIdRow(tracker.model().b3.nights.rows, "n3").number_1, "", "bg return adds n3 empty");

  releasePress();
  pressGate = null;
  await clock.advance(2000);
  assert.equal(byIdRow(tracker.model().b3.nights.rows, "n1").number_1, "", "done clears sent n1");
  assert.equal(byIdRow(tracker.model().b3.nights.rows, "n1").known_1, true, "done shows updated n1 fact");
  assert.equal(byIdRow(tracker.model().b3.nights.rows, "n2").number_1, "9", "done keeps unsent n2");
  assert.equal(byIdRow(tracker.model().b3.nights.rows, "n3").number_1, "", "done leaves added n3 empty");
  assert.equal(tracker.model().b3.form.words, "keep form", "done keeps unrelated /b3/form");
  assert.equal(tracker.model().b4.bills.rows[0].amount, 777, "done keeps unrelated b4 list");

  pressGate = { promise: new Promise((r) => { releasePress = r; }) };
  pressMode = "done";
  sendSave([{ id: "n2", number_1: "9" }]);
  await clock.advance(200);
  server.pages["/a"].custom = nightsPage([nightRow("n4"), nightRow("n3"), nightRow("n1", { known_1: true, cost_1_cents: 500 })]);
  server.change("/a", "liveOnly");
  await clock.advance(2000);
  byIdRow(tracker.model().b3.nights.rows, "n4").number_1 = "55";
  releasePress();
  pressGate = null;
  await clock.advance(2000);
  assert.equal(byIdRow(tracker.model().b3.nights.rows, "n2"), undefined, "replaced n2 gone");
  assert.equal(byIdRow(tracker.model().b3.nights.rows, "n4").number_1, "55", "remap never clears replacement row n4 at old slot of n2");

  server.pages["/a"].custom = gapsPage([gapRow("g1", [fieldRow("1", "Bar")]), gapRow("g2", [fieldRow("1", "Door"), fieldRow("2", "Clean")])]);
  server.change("/a", "stamp");
  await clock.advance(9000);
  byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g1").fields, "1").number = "3";
  byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g2").fields, "1").number = "9";
  byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g2").fields, "2").amount = 400;
  pressMode = "done";
  tab.sendAction({
    name: "money.answer_cost_gap", surfaceId: tracker.surfaceId(), sourceComponentId: "b3__save",
    context: { gap: "g2", answers: [{ id: "1", number: "9" }, {}] },
  });
  await clock.advance(2000);
  assert.equal(byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g1").fields, "1").number, "3", "nested done keeps g1");
  assert.equal(byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g2").fields, "1").number, "", "nested done clears sent g2.1");
  assert.equal(byIdRow(byIdRow(tracker.model().b3.gaps.rows, "g2").fields, "2").amount, 400, "nested done keeps unsent g2.2");
  tab.close();
}

const GAP_TABLE_COMPS = [
  { id: "b3__nights_list", component: "Column", children: { path: "/b3/nights/rows", componentId: "b3__night_row" } },
  { id: "b3__night_row", component: "Row", children: ["b3__n_in"] },
  { id: "b3__n_in", component: "TextField", variant: "number", value: { "@path": "number_1" } },
  { id: "b3__head_list", component: "Column", children: { path: "/b3/head/rows", componentId: "b3__head_row" } },
  { id: "b3__head_row", component: "Row", children: ["b3__h_vat"] },
  { id: "b3__h_vat", component: "Select", value: { "@path": "vat_1" } },
  { id: "b3__bills_list", component: "Column", children: { path: "/b3/bills/rows", componentId: "b3__bill_row" } },
  { id: "b3__bill_row", component: "Row", children: ["b3__b_amt", "b3__b_vat"] },
  { id: "b3__b_amt", component: "MoneyInput", value: { "@path": "amount" } },
  { id: "b3__b_vat", component: "Select", value: { "@path": "vat" } },
  { id: "b3__save", component: "Button", action: { event: { name: "money.fill_costs", context: { nights: { "@path": "/b3/nights/rows" }, lines: { "@path": "/b3/head/rows" }, bills: { "@path": "/b3/bills/rows" } } } } },
];
const gapTablePage = (nights, head, bills) => ({
  dataModel: {
    _: { title: "Gaps" }, nav: { route: "/a" }, answers: [],
    b3: { nights: { rows: nights, none: [], may: [{}] }, head: { rows: head, none: [], may: [{}] }, bills: { rows: bills, none: [], may: [{}] } },
  },
  components: GAP_TABLE_COMPS,
});

async function check67_gapTableThreeListsStayAcrossRedraws() {
  for (const kind of ["liveOnly", "stamp"]) {
    const tracker = makeModelTracker();
    const { clock, server, tab } = await openLiveTab({ onFeed: tracker.onFeed });
    server.stays = true;
    const baseNights = () => [{ id: "2026-06-06", number_1: "" }, { id: "2026-06-07", number_1: "" }];
    const baseHead = () => [{ id: "2026-06-01-0123456789abcdef", vat_1: [] }];
    const baseBills = () => [{ id: "bill-6", amount: null, vat: [] }];
    server.pages["/a"].custom = gapTablePage(baseNights(), baseHead(), baseBills());
    server.change("/a", "stamp");
    await clock.advance(9000);
    tab.touch();
    byIdRow(tracker.model().b3.nights.rows, "2026-06-06").number_1 = "3.5";
    byIdRow(tracker.model().b3.nights.rows, "2026-06-07").number_1 = "4";
    byIdRow(tracker.model().b3.head.rows, "2026-06-01-0123456789abcdef").vat_1 = ["9"];
    byIdRow(tracker.model().b3.bills.rows, "bill-6").amount = 61540;
    byIdRow(tracker.model().b3.bills.rows, "bill-6").vat = ["20"];

    server.pages["/a"].custom = gapTablePage(
      [{ id: "2026-06-06", number_1: "" }, { id: "2026-06-07", number_1: "" }, { id: "2026-06-08", number_1: "" }],
      [{ id: "2026-06-01-0123456789abcdef", vat_1: [] }],
      [{ id: "bill-6", amount: null, vat: [] }],
    );
    server.change("/a", kind);
    await clock.advance(9000);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "2026-06-06").number_1, "3.5", `${kind}: table keeps night 1`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "2026-06-07").number_1, "4", `${kind}: table keeps night 2`);
    assert.equal(byIdRow(tracker.model().b3.nights.rows, "2026-06-08").number_1, "", `${kind}: added night starts empty`);
    assert.deepEqual(byIdRow(tracker.model().b3.head.rows, "2026-06-01-0123456789abcdef").vat_1, ["9"], `${kind}: table keeps head vat`);
    assert.equal(byIdRow(tracker.model().b3.bills.rows, "bill-6").amount, 61540, `${kind}: table keeps bill amount`);
    assert.deepEqual(byIdRow(tracker.model().b3.bills.rows, "bill-6").vat, ["20"], `${kind}: table keeps bill vat`);
    tab.close();
  }
}

const OWN_PAGES = ["/a", "/b", "/c", "/d", "/f"];

// Five held pages, /a is shown. A press there changes /a and /b.
async function openForPress(opts = {}) {
  const changes = ["/a", "/b"];
  const all = await openLiveTab({ onPress: () => { for (const at of changes) all.server.change(at, "liveOnly"); return [...changes]; }, ...opts });
  const { clock, server, tab } = all;
  for (const at of ["/b", "/c", "/d", "/f", "/a"]) { tab.tapGo(at); await clock.advance(1500); }
  await clock.advance(61000);
  const kept = async () => {
    const have = [];
    for (const at of OWN_PAGES) { const one = await tab.workerAsk("getPage", { at, layout: LAYOUT }); if (one) have.push(`${at}${versionOfPage(one.page)}`); }
    return have.join(" ");
  };
  const count = () => `${server.looks.length} ${server.aheads.length}`;
  const opens = async (at, ms = 300) => {
    const before = server.looks.length, seen = tab.events.seen.length;
    tab.tapGo(at); await clock.advance(ms);
    return { first: versionOfPage(tab.events.seen.slice(seen).find((one) => one.at === at)), asked: server.looks.length - before };
  };
  assert.equal(await kept(), "/a1 /b1 /c1 /d1", "a page with a form is not kept");
  return { ...all, changes, kept, count, opens };
}

async function check68_aPressLeavesWhatItDidNotChange() {
  const { clock, server, tab, kept, opens } = await openForPress({ checkMs: 200 });
  const looks = server.looks.length, aheads = server.aheads.length;
  tab.tapPress();
  await clock.advance(60);
  assert.equal(await kept(), "/a2", "until the line has answered, only what was fetched since counts as held");
  await clock.advance(1000);
  assert.equal(await kept(), "/a2 /b2 /c1 /d1");
  assert.deepEqual([server.looks.length - looks, server.aheads.slice(aheads).map((one) => one.at)], [1, ["/b"]], "the changed page alone is fetched again");
  assert.deepEqual([await opens("/c"), await opens("/b")], [{ first: 1, asked: 0 }, { first: 2, asked: 0 }], "both open at once");
  tab.close();
}

async function check69_aTapBeforeTheLineAnswersAsksTheServer() {
  for (const [at, version] of [["/b", 2], ["/c", 1]]) {
    const { clock, tab, opens } = await openForPress({ checkMs: 400 });
    tab.tapPress();
    await clock.advance(40);
    assert.deepEqual(await opens(at, 100), { first: version, asked: 1 }, at);
    tab.close();
  }
}

async function check70_withoutAnAnswerOfTheLineEverythingGoes() {
  const dropped = async (name, opts, act = () => {}) => {
    const { clock, server, tab, kept } = await openForPress(opts);
    act(server, tab);
    const aheads = server.aheads.length;
    tab.tapPress();
    await clock.advance(40);
    assert.ok(!/[bcd]1/.test(await kept()), `${name}: nothing from before`);
    if (name === "dies") { server.slots.at(-1).closed = true; server.slots.at(-1).sock.serverClose(1006); }
    await clock.advance(6000);
    assert.ok(server.aheads.length - aheads >= 3, `${name}: fetched again, ${server.aheads.length - aheads}`);
    assert.equal((await kept()).split(" ").slice(0, 2).join(" "), "/a2 /b2", name);
    await clock.advance(70000);
    assert.equal(await kept(), "/a2 /b2 /c1 /d1", `${name}: all is back in a minute`);
    tab.close();
  };
  await dropped("old server", { hasLists: false });
  await dropped("slow", { checkMs: 5500 });
  await dropped("dies", { checkMs: 3000 });
  await dropped("closed", {}, (server) => { server.slots.at(-1).closed = true; server.slots.at(-1).sock.serverClose(4001); });
}

async function check71_twoQuickPressesWaitForTheSecondAnswer() {
  const { clock, server, tab, changes, kept } = await openForPress({ checkMs: 150 });
  tab.tapPress(); await clock.advance(100);
  changes.splice(0, 9, "/a", "/c");
  tab.tapPress(); await clock.advance(100);
  const said = server.slots.at(-1).n;
  assert.ok(!/[bcd]1/.test(await kept()), "the answer to the first list is not one to the second press");
  await clock.advance(1500);
  assert.ok(server.slots.at(-1).n > said);
  assert.equal(await kept(), "/a3 /b2 /c2 /d1");
  tab.close();
}

const stackOf = (tab) => tab.dbg().pages.map((page) => `${page.at}${versionOfPage(page)}`).join(" ");

async function check72_aTapWhileThePressIsOnItsWayShowsNothingOld() {
  const { clock, server, tab, opens } = await openForPress({ parents: { "/b": "/a" } });
  server.stays = true;
  tab.tapGo("/b"); await clock.advance(1500);
  assert.equal(stackOf(tab), "/a1 /b1");
  server.pressMs = 800; server.lookMs = 50;
  tab.tapPress(); await clock.advance(100);
  const before = server.looks.length, seen = tab.events.seen.length;
  tab.tapBack(); await clock.advance(40);
  assert.deepEqual([server.looks.length - before, tab.events.seen.length], [1, seen], "the way back asks too");
  await clock.advance(2000);
  assert.ok(tab.events.seen.slice(seen).every((one) => versionOfPage(one) === 2));
  assert.equal((await opens("/c")).asked, 0, "and is as before when all is over");
  tab.close();
}

async function check73_anUnknownEndEmptiesTheStoreAndARefusalDoesNot() {
  for (const [text, status, left] of [['{"outcome":"unknown"}', 200, ""], ["{}", 0, ""], ['{"outcome":"refused","words":"No."}', 200, "/b1 /c1 /d1"]]) {
    const { clock, server, tab, kept } = await openForPress();
    server.failAhead = () => ({ status: 500 });
    server.onPress = null; server.pressText = text; server.forcePress = { status, after: 0 };
    tab.tapPress(); await clock.advance(100);
    assert.equal((await kept()).replace(/^\/a\d ?/, ""), left, text);
    tab.close();
  }
}

async function check74_whatTheLineTellsLateIsNeverKeptOverAPress() {
  for (const word of ['"late":true', '"other":1']) await lateIsDropped(word); // A server of before says nothing.
}

async function lateIsDropped(word) {
  const { clock, server, tab, kept } = await openForPress();
  const build = server.buildLook;
  server.buildLook = (at, ...rest) => { const one = build(at, ...rest); return at === "/d" ? { ...one, text: one.text.replace('"late":false', word) } : one; };
  server.change("/d", "liveOnly");
  await clock.advance(61000);
  assert.equal(await kept(), "/a1 /b1 /c1 /d2");
  server.failAhead = (at) => (at === "/d" ? { status: 500 } : null);
  tab.tapPress(); await clock.advance(1000);
  assert.equal(await kept(), "/a2 /b2 /c1");
  tab.close();
}

async function check75_aFormThatIsSavedIsAPressToo() {
  for (const [text, left] of [['{"outcome":"done"}', "/c1 /d1"], ['{"outcome":"refused"}', "/b1 /c1 /d1"], ["?", ""]]) {
    const { clock, server, tab, kept, opens } = await openForPress({ loadForm: async () => ({ fill: async (_, tools) => { await tools.request("/press", undefined, 0, "{}"); } }) });
    server.failAhead = () => ({ status: 500 }); server.pressText = text;
    tab.sendAction({ name: "money.set_cost", surfaceId: "p1", sourceComponentId: "b3__save", context: {} });
    await clock.advance(200);
    assert.equal((await kept()).replace(/^\/a\d ?/, ""), left, text);
    if (left) assert.deepEqual(await opens("/c"), { first: 1, asked: 0 }, `${text}: the press is over, a held page opens at once`);
    tab.close();
  }
}

// What was drawn after the answer to a press and is from before it.
const drawnOld = ({ server, tab }) => tab.events.seen.filter((one) => server.floors.some((floor) => floor.at === one.at && floor.t < one.t && versionOfPage(one) < floor.v)).map((one) => `${one.at}${versionOfPage(one)}`);

async function check76_aLateWordOfThePressBeforeProvesNothing() {
  const all = await openForPress({ checkMs: 60, sureMs: 20, parents: { "/d": "/b" } }), { clock, server, tab, changes } = all;
  tab.tapGo("/b"); await clock.advance(1500);
  tab.tapGo("/d"); await clock.advance(1500);
  changes.splice(0, 9, "/d"); server.stays = true;
  tab.tapPress(); await clock.advance(70);
  assert.equal(stackOf(tab), "/b1 /d2");
  changes.splice(0, 9, "/b", "/d");
  tab.tapPress(); await clock.advance(20);
  tab.tapBack(); await clock.advance(2000);
  assert.deepEqual([server.presses.length, tab.dbg().top.at, versionOfPage(tab.dbg().top), drawnOld(all)], [2, "/b", 2, []]);
  tab.close();
}

async function check77_theWordForAnOlderListProvesNothing() {
  const { clock, server, tab, changes, kept } = await openForPress({ checkMs: 150 });
  tab.tapPress(); await clock.advance(100);
  const slot = server.slots.at(-1), { list } = slot, mark = String(server.liveMark);
  changes.splice(0, 9, "/a", "/c");
  server.autoServer = false;
  tab.tapPress(); await clock.advance(20);
  server.autoServer = true;
  assert.ok(list > 0 && slot.list > list);
  slot.sock.serverJson({ n: ++slot.n, alive: true, mark, checked: true, list });
  await clock.advance(20);
  assert.ok(!/[bcd]1/.test(await kept()), "it was sent before the second press");
  await clock.advance(1500);
  assert.equal(await kept(), "/a3 /b2 /c2 /d1");
  tab.close();
}

async function check78_whatWasAskedForBeforeAFormWasSavedIsNotDrawnAfterIt() {
  const saves = async () => ({ fill: async (_, tools) => { await tools.request("/press", undefined, 0, "{}"); } });
  for (const [name, at, looks] of [["an answer on its way", "/f", 2], ["a held page on its way", "/b", 1], ["a tap while it is saved", "/b", 1]]) {
    const all = await openForPress({ loadForm: saves, checkMs: 200 }), { clock, server, tab, changes } = all, before = server.looks.length, seen = tab.events.seen.length;
    const save = () => tab.sendAction({ name: "money.set_cost", surfaceId: "p1", sourceComponentId: "b3__save", context: {} });
    const isAfter = name.startsWith("a tap");
    changes.splice(0, 9, at);
    Object.assign(server, { lookMs: 50, pressMs: isAfter ? 100 : 1 });
    if (isAfter) { save(); await clock.advance(20); tab.tapGo(at); } else { tab.tapGo(at); if (looks > 1) await clock.advance(10); save(); }
    await clock.advance(3000);
    assert.deepEqual([server.looks.length - before, tab.dbg().top.at, tab.events.seen.slice(seen).filter((one) => versionOfPage(one) < 2)], [looks, at, []], name);
    tab.close();
  }
}

const pairOf = (looks) => looks.map((one) => (one.withPress ? "with" : "look")).join(" ");

async function check79_onePressTwoRequestsAtOnceAndOnePicture() {
  for (const stays of [false, true]) {
    const all = await openForPress({ checkMs: 200 }), { clock, server, tab, kept } = all, looks = server.looks.length, seen = tab.events.seen.length;
    Object.assign(server, { stays, pressMs: 40, lookMs: 60, pairMs: 2 });
    const began = clock.now, tag = tab.tapPress() ?? [...tab.events.activeTags.keys()].at(-1);
    await clock.advance(50);
    const [look] = server.looks.slice(looks), [press] = server.presses;
    assert.deepEqual([pairOf(server.looks.slice(looks)), look.t, press.t], ["with", began, began], "both leave at once");
    assert.equal(versionOfPage(tab.events.seen.slice(seen).at(0)), 2, "drawn 42 ms after the tap, and never the page from before");
    assert.equal(tab.events.answered.get(tag), 1);
    await clock.advance(2000);
    assert.deepEqual([pairOf(server.looks.slice(looks)), await kept(), drawnOld(all)], ["with", "/a2 /b2 /c1 /d1", []], "no other look, and what is held is as after a look of its own");
    tab.close();
  }
}

async function check80_aPressThatIsNotDoneBringsNoPage() {
  for (const [text, status, more] of [['{"outcome":"refused","words":"No."}', 200, ""], ['{"outcome":"unknown"}', 200, ""], ['{"outcome":"waits","words":"Later."}', 200, ""], ["{}", 500, ""], ["{}", 0, ""]]) {
    const words = [];
    for (const pairs of [true, false]) {
      const { clock, server, tab } = await openForPress({ pairs }), seen = tab.events.seen.length;
      server.onPress = null; server.pressText = text; server.forcePress = { status, after: 0 };
      const looks = server.looks.length;
      tab.tapPress(); await clock.advance(500);
      assert.deepEqual([pairOf(server.looks.slice(looks)), tab.events.seen.length - seen], [pairs ? "with" : "look", 0], `${text} ${status}: nothing is drawn`);
      if (pairs && status !== 200) assert.equal(server.looks.at(-1).delivered, false, "a page nobody can use is not waited for");
      words.push(tab.events.notices.join("|"));
      tab.close();
    }
    assert.equal(words[0], words[1], `${text} ${status}: and the words are as without it${more}`);
  }
}

async function check81_aServerOfBeforeIsAskedTwiceInVainAndNoMore() {
  const all = await openForPress({ pairs: false }), { clock, server, tab } = all, looks = server.looks.length;
  for (let press = 0; press < 4; press++) { tab.tapPress(); await clock.advance(4000); }
  const targets = server.looks.slice(looks).map(({ target }) => (target.includes("with=press") ? "with" : "look"));
  assert.deepEqual(targets, ["with", "look", "with", "look", "look", "look"]);
  assert.deepEqual([server.presses.length, versionOfPage(tab.dbg().top), drawnOld(all)], [4, 5, []]);
  tab.close();
}

async function check82_thePageOfOnePressIsNeverThatOfTheNext() {
  for (const gap of [5, 25, 45, 70]) {
    const all = await openForPress(), { clock, server, tab } = all, looks = server.looks.length, seen = tab.events.seen.length;
    Object.assign(server, { pressMs: 40, lookMs: 60, pairMs: 20 });
    tab.tapPress(); await clock.advance(gap);
    tab.tapPress(); await clock.advance(3000);
    const drawn = tab.events.seen.slice(seen).map(versionOfPage);
    assert.deepEqual([server.presses.length, drawn.at(-1), drawnOld(all), tab.events.consoles], [2, 3, [], []], `a second press ${gap} ms after the first: drawn ${drawn}`);
    assert.equal(server.looks.slice(looks).filter((one) => one.withPress).length, 2, "each press has its own look");
    tab.close();
  }
  const { clock, server, tab } = await openForPress(), looks = server.looks.length;
  server.pressMs = 40;
  for (let press = 0; press < 3; press++) { tab.tapPress(); await clock.advance(5); }
  await clock.advance(3000);
  assert.deepEqual([server.presses.length, server.looks.slice(looks).filter((one) => one.withPress).length, versionOfPage(tab.dbg().top)], [3, 2, 4], "none for a press that another one follows");
  tab.close();
}

async function check83_whoeverGoesAwayIsNotBroughtBack() {
  const all = await openForPress(), { clock, server, tab } = all;
  Object.assign(server, { pressMs: 60, lookMs: 30, pairMs: 30 });
  tab.tapPress(); await clock.advance(20);
  tab.tapGo("/c"); await clock.advance(3000);
  assert.deepEqual([tab.dbg().top.at, drawnOld(all)], ["/c", []]);
  assert.equal(server.looks.filter((one) => one.withPress && one.delivered).length, 0, "the look that went with the press was given up");
  tab.close();
}

async function check84_aPressSentAgainBringsThePageAsItIsThen() {
  const all = await openForPress(), { clock, server, tab } = all, looks = server.looks.length;
  server.forcePress = { status: 0, after: 0 };
  tab.tapPress(); await clock.advance(100);
  server.forcePress = null;
  await clock.advance(4000);
  const [one, two] = server.presses;
  assert.deepEqual([server.presses.length, one.number === two.number, pairOf(server.looks.slice(looks))], [2, true, "with with"]);
  assert.deepEqual([versionOfPage(tab.dbg().top), drawnOld(all)], [2, []]);
  tab.close();
}

// A look tells the end of a press before the press's own answer is there.
async function check85_anEndThatIsToldTwiceCountsOnce() {
  const { clock, server, tab, kept } = await openForPress();
  tab.tapPress(); await clock.advance(2000);
  assert.equal(await kept(), "/a2 /b2 /c1 /d1");
  Object.assign(server, { pressMs: 20, wordMs: 300 });
  server.failAhead = () => ({ status: 500 });
  tab.tapPress(); await clock.advance(50);
  const looks = server.looks.length, lists = server.lists;
  tab.sendAction({ name: "_again", context: {} }); await clock.advance(150);
  assert.match(server.looks.at(-1).target, /&was=/);
  assert.deepEqual([server.looks.length - looks, await kept()], [1, "/a3 /c1 /d1"], "what the press did not change stays");
  await clock.advance(1000);
  assert.deepEqual([server.looks.length - looks, await kept()], [2, "/a3 /c1 /d1"], "and its own answer empties nothing more");
  assert.equal(server.lists - lists, 1, "the server is asked once what changed");
  tab.close();
}

async function check86_anEndThatOnlyALookTellsEmptiesTheStore() {
  const { clock, server, tab, kept } = await openForPress();
  server.onPress = null; server.forcePress = { status: 0, after: 0 };
  tab.tapPress(); await clock.advance(200);
  server.presses.at(-1).end = "done"; server.failAhead = () => ({ status: 500 });
  tab.tapGo("/c"); await clock.advance(200);
  assert.deepEqual([server.presses.length, tab.dbg().top.at, await kept()], [1, "/c", ""], "nobody knows what was asked for before that end, so nothing stays");
  tab.close();
}

async function check87_aPageForAnotherLookIsNotDrawn() {
  const all = await openForPress(), { clock, server, tab } = all, looks = server.looks.length;
  Object.assign(server, { pressMs: 30 });
  tab.tapPress(); await clock.advance(10);
  tab.turn(700); await clock.advance(1000);
  assert.deepEqual(server.looks.slice(looks).map((one) => [one.withPress, /&wide=700&/.test(one.target)]), [[true, false], [false, true]], "the phone was turned while it was saved");
  tab.close();
}

// The press ended at 10 ms and its page was read then, a form was saved at 35, the answer of the press came at 70.
async function check88_aPageFromBeforeAFormWasSavedIsNotDrawn() {
  const saves = async () => ({ fill: async (_, tools) => { await tools.request("/press", undefined, 0, "{}"); } });
  const { clock, server, tab } = await openForPress({ loadForm: saves }), seen = tab.events.seen.length;
  Object.assign(server, { pressMs: 10, wordMs: 60 });
  tab.tapPress(); await clock.advance(15);
  Object.assign(server, { pressMs: 20, wordMs: 0 });
  tab.sendAction({ name: "money.set_cost", surfaceId: "p1", sourceComponentId: "b3__save", context: {} });
  await clock.advance(2000);
  assert.deepEqual([...new Set(tab.events.seen.slice(seen).map(versionOfPage))], [3]);
  tab.close();
}

async function check89_theLookWaitsForItsOwnPressAndNoOlderOne() {
  const { clock, server, tab } = await openForPress(), onPress = server.onPress;
  server.onPress = null; server.forcePress = { status: 500, after: 0 };
  tab.tapPress(); await clock.advance(200);
  server.onPress = onPress; server.forcePress = null;
  for (let press = 0; press < 2; press++) { tab.tapPress(); await clock.advance(200); }
  const look = server.looks.findLast((one) => one.withPress), was = new URLSearchParams(look.target.slice(6)).get("was").split(".");
  assert.deepEqual([was[0], was[1]], [server.presses[2].number, server.presses[0].number]);
  tab.close();
}

async function check90_aPressThatTakesLongerThanTheWaitShowsNothingOld() {
  const all = await openForPress(), { clock, server, tab } = all, looks = server.looks.length, seen = tab.events.seen.length;
  const change = server.onPress;
  Object.assign(server, { pressMs: 120, onPress: (body) => { clock.setTimeout(() => change(body), 110); return []; } });
  tab.tapPress(); await clock.advance(1000);
  assert.deepEqual([pairOf(server.looks.slice(looks)), tab.events.seen.slice(seen).map(versionOfPage)], ["with look", [2]]);
  tab.close();
}

async function check91_withoutTheWorkerOrTheSignInThePairIsAsALook() {
  for (const broken of ["worker", "sign-in"]) {
    const all = await openForPress(), { clock, server, tab } = all, seen = tab.events.seen.length;
    server.pressMs = 30; server.pairMs = 10;
    tab.tapPress(); await clock.advance(32);
    if (broken === "worker") for (const worker of tab.workers) worker.terminate();
    if (broken === "worker") { await clock.advance(40000); assert.deepEqual([server.presses.length, tab.events.seen.slice(seen).map(versionOfPage).at(-1)], [1, 2]); }
    else { server.signedIn = false; tab.tapGo("/c"); await clock.advance(3000); assert.ok(tab.events.seen.slice(seen).every((one) => versionOfPage(one) !== 1)); }
    tab.close();
  }
}

async function check92_aTapBetweenTwoPressesIsAnswered() {
  const { clock, server, tab } = await openForPress();
  Object.assign(server, { pressMs: 50, lookMs: 60 });
  tab.tapPress(); tab.tapPress(); await clock.advance(10);
  tab.tapGo("/c"); await clock.advance(3000);
  assert.deepEqual([server.presses.length, tab.dbg().top.at, tab.events.answered.get([...tab.events.activeTags.keys()].at(-1))], [2, "/c", 1]);
  tab.close();
}

// An exchange of the application between two loads: a script of before, or one whose pair is broken.
async function check93_aFaultOfThePairTouchesNoPressAndNoLook() {
  const without = (text) => text.replace("pair: pairs, ", ""), parts = ["drop()", "ask(id,", "refused()", "due(id)", "take(look,", "async read("];
  assert.notEqual(without(laterSource), laterSource);
  const broken = parts.map((part) => (text) => { assert.ok(text.includes(`    ${part}`), part); return text.replace(`    ${part}`, `    ${part.replace(/(async )?(\w+)\(/, (_, kind = "", name) => `${kind}${name}() { throw new Error("broken"); }, ${kind}old_${name}(`)}`); });
  for (const [index, patchLater] of [without, ...broken].entries()) {
    const { clock, server, tab } = await openForPress({ patchLater }), name = index ? parts[index - 1] : "a script of before", said = tab.events.notices.length;
    tab.tapPress(); await clock.advance(2000);
    assert.deepEqual([server.presses.length, versionOfPage(tab.dbg().top), tab.events.notices.slice(said)], [1, 2, []], `${name}: the press is sent, and its page is drawn`);
    tab.tapGo("/c"); await clock.advance(1000);
    assert.equal(tab.dbg().top.at, "/c", `${name}: pages open`);
    tab.close();
  }
}

// press.js of before tells no number with the end of a press.
async function check94_aPressOfAnOlderScriptEmptiesWhatIsHeldToo() {
  const { clock, server, tab, kept } = await openForPress({ patchPress: (text) => text.replace("safe(t.onDone, x.note, x.id)", "safe(t.onDone, x.note)") });
  server.failAhead = () => ({ status: 500 });
  tab.tapPress(); await clock.advance(200);
  assert.ok(!(await kept()).includes("/b1"), "what the press changed is no longer held");
  tab.close();
}

// The page was read at 10 ms, somebody else changed it at 30, the answer of the press came at 70.
async function check95_newsWhileThePressIsAnsweredIsNotSettledByItsPage() {
  const { clock, server, tab } = await openForPress();
  Object.assign(server, { pressMs: 10, wordMs: 60, pairMs: 2, autoServer: false, liveValue: "0" });
  const slot = server.slots.at(-1);
  tab.tapPress(); await clock.advance(30);
  server.change("/a", "liveOnly");
  slot.sock.serverJson({ n: ++slot.n, changed: ["/a"], mark: "0" });
  await clock.advance(9000);
  assert.equal(versionOfPage(tab.dbg().top), 3);
  tab.close();
}

// The line closes while the first press is on its way, so the second one is checked against the page as it is now.
async function check96_thePageOfAPressServesNoLaterLook() {
  const { clock, server, tab } = await openForPress(), seen = tab.events.seen.length, looks = server.looks.length;
  Object.assign(server, { pressMs: 10, wordMs: 60, pairMs: 2 });
  tab.tapPress(); await clock.advance(30);
  server.slots.at(-1).sock.serverClose(1006); server.change("/a"); await clock.advance(5);
  tab.tapPress(); await clock.advance(3000);
  assert.deepEqual([pairOf(server.looks.slice(looks)), tab.events.seen.slice(seen).map(versionOfPage)], ["with look look", [3, 3]]);
  assert.equal(server.presses.length, 1, "what was pressed is no longer there, so the second press is not sent");
  tab.close();
}

async function check97_refusedPressesLeaveRoomForNews() {
  const { clock, server, tab } = await openForPress(), onPress = server.onPress, looks = server.looks.length;
  server.onPress = null; server.pressText = '{"outcome":"refused","words":"No."}';
  for (let press = 0; press < 6; press++) { tab.tapPress(); await clock.advance(300); }
  const unused = server.looks.length - looks, began = clock.now;
  server.change("/a", "liveOnly");
  while (versionOfPage(tab.dbg().top) < 2 && clock.now < began + 9000) await clock.advance(10);
  assert.deepEqual([server.presses.length, unused], [6, 1], "one of them brought its look");
  assert.ok(clock.now - began <= 500, `and the change of somebody else is drawn after ${clock.now - began} ms`);
  Object.assign(server, { onPress, pressText: undefined });
  const before = server.looks.length;
  for (let press = 0; press < 2; press++) { tab.tapPress(); await clock.advance(3000); }
  assert.equal(pairOf(server.looks.slice(before)), "look with", "after one that was done the next brings its look again");
  tab.close();
}

// No line, and the first mark comes while the press is answered: the page of the press was read before a change that this mark counts.
async function check98_theFirstMarkProvesNothingOfThePageOfAPress() {
  for (const [name, change, changes] of [["somebody else changed it", 20, 1], ["nobody did", 0, 0]]) {
    const clock = makeClock(), server = makeLiveServer(clock, null, { sendLive: false }), { handleFetch } = server;
    let isLate = false;
    server.handleFetch = (target, init) => {
      if (target !== "/look?mark") return handleFetch(target, init);
      if (!isLate) return Promise.resolve(responseOf(503, ""));
      return new Promise((done) => clock.setTimeout(() => done(responseOf(200, JSON.stringify({ mark: server.mark }))), 30));
    };
    const tab = spawnLiveTab("/a", clock, null, server, { noWebSocket: true });
    await clock.advance(9000);
    Object.assign(server, { pressMs: 2, wordMs: 70 }); isLate = true;
    await clock.advance(1005);
    tab.tapPress(); await clock.advance(change);
    if (changes) server.change("/a");
    await clock.advance(25000);
    assert.deepEqual([server.presses.length, versionOfPage(tab.dbg().top)], [1, 1 + changes], name);
    tab.close();
  }
}

const NIGHTS = ["/night/2026-12-04", "/night/2026-12-05", "/night/2026-12-11"], TYPED = { amount: 123457, day: "2031-03-07", kind: ["typed kind"], paid: true, words: "typed words" };
const nightFields = [["amount", "MoneyInput"], ["day", "DateTimeInput"], ["kind", "Select"], ["paid", "CheckBox"], ["words", "TextField"]];
const nightPage = (at, { says = "first", form } = {}) => ({
  components: [
    { id: "root", component: "Column", children: ["b3__says", "b3__form"] }, { id: "b3__says", component: "Text", text: { "@path": "/b3/says" } },
    { id: "b3__form", component: "Form", children: [...nightFields.map(([name]) => `b3__${name}`), "b3__save"] },
    ...nightFields.map(([name, component]) => ({ id: `b3__${name}`, component, value: { "@path": `/b3/form/${name}` } })),
    { id: "b3__save", component: "Button", action: { event: { name: "money.set_night", context: { date: { "@path": "/b3/date" }, ...Object.fromEntries(nightFields.map(([name]) => [name, { "@path": `/b3/form/${name}` }])) } } } },
  ],
  dataModel: { _: { title: at }, nav: { route: "/night/*" }, answers: [], b3: { date: at.split("/")[2], says, ...(form ? { form } : {}) } },
  head: { next: NIGHTS.filter((other) => other !== at) },
});

// The list of nights, and every night of it held. What is typed goes into the open surface, as JUI does it.
async function openNights(opts = {}) {
  const tracker = makeModelTracker(), all = await openLiveTab({ addrs: ["/a", "/nights", ...NIGHTS], onFeed: tracker.onFeed, ...opts }), { clock, server, tab } = all;
  server.stays = true;
  server.pages["/nights"].custom = { components: [{ id: "root", component: "Column", children: [] }], dataModel: { _: {}, nav: { route: "/nights" }, answers: [] }, head: { next: NIGHTS } };
  const show = (at, more, kind) => { server.pages[at].custom = nightPage(at, more); if (kind) server.change(at, kind); };
  for (const at of NIGHTS) show(at);
  const model = () => tracker.surfaces.get(tab.dbg().top.surface).model, kept = async (at) => (await tab.workerAsk("getPage", { at, layout: LAYOUT }))?.page;
  const open = async (at, ms = 300) => { const before = server.looks.length; tab.tapGo(at); await clock.advance(ms); assert.equal(tab.dbg().top.at, at); return server.looks.length - before; };
  const type = () => { tab.touch(); model().b3.form = { ...model().b3.form, ...structuredClone(TYPED) }; };
  const sends = () => {
    const { context } = tracker.surfaces.get(tab.dbg().top.surface).comps.get("b3__save").action.event, read = (at) => at.slice(1).split("/").reduce((value, name) => value?.[name], model());
    return JSON.parse(JSON.stringify(Object.fromEntries(Object.entries(context).map(([name, value]) => [name, read(value["@path"])]))));
  };
  const save = () => tab.sendAction({ name: "money.set_night", surfaceId: tab.dbg().top.surface, sourceComponentId: "b3__save", context: sends() });
  if (opts.isHeld === false) server.failAhead = () => ({ status: 500 });
  await open("/nights", 9000);
  return { ...all, tracker, show, model, kept, open, type, sends, save };
}
const isOnly = (all, at, name) => assert.deepEqual([all.model().b3.form ?? {}, all.sends()], [{}, { date: at.split("/")[2] }], name);

async function check99_whatIsTypedOnOneNightNeverMeetsAnother() {
  const [one, two, three] = NIGHTS, ways = {
    "a row": async ({ tab, clock, open }) => { tab.tapBack(); await clock.advance(300); assert.equal(await open(two), 0, "a row: held"); },
    "Later": async ({ open }) => assert.equal(await open(two), 0, "Later: held"),
    "Earlier, by way of a third": async ({ open }) => { await open(three); assert.equal(await open(two), 0); },
    "a held page that somebody else changed": async ({ show, open, clock }) => { show(two, { says: "second" }, "liveOnly"); await clock.advance(9000); assert.equal(await open(two), 1, "drawn and renewed"); },
  };
  for (const [name, go] of Object.entries({ ...ways, "Later, and nothing held": async ({ open }) => assert.equal(await open(two), 1) })) {
    const isHeld = !name.endsWith("nothing held"), all = await openNights({ isHeld }), { clock, server, tab, show, model, open, type, sends } = all;
    if (isHeld) assert.deepEqual(server.aheads.slice(-3).map(({ at, how }) => [at, how]), [[one, "new"], [two, "stay"], [three, "stay"]], "one frame for all nights, and the data of each");
    assert.equal(await open(one), isHeld ? 0 : 1, `${name}: the first night is held too`);
    isOnly(all, one, name);
    type();
    assert.deepEqual(sends(), { date: "2026-12-04", ...TYPED });
    await go(all);
    isOnly(all, two, name);
    for (const kind of ["liveOnly", "stamp"]) {
      show(two, { says: kind }, kind); await clock.advance(9000);
      assert.equal(model().b3.says, kind);
      isOnly(all, two, `${name}: renewed, ${kind}`);
    }
    tab.tapBack(); await clock.advance(500);
    for (const at of [three, one]) { await open(at); isOnly(all, at, `${name}: on to ${at}`); }
    assert.deepEqual(server.presses, []);
    tab.close();
  }
}

async function check100_whatIsTypedOnAnOpenNightStays() {
  for (const kind of ["liveOnly", "stamp"]) for (const first of ["typed before the page is known to be current", "typed later"]) {
    const all = await openNights(), { clock, tab, show, model, open, type, sends } = all, [one] = NIGHTS;
    if (first === "typed later") await open(one);
    else { all.server.slots.at(-1).sock.serverClose(1006); all.server.lookMs = 200; show(one, { says: "meanwhile" }, kind); await open(one, 30); }
    type();
    await clock.advance(9000);
    assert.equal(model().b3.says, first === "typed later" ? "first" : "meanwhile");
    for (const says of ["second", "third"]) {
      show(one, { says }, kind); await clock.advance(9000);
      assert.deepEqual([model().b3.says, sends()], [says, { date: "2026-12-04", ...TYPED }], `${first}, ${kind}`);
    }
    tab.close();
  }
}

// Under a page that was opened from it, a page stays as it was left. From every other way back it is the page of the server.
async function check101_aNightThatWasLeftIsAsItWas() {
  const [one, two] = NIGHTS, below = `${one}/bar`;
  for (const [name, leave, left] of [["deeper and back", below, TYPED], ["another night and back", two, {}], ["the list and the row", "/nights", {}]]) {
    const all = await openNights({ addrs: ["/a", "/nights", ...NIGHTS, below] }), { clock, server, tab, open, type, model } = all;
    server.pages[below].custom = { components: [{ id: "root", component: "Button", action: { event: { name: `_back.${one}` } } }], dataModel: { _: {}, nav: { route: "/" }, answers: [] }, head: { drop: [] } };
    await open(one); type();
    if (leave === "/nights") { tab.tapBack(); await clock.advance(500); await open(one); } else { await open(leave); tab.tapBack(); await clock.advance(500); }
    assert.deepEqual([tab.dbg().top.at, model().b3.form ?? {}], [one, left], name);
    tab.close();
  }
}

async function check102_afterASavedFormNothingFromBeforeIsShown() {
  const [one, two, three] = NIGHTS;
  for (const [outcome, looks] of [["done", [0, 0]], ["refused", [0, 0]], ["unknown", [1, 1]]]) {
    const all = await openNights({ checkMs: 60 }), { clock, server, tab, show, model, open, type, save } = all, sent = [], { handleFetch } = server;
    server.handleFetch = (target, init) => { if (target === "/press") sent.push(init.body); return handleFetch(target, init); };
    server.pressText = JSON.stringify({ outcome, words: "" });
    server.onPress = () => { if (outcome === "refused") return []; for (const at of [one, two]) show(at, { says: "after" }, "liveOnly"); return [one, two]; };
    await open(one); type(); tab.events.seen.length = 0; save();
    await clock.advance(outcome === "unknown" ? 20 : 3000);
    assert.deepEqual(sent.map((body) => JSON.parse(body).fields), [{ date: "2026-12-04", ...TYPED }]);
    const isSaved = outcome === "done", says = outcome === "refused" ? "first" : "after";
    if (outcome !== "unknown") assert.deepEqual(model().b3.form?.amount, isSaved ? undefined : TYPED.amount, `${outcome}: the words of the person`);
    for (const [index, at] of [two, three].entries()) {
      assert.equal(await open(at), looks[index], `${outcome}: ${at}`);
      assert.equal(model().b3.says, at === two ? says : "first", outcome);
      isOnly(all, at, outcome);
    }
    tab.close();
  }
}

async function check103_theWorkerHoldsNoTypedWord() {
  const all = await openNights(), { clock, server, tab, kept, show, open, type, save } = all, [one, two] = NIGHTS, held = [];
  const note = async () => { for (const at of NIGHTS) held.push(JSON.stringify(await kept(at))); };
  await open(one); type();
  for (const step of [() => show(one, { says: "second" }, "liveOnly"), () => show(one, { says: "third" }, "stamp"), () => save(), () => open(two), () => open(one)]) { await step(); await clock.advance(3000); await note(); }
  assert.ok(held.filter((page) => page !== "null").length >= 12, "pages are held");
  for (const word of ["123457", "2031-03-07", "typed"]) assert.ok(!held.join().includes(word) && !server.looks.concat(server.aheads).some(({ target }) => target.includes(word)), word);
  tab.close();
}

// A renewal leaves a field as it stands, for it may be typed. So a page with a value of the server in a field is not held.
async function check104_aValueOfTheServerInAFieldIsNeverThatOfBefore() {
  const [one, two] = NIGHTS, all = await openNights(), { clock, server, tab, show, model, kept, open } = all;
  for (const [says, amount, looks] of [["one value", 100, 1], ["another", 250, 1], ["taken away", undefined, 1], ["empty", undefined, 0]]) {
    show(two, { says, form: amount && { amount } }, "liveOnly"); await clock.advance(9000);
    if (says === "one value") await open(two);
    await open(one);
    assert.equal(await open(two), looks, says);
    assert.deepEqual([model().b3.says, model().b3.form?.amount, Boolean(await kept(two))], [says, amount, !amount], says);
  }
  assert.ok(server.looks.length);
  tab.close();
}

// The address stays while the question on it changes, and the same field stands in the next one: only the row outside tells them apart. Nothing but the page refuses a wrong number here.
async function check105_theNextQuestionOfOneAddressHasNothingOfTheLast() {
  const at = "/money/2026-12/gaps", tap = "money.answer_cost_gap", question = (day, number) => ({ ...gapsPage([gapRow(`night-${day}`, [fieldRow("1", "Bar", { number })])]), head: {} });
  for (const kind of ["liveOnly", "stamp"]) for (const way of ["saved", "changed by another before", "lost, and sent again"]) {
    const name = `${way}, ${kind}`, all = await openNights({ addrs: ["/a", "/nights", at, ...NIGHTS], checkMs: 60 }), { clock, server, tab, model, kept, open } = all, sent = [], { handleFetch } = server;
    const ask = (day, number) => { server.pages[at].custom = question(day, number); };
    const field = () => { const [row] = model().b3.gaps.rows.filter((one) => one.id !== undefined && one.id !== null && one.id !== ""); return { gap: row.id, number: row.fields[0].number }; };
    const save = () => tab.sendAction({ name: tap, surfaceId: tab.dbg().top.surface, sourceComponentId: "b3__save", context: { gap: field().gap, answers: [{ id: "1", number: field().number }] } });
    server.handleFetch = (target, init) => { if (target === "/press") sent.push(JSON.parse(init.body).fields); return handleFetch(target, init); };
    ask("04", "3");
    server.pages["/nights"].custom.head.next = [at, ...NIGHTS]; server.change("/nights", "liveOnly");
    await open(at, 9000); tab.tapBack(); await clock.advance(9000);
    assert.equal(await kept(at), undefined, `${name}: no copy from before`);
    if (way === "changed by another before") { ask("03", "8"); server.change(at, kind); await clock.advance(9000); ask("04", "3"); server.change(at, kind); await clock.advance(9000); }
    assert.equal(await open(at), 1, name);
    assert.deepEqual(field(), { gap: "night-04", number: "3" }, `${name}: the suggestion`);
    tab.touch(); model().b3.gaps.rows[0].fields[0].number = "97";
    server.onPress = () => { ask("05", "5"); server.change(at, kind); return [at]; };
    if (way.startsWith("lost")) Object.assign(server, { forcePress: { status: 500 }, isLost: true });
    const seen = tab.events.fed.length;
    save();
    if (way.startsWith("lost")) { ask("05", "5"); server.change(at, kind); }
    await clock.advance(3000);
    assert.deepEqual([sent, field()], [[{ gap: "night-04", answers: [{ id: "1", number: "97" }] }], { gap: "night-05", number: "5" }], name);
    tab.tapBack(); await clock.advance(500); await open(at);
    assert.deepEqual(field(), { gap: "night-05", number: "5" }, `${name}: left and opened again`);
    assert.ok(!tab.events.fed.slice(seen).flat().some((line) => line.includes("night-04") && line.includes("dataModel")), `${name}: the question of before is not drawn again`);
    Object.assign(server, { forcePress: null, onPress: () => [] });
    save(); await clock.advance(1000);
    assert.deepEqual(sent.slice(1), [{ gap: "night-05", answers: [{ id: "1", number: "5" }] }], `${name}: and the next one sends its own`);
    tab.close();
  }
}

// A form asks first, and the person says yes. `ends` holds what each yes is answered with.
async function openForms(opts = {}) {
  const ends = [], sent = [], all = await openNights({ formAsks: (box) => { const [no, yes] = box.children.slice(2); (all.says === "no" ? no : yes).heard.click(); }, ...opts }), { server } = all, { handleFetch } = server;
  let asked = 0;
  server.handleFetch = (target, init) => {
    if (target !== "/press") return handleFetch(target, init);
    const body = JSON.parse(init.body);
    sent.push(body);
    if (body.no) return Promise.resolve(responseOf(200, '{"outcome":"closed"}'));
    if (all.faults) return Promise.resolve(responseOf(200, JSON.stringify({ outcome: "faults", faults: all.faults })));
    if (!body.yes) return Promise.resolve(responseOf(200, JSON.stringify({ outcome: "ask", number: (++asked).toString(16).padStart(32, "0"), title: "Save?" })));
    const end = ends.shift() ?? "done";
    server.pressText = end === "lost" ? null : JSON.stringify({ outcome: end, words: "" });
    server.forcePress = end === "lost" ? { status: 500 } : null;
    return handleFetch(target, { ...init, body: JSON.stringify({ ...body, number: body.yes }) });
  };
  return Object.assign(all, { ends, sent });
}

async function check106_theYesToAFormBringsItsPageAlong() {
  const [one, two] = NIGHTS;
  for (const stays of [true, false]) {
    const all = await openForms({ checkMs: 60 }), { clock, server, tab, show, model, open, type, save, sent } = all;
    await open(one); type();
    Object.assign(server, { stays, pressMs: 40, lookMs: 60, pairMs: 2, onPress: () => { show(one, { says: "after" }, "liveOnly"); return [one]; } });
    const looks = server.looks.length, began = clock.now;
    save(); await clock.advance(55);
    const [look] = server.looks.slice(looks), [press] = server.presses;
    assert.deepEqual([pairOf(server.looks.slice(looks)), look.t, sent.length, sent[1]], ["with", press.t, 2, { yes: press.number, who: "alice" }], "the look goes with the yes, not with the question");
    assert.ok(look.target.includes(`was=${press.number}`) && clock.now - began <= 60);
    assert.deepEqual([model().b3.says, model().b3.form], ["after", {}], "drawn with the answer, and the fields are empty");
    await clock.advance(3000);
    assert.equal(pairOf(server.looks.slice(looks)), "with", "no other look");
    assert.equal(await open(two), 0, "the other nights are held as after any press");
    isOnly(all, two, "the next night");
    tab.close();
  }
}

async function check107_aFormThatIsNotDoneBringsNoPage() {
  for (const [ends, looks, sends] of [[["refused", "refused", "done", "done"], "with look with", 8], [["unknown", "done"], "with look", 4], [["lost", "done"], "with with", 4], [["early", "done"], "with with", 3], [["no"], "", 2]]) {
    const all = await openForms(), { clock, server, tab, open, type, model, save, sent } = all, [one] = NIGHTS, isNo = ends[0] === "no";
    all.ends.push(...ends); all.says = ends[0];
    Object.assign(server, { pressMs: 10, pairMs: 2, lookMs: 5 });
    await open(one);
    const from = server.looks.length;
    while (sent.length < sends) {
      const end = all.ends[0], isKept = end !== "done" && end !== "early";
      type(); save(); await clock.advance(1000);
      assert.deepEqual(model().b3.form?.amount, isKept ? TYPED.amount : undefined, `${ends}: ${end}`);
    }
    assert.deepEqual([sent.length, isNo ? pairOf(server.looks.slice(from)) : pairOf(server.looks.slice(from).filter((look) => look.withPress || !ends.includes("lost")))], [sends, looks], ends.join());
    tab.close();
  }
}

// The page of a yes is the next question: never the one before, also when the server could not wait for the end.
async function check108_theYesToAQuestionBringsTheNextOne() {
  const at = "/money/2026-12/gaps", question = (day, number, name = "Night") => ({ ...gapsPage([gapRow(`night-${day}`, [fieldRow("1", "Bar", { number })], { name })]), head: {} });
  for (const [pressMs, looks] of [[10, "with"], [200, "with look"]]) for (const kind of ["liveOnly", "stamp"]) {
    const all = await openForms({ addrs: ["/a", "/nights", at, ...NIGHTS], checkMs: 60 }), { clock, server, tab, model, open, sent } = all;
    server.pages[at].custom = question("04", "3");
    await open(at); tab.touch();
    model().b3.gaps.rows[0].fields[0].number = "97";
    Object.assign(server, { pressMs, pairMs: 2, onPress: () => [] });
    const from = server.looks.length, fed = tab.events.fed.length;
    clock.setTimeout(() => { server.pages[at].custom = question("04", "3", "before the yes"); }, 1); // Read by a look that was not held long enough.
    clock.setTimeout(() => { server.pages[at].custom = question("05", "5"); server.change(at, kind); }, pressMs - 1);
    tab.sendAction({ name: "money.answer_cost_gap", surfaceId: tab.dbg().top.surface, sourceComponentId: "b3__save", context: { gap: "night-04", answers: [{ id: "1", number: "97" }] } });
    await clock.advance(1500);
    const rows = model().b3.gaps.rows.filter((row) => row.id);
    assert.deepEqual([pairOf(server.looks.slice(from)), sent.length, rows.map((row) => [row.id, row.fields[0].number])], [looks, 2, [["night-05", "5"]]], `${pressMs} ms, ${kind}`);
    assert.ok(!tab.events.fed.slice(fed).flat().some((line) => line.includes("night-04") || line.includes("before the yes")), "the question before is not drawn again");
    tab.close();
  }
}

// The form of `openForms` with another step after the yes is done and before the look.
const afterDone = (step) => { const clears = "const c=await tools.clear?.(sent);"; assert.ok(formSource.includes(clears)); return { formSource: formSource.replace(clears, step(clears)) }; };

async function check109_aFormThatFailsAfterItsEndIsLookedAtOnce() {
  const [one, two] = NIGHTS, fails = 'throw new Error("no way on");', lost = [], note = (error) => lost.push(error.message);
  process.on("unhandledRejection", note);
  for (const [name, step] of [["clear", () => fails], ["the next line", (clears) => `${clears}${fails}`]]) for (const pressMs of [10, 200]) {
    const all = await openForms({ checkMs: 60, ...afterDone(step) }), { clock, server, tab, show, model, open, type, save } = all;
    await open(one); type();
    Object.assign(server, { pressMs, pairMs: 2, lookMs: 5, onPress: () => { show(one, { says: "after" }); return []; } }); // No news of it comes by the line.
    const from = server.looks.length;
    save(); await clock.advance(pressMs + 50); await new Promise((go) => setImmediate(go));
    assert.deepEqual([pairOf(server.looks.slice(from)), model().b3.says, lost], ["with look", "after", []], `${name}, ${pressMs} ms`);
    assert.ok(!tab.dbg().notes.refused, `${name}: something was sent, so nobody says that nothing was`);
    await clock.advance(1000);
    assert.equal(await open(two), 0, `${name}: and a tap is answered as before`);
    tab.close();
  }
  const words = "const w=[", all = await openForms({ formSource: formSource.replace(words, `${fails}${words}`) }), { clock, server, open, type, save } = all;
  assert.ok(formSource.includes(words));
  await open(one); type(); server.pressMs = 10; server.pairMs = 2;
  const from = server.looks.length;
  save(); await clock.advance(3000); await new Promise((go) => setImmediate(go));
  assert.deepEqual([pairOf(server.looks.slice(from)), lost], ["with", []], "what fails after the look asks for no other");
  all.tab.close();
  process.off("unhandledRejection", note);
}

// From the look on nothing waits for the form any more.
async function check110_aTapWhileThePageOfTheYesIsOnItsWayIsAnswered() {
  const [one, two] = NIGHTS;
  for (const [name, go, at] of [["another night", ({ tab }) => tab.tapGo(two), two], ["Back", ({ tab }) => tab.tapBack(), "/nights"]]) {
    const all = await openForms({ checkMs: 20 }), { clock, server, tab, open, type, save } = all;
    await open(one); type();
    Object.assign(server, { pressMs: 10, pairMs: 2000, lookMs: 2000, onPress: () => [one] });
    save(); await clock.advance(200);
    const from = server.looks.length, drawn = tab.events.drawn.length;
    go(all); await clock.advance(20);
    assert.deepEqual([server.looks.length - from, tab.events.drawn.slice(drawn).some((page) => page.at === at)], [0, true], `${name}: drawn at once`);
    tab.close();
  }
}

async function check111_aSecondTapOnSaveTakesNothingFromTheFirst() {
  const [one] = NIGHTS, all = await openForms({ checkMs: 60, ...afterDone((clears) => `await new Promise((go) => setTimeout(go, 1500));${clears}`) }), { clock, server, tab, show, model, open, type, save, sent } = all;
  await open(one); type();
  Object.assign(server, { pressMs: 10, pairMs: 2, lookMs: 5, onPress: () => { show(one, { says: "after" }, "liveOnly"); return [one]; } });
  const from = server.looks.length;
  save(); await clock.advance(20);
  assert.equal(server.presses.length, 1, "done, and the look is not asked for yet");
  save(); await clock.advance(20);
  show(one, { says: "after" }, "liveOnly"); await clock.advance(1000); // News in between would renew the page, and take the one of the yes.
  assert.equal(pairOf(server.looks.slice(from)), "with", "nothing is renewed before the fields are emptied");
  await clock.advance(5000);
  assert.deepEqual([pairOf(server.looks.slice(from)).split(" ")[0], sent.length, model().b3.says, model().b3.form], ["with", 2, "after", {}]);
  tab.close();
}

// What is at "/" is another night tomorrow. So a form there is read from the server each time, and no word of before is in it.
async function check112_aFormOnAPageOfTheDayIsNotHeld() {
  for (const at of ["/", "/nights/all", "/money/2026-12"]) {
    const all = await openNights({ addrs: ["/a", "/nights", at, ...NIGHTS] }), { clock, server, tab, kept, open, type, sends } = all, night = (day) => ({ ...nightPage(`/night/${day}`), head: {} });
    server.pages[at].custom = night("2026-12-04");
    server.pages["/nights"].custom.head.next = [at, ...NIGHTS]; server.change("/nights", "liveOnly"); await clock.advance(9000);
    assert.equal(await open(at), 1, at);
    type(); tab.tapBack(); await clock.advance(500);
    assert.equal(await kept(at), undefined, `${at}: not held`);
    server.slots.at(-1).sock.serverClose(1006); // No word of the change comes.
    server.pages[at].custom = night("2026-12-05"); server.change(at, "liveOnly");
    assert.equal(await open(at), 1, at);
    assert.deepEqual(sends(), { date: "2026-12-05" }, at);
    tab.close();
  }
}

// The line knows one mark of an address, so the pages of one layout are held: that of now.
async function check113_aPageOfAnotherLayoutFromBeforeAPressIsNotShown() {
  for (const pressMs of [10, 200]) for (const checkMs of [5, 60, 400]) for (const back of ["after the save", "while the line compares"]) {
    const all = await openForms({ checkMs }), { clock, server, tab, show, model, open, type, save } = all, [one, two] = NIGHTS, name = `${pressMs}, ${checkMs}, ${back}`;
    await open(two); await open(one); type();
    tab.turn(800);
    Object.assign(server, { pressMs, pairMs: 2, onPress: () => { show(one, { says: "after" }, "liveOnly"); return [one]; } });
    save(); await clock.advance(back === "after the save" ? 3000 : pressMs + 3);
    tab.turn(400);
    await open("/nights", 1000);
    const fed = tab.events.fed.length;
    await open(one, 1000);
    assert.equal(model().b3.says, "after", name);
    assert.ok(!tab.events.fed.slice(fed).some((lines) => lines.filter((line) => line.includes('"says"')).at(-1)?.includes('"first"')), `form, ${name}: nothing from before is drawn`);
    tab.close();
  }
  for (const stays of [true, false]) for (const waitMs of [45, 3000]) {
    const all = await openForPress({ checkMs: 20, pairMs: 2, pressMs: 40 }), { clock, server, tab, opens } = all;
    server.stays = stays;
    tab.turn(800); tab.tapPress(); await clock.advance(waitMs);
    tab.turn(400); await opens("/c", 1000);
    assert.equal((await opens("/a", 1000)).first, 2, `a button, ${stays}, ${waitMs}`);
    tab.close();
  }
}

async function check118_newsWhileThePhoneIsTurnedReachThePage() {
  for (const stays of [true, false]) {
    const all = await openLiveTab(), { clock, server, tab } = all;
    server.stays = stays;
    for (const at of ["/b", "/a", "/c"]) { tab.tapGo(at); await clock.advance(3000); }
    tab.turn(800); tab.tapGo("/a"); await clock.advance(300);
    tab.setHidden(true); await clock.advance(15000);
    server.change("/b", "liveOnly"); await clock.advance(15000);
    tab.setHidden(false); await clock.advance(200);
    tab.turn(400); tab.tapGo("/b"); await clock.advance(20000);
    assert.deepEqual([tab.dbg().top.at, versionOfPage(tab.dbg().top)], ["/b", 2], `${stays}`);
    tab.close();
  }
}

// A keyboard and the bar of the address change the height alone, and a phone is as wide as before.
async function check119_onlyATurnDropsWhatIsHeld() {
  const rounds = async (wide) => {
    const all = await openNights(), { clock, server, tab, open } = all, from = [server.looks.length, server.aheads.length];
    await open(NIGHTS[0]);
    for (const high of [760, 660, 420, 660, 330, 760]) { tab.turn(wide(), high); await open(NIGHTS[1]); await open(NIGHTS[2]); await open(NIGHTS[0]); }
    tab.close();
    return [server.looks.length - from[0], server.aheads.length - from[1]];
  };
  assert.deepEqual(await rounds(() => 400), [0, 0]);
  const all = await openNights(), { clock, server, tab, open } = all;
  for (const [wide, looks] of [[800, 1], [400, 1], [400, 0]]) {
    tab.turn(wide);
    assert.equal(await open(NIGHTS[0], 9000), looks, `${wide}: the first page after a turn is asked for`);
    for (const at of NIGHTS.slice(1)) assert.equal(await open(at), 0, `${wide}: and the others are held again`);
  }
  tab.close();
}

// The worker may start while a yes is on its way. It fetches nothing before the end, and all that it should after it.
async function check114_aWorkerThatStartsDuringAYesGoesOnAfterIt() {
  const [one, two, three] = NIGHTS;
  for (const end of ["done", "refused", "lost"]) {
    let start;
    const all = await openForms({ isHeld: false, laterWait: new Promise((go) => { start = go; }) }), { clock, server, tab, kept, open, show, type, save, ends } = all;
    server.failAhead = null;
    await open(one); type(); ends.push(end);
    Object.assign(server, { pressMs: 500, onPress: () => { for (const at of NIGHTS) show(at, { says: "after" }, "liveOnly"); return NIGHTS; } });
    save(); await clock.advance(200);
    assert.equal(tab.workers.length, 0, "no worker yet");
    start(); await clock.advance(290);
    assert.deepEqual([tab.workers.length, server.aheads.length], [1, 0], `${end}: nothing that was read before the end`);
    await clock.advance(70000);
    if (end === "done") for (const at of [two, three]) assert.ok(JSON.stringify(await kept(at)).includes("after"), `${end}: ${at} is held`);
    await open(two, 9000);
    assert.ok(server.aheads.length > 0, `${end}: fetched ahead`);
    tab.close();
  }
}

// A page may have come since the tap, also before the form was even loaded. What the form says belongs to its own page.
async function check115_aFormSaysNothingToThePageAfterIt() {
  const [one, two] = NIGHTS, mine = { amount: 999, words: "of the other night" };
  for (const formMs of [0, 400]) for (const isLate of [false, true]) for (const faults of [undefined, { amount: "Too much." }]) {
    const all = await openForms({ formMs, checkMs: 60 }), { clock, server, tab, model, open, type, sends } = all, name = `${formMs}, ${isLate}, ${Boolean(faults)}`;
    await open(one); type();
    Object.assign(server, { pressMs: 300 }); all.faults = faults;
    const save = { name: "money.set_night", surfaceId: tab.dbg().top.surface, sourceComponentId: "b3__save", context: sends() };
    if (isLate) { tab.tapGo(two); await clock.advance(20); tab.sendAction(save); } else { tab.sendAction(save); await open(two, 20); }
    assert.equal(tab.dbg().top.at, two);
    await clock.advance(50); tab.touch(); model().b3.form = { ...mine };
    await clock.advance(5000);
    assert.deepEqual([all.sent[0].fields, model().b3.form], [{ date: "2026-12-04", ...TYPED }, mine], name);
    tab.close();
  }
  const below = `${one}/bar`, deep = await openForms({ addrs: ["/a", "/nights", ...NIGHTS, below] });
  deep.server.pages[below].custom = { components: [{ id: "root", component: "Button", action: { event: { name: `_back.${one}` } } }], dataModel: { _: {}, nav: { route: "/" }, answers: [] }, head: { drop: [] } };
  deep.server.pressMs = 300;
  await deep.open(one); deep.type(); deep.save(); await deep.open(below, 1000);
  assert.equal(deep.tab.dbg().pages.length, 2);
  deep.tab.tapBack(); await deep.clock.advance(1000);
  assert.deepEqual([deep.tab.dbg().top.at, deep.model().b3.form], [one, {}], "under another page its fields are emptied too");
  deep.tab.close();
  const all = await openForms(), { clock, model, open, type, save } = all;
  await open(one); type(); all.faults = { amount: "Too much." };
  save(); await clock.advance(500);
  assert.deepEqual(model().b3.form, { ...TYPED, faults: all.faults }, "on its own page they are seen");
  all.tab.close();
}

async function check116_aFormThatNeverWentOutSaysSo() {
  const words = "Nothing was sent. Try again.", puts = 'await put("/faults",d.faults??{});', [one] = NIGHTS;
  assert.ok(formSource.includes(puts));
  const fails = { formSource: formSource.replace(puts, 'throw new Error("no way on");') };
  for (const [name, opts, text, told] of [["the faults", fails, null, words], ["no form.js", { loadForm: () => { throw new Error("no form.js"); } }, null, words], ["saved without a question", fails, '{"outcome":"done"}', undefined], ["an end that is not known", fails, "{}", undefined]]) {
    const all = await openForms(opts), { clock, server, tab, open, type, save, model } = all;
    await open(one); type();
    const { handleFetch } = server;
    if (text) server.handleFetch = (target, init) => (target === "/press" ? Promise.resolve(responseOf(200, text)) : handleFetch(target, init));
    save(); await clock.advance(1000);
    assert.equal(tab.dbg().notes.refused?.words, told, name);
    assert.equal(model().b3.form.amount, TYPED.amount, `${name}: the words of the person stay`);
    tab.close();
  }
}

// A look that is on its way, or a page that somebody tries out, is not the page of the yes.
async function check117_aYesTakesNoLookAlongBesideALookOrATry() {
  const [one] = NIGHTS, tried = `${one}?try=abc`;
  for (const at of [one, tried]) {
    const all = await openForms({ addrs: ["/a", "/nights", ...NIGHTS, tried] }), { clock, server, tab, model, show, open, type, save } = all;
    show(tried);
    await open(at); type();
    Object.assign(server, { pressMs: 50, pairMs: 2, lookMs: at === one ? 400 : 5, onPress: () => { show(at, { says: "after" }); return []; } });
    if (at === one) { tab.sendAction({ name: "_again", surfaceId: tab.dbg().top.surface, sourceComponentId: "b3__says", context: {} }); await clock.advance(5); assert.ok(tab.dbg().asking); }
    const from = server.looks.length;
    save(); await clock.advance(3000);
    assert.deepEqual([pairOf(server.looks.slice(from)), model().b3.says], ["look", "after"], at);
    tab.close();
  }
}

const checks = [
  check0_noLiveIdenticalAndInvalidIgnored,
  check1_missingOrThrowingWebSocket,
  check2_holdKeepsScreenFirstAndTracksChanges,
  check3_changedRefetchesOnceAndRenewsScreenRespectingFlags,
  check4_goneDropsLike403AndComesBackWhenAllowed,
  check5_liveFreshIgnoresMarkAndAgeAndDropsOnClose,
  check6_watchedRunsEvery5MinWhileOpen,
  check7_overEndsLineOnlyAndAgainOnNextLive,
  check8_wokeAndDoubtPassThrough,
  check9_stopClearsOnSignOutPersonSwitchAndTerminate,
  check10_answerWithoutMarkDoesNotForgetTheNews,
  check11_answerOnItsWayWhenTheNewsCameIsNotTheNewPage,
  check12_theFirstPageIsHeldFromTheStart,
  check13_aNewLayoutCountsBeforeThePageIsLookedUp,
  check14_aPageThatIsNoLongerFreshIsStale,
  check15_newsOfAPageThatIsBeingOpenedReachTheScreen,
  check16_manyChangesBecomeFewFetchesTheScreenFirst,
  check17_looksAheadStayInTheirRoomAndNeverHoldATap,
  check18_aPageBuiltAnewGoesIntoTheOpenSurface,
  check19_aRenewalThatFailsSaysNothingAtFirst,
  check20_aPhoneAsleepAsksForNothingAndCatchesUp,
  check21_aPageThatChangesAllTheTimeLeavesRoomForTaps,
  check22_typedWordsAreNeverWrittenOver,
  check23_whatCannotGoIntoTheOpenSurfaceWaitsForTheReader,
  check24_aPhoneThatSavesDataStillRenewsTheScreen,
  check25_aTabThatLostItsPlaceWaitsForTheReader,
  check26_newsWithoutAMarkIsAlwaysNews,
  check27_theLineTellsOfAnotherPerson,
  check28_aTabThatComesIntoSightLooksOnce,
  check29_aTapBeforeThatLookDoesNotLoseIt,
  check30_nobodyAskedForThatLookSoItIsSilent,
  check31_anAnswerFromBeforeTheTabWasAwayTellsNothing,
  check32_aGreetingAloneNeverLoadsThePageAgain,
  check33_aPageThatNobodyOpenedIsRenewedSeldom,
  check34_aTurnedPhoneRenewsAnUnopenedPageSeldomToo,
  check35_newsOfUnopenedPagesAloneRenewThemToo,
  check36_aPageThatWasMergedIsAsAWholeOne,
  check37_whatDoesNotFitIsFetchedWhole,
  check38_withoutAMarkEveryPageIsFetchedWhole,
  check39_aTurnedPhoneTellsOfNoPageOfTheOtherLayout,
  check40_aPageReplacedMeanwhileIsNotMergedInto,
  check41_dataAloneAsksForALineAgainAsAWholePageDoes,
  check42_dataThatNeverFitsCostsOneLookMoreAndNotOneEachTime,
  check43_oneThatFitsForgetsTheOneThatDidNot,
  check44_aMergedPageCountsWithAllItsBytes,
  check45_aNamedPageWhoseDataDoesNotFitIsFetchedWholeAtOnce,
  check46_theFirstPageNamesItsOwnPages,
  check47_aMisfitARefusalAndABrokenAnswerEachGoTheirWay,
  check48_twoOpenPagesShareTheThirtyWithFewRefusals,
  check49_newsLeaveRoomForThePagesThatAreNotHeld,
  check50_theLineHoldsTheOpenedPagesFirst,
  check51_rowsLeaveRoomForNews,
  check52_aChangedRowThatNobodyOpenedIsLeftAlone,
  check53_aRowBesideTheLineIsAnOldOne,
  check54_aRowOnASilentLineIsAnOldOne,
  check55_thePageOnTheScreenIsRenewedWhenTheLineIsDead,
  check56_aWatchedPageStaysCurrent,
  check57_aSlowLineIsNotClosedAgainAndAgain,
  check58_thePageOnTheScreenIsCurrentOnlyWhenConfirmed,
  check59_wakingWithADeadSocketOpensANewLineAtOnce,
  check60_aLineThatIsFastAgainIsTrustedAsBefore,
  check61_theSecondOldPageIsAskedForAtOnce,
  check62_theMostLooksInAMinuteStay,
  check63_wakingIsNotPatient,
  check64_rowTypedValuesStayAcrossRedraws,
  check65_laterNextNeverMovesTypedValueToAnotherRow,
  check66_rowPressClearsOnlySentListAndTwoPressesBackground,
  check67_gapTableThreeListsStayAcrossRedraws,
  check68_aPressLeavesWhatItDidNotChange,
  check69_aTapBeforeTheLineAnswersAsksTheServer,
  check70_withoutAnAnswerOfTheLineEverythingGoes,
  check71_twoQuickPressesWaitForTheSecondAnswer,
  check72_aTapWhileThePressIsOnItsWayShowsNothingOld,
  check73_anUnknownEndEmptiesTheStoreAndARefusalDoesNot,
  check74_whatTheLineTellsLateIsNeverKeptOverAPress,
  check75_aFormThatIsSavedIsAPressToo,
  check76_aLateWordOfThePressBeforeProvesNothing,
  check77_theWordForAnOlderListProvesNothing,
  check78_whatWasAskedForBeforeAFormWasSavedIsNotDrawnAfterIt,
  check79_onePressTwoRequestsAtOnceAndOnePicture,
  check80_aPressThatIsNotDoneBringsNoPage,
  check81_aServerOfBeforeIsAskedTwiceInVainAndNoMore,
  check82_thePageOfOnePressIsNeverThatOfTheNext,
  check83_whoeverGoesAwayIsNotBroughtBack,
  check84_aPressSentAgainBringsThePageAsItIsThen,
  check85_anEndThatIsToldTwiceCountsOnce,
  check86_anEndThatOnlyALookTellsEmptiesTheStore,
  check87_aPageForAnotherLookIsNotDrawn,
  check88_aPageFromBeforeAFormWasSavedIsNotDrawn,
  check89_theLookWaitsForItsOwnPressAndNoOlderOne,
  check90_aPressThatTakesLongerThanTheWaitShowsNothingOld,
  check91_withoutTheWorkerOrTheSignInThePairIsAsALook,
  check92_aTapBetweenTwoPressesIsAnswered,
  check93_aFaultOfThePairTouchesNoPressAndNoLook,
  check94_aPressOfAnOlderScriptEmptiesWhatIsHeldToo,
  check95_newsWhileThePressIsAnsweredIsNotSettledByItsPage,
  check96_thePageOfAPressServesNoLaterLook,
  check97_refusedPressesLeaveRoomForNews,
  check98_theFirstMarkProvesNothingOfThePageOfAPress,
  check99_whatIsTypedOnOneNightNeverMeetsAnother,
  check100_whatIsTypedOnAnOpenNightStays,
  check101_aNightThatWasLeftIsAsItWas,
  check102_afterASavedFormNothingFromBeforeIsShown,
  check103_theWorkerHoldsNoTypedWord,
  check104_aValueOfTheServerInAFieldIsNeverThatOfBefore,
  check105_theNextQuestionOfOneAddressHasNothingOfTheLast,
  check106_theYesToAFormBringsItsPageAlong,
  check107_aFormThatIsNotDoneBringsNoPage,
  check108_theYesToAQuestionBringsTheNextOne,
  check109_aFormThatFailsAfterItsEndIsLookedAtOnce,
  check110_aTapWhileThePageOfTheYesIsOnItsWayIsAnswered,
  check111_aSecondTapOnSaveTakesNothingFromTheFirst,
  check112_aFormOnAPageOfTheDayIsNotHeld,
  check113_aPageOfAnotherLayoutFromBeforeAPressIsNotShown,
  check114_aWorkerThatStartsDuringAYesGoesOnAfterIt,
  check115_aFormSaysNothingToThePageAfterIt,
  check116_aFormThatNeverWentOutSaysSo,
  check117_aYesTakesNoLookAlongBesideALookOrATry,
  check118_newsWhileThePhoneIsTurnedReachThePage,
  check119_onlyATurnDropsWhatIsHeld,
];

const only = process.env.ONLY;
for (const check of checks) if (!only || check.name.startsWith(`check${only}_`)) await check();
if (only) process.exit(0);

const seedCount = Number(process.argv[2]) || 200;
for (let seed = 1; seed <= seedCount; seed++) await runSeed(seed);

const faults = ["a", "b", "c", "d", "e", "f", "g"];
for (const law of faults) {
  let caught = false;
  const tag = `LAW_${law.toUpperCase()}`;
  const overrides = { ...makeFaulted(law), ...(law === "c" ? { forceNoLive: true } : {}) };
  for (let seed = 1; seed <= 100 && !caught; seed++) {
    try { await runSeed(seed, overrides); } catch (err) { if (String(err?.message ?? err).includes(tag)) caught = true; }
  }
  assert.ok(caught, `planted fault for law ${law} was not caught by ${tag}`);
}

console.log(`club_js_live_test: all ${checks.length} checks, ${seedCount} seeds, and ${faults.length} planted faults passed`);
