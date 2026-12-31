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

function patchPages(pSrc = pagesSource, lSrc = lineSource) {
  const lineMod = `const { makeLine } = (() => {\n${lSrc.replace("export function makeLine", "function makeLine")}\nreturn { makeLine };\n})();`;
  return pSrc.replace('import { makeLine } from "./line.js";', lineMod);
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
    blackhole: false, autoServer: opts.autoServer ?? true,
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
      const liveField = liveVal !== undefined ? { live: liveVal } : {};
      if (!p.allowed) {
        const head = { at, title: "None", how: "new", surface: "p1", stamp: "2222222222222222", weight: [10, 10, 10, 10], drop: [], me, ...liveField };
        const body = { version: "1.0", createSurface: { surfaceId: "p1", components: [{ id: "n", name: "no_page", text: "There is no such page for you." }], dataModel: { _: { as_of: "10:00" } } } };
        return { status: 200, text: `${JSON.stringify(head)}\n${JSON.stringify(body)}\n`, snap: { at, me, version: p.version, allowed: false, seen: p.seen, ok: p.ok, btn: p.btn, ended: false, live: liveVal } };
      }
      const model = { items: [{ id: `${at}:item`, s: p.seen, can: p.ok, v: p.version }], as_of: "10:00" };
      const useStay = stay && holds && holds.includes(`.${p.stamp}.`) && from === at && !p.form;
      const ended = p.mode === "ended" ? { ended: "Ended." } : {};
      const head = { at, title: `Page ${at} v${p.version}`, how: useStay ? "stay" : "new", surface: "p1", stamp: p.stamp, weight: [10, 10, 100, 100], drop: [], me, ...ended, ...liveField };
      const btns = p.btn ? [{ id: "btn1", component: "Button", "@checks": [{ condition: { "@path": "can" } }], action: { event: { name: "_press", context: { tap: "act", thing: { "@path": "id" }, seen: { "@path": "s" } } } } }] : [];
      const formComp = p.form ? [{ id: "fld", component: "TextField" }] : [];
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
        const m = JSON.parse(raw);
        slot.lastHeard = clock.now;
        if (!slot.greeted && m.v === 1 && m.hello) {
          slot.greeted = true;
          slot.held = new Map((m.hello.held ?? []).map((e) => [e.at, e.mark]));
          const reply = () => {
            if (slot.closed || server.blackhole) return;
            slot.lastSent = clock.now;
            sock.serverJson({ n: ++slot.n, hello: { v: 1, mark: String(server.liveMark), every: 20 } });
            clock.setTimeout(() => server.scanSlot(slot), 250);
          };
          if (server.autoServer) clock.setTimeout(reply, rng ? rng.range(5, 30) : 5);
          return;
        }
        if (Array.isArray(m.held)) {
          slot.held = new Map(m.held.map((e) => [e.at, e.mark]));
          if (server.autoServer) clock.setTimeout(() => server.scanSlot(slot), 250);
        }
        if (m.ask) {
          clock.setTimeout(() => {
            if (slot.closed || server.blackhole) return;
            slot.lastSent = clock.now;
            sock.serverJson({ n: ++slot.n, alive: true, mark: String(server.liveMark) });
          }, rng ? rng.range(5, 30) : 5);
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
        slot.sock.serverJson({ n: ++slot.n, changed, mark: cur });
      }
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
        else if (opts.enforceRate) {
          const bucket = ahead ? server.aheads : server.looks;
          const recent = bucket.filter((r) => started - r.t < 60000 && !r.firstUnkept && r.status !== 429);
          const cap = ahead ? 10 : 30;
          if (recent.length >= cap) { status = 429; after = 10; }
        }
        if (status === 200 && !server.healthy && rng) {
          const roll = rng.unit();
          if (roll < 0.16) { status = 429; after = rng.pick([1, 2, 10]); }
          else if (roll < 0.24) { status = 503; after = rng.pick([0, 2]); }
          else if (roll < 0.29) status = 500;
          else if (roll < 0.34) status = 0;
        }
        const built = server.buildLook(at, server.who, query.get("from"), query.get("holds"), !server.healthy && !ahead && rng && rng.chance(0.3));
        const rec = { t: started, finishedAt: started, delivered: false, target, at, ahead, firstUnkept, status, after, me: server.who, snap: built.snap };
        (ahead ? server.aheads : server.looks).push(rec);
        return delayResponse(clock, server.healthy ? (rng ? rng.range(5, 20) : 5) : (rng ? rng.pick([5, 20, 80, 300]) : 5), init.signal, () => {
          rec.finishedAt = clock.now;
          rec.delivered = true;
          if (status === 0) throw new TypeError("offline");
          return responseOf(status, status === 200 ? built.text : "", after);
        });
      }
      if (target === "/press") {
        const body = JSON.parse(init.body || "{}");
        let status = 200, after = 0, text = '{"outcome":"done","words":""}';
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
        server.presses.push({ t: started, number: body.number, seen: body.seen, at, who: body.who, status, serverOk });
        return delayResponse(clock, rng ? rng.range(5, 25) : 5, init.signal, () => {
          if (status === 0) throw new TypeError("offline");
          return responseOf(status, status === 200 ? text : "", after);
        });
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
  const events = { answered: new Map(), activeTags: new Map(), notices: [], consoles: [], busy: false, tapped: [], drawn: [], reloads: 0 };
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
      workerSelf.postMessage = (msg) => {
        if (this.terminated) return;
        clock.setTimeout(() => { if (!this.terminated) this.onmessage?.({ data: msg }); }, rng ? rng.range(1, 3) : 1);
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
    URLSearchParams, AbortController, Map, Set, Array, Object, Number, String, Boolean, JSON,
    Math: Object.assign(Object.create(Math), { random: () => (rng ? rng.unit() : 0) }), Promise, RegExp, Error, Uint8Array,
    crypto: { getRandomValues(arr) { const v = ++hexSeq + (rng ? rng.next() : 1); for (let i = 0; i < arr.length; i++) arr[i] = (v >>> ((i % 4) * 8)) & 255; return arr; } },
    navigator: { get onLine() { return online; }, connection: { saveData: false } },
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
    loadLaterMod: () => laterFn(),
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
            const drawsPage = lines.some((l) => { const p = JSON.parse(l); return Boolean(p.createSurface || (p.updateDataModel && p.updateDataModel.path !== "/answers")); });
            const top = ctx.dbg?.()?.pages?.at(-1);
            if (drawsPage && top) events.drawn.push({ t: clock.now, at: top.at, title: top.title, stale: Boolean(top.stale), old: Boolean(top.old), fresh: Boolean(top.fresh), lines: top.lines });
            clock.setTimeout(() => { onJui(null, { type: "streamed", tag: msg.tag, failures: 0 }); onJui(null, { type: "a11y" }); }, 1);
          },
        },
      };
    },
  });
  const notesCode = sources.notes.replace(/export function /g, "function ");
  const pressCode = sources.press.replace("export function makePressLine", "function makePressLine")
    .replace("return { add, resume, dropChecks, hasOn, holds: (n) => waited.has(n) };", "globalThis.dbgPress = () => ({ qLen: q.length, active: Boolean(active) }); return { add, resume, dropChecks, hasOn, holds: (n) => waited.has(n) };");
  const laterCode = sources.later.replace('const pagesUrl = typeof import.meta?.url === "string" ? new URL("./pages.js", import.meta.url) : null;', 'const pagesUrl = "/app/0/pages.js";').replace("export function open(", "function open(");
  laterFn = () => vm.runInContext(`(() => {\n${laterCode}\nreturn { open };\n})()`, ctx, { filename: "later.js" });
  const clubCode = sources.club
    .replace('import { makeNotes, makeRate } from "./notes.js";', `const { makeNotes, makeRate } = (() => {\n${notesCode}\nreturn { makeNotes, makeRate };\n})();`)
    .replace('import { makePressLine } from "./press.js";', `const { makePressLine } = (() => {\n${pressCode}\nreturn { makePressLine };\n})();`)
    .replace('import("./later.js")', "Promise.resolve(globalThis.loadLaterMod())")
    .replace("import(`${base}js/main.js`)", "Promise.resolve({ startJui: globalThis.startJui })")
    .replace("ready = start();", "globalThis.dbg = () => ({ pages, goal, busy, notes, live, press: globalThis.dbgPress?.(), top: pages.at(-1), asking: Boolean(asking) }); ready = start();");
  vm.runInContext(clubCode, ctx, { filename: "club.js" });
  const send = (action) => onJui?.(null, { type: "action", json: JSON.stringify({ action }) });
  return {
    events, workers, storage, dbg: () => ctx.dbg?.(),
    setHidden(v) { if (hidden !== v) { hidden = v; (docListeners.get("visibilitychange") ?? []).forEach((fn) => fn({})); } },
    setOnline(v) { online = v; if (v) (winListeners.get("online") ?? []).forEach((fn) => fn({})); },
    pageshow(persisted = false) { (winListeners.get("pageshow") ?? []).forEach((fn) => fn({ persisted })); },
    tapGo(at) { const tag = `0123456789abcdef-${++tapSeq}`; events.activeTags.set(tag, { name: `_go.${at}`, at }); send({ name: `_go.${at}`, metadata: { extensions: { org_simplesoftware_jui_press: tag } } }); },
    tapBack() { const tag = `0123456789abcdef-${++tapSeq}`; events.activeTags.set(tag, { name: "_back", at: currentPath }); send({ name: "_back", metadata: { extensions: { org_simplesoftware_jui_press: tag } } }); },
    tapPress() {
      const top = ctx.dbg?.()?.pages?.at(-1);
      if (!top || !server.pages[top.at]?.allowed) return;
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
    await clock.advance(12000);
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
  assert.equal(Boolean(tab.dbg().top.old), true, "20 min old page immediately marked old on close");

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

function makeFaulted(law) {
  if (law === "a") return { pagesSource: pagesSource.replace("changedQueue.push(address);", "") };
  if (law === "b") return { pagesSource: pagesSource.replace("&& !changedSince.has(address)", "").replace("changedSince.has(entry.at) || ", "") };
  if (law === "c") return { pagesSource: pagesSource.replace("startLine(page.live);", 'startLine(page.live ?? "0");') };
  if (law === "d") return {
    notesSource: notesSource.replace("return Math.max(left(), gap, opens || room >= 1 ? 0 : Math.ceil((1 - room) * eachMs));", "return 0;"),
    pagesSource: pagesSource.replace("if (waitMs > 0) return", "if (false) return"),
  };
  if (law === "e") return {
    laterSource: laterSource.replace(
      'if ("open" in message) {\n      setLive(message.open);\n      return;\n    }',
      'if ("open" in message) {\n      setLive(message.open);\n      if (!message.open) host.noted("refused", "Live line lost.");\n      return;\n    }',
    ),
  };
  if (law === "f") return { clubSource: clubSource.replace("if (tag) { lines.push(answeredTo(tag)); if (askTag === tag) askTag = null; }", "if (tag) { if (askTag === tag) askTag = null; }") };
  return {};
}

async function runSeed(seed, overrides = {}) {
  const sendLive = overrides.forceNoLive ? false : (seed % 10 !== 0);
  const rng = makeRng(seed);
  const clock = makeClock();
  const server = makeLiveServer(clock, rng, { sendLive, enforceRate: true });
  server.healthy = true;
  const tab = spawnLiveTab("/a", clock, rng, server, overrides);
  await clock.advance(1500);
  tab.tapGo("/b"); await clock.advance(1000);
  tab.tapGo("/c"); await clock.advance(1000);
  tab.tapGo("/a"); await clock.advance(1000);

  server.healthy = false;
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
        else { slot.closed = true; slot.sock.serverClose(rng.pick([1000, 1001, 1013])); }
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
  let lookUntil = 0;
  const timeline = [...server.looks, ...server.aheads].flatMap((l) => [...(l.delivered ? [{ end: true, t: l.finishedAt, l }] : []), { end: false, t: l.t, l }])
    .sort((a, b) => a.t - b.t || (a.end ? -1 : 1));
  for (const ev of timeline) {
    if (!ev.end && (!ev.l.ahead || ev.l.after > 0)) assert.ok(ev.l.t + 8 >= lookUntil, `seed=${seed} LAW_D 429 early=${lookUntil - ev.l.t}`);
    else if (ev.end && ev.l.status === 429 && (!ev.l.ahead || ev.l.after > 0)) lookUntil = Math.max(lookUntil, ev.l.finishedAt + Math.min(Math.max(ev.l.after * 1000, 1000), 60000));
  }

  // Law (b): a page shown as new was never older than the last thing the line could know at that moment
  const maxKnown = new Map();
  for (const slot of server.slots) {
    for (const [at, v] of slot.knownVersion) maxKnown.set(at, Math.max(maxKnown.get(at) ?? 0, v));
  }
  if (sendLive) {
    for (const d of tab.events.drawn) {
      if (!d.stale && !d.old) {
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
    if (dbg?.top && !dbg.notes?.over && !dbg.notes?.cannot && server.pages[dbg.top.at] && curSlot?.held.has(dbg.top.at)) {
      assert.equal(versionOfPage(dbg.top), server.pages[dbg.top.at].version, `seed=${seed} LAW_A screen ${dbg.top.at} v=${versionOfPage(dbg.top)} != ${server.pages[dbg.top.at].version}`);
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
];

for (const check of checks) await check();

const seedCount = Number(process.argv[2]) || 200;
for (let seed = 1; seed <= seedCount; seed++) await runSeed(seed);

const faults = ["a", "b", "c", "d", "e", "f"];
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
