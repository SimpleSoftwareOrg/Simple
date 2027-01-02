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
const patchedPagesSource = pagesSource.replace('import { makeLine } from "./line.js";\nimport { makeTyped, withLeft, withValue } from "./typed.js";', `const { makeLine } = (() => {\n${lineSource.replace("export function makeLine", "function makeLine")}\nreturn { makeLine };\n})();\nconst { makeTyped, withLeft, withValue } = (() => {\n${typedSource.replace(/^export /gm, "")}\nreturn { makeTyped, withLeft, withValue };\n})();`);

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
    async flush(limit = 30) { for (let i = 0; i < limit; i++) await Promise.resolve(); },
    async advance(ms, maxSteps = 8000) {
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

function makeSharedStorage() {
  const data = new Map();
  const listeners = new Set();
  const makeView = (tabId) => {
    const view = {
      get length() { return data.size; },
      key: (i) => [...data.keys()][i] ?? null,
      getItem: (k) => (data.has(k) ? data.get(k) : null),
      setItem(k, v) {
        data.set(String(k), String(v));
        for (const entry of listeners) if (entry.tabId !== tabId) entry.fn({ key: String(k), storageArea: entry.view });
      },
      removeItem(k) {
        data.delete(String(k));
        for (const entry of listeners) if (entry.tabId !== tabId) entry.fn({ key: String(k), storageArea: entry.view });
      },
    };
    return { view, listen: (fn) => listeners.add({ tabId, fn, view }) };
  };
  return { data, makeView };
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

function makeServer(clock, rng) {
  const addrs = ["/a", "/b", "/c", "/u1", "/u2"];
  const pages = {};
  for (const at of addrs) {
    pages[at] = { stamp: "1111111111111111", version: 1, seen: "1", ok: true, mode: "normal", btn: true, nav: at.startsWith("/u") ? ["/a"] : ["/a", "/b", "/c"] };
  }
  const server = {
    mark: 1, who: "alice", signedIn: true, healthy: false, forceLook: null, forcePress: null,
    pages, visited: new Set(), looks: [], presses: [],
    change(at, kind) {
      const page = pages[at];
      page.version++;
      server.mark++;
      if (kind === "seen") page.seen = String(Number(page.seen) + 1);
      else if (kind === "ok") page.ok = !page.ok;
      else if (kind === "btn") page.btn = !page.btn;
      else if (kind === "stamp") page.stamp = String(page.version).padStart(16, "0");
      else if (kind === "ended") page.mode = page.mode === "ended" ? "normal" : "ended";
    },
    buildLook(at, me, from, holds, stay) {
      const page = pages[at], stamp = page.btn ? page.stamp : `f${page.stamp.slice(1)}`;
      const model = { items: [{ id: `${at}:item`, s: page.seen, can: page.ok }], as_of: "10:00" };
      const useStay = stay && holds && holds.includes(`.${stamp}.`) && from === at;
      const ended = page.mode === "ended" ? { ended: "Ended." } : {};
      const head = { at, title: `Page ${at}`, how: useStay ? "stay" : "new", surface: "p1", stamp, weight: [10, 10, 100, 100], drop: [], me, ...ended };
      const btns = page.btn ? [{ id: "btn1", component: "Button", "@checks": [{ condition: { "@path": "can" } }], action: { event: { name: "_press", context: { tap: "act", thing: { "@path": "id" }, seen: { "@path": "s" } } } } }] : [];
      const comps = [{ id: "root", component: "Column", children: [...btns.map((b) => b.id), ...page.nav.map((n) => `nav_${n}`)] }, ...btns, ...page.nav.map((n) => ({ id: `nav_${n}`, component: "NavItem", action: { event: { name: `_go.${n}` } } }))];
      const body = useStay ? { version: "1.0", updateDataModel: { surfaceId: "p1", path: "/", value: model } } : { version: "1.0", createSurface: { surfaceId: "p1", components: comps, dataModel: model } };
      return { text: `${JSON.stringify(head)}\n${JSON.stringify(body)}\n`, snap: { at, me, seen: page.seen, ok: page.ok, btn: page.btn, ended: page.mode === "ended" } };
    },
    handleFetch(tabId, target, init = {}) {
      const started = clock.now;
      if (target === "/receipt") return Promise.resolve(responseOf(200, ""));
      if (target === "/look?mark") {
        if (!server.signedIn) return Promise.resolve(responseOf(401, ""));
        return delayResponse(clock, rng.range(10, 60), init.signal, () => responseOf(200, JSON.stringify({ mark: server.mark })));
      }
      if (target.startsWith("/look?at=")) {
        const query = new URLSearchParams(target.slice(6));
        const at = query.get("at") ?? "/";
        const ahead = query.get("ahead") === "1";
        const firstUnkept = at.startsWith("/u") && !server.visited.has(at);
        if (at.startsWith("/u") && !ahead) server.visited.add(at);
        let status = 200, after = 0;
        if (!server.healthy) {
          if (server.forceLook) ({ status, after } = server.forceLook);
          else if (!server.signedIn) status = 401;
          else {
            const roll = rng.unit();
            if (roll < 0.22) { status = 429; after = rng.pick([0, 1, 2, 10, 30, 60]); }
            else if (roll < 0.30) { status = 503; after = rng.pick([0, 2, 10]); }
            else if (roll < 0.34) { status = 409; after = 1; }
            else if (roll < 0.39) status = 500;
            else if (roll < 0.44) status = 0;
          }
        } else if (!server.signedIn) status = 401;
        const built = server.buildLook(at, server.who, query.get("from"), query.get("holds"), !server.healthy && !ahead && rng.chance(0.3));
        const rec = { t: started, finishedAt: started, delivered: false, at, ahead, toShow: query.has("from"), firstUnkept, status, after, me: server.who, tabId, snap: built.snap };
        server.looks.push(rec);
        return delayResponse(clock, server.healthy ? rng.range(5, 30) : rng.pick([5, 20, 80, 300, 1000]), init.signal, () => {
          rec.finishedAt = clock.now;
          rec.delivered = true;
          if (status === 0) throw new TypeError("offline");
          return responseOf(status, status === 200 ? built.text : "", after);
        });
      }
      if (target === "/press") {
        const body = JSON.parse(init.body || "{}");
        let status = 200, after = 0, text = '{"outcome":"done","words":""}';
        if (!server.healthy) {
          if (server.forcePress) ({ status, after } = server.forcePress);
          else if (!server.signedIn) status = 401;
          else {
            const roll = rng.unit();
            if (roll < 0.20) { status = 429; after = rng.pick([0, 1, 2, 10, 30, 60]); }
            else if (roll < 0.27) { status = 409; after = rng.pick([0, 1, 5, 20]); }
            else if (roll < 0.34) { status = 503; after = rng.pick([0, 1, 5, 60]); }
            else if (roll < 0.40) status = 0;
            else if (roll < 0.44) { status = 200; text = '{"outcome":"refused","words":"Server refused."}'; }
          }
        } else if (!server.signedIn) status = 401;
        const at = String(body.thing ?? "").split(":")[0];
        const page = pages[at];
        const serverOk = Boolean(page && page.mode !== "ended" && page.btn && page.ok && page.seen === body.seen && server.signedIn && (!body.who || body.who === server.who));
        server.presses.push({ t: started, number: body.number, seen: body.seen, at, who: body.who, status, tabId, serverOk });
        return delayResponse(clock, server.healthy ? rng.range(5, 30) : rng.pick([5, 30, 150, 600]), init.signal, () => {
          if (status === 0) throw new TypeError("offline");
          return responseOf(status, status === 200 ? text : "", after);
        });
      }
      return Promise.resolve(responseOf(404, ""));
    },
  };
  return server;
}

function spawnTab(tabId, startAt, clock, rng, server, shared) {
  const { view, listen } = shared.makeView(tabId);
  const events = { answered: new Map(), activeTags: new Map(), notices: [], surfaces: new Map(), surfGen: 0, busy: false, tapped: [], deadWorkers: 0 };
  const winListeners = new Map(), docListeners = new Map(), elements = new Map(), blobs = new Map(), workers = [];
  let currentPath = startAt, hidden = false, online = true, onJui = null, tapSeq = 0, blobSeq = 0, hexSeq = 0, lastNotice = "";
  const hist = [{ at: startAt, state: null }];
  let histIdx = 0;
  const noteNotice = () => {
    const cls = elements.get("notice")?.className, txt = elements.get("notice-text")?.textContent ?? "";
    const key = `${cls}|${txt}`;
    if (key === lastNotice) return;
    lastNotice = key;
    if (cls !== "gone" && txt) events.notices.push({ t: clock.now, txt });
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
      Object.defineProperty(el, "textContent", { get: () => txt, set: (v) => { txt = String(v); if (id === "notice-text") noteNotice(); } });
      Object.defineProperty(el, "className", { get: () => cls, set: (v) => { cls = String(v); } });
      elements.set(id, el);
    }
    return elements.get(id);
  };
  class FakeWorker {
    constructor() {
      this.terminated = false;
      function WorkerGlobalScope() {}
      const workerSelf = Object.create(WorkerGlobalScope.prototype);
      workerSelf.postMessage = (msg) => {
        if (this.terminated) return;
        clock.setTimeout(() => { if (!this.terminated) this.onmessage?.({ data: msg }); }, rng.range(1, 6));
      };
      this.workerSelf = workerSelf;
      const wCtx = vm.createContext({
        Date: { now: clock.dateNow }, setTimeout: clock.setTimeout, clearTimeout: clock.clearTimeout,
        URL, URLSearchParams, TextEncoder, AbortController, Map, Set, Array, Object, Number, String, Boolean, JSON, Math: Object.assign(Object.create(Math), { random: () => rng.unit() }), Promise, RegExp, Error,
        WorkerGlobalScope, self: workerSelf, fetch: (u, init) => server.handleFetch(tabId, u, init),
      });
      vm.runInContext(patchedPagesSource, wCtx, { filename: "pages.js" });
      workers.push(this);
    }
    postMessage(msg) {
      if (this.terminated) return;
      clock.setTimeout(() => { if (!this.terminated) this.workerSelf.onmessage?.({ data: msg }); }, rng.range(1, 6));
    }
    terminate() { this.terminated = true; }
    crash() { if (!this.terminated) { events.deadWorkers++; this.onerror?.(new Error("crash")); } }
  }
  let laterFn = null;
  const ctx = vm.createContext({
    Date: { now: clock.dateNow }, performance: { timeOrigin: 0, now: () => clock.now },
    setTimeout: clock.setTimeout, clearTimeout: clock.clearTimeout, setInterval: clock.setInterval, clearInterval: clock.clearInterval,
    URL: class FakeURL extends URL {
      static createObjectURL(b) { const u = `blob:${tabId}:${++blobSeq}`; blobs.set(u, b.text); return u; }
      static revokeObjectURL(u) { blobs.delete(u); }
    },
    Blob: class FakeBlob { constructor(parts) { this.text = parts.join(""); } },
    URLSearchParams, AbortController, queueMicrotask, Map, Set, Array, Object, Number, String, Boolean, JSON, Math: Object.assign(Object.create(Math), { random: () => rng.unit() }),
    Promise, RegExp, Error, Uint8Array,
    crypto: { getRandomValues(arr) { const v = ++hexSeq + tabId * 100000 + rng.next(); for (let i = 0; i < arr.length; i++) arr[i] = (v >>> ((i % 4) * 8)) & 255; return arr; } },
    navigator: { get onLine() { return online; }, connection: { saveData: false } },
    innerWidth: 400, innerHeight: 800, getComputedStyle: () => ({ fontSize: "16px" }),
    matchMedia: () => ({ matches: false, addEventListener() {} }),
    requestAnimationFrame: (fn) => clock.setTimeout(fn, 16), requestIdleCallback: (fn) => clock.setTimeout(fn, 16),
    OffscreenCanvas: class { getContext() { return { drawImage() {}, getImageData: () => ({ data: [0, 0, 0, 255] }) }; } },
    Worker: FakeWorker, localStorage: view,
    location: { origin: "http://example.invalid", get pathname() { return currentPath.split("?")[0]; }, get search() { const i = currentPath.indexOf("?"); return i < 0 ? "" : currentPath.slice(i); }, reload() {}, assign() {} },
    history: {
      get state() { return hist[histIdx]?.state ?? null; },
      replaceState(st, _t, u) { currentPath = String(u).replace(/^http:\/\/example\.invalid/, ""); hist[histIdx] = { at: currentPath, state: st }; },
      pushState(st, _t, u) { currentPath = String(u).replace(/^http:\/\/example\.invalid/, ""); hist.splice(histIdx + 1); hist.push({ at: currentPath, state: st }); histIdx++; },
      back() { if (histIdx > 0) { histIdx--; currentPath = hist[histIdx].at; clock.setTimeout(() => (winListeners.get("popstate") ?? []).forEach((fn) => fn({})), 1); } },
    },
    document: { get hidden() { return hidden; }, title: "Club", documentElement: { style: { setProperty() {} } }, getElementById: getEl, querySelector: () => ({ content: "/ui/0/" }), elementFromPoint: () => null, addEventListener: (e, fn) => (docListeners.get(e) ?? docListeners.set(e, []).get(e)).push(fn) },
    addEventListener: (e, fn) => (winListeners.get(e) ?? winListeners.set(e, []).get(e)).push(fn),
    fetch: (u, init) => server.handleFetch(tabId, u, init),
    bringLater: () => laterFn(),
    startJui: async (_el, cfg) => {
      onJui = cfg.onMessage;
      return {
        protocol: {
          postMessage(msg) {
            if (msg.type !== "stream") return;
            const lines = (blobs.get(msg.url) ?? "").split("\n").filter(Boolean);
            for (const line of lines) {
              const parsed = JSON.parse(line);
              if (parsed.createSurface) events.surfaces.set(parsed.createSurface.surfaceId, { at: currentPath, gen: ++events.surfGen });
              if (parsed.deleteSurface) events.surfaces.delete(parsed.deleteSurface.surfaceId);
              if (parsed.juiAnswered) events.answered.set(parsed.juiAnswered.press, (events.answered.get(parsed.juiAnswered.press) ?? 0) + 1);
            }
            clock.setTimeout(() => { onJui(null, { type: "streamed", tag: msg.tag, failures: 0 }); onJui(null, { type: "a11y" }); }, 1);
          },
        },
      };
    },
  });
  const notesCode = notesSource.replace(/export function /g, "function ");
  const pressCode = pressSource.replace("export function makePressLine", "function makePressLine")
    .replace("return { add, resume, dropChecks, hasOn, holds: (n) => waited.has(n) };", "globalThis.dbgPress = () => ({ qLen: q.length, active: Boolean(active) }); return { add, resume, dropChecks, hasOn, holds: (n) => waited.has(n) };");
  const laterCode = laterSource.replace('const pagesUrl = typeof import.meta?.url === "string" ? new URL("./pages.js", import.meta.url) : null;', 'const pagesUrl = "/app/0/pages.js";').replace("export function open(", "function open(");
  laterFn = () => vm.runInContext(`(() => {\n${laterCode}\nreturn { open };\n})()`, ctx, { filename: "later.js" });
  const clubCode = clubSource
    .replace('import { makeNotes, makeRate } from "./notes.js";', `const { makeNotes, makeRate } = (() => {\n${notesCode}\nreturn { makeNotes, makeRate };\n})();`)
    .replace('import { makePressLine } from "./press.js";', `const { makePressLine } = (() => {\n${pressCode}\nreturn { makePressLine };\n})();`)
    .replace('import("./later.js")', "Promise.resolve(bringLater())")
    .replace("import(`${base}js/main.js`)", "Promise.resolve({ startJui: globalThis.startJui })")
    .replace("ready = start();", "globalThis.dbg = () => ({ pages, goal, busy, notes, press: globalThis.dbgPress?.(), topAt: pages.at(-1)?.at, topOld: pages.at(-1)?.old, asking: Boolean(asking) }); ready = start();");
  listen((ev) => (winListeners.get("storage") ?? []).forEach((fn) => fn(ev)));
  vm.runInContext(clubCode, ctx, { filename: "club.js" });
  const send = (action) => onJui?.(null, { type: "action", json: JSON.stringify({ action }) });
  return {
    tabId, events, workers, dbg: () => ctx.dbg?.(),
    crashWorker() { workers.at(-1)?.crash(); },
    setHidden(value) { if (hidden !== value) { hidden = value; (docListeners.get("visibilitychange") ?? []).forEach((fn) => fn({})); } },
    setOnline(value) { online = value; if (value) (winListeners.get("online") ?? []).forEach((fn) => fn({})); },
    tapGo(at) { const tag = `0123456789abcdef-${++tapSeq}`; events.activeTags.set(tag, { name: `_go.${at}`, at }); send({ name: `_go.${at}`, metadata: { extensions: { org_simplesoftware_jui_press: tag } } }); },
    tapBack() { const tag = `0123456789abcdef-${++tapSeq}`; events.activeTags.set(tag, { name: "_back", at: currentPath }); send({ name: "_back", metadata: { extensions: { org_simplesoftware_jui_press: tag } } }); },
    tapPress() {
      const top = ctx.dbg?.()?.pages?.at(-1);
      if (!top) return;
      const tag = `0123456789abcdef-${++tapSeq}`;
      const num = "0123456789abcdef" + tapSeq.toString(16).padStart(16, "0");
      let seen = server.pages[top.at]?.seen ?? "1";
      for (const line of top.lines ?? []) {
        const msg = JSON.parse(line);
        const model = msg.createSurface?.dataModel ?? msg.updateDataModel?.value;
        if (model?.items?.[0]?.s) seen = model.items[0].s;
      }
      events.activeTags.set(tag, { name: "_press", at: top.at, surface: top.surface, gen: events.surfaces.get(top.surface)?.gen });
      events.tapped.push({ t: clock.now, number: num, staleAtTap: Boolean(top.stale) });
      send({ name: "_press", sourceComponentId: "btn1", surfaceId: top.surface, context: { tap: "act", thing: `${top.at}:item`, seen, named: true, kind: "Act" }, metadata: { extensions: { org_simplesoftware_jui_press: tag } } });
    },
    close() { for (const w of workers) w.terminate(); },
  };
}

const clampedWait = (after) => Math.min(Math.max(after * 1000, 1000), 60000);

function trulyFailed(server, t) {
  const told = server.looks.filter((l) => l.toShow && l.delivered && l.finishedAt <= t && [200, 500, 0].includes(l.status));
  return told.length > 0 && told.reduce((a, b) => (b.finishedAt >= a.finishedAt ? b : a)).status !== 200;
}

async function runSeed(seed) {
  const scenario = ["sleep_check", "two_tab_reload", "calm_only", "heavy_press", "hidden_renew"][seed % 5] ?? "mixed";
  const rng = makeRng(seed);
  const clock = makeClock();
  const server = makeServer(clock, rng);
  const shared = makeSharedStorage();
  const tabs = [];
  server.healthy = true;
  const tab1 = spawnTab(1, "/a", clock, rng, server, shared);
  tabs.push(tab1);
  await clock.advance(1000);
  if (rng.chance(0.8)) { tab1.tapGo("/b"); await clock.advance(1000); tab1.tapGo("/c"); await clock.advance(1000); tab1.tapGo("/a"); await clock.advance(1000); }
  server.healthy = false;
  if (scenario === "hidden_renew") {
    tab1.tapGo("/b"); await clock.advance(1000); tab1.tapGo("/c"); await clock.advance(1000); await clock.advance(360000);
    server.healthy = true; tab1.tapGo("/a"); await clock.advance(50);
    tab1.setHidden(true); await clock.advance(rng.range(1000, 19000)); tab1.setHidden(false); await clock.advance(120000);
  } else if (scenario === "two_tab_reload") {
    server.change("/b", "seen"); server.forceLook = { status: 429, after: 30 };
    tab1.tapGo("/b"); await clock.advance(50); tab1.tapPress(); await clock.advance(50);
    server.change("/b", "ok"); server.healthy = true; server.forceLook = null;
    const tab2 = spawnTab(2, "/c", clock, rng, server, shared); tabs.push(tab2); await clock.advance(2000);
  } else if (scenario === "calm_only") {
    for (let i = 0; i < 35; i++) {
      const roll = rng.unit();
      if (roll < 0.45) tab1.tapPress();
      else if (roll < 0.75) tab1.tapGo(rng.pick(["/a", "/b", "/c", "/u1", "/u2"]));
      else if (roll < 0.85) tab1.setHidden(rng.chance(0.5));
      else server.forceLook = rng.pick([{ status: 429, after: rng.pick([1, 5, 10]) }, { status: 503, after: 2 }, { status: 409, after: 1 }]);
      server.forcePress = rng.pick([{ status: 429, after: 2 }, { status: 409, after: 1 }, { status: 503, after: 2 }, null]);
      await clock.advance(rng.range(10, 700));
    }
    for (const notice of tab1.events.notices) {
      assert.ok(!/could not be shown/.test(notice.txt) && (!/Connecting again/.test(notice.txt) || trulyFailed(server, notice.t)), `seed=${seed} calm notice=${notice.txt}`);
    }
  } else {
    const steps = scenario === "heavy_press" ? 40 : 30;
    for (let i = 0; i < steps; i++) {
      const roll = rng.unit();
      if (roll < 0.28) tab1.tapPress();
      else if (roll < 0.48) tab1.tapGo(rng.pick(["/a", "/b", "/c", "/u1", "/u2"]));
      else if (roll < 0.55) tab1.tapBack();
      else if (roll < 0.63) server.change(rng.pick(["/a", "/b", "/c"]), rng.pick(["seen", "ok", "btn", "stamp", "ended"]));
      else if (roll < 0.70) tab1.setHidden(rng.chance(0.5));
      else if (roll < 0.74) tab1.setOnline(rng.chance(0.5));
      else if (roll < 0.78) server.signedIn = rng.chance(0.8);
      else if (roll < 0.81 && tabs.length < 2) { const tab2 = spawnTab(2, rng.pick(["/a", "/b"]), clock, rng, server, shared); tabs.push(tab2); }
      else if (roll < 0.85) clock.jump(rng.range(1000, 150000));
      const res = await clock.advance(rng.range(5, 3500));
      assert.equal(res.spin, false, `seed=${seed} spin`);
    }
  }
  server.healthy = true; server.forceLook = null; server.forcePress = null; server.signedIn = true;
  for (const tab of tabs) { tab.setHidden(false); tab.setOnline(true); }
  assert.equal((await clock.advance(70000)).spin, false, `seed=${seed} recovery1 spin`);
  assert.equal((await clock.advance(900000)).spin, false, `seed=${seed} recovery2 spin`);

  for (const press of server.presses) {
    if (press.status !== 200) continue;
    const tap = tabs.flatMap((t) => t.events.tapped).find((x) => x.number === press.number);
    if (!tap || (!tap.staleAtTap && press.t - tap.t <= 60000)) continue;
    const freshOk = server.looks.some((l) => l.delivered && l.status === 200 && l.at === press.at && l.me === press.who && !l.snap.ended && l.snap.btn && l.snap.ok && l.snap.seen === press.seen && l.t >= press.t - 60000 && l.finishedAt <= press.t);
    const wasUnsure = server.presses.some((q) => q.number === press.number && q.t < press.t && q.status === 0);
    assert.ok(freshOk || press.serverOk || (wasUnsure && !tap.staleAtTap && press.t - tap.t <= 120000), `seed=${seed} INV1 ${press.number}`);
  }
  const seenPress = new Map();
  for (const press of server.presses) {
    const prev = seenPress.get(press.number);
    if (prev && prev.tabId === press.tabId) assert.ok([0, 401, 409, 429, 503].includes(prev.status), `seed=${seed} INV2_DOUBLE`);
    seenPress.set(press.number, press);
  }
  for (const tab of tabs) {
    const nonAhead = server.looks.filter((l) => l.tabId === tab.tabId && !l.ahead && !l.firstUnkept);
    for (let i = 0, j = 0; i < nonAhead.length; i++) {
      while (nonAhead[i].t - nonAhead[j].t >= 60000) j++;
      assert.ok(i - j + 1 <= 30, `seed=${seed} INV4_RATE ${i - j + 1}`);
    }
    let named = 0, aheadNamed = 0, guessed = 0, aheadGuessed = 0; // The server counts looks ahead apart.
    const timeline = server.looks.filter((l) => l.tabId === tab.tabId).flatMap((l) => [...(l.delivered ? [{ end: true, t: l.finishedAt, l }] : []), { end: false, t: l.t, l }]).sort((a, b) => a.t - b.t || (a.end ? -1 : 1));
    for (const ev of timeline) {
      const { l } = ev;
      if (!ev.end) {
        const lookUntil = Math.max(named, l.ahead ? Math.max(aheadGuessed, aheadNamed) : guessed);
        assert.ok(l.t + 8 >= lookUntil, `seed=${seed} INV4_429 early=${lookUntil - l.t}`);
      } else if (l.after > 0 && l.ahead) aheadNamed = Math.max(aheadNamed, l.finishedAt + clampedWait(l.after));
      else if (l.after > 0) named = Math.max(named, l.finishedAt + clampedWait(l.after));
      else if (l.status === 429) { aheadGuessed = l.finishedAt + 10000; if (!l.ahead) guessed = aheadGuessed; }
      else if (l.status === 200 && l.toShow) aheadGuessed = 0;
    }
  }
  const dbg = tab1.dbg();
  if (!dbg?.notes?.over && !dbg?.notes?.cannot) {
    assert.equal(dbg.press.qLen, 0, `seed=${seed} INV2_STUCK_QUEUE`);
    assert.equal(dbg.press.active, false, `seed=${seed} INV2_ACTIVE`);
    assert.ok(!dbg.topOld, `seed=${seed} INV5_STUCK_OLD`);
    assert.equal(dbg.busy, 0, `seed=${seed} INV6_BUSY`);
    for (const [tag, info] of tab1.events.activeTags) {
      const count = tab1.events.answered.get(tag) ?? 0;
      if (info.name.startsWith("_go.")) assert.equal(count, 1, `seed=${seed} INV6_GO ${tag} count=${count}`);
      else if (info.name === "_press" && tab1.events.surfaces.get(info.surface)?.gen === info.gen && dbg.topAt === info.at) {
        assert.equal(count, 1, `seed=${seed} INV6_PRESS ${tag} count=${count}`);
      }
    }
  }
  for (const [key, val] of shared.data) if (key.startsWith("was.") && !dbg?.notes?.over) assert.equal(JSON.parse(val).q, undefined, `seed=${seed} INV2_LEFTOVER_Q`);
  for (const tab of tabs) tab.close();
}

async function theLastTapWins() {
  const rng = makeRng(7), clock = makeClock(), server = makeServer(clock, rng), shared = makeSharedStorage();
  server.healthy = true;
  const tab = spawnTab(1, "/a", clock, rng, server, shared);
  await clock.advance(1000);
  for (const at of ["/b", "/c", "/a"]) { tab.tapGo(at); await clock.advance(1000); }
  for (let early = 40; early >= -4; early--) {
    tab.tapGo("/b"); await clock.advance(30000);
    const began = clock.now;
    for (let i = 0; i < 12; i++) { tab.tapGo("/b"); await clock.advance(60); }
    await clock.advance(3000 - early - (clock.now - began));
    const other = tab.dbg().pages.at(-2)?.at === "/c" ? "/a" : "/c";
    tab.tapGo(other); await clock.advance(2500);
    const { topAt, goal, asking } = tab.dbg();
    assert.deepEqual([topAt, goal.at, asking], [other, other, false], `twelve taps on the shown page, then another page ${early} ms before the next request may go`);
  }
  tab.close();
}

async function aPressIsAnsweredThoughTheReaderMovesOn() {
  for (const status of [500, 200]) {
    const rng = makeRng(7), clock = makeClock(), server = makeServer(clock, rng), shared = makeSharedStorage();
    server.healthy = true;
    const tab = spawnTab(1, "/a", clock, rng, server, shared);
    await clock.advance(1000);
    server.healthy = false; server.forcePress = { status: 200, after: 0 }; server.forceLook = { status, after: 0 };
    const count = server.looks.length;
    tab.tapPress();
    const tag = [...tab.events.activeTags.keys()].at(-1);
    for (let i = 0; i < 3000 && server.looks.length < count + 2; i++) await clock.advance(1);
    const refresh = server.looks.at(-1);
    assert.deepEqual([server.looks.length, refresh.at, refresh.delivered], [count + 2, "/a", false], "a server of before answers the look that went with the press too early: the refresh after it is under way");
    tab.tapGo("/u1"); await clock.advance(3000);
    assert.equal(refresh.delivered, false, "the tap gives up the refresh");
    assert.equal(tab.dbg().topAt, status === 200 ? "/u1" : "/a", `the page shown after an answer ${status}`);
    if (status === 200) { tab.tapBack(); await clock.advance(500); assert.equal(tab.dbg().topAt, "/a", "back on the page of the press"); }
    assert.equal(tab.events.answered.get(tag), 1, `the press is answered once, the next page answered ${status}`);
    tab.close();
  }
}

async function aPressAnsweredElsewhereIsAnsweredOnTheWayBack() {
  for (const status of [200, 400]) {
    const rng = makeRng(7), clock = makeClock(), server = makeServer(clock, rng), shared = makeSharedStorage();
    server.healthy = true;
    const tab = spawnTab(1, "/a", clock, rng, server, shared);
    await clock.advance(1000);
    server.healthy = false; server.forcePress = { status: 429, after: 5 }; server.forceLook = { status: 200, after: 0 };
    tab.tapPress();
    const tag = [...tab.events.activeTags.keys()].at(-1), pressedOn = tab.dbg().pages.at(-1).surface;
    await clock.advance(700); tab.tapGo("/u1"); await clock.advance(2000);
    server.forcePress = { status, after: 0 }; await clock.advance(8000);
    assert.deepEqual([tab.dbg().topAt, server.presses.map((p) => p.status)], ["/u1", [429, status]], "the press is over while another page is shown");
    tab.tapBack(); await clock.advance(300);
    const isAnew = tab.dbg().pages.at(-1).surface !== pressedOn;
    assert.deepEqual([tab.dbg().topAt, isAnew, tab.events.answered.get(tag) ?? 0], ["/a", status === 200, status === 200 ? 0 : 1],
      `back after status ${status}: a press that was done brings the page anew, another one is answered once on the page that waited`);
    tab.close();
  }
}

await theLastTapWins();
await aPressIsAnsweredThoughTheReaderMovesOn();
await aPressAnsweredElsewhereIsAnsweredOnTheWayBack();
for (let seed = 1; seed <= 200; seed++) await runSeed(seed);
console.log("club_js_calm_test: all 200 seeds passed");
