import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import vm from "node:vm";

import { deferred, loadLaterIn, lookResponse, makeHarness, makePressAction, okResponse, patchPagesSource, startPagesWorker, TEST_NOW, withTestTime } from "./club_js_press_test.mjs";

const ME = "aaaaaaaaaaaaaaaa";
const OTHER = "bbbbbbbbbbbbbbbb";
const LAYOUT = "wide=412&line=37&ground=0&charts=1";
const ORIGIN = 1800000000000;
const RAW = (index) => `0123456789abcdef-${index}`;
const NUMBER = (index) => `0123456789abcdef${String(index).padStart(16, "0")}`;
const PAGES_SRC = fs.readFileSync(path.resolve(process.cwd(), "apps/club/clubd/page/pages.js"), "utf8");
const LATER_SRC = fs.readFileSync(path.resolve(process.cwd(), "apps/club/clubd/page/later.js"), "utf8");
const CLUB_SRC = fs.readFileSync(path.resolve(process.cwd(), "apps/club/clubd/page/club.js"), "utf8");
const PRESS_SRC = fs.readFileSync(path.resolve(process.cwd(), "apps/club/clubd/page/press.js"), "utf8");
const NOTES_SRC = fs.readFileSync(path.resolve(process.cwd(), "apps/club/clubd/page/notes.js"), "utf8");
const HTML_SRC = fs.readFileSync(path.resolve(process.cwd(), "apps/club/clubd/page/club.html"), "utf8");

function navComponents(addresses) {
  return addresses.map((at, index) => ({
    id: `_go__${index}`, component: "NavItem", route: at, label: at, action: { event: { name: `_go.${at}` } },
  }));
}

async function lookBody(at, surface, stamp, clock = "12:00", extra = {}) {
  return lookResponse(at, surface, stamp, clock, { me: ME, ...extra }).text();
}

const NO_PAGE = (at, s = "p1") => lookResponse(at, s, "2222222222222222", "12:01", {
  me: ME, components: [{ id: "n", name: "no_page", text: "There is no such page for you." }],
});

const tick = async (n = 8) => { for (let i = 0; i < n; i++) await new Promise((r) => setImmediate(r)); };

const JUI_LIMITS = [512, 2047, 32768, 81920];
const utf8Len = (s) => Buffer.byteLength(s, "utf8");
const round4 = (n) => Math.ceil(n / 4) * 4;
const juiEncoder = (v) => {
  let values = 0, bytes = 0;
  const walk = (x) => {
    values++;
    if (typeof x === "string") { bytes += 8 + round4(utf8Len(x)); return; }
    if (!x || typeof x !== "object") return;
    if (Array.isArray(x)) { for (const one of x) walk(one); return; }
    for (const [k, one] of Object.entries(x)) { bytes += 8 + round4(utf8Len(k)); walk(one); }
  };
  walk(v);
  return { values, bytes };
};
const juiKeptPart = (part) => {
  let kept = 4;
  for (const [k, v] of Object.entries(part)) {
    if (k === "id" || k === "component" || k === "@catalogId") continue;
    if (k === "@accessibility" && v && typeof v === "object") {
      kept += 16;
      for (const [ak, av] of Object.entries(v)) {
        const b = typeof av === "string" ? Math.max(utf8Len(av), 9) : av && typeof av === "object" ? utf8Len(JSON.stringify(av)) : 0;
        kept += (av && typeof av === "object" ? utf8Len(ak) + b : 16 + utf8Len(ak) + b);
      }
    } else if (k === "children" && v && typeof v === "object" && !Array.isArray(v) && typeof v.path === "string") {
      kept += 9 + utf8Len(v.path);
    } else if ((k === "child" && typeof v === "string") || (k === "children" && (typeof v === "string" || Array.isArray(v)))) {
      kept += 13 + 4 * (Array.isArray(v) ? v.length : 1);
    } else if (v && typeof v === "object") {
      kept += utf8Len(JSON.stringify(v));
    } else {
      const b = typeof v === "string" ? Math.max(utf8Len(v), 8) : typeof v === "number" ? 8 : 0;
      kept += 16 + b;
    }
  }
  return 8 + round4(kept);
};
const juiApplyPtr = (root, p, v) => {
  if (!p || p === "/") return v;
  const ks = p.slice(1).split("/").map((k) => k.replace(/~1/g, "/").replace(/~0/g, "~"));
  const out = root && typeof root === "object" ? structuredClone(root) : {};
  let cur = out;
  for (let i = 0; i < ks.length - 1; i++) {
    const k = ks[i];
    if (!cur[k] || typeof cur[k] !== "object") cur[k] = {};
    cur = cur[k];
  }
  cur[ks.at(-1)] = v;
  return out;
};
let activeJuis = [];
function makeFakeJui() {
  const active = new Map(), faults = [];
  const totals = () => {
    const sum = [0, 0, 0, 0];
    for (const s of active.values()) {
      const comps = [...s.comps.values()];
      sum[0] += comps.length;
      const d = s.hasModel ? juiEncoder(s.model) : { values: 0, bytes: 0 };
      sum[1] += d.values;
      sum[2] += d.bytes;
      for (const c of comps) sum[3] += juiKeptPart(c);
    }
    return sum;
  };
  const checkLimits = (where) => {
    const sum = totals();
    const names = ["components", "values", "bytes", "kept"];
    for (let i = 0; i < 4; i++) {
      if (sum[i] > JUI_LIMITS[i]) {
        faults.push(`LIMIT_ERROR (${where}): ${names[i]} ${sum[i]} > ${JUI_LIMITS[i]}`);
        return true;
      }
    }
    return false;
  };
  const feed = (raw) => {
    const msg = JSON.parse(raw);
    if (msg.createSurface) {
      const cs = msg.createSurface, id = cs.surfaceId;
      if (active.has(id)) { faults.push(`INTEGRITY_ERROR: Surface is already active: ${id}`); return true; }
      const comps = new Map();
      for (const c of cs.components ?? []) comps.set(c.id, c);
      const hasModel = Object.hasOwn(cs, "dataModel");
      active.set(id, { comps, model: hasModel ? cs.dataModel : null, hasModel });
      return checkLimits(`createSurface ${id}`);
    }
    if (msg.updateDataModel) {
      const u = msg.updateDataModel, s = active.get(u.surfaceId);
      if (!s) { faults.push(`INTEGRITY_ERROR: updateDataModel for unknown surface: ${u.surfaceId}`); return true; }
      s.model = juiApplyPtr(s.model, u.path, u.value);
      s.hasModel = true;
      return checkLimits(`updateDataModel ${u.surfaceId}`);
    }
    if (msg.updateComponents) {
      const u = msg.updateComponents, s = active.get(u.surfaceId);
      if (!s) { faults.push(`INTEGRITY_ERROR: updateComponents for unknown surface: ${u.surfaceId}`); return true; }
      for (const c of u.components ?? []) s.comps.set(c.id, c);
      return checkLimits(`updateComponents ${u.surfaceId}`);
    }
    if (msg.deleteSurface) {
      const id = msg.deleteSurface.surfaceId;
      if (!active.has(id)) { faults.push(`INTEGRITY_ERROR: deleteSurface for unknown surface: ${id}`); return true; }
      active.delete(id);
    }
    return false;
  };
  const jui = { active, faults, totals, feed };
  activeJuis.push(jui);
  return jui;
}

function freeLook(url, extra = {}) {
  const asked = new URLSearchParams(url.slice(6)), at = asked.get("at");
  const holds = (asked.get("holds") ?? "").split(",").filter(Boolean).map((one) => one.split(".")[0]);
  let free = 1; while (holds.includes(`p${free}`)) free++;
  return lookResponse(at, `p${free}`, "1111111111111111", "12:00", { me: ME, drop: holds, ...extra });
}

function makeFakeWorkerClass(fetchFn, nowFn, controls = { workers: [] }) {
  return class FakeWorker {
    constructor(url, options) {
      assert.equal(options?.type, "module");
      this.url = url;
      this.terminated = false;
      this.posted = [];
      this.events = [];
      this.replies = new Map();
      const selfObj = {
        postMessage: (msg) => {
          if (this.terminated) return;
          if (msg?.event) this.events.push(msg);
          if (msg?.id !== undefined) this.replies.set(msg.id, msg.result);
          queueMicrotask(() => !this.terminated && this.onmessage?.({ data: msg }));
        },
      };
      this.self = selfObj;
      startPagesWorker(selfObj, {
        fetch: fetchFn,
        Date: { now: nowFn ?? (() => TEST_NOW) },
        ...(controls.setTimeoutFn ? { setTimeout: controls.setTimeoutFn } : {}),
        ...(controls.clearTimeoutFn ? { clearTimeout: controls.clearTimeoutFn } : {}),
        ...controls.workerGlobals?.(this),
      });
      controls.workers.push(this);
      this.crash = () => {
        if (this.terminated) return;
        this.terminated = true;
        this.onerror?.(new Error("worker died"));
      };
    }
    postMessage(msg) {
      if (this.terminated) throw new Error("terminated");
      this.isStopped ||= JSON.stringify(msg) === '{"cmd":"setState","args":{"stopped":true}}';
      this.posted.push(msg);
      if (controls.intercept?.(msg, this)) return;
      this.self.onmessage?.({ data: msg });
    }
    terminate() { this.terminated = true; }
  };
}

function makeDirectWorker(fetchFn, nowFn = () => 1000, controls = { workers: [] }) {
  const WorkerClass = makeFakeWorkerClass(fetchFn, nowFn, controls);
  const w = new WorkerClass("/app/000000000000/pages.js", { type: "module" });
  let next = 1;
  w.ask = (cmd, args) => new Promise((resolve) => {
    const id = next++;
    const orig = w.onmessage;
    w.onmessage = ({ data: msg }) => {
      orig?.({ data: msg });
      if (msg?.id === id) { w.onmessage = orig; resolve(msg.result); }
    };
    w.postMessage({ id, cmd, args });
  });
  w.postMessage = w.postMessage.bind(w);
  if (!controls.noMark) w.postMessage({ cmd: "setState", args: { activeMark: "1" } });
  return w;
}

class Canvas {
  getContext() { return { drawImage() {}, getImageData: () => ({ data: [16, 17, 19, 255] }) }; }
}

function makeColourCanvas() {
  return class ColourCanvas {
    getContext() {
      let sign = "";
      return {
        drawImage() {}, clearRect() {}, fillText(t) { sign = t; },
        measureText: () => ({ width: 20 }),
        getImageData: (x, y, w, h) => {
          const red = sign !== "A" ? 255 : 0;
          return { data: Uint8ClampedArray.from({ length: w * h * 4 }, (_, i) => [red, 0, 0, 255][i % 4]) };
        },
      };
    }
  };
}

function makeStorage() {
  const data = new Map();
  return {
    data,
    get length() { return data.size; },
    key(i) { return [...data.keys()][i]; },
    getItem(k) { return data.get(k) ?? null; },
    setItem(k, v) { data.set(k, String(v)); },
    removeItem(k) { data.delete(k); },
  };
}

async function drawFirst(page) {
  page.elements.get("stage").querySelector = (q) => (q === "[data-id]" ? {} : null);
  page.send({ type: "a11y" });
  await page.flush();
}

function makeFakeClockTimers(start = 1000) {
  let now = start, nextTimer = 1;
  const timers = [];
  return {
    nowFn: () => now,
    advance(ms) {
      now += ms;
      for (const t of timers.filter((one) => !one.cleared && !one.fired && one.at <= now)) {
        t.fired = true; t.cb();
      }
    },
    setTimeoutFn: (cb, ms) => { const id = nextTimer++; timers.push({ id, cb, ms, at: now + (ms ?? 0) }); return id; },
    clearTimeoutFn: (id) => { const found = timers.find((t) => t.id === id); if (found) found.cleared = true; },
  };
}

function openWithWorker(fetchFn, extra = {}) {
  const controls = extra.controls ?? { workers: [] };
  const WorkerClass = extra.Worker ?? makeFakeWorkerClass(fetchFn, extra.nowFn ?? (() => 1000), controls);
  const jui = extra.jui ?? makeFakeJui();
  const page = makeHarness(undefined, {
    withLater: true, Worker: WorkerClass, OffscreenCanvas: Canvas, pagesUrl: "/app/000000000000/pages.js",
    localStorage: makeStorage(), fetch: fetchFn, onFeed: (line) => jui.feed(line), ...extra,
  });
  page.jui = jui;
  if (extra.marks) { page.marks.push(...extra.marks); if (extra.marks.length) page.every[0].callback(); }
  else if (!extra.noMark) { page.marks.push(1); page.every[0].callback(); }
  return { page, controls, jui };
}

async function workerStartsAfterFirstPictureAndReceiptStaysMain() {
  assert.ok(!HTML_SRC.includes("pages.js"), "no modulepreload for pages.js in club.html");
  assert.ok(!CLUB_SRC.includes("pages.js"), "no pages.js reference in club.js");
  assert.ok(!LATER_SRC.includes('import("./pages.js")'), "no dynamic import of pages.js in later.js");
  assert.ok(!PAGES_SRC.includes("export "), "pages.js has no exports");

  const controls = { workers: [] }, fetches = [], winListeners = new Map();
  let hold = null;
  const WorkerClass = makeFakeWorkerClass(async (target) => {
    if (hold) await hold.promise;
    const at = new URLSearchParams(String(target).slice(6)).get("at");
    return { ...lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME }), headers: { get: (k) => (k === "request-number" ? "202" : "text/plain") } };
  }, () => 1000, controls);
  const jui = makeFakeJui();
  const page = makeHarness(undefined, {
    withLater: true, Worker: WorkerClass, OffscreenCanvas: Canvas, pagesUrl: "/app/000000000000/pages.js",
    localStorage: makeStorage(), performance: { timeOrigin: ORIGIN, now: () => 100 },
    addEventListener: (name, fn) => winListeners.set(name, fn),
    onFeed: (line) => jui.feed(line),
    fetch: async (target, init) => {
      fetches.push({ target: String(target), keepalive: init?.keepalive });
      if (target === "/receipt") return okResponse(200, "{}");
      const at = new URLSearchParams(String(target).slice(6)).get("at");
      return { ...lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME }), headers: { get: (k) => (k === "request-number" ? "101" : "text/plain") } };
    },
  });
  page.marks.push(1); page.every[0].callback();
  await page.flush();
  assert.equal(controls.workers.length, 0, "worker must not start before first picture");
  assert.equal(fetches.length, 1, "first look goes straight out from club.js");
  await drawFirst(page);
  assert.equal(controls.workers.length, 1, "worker starts after first picture");
  page.send({ type: "felt", input: 1, down: 1, up: 1, reacted: 1, drawn: 1 });
  hold = deferred();
  page.sendAction({ name: "_go./nights", context: {}, metadata: { extensions: { org_simplesoftware_jui_press: RAW(2) } } });
  await page.flush(3);
  page.hide(true);
  await page.flush();
  assert.ok(fetches.some((f) => f.target === "/receipt" && f.keepalive === true), "visibilitychange receipt stays main");
  assert.ok(controls.workers[0].posted.every((m) => m.args?.target !== "/receipt"), "receipt never goes through worker");
  hold.resolve();
  fetches.length = 0;
  page.hide(false);
  await page.flush(4);
  hold = deferred();
  page.sendAction({ name: "_go./shifts", context: {}, metadata: { extensions: { org_simplesoftware_jui_press: RAW(3) } } });
  await page.flush(3);
  winListeners.get("pagehide")?.();
  await page.flush();
  hold.resolve();
  assert.ok(fetches.some((f) => f.target === "/receipt" && f.keepalive === true), "pagehide receipt stays main");
}

const fireRenew = (page, delay = 600) => page.timers.filter((t) => !t.cleared && t.delay === delay).at(-1).callback();

async function aKeptPageTapMakesNoRequestBeforeThePicture() {
  const clock = { now: 1000 };
  const server = { looks: [], waits: null, components: navComponents(["/nights"]) };
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    server.looks.push(url);
    if (server.waits) await server.waits.promise;
    const at = new URLSearchParams(url.slice(6)).get("at");
    return lookResponse(at, at === "/nights" ? "p2" : "p1", "1111111111111111", "12:00", { me: ME, components: server.components });
  }, { Date: { now: () => clock.now }, nowFn: () => clock.now });
  await page.flush();
  await drawFirst(page);
  assert.ok(server.looks.some((url) => url.startsWith("/look?at=/nights&") && url.includes("&ahead=1")));

  server.looks.length = 0;
  page.events.length = 0;
  server.waits = deferred();
  clock.now += 6000;
  page.sendAction({ name: "_go./nights", context: {}, metadata: { extensions: { org_simplesoftware_jui_press: RAW(5) } } });
  await page.flush();
  const lines = page.parsedLines();
  assert.ok(lines.some((line) => line.createSurface?.surfaceId === "p2"), "kept page drawn while revalidation waits");
  assert.ok(lines.some((line) => line.juiAnswered?.press === RAW(5)), "juiAnswered sent with kept page");
  assert.equal(server.looks.length, 0, "no renewal before 600 ms");
  fireRenew(page);
  await page.flush();
  assert.equal(server.looks.length, 1, "revalidation starts after 600 ms");
  assert.ok(server.looks[0].includes("&from=/nights&holds=p2.1111111111111111."), "kept renewal sends from and holds");
  server.waits.resolve();
  await page.flush();
}

async function inPlaceRefreshDoesNotJumpOrRecreate() {
  const server = { waits: null, stay: null };
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    if (server.waits) await server.waits.promise;
    if (server.stay) return server.stay;
    const at = new URLSearchParams(url.slice(6)).get("at");
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/nights"]) });
  });
  await page.flush();
  await drawFirst(page);
  server.waits = deferred();
  const updated = JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: "p1", path: "/_/as_of", value: "As of 12:05" } });
  const head = JSON.stringify({ at: "/posts", title: "Article", how: "stay", surface: "p1", stamp: "2222222222222222", weight: [30, 4864, 35, 0], drop: [], me: ME });
  server.stay = okResponse(200, `${head}\n${updated}\n`);
  page.sendAction({ name: "_again", context: {} });
  await page.flush();
  const before = page.parsedLines().filter((line) => line.createSurface).length;
  server.waits.resolve();
  await page.flush();
  const after = page.parsedLines();
  assert.equal(after.filter((line) => line.createSurface).length, before, "no surface recreated on stay");
  assert.ok(after.some((line) => line.updateDataModel?.value === "As of 12:05"), "updated in place");
}

async function staleBannerShowsMinutesClearsAndChecksPress() {
  const clock = { now: 1000000 };
  const server = { waits: null, presses: [], seen: "1", asOf: "12:00" };
  const pressBtn = () => ({ id: "btn", component: "Button", action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: server.seen } } } });
  const { page } = openWithWorker(async (target, init) => {
    if (String(target).endsWith("/js/signs.js")) return okResponse(404, "");
    if (target === "/press") { server.presses.push(JSON.parse(init.body)); return okResponse(200, '{"outcome":"done","words":"Done."}'); }
    if (server.waits) await server.waits.promise;
    const at = new URLSearchParams(String(target).slice(6)).get("at");
    return lookResponse(at, "p1", "1111111111111111", server.asOf, { me: ME, components: [pressBtn(), ...navComponents(["/nights", "/shifts"])] });
  }, { Date: { now: () => clock.now }, nowFn: () => clock.now });
  await page.flush();
  await drawFirst(page);
  clock.now += 720000;
  server.waits = deferred();
  server.asOf = "12:07";
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush();
  assert.equal(page.elements.get("notice-text").textContent, "From 12 minutes ago. Updating.");

  page.sendAction({ ...makePressAction(RAW(2)), sourceComponentId: "btn" });
  await page.flush();
  assert.equal(server.presses.length, 0, "press waits for confirmation");
  assert.ok(!page.elements.get("notice-text").textContent.includes("Wait a moment"));

  server.waits.resolve();
  await page.flush();
  assert.equal(page.elements.get("notice-text").textContent, "", "stale banner cleared on whole new page");
  assert.equal(server.presses.length, 1, "queued press sent once confirmed with same seen even when as_of changed");

  server.waits = null;
  page.sendAction({ name: "_go./other", context: {} });
  await page.flush();
  page.sendAction({ name: "_go./third", context: {} });
  await page.flush();
  clock.now += 2000;
  server.waits = deferred();
  server.seen = "2";
  page.events.length = 0;
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush();
  page.sendAction({ ...makePressAction(RAW(3)), sourceComponentId: "btn" });
  await page.flush();
  assert.equal(server.presses.length, 1, "press waits while cached /nights updates");
  server.waits.resolve();
  await page.flush();
  assert.equal(server.presses.length, 1, "press refused when seen changed on server");
  assert.ok(page.parsedLines().some((l) => l.juiAnswered?.press === RAW(3)), "refused press frees button");
  assert.equal(page.elements.get("notice-text").textContent, "The page has changed. Tap again.");
}

async function pagesOlderThanThirtyMinutesAreNotDrawnFromCache() {
  let now = 1000;
  const w = makeDirectWorker(async (t) => lookResponse(new URLSearchParams(String(t).slice(6)).get("at"), "p1", "1111111111111111", "12:00", { me: ME }), () => now);
  await w.ask("request", { target: `/look?at=/nights&${LAYOUT}`, parse: true, at: "/nights", layout: LAYOUT });
  now += 1800000;
  assert.ok(await w.ask("getPage", { at: "/nights", layout: LAYOUT }), "30 min exact still drawable");
  now += 1;
  assert.equal(await w.ask("getPage", { at: "/nights", layout: LAYOUT }), null, "older than 30 min dropped");
}

async function lruEvictsAtTwentyFourPagesAndOneMegabyte() {
  const w = makeDirectWorker(async (target) => {
    const at = new URLSearchParams(String(target).slice(6)).get("at");
    if (at === "/big") return lookResponse(at, "sb", "1111111111111111", "12:00", { me: ME, components: [{ id: "t", component: "Text", text: "x".repeat(300000) }] });
    if (at === "/big2") return lookResponse(at, "sb2", "1111111111111111", "12:00", { me: ME, components: [{ id: "t", component: "Text", text: "y".repeat(300000) }] });
    if (at === "/huge") return lookResponse(at, "sh", "1111111111111111", "12:00", { me: ME, components: [{ id: "t", component: "Text", text: "z".repeat(1100000) }] });
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME });
  });
  for (let i = 1; i <= 25; i++) {
    await w.ask("request", { target: `/look?at=/p${i}&${LAYOUT}`, parse: true, at: `/p${i}`, layout: LAYOUT });
    if (i === 24) assert.ok(await w.ask("getPage", { at: "/p1", layout: LAYOUT }));
  }
  assert.equal((await w.ask("stats", {})).count, 24);
  assert.equal(await w.ask("getPage", { at: "/p2", layout: LAYOUT }), null);
  assert.ok(await w.ask("getPage", { at: "/p1", layout: LAYOUT }));

  await w.ask("request", { target: `/look?at=/big&${LAYOUT}`, parse: true, at: "/big", layout: LAYOUT });
  await w.ask("request", { target: `/look?at=/big2&${LAYOUT}`, parse: true, at: "/big2", layout: LAYOUT });
  assert.equal(await w.ask("getPage", { at: "/big", layout: LAYOUT }), null);
  assert.ok((await w.ask("stats", {})).bytes <= 1048576);
  await w.ask("request", { target: `/look?at=/huge&${LAYOUT}`, parse: true, at: "/huge", layout: LAYOUT });
  assert.equal(await w.ask("getPage", { at: "/huge", layout: LAYOUT }), null);
}

async function pressesStayInOrderDirectlyFromPage() {
  const sentOrder = [], gates = [deferred(), deferred(), deferred()];
  const { page, controls } = openWithWorker(async (target, init) => {
    if (String(target).endsWith("/js/signs.js")) return okResponse(404, "");
    if (target === "/press") {
      sentOrder.push(JSON.parse(init.body).number);
      await gates[sentOrder.length - 1].promise;
      return okResponse(200, '{"outcome":"done","words":"Done."}');
    }
    return lookResponse(new URLSearchParams(String(target).slice(6)).get("at"), "p1", "1111111111111111", "12:00", { me: ME });
  });
  await page.flush();
  await drawFirst(page);
  assert.equal(controls.workers.length, 1);
  page.sendAction(makePressAction(RAW(1)));
  page.sendAction(makePressAction(RAW(2)));
  page.sendAction(makePressAction(RAW(3)));
  await page.flush();
  assert.deepEqual(sentOrder, [NUMBER(1)]);
  gates[0].resolve(); await page.flush();
  assert.deepEqual(sentOrder, [NUMBER(1), NUMBER(2)]);
  gates[1].resolve(); await page.flush();
  assert.deepEqual(sentOrder, [NUMBER(1), NUMBER(2), NUMBER(3)]);
  gates[2].resolve(); await page.flush();
  assert.ok(controls.workers[0].posted.every((m) => m.args?.target !== "/press"), "press never goes through worker");
}

async function workerDeathMidPressDoesNotAffectDirectPress() {
  const attempts = [], gate = deferred();
  const { page, controls } = openWithWorker(async (target, init) => {
    if (String(target).endsWith("/js/signs.js")) return okResponse(404, "");
    if (target === "/press") {
      attempts.push(JSON.parse(init.body).number);
      await gate.promise;
      return okResponse(200, '{"outcome":"done","words":"Done."}');
    }
    return lookResponse(new URLSearchParams(String(target).slice(6)).get("at"), "p1", "1111111111111111", "12:00", { me: ME });
  });
  await page.flush();
  await drawFirst(page);
  page.sendAction(makePressAction(RAW(1)));
  await page.flush();
  assert.deepEqual(attempts, [NUMBER(1)]);
  controls.workers[0].crash();
  gate.resolve();
  await page.flush();
  assert.deepEqual(attempts, [NUMBER(1)], "direct /press finishes once without retry");
  assert.ok(controls.workers.length >= 2);
}

async function withoutWorkerWorksAsLaneBaseNoCacheOrPrefetch() {
  const looks = [];
  let tries = 0;
  const jui = makeFakeJui();
  const page = makeHarness(undefined, {
    withLater: true, Worker: class { constructor() { tries++; throw new Error("no worker"); } }, pagesUrl: "/app/000000000000/pages.js",
    OffscreenCanvas: Canvas, localStorage: makeStorage(),
    onFeed: (line) => jui.feed(line),
    fetch: async (target) => {
      const url = String(target);
      if (url.endsWith("/js/signs.js")) return okResponse(404, "");
      looks.push(url);
      return freeLook(url, { components: navComponents(["/nights"]) });
    },
  });
  await page.flush();
  await drawFirst(page);
  assert.equal(looks.filter((u) => u.includes("ahead=1")).length, 0, "no prefetch without worker");
  looks.length = 0;
  page.events.length = 0;
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush();
  assert.equal(looks.length, 1, "direct server look without worker");
  assert.ok(looks[0].startsWith("/look?at=/nights&") && !looks[0].includes("ahead=1"));
  page.sendAction({ name: "_go./other", context: {} });
  await page.flush();
  looks.length = 0;
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush();
  assert.equal(looks.length, 1, "nothing cached without worker");
  assert.equal(tries, 1, "a worker that cannot be made is asked for once");
}

async function F1a_revokedPageDroppedAfterNoPageAnd403And404AndEnded() {
  for (const mode of ["no_page", "403", "404", "ended"]) {
    const clock = { now: 1000 };
    let allowed = true, hold = null;
    const { page } = openWithWorker(async (target) => {
      const url = String(target);
      if (url.endsWith("/js/signs.js")) return okResponse(404, "");
      const at = new URLSearchParams(url.slice(6)).get("at");
      if (hold && at === "/money") await hold.promise;
      if (at === "/money" && !allowed) {
        if (mode === "no_page") return NO_PAGE("/money", "p2");
        if (mode === "403") return okResponse(403, "");
        if (mode === "404") return okResponse(404, "");
        return lookResponse("/money", "p2", "2222222222222222", "12:01", { me: ME, ended: "Ended." });
      }
      if (at === "/other") {
        const head = JSON.stringify({ at: "/other", title: "O", how: "new", surface: "p3", stamp: "3333333333333333", weight: [30, 4864, 35, 0], drop: ["p1", "p2"], me: ME });
        const line = JSON.stringify({ version: "1.0", createSurface: { surfaceId: "p3", components: navComponents(["/money"]), dataModel: { _: { as_of: "As of 12:02" }, answers: [] } } });
        return okResponse(200, `${head}\n${line}\n`);
      }
      return lookResponse(at, "p1", "1111111111111111", "12:00", {
        me: ME, components: at === "/money" ? [{ id: "m", component: "Text", text: "SECRET 999" }] : navComponents(["/money"]),
      });
    }, { Date: { now: () => clock.now }, nowFn: () => clock.now });
    await page.flush();
    await drawFirst(page);
    allowed = false;
    clock.now += 6000;
    page.sendAction({ name: "_go./money", context: {} });
    await page.flush();
    fireRenew(page);
    await page.flush();
    page.sendAction({ name: "_go./other", context: {} });
    await page.flush();
    hold = deferred();
    page.events.length = 0;
    page.sendAction({ name: "_go./money", context: {} });
    await page.flush(3);
    fireRenew(page);
    await page.flush(3);
    const drawn = page.parsedLines().filter((l) => l.createSurface).map((l) => JSON.stringify(l)).join("");
    hold.resolve();
    await page.flush();
    assert.ok(!drawn.includes("SECRET 999"), `F1a (${mode}): revoked /money drawn again`);
  }
}

async function F1b_401NotRepopulatedByInflightPrefetch() {
  const gate = deferred();
  let calls = 0;
  const w = makeDirectWorker(async (target) => {
    const at = new URLSearchParams(String(target).slice(6)).get("at");
    if (at === "/nights") { await gate.promise; return lookResponse("/nights", "p1", "1111111111111111", "12:00", { me: ME }); }
    if (++calls === 1) return okResponse(401, "");
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME });
  });
  await w.ask("schedulePrefetch", { at: "/", addresses: ["/nights"], layout: LAYOUT, mark: "1" });
  await tick(2);
  await w.ask("request", { target: `/look?at=/posts&${LAYOUT}` });
  gate.resolve();
  await tick();
  assert.equal(await w.ask("getPage", { at: "/nights", layout: LAYOUT }), null);
}

async function F1c_missingMeNeverKeptAndClearsKnown() {
  const controls = { workers: [] };
  const w = makeDirectWorker(async (target) => {
    const at = new URLSearchParams(String(target).slice(6)).get("at");
    return lookResponse(at, "p1", "1111111111111111", "12:00", at === "/with" ? { me: ME } : {});
  }, () => 1000, controls);
  await w.ask("request", { target: `/look?at=/a&${LAYOUT}`, parse: true, at: "/a", layout: LAYOUT });
  assert.equal(await w.ask("getPage", { at: "/a", layout: LAYOUT }), null);
  await w.ask("request", { target: `/look?at=/with&${LAYOUT}`, parse: true, at: "/with", layout: LAYOUT });
  assert.ok(await w.ask("getPage", { at: "/with", layout: LAYOUT }));
  const nom = await w.ask("request", { target: `/look?at=/nom&${LAYOUT}`, parse: true, at: "/nom", layout: LAYOUT });
  assert.equal(nom.status, 0, "missing me never handed on as a page");
  assert.equal(nom.page, undefined, "missing me omits page");
  assert.equal(await w.ask("getPage", { at: "/nom", layout: LAYOUT }), null, "missing me never kept");
  assert.deepEqual(controls.workers[0].events.filter((e) => e.event !== "met").map((e) => `${e.event}:${e.me}`), ["person:null"]);
}

async function F1d_inflightPrefetchFromADoesNotWipeB() {
  const gate = deferred();
  const w = makeDirectWorker(async (target) => {
    const at = new URLSearchParams(String(target).slice(6)).get("at");
    if (at === "/nights") { await gate.promise; return lookResponse("/nights", "p1", "1111111111111111", "12:00", { me: ME }); }
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: OTHER });
  });
  await w.ask("schedulePrefetch", { at: "/", addresses: ["/nights"], layout: LAYOUT, mark: "1" });
  await tick(2);
  await w.ask("request", { target: `/look?at=/b&${LAYOUT}`, parse: true, at: "/b", layout: LAYOUT });
  gate.resolve();
  await tick();
  assert.ok(await w.ask("getPage", { at: "/b", layout: LAYOUT }));
  assert.equal(await w.ask("getPage", { at: "/nights", layout: LAYOUT }), null);
}

async function F1e_goDuring401DoesNotDrawCachedPage() {
  const getGate = deferred();
  const controls = { workers: [], intercept: (msg, w) => {
    if (msg.cmd === "getPage") { getGate.promise.then((res) => w.onmessage?.({ data: { id: msg.id, result: res } })); return true; }
    if (msg.cmd === "request") {
      w.onmessage?.({ data: { event: "unauthorized" } });
      w.onmessage?.({ data: { id: msg.id, result: { status: 401, text: "", after: 0, requestNumber: 0 } } });
      return true;
    }
    return false;
  } };
  const { page } = openWithWorker(async () => okResponse(401, ""), { controls });
  await page.flush();
  await drawFirst(page);
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush(2);
  page.sendAction({ name: "_again", context: {} });
  await page.flush(2);
  assert.equal(page.elements.get("notice-text").textContent, "Your sign-in is over.");
  page.events.length = 0;
  getGate.resolve({
    at: "/nights",
    page: { at: "/nights", title: "N", how: "new", surface: "p1", stamp: "1111111111111111", weight: [1, 1, 1, 0], drop: [], lines: ['{"version":"1.0","createSurface":{"surfaceId":"p1","components":[]}}'], clock: "12:00" },
    fetchedAt: 1, ageMs: 0, stale: false,
  });
  await page.flush(4);
  assert.equal(page.parsedLines().filter((l) => l.createSurface).length, 0);
}

async function F2b_ownPressAndFormInvalidateOtherKeptPages() {
  for (const kind of ["press", "form"]) {
    let version = 1;
    const { page } = openWithWorker(async (target) => {
      if (String(target).endsWith("/js/signs.js")) return okResponse(404, "");
      if (target === "/press") { version = 2; return okResponse(200, '{"outcome":"done","words":"Done."}'); }
      const at = new URLSearchParams(String(target).slice(6)).get("at");
      return lookResponse(at, "p1", "1111111111111111", "12:00", {
        me: ME, components: [{ id: "v", component: "Text", text: `VER_${version}` }, ...navComponents(["/nights"])],
      });
    }, { loadForm: async () => ({ fill: async (action, tools) => { version = 2; await tools.request("/press", undefined, 0, "{}"); await tools.look(); } }) });
    await page.flush();
    await drawFirst(page);
    if (kind === "press") page.sendAction({ name: "_press", context: { tap: "knowhow.read", thing: "7", seen: "1", named: true } });
    else page.sendAction({ name: "till.count", surfaceId: "p1", sourceComponentId: "b3__save", context: {} });
    await page.flush();
    page.events.length = 0;
    page.sendAction({ name: "_go./nights", context: {} });
    await page.flush(3);
    const firstDraw = page.parsedLines().filter((l) => l.createSurface).map((l) => JSON.stringify(l)).join("");
    assert.ok(!firstDraw.includes("VER_1"), `F2b (${kind}): pre-press kept /nights shown`);
  }
}

async function F2c_howOverDropsOldKeptPage() {
  let step = 0;
  const w = makeDirectWorker(async () => {
    step++;
    if (step === 1) return okResponse(200, await lookBody("/nights", "p1", "1111111111111111"));
    const overHead = JSON.stringify({ at: "/nights", title: "N", how: "over", surface: "p2", stamp: "2222222222222222", weight: [1, 1, 1, 0], drop: ["p1"], me: ME });
    return okResponse(200, `${overHead}\n{"version":"1.0","createSurface":{"surfaceId":"p2","components":[],"dataModel":{"_":{"as_of":"12:05"}}}}\n`);
  });
  await w.ask("request", { target: `/look?at=/nights&${LAYOUT}`, parse: true, at: "/nights", layout: LAYOUT });
  assert.ok(await w.ask("getPage", { at: "/nights", layout: LAYOUT }));
  await w.ask("request", { target: `/look?at=/nights&${LAYOUT}`, parse: true, at: "/nights", layout: LAYOUT });
  assert.equal(await w.ask("getPage", { at: "/nights", layout: LAYOUT }), null);
}

async function F2d_emojiProbeSettlesBeforePrefetchAndCachesSentLayout() {
  const gate = deferred(), emojiGate = deferred(), looks = [];
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) {
      await emojiGate.promise;
      return { ...okResponse(200, "signs"), headers: { get: () => "text/javascript" } };
    }
    looks.push(url);
    if (url.includes("at=/nights") && !url.includes("ahead=1")) await gate.promise;
    const at = new URLSearchParams(url.slice(6)).get("at");
    return lookResponse(at, "p1", "1111111111111111", "12:00", {
      me: ME, components: at === "/nights" ? [{ id: "t", component: "Text", text: "NO_EMOJI_BODY" }, ...navComponents(["/nights", "/shifts"])] : navComponents(["/nights"]),
    });
  }, { OffscreenCanvas: makeColourCanvas(), requestIdleCallback: (cb) => queueMicrotask(cb) });
  await page.flush();
  await drawFirst(page);
  assert.equal(looks.filter((u) => u.includes("ahead=1")).length, 0, "no prefetch before emoji settles");
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush(3);
  emojiGate.resolve();
  await page.flush(3);
  gate.resolve();
  await page.flush();
  const nightsLook = looks.find((u) => u.includes("at=/nights") && !u.includes("ahead=1"));
  assert.ok(!nightsLook.includes("&emoji=1"));
  assert.ok(!looks.filter((u) => u.includes("ahead=1")).some((u) => u.includes("&emoji=1")));
}

async function F3a_F3f_F3g_surfaceCollisionsAndTargetHolds() {
  const waits = deferred(), postWait = deferred(), looks = [];
  const { page: pageBack } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    looks.push(url);
    const asked = new URLSearchParams(url.slice(6)), at = asked.get("at");
    const holds = (asked.get("holds") ?? "").split(",").filter(Boolean).map((one) => one.split(".")[0]);
    let free = 1; while (holds.includes(`p${free}`)) free++;
    if (url.includes("at=/nights") && !url.includes("ahead=1")) await waits.promise;
    if (url.includes("from=/posts") && at === "/posts") await postWait.promise;
    if (at === "/money" && !url.includes("ahead=1")) return lookResponse("/money", `p${free}`, "2222222222222222", "12:01", { me: ME, drop: [] });
    const comps = at === "/nights" ? [...navComponents(["/nights", "/money"]), { id: "_back", component: "Button", action: { event: { name: "_back./posts" } } }] : navComponents(["/nights", "/money"]);
    return lookResponse(at, `p${free}`, "1111111111111111", "12:00", { me: ME, weight: [30, 35, 400, 1000], components: comps });
  });
  await pageBack.flush();
  await drawFirst(pageBack);
  pageBack.sendAction({ name: "_go./nights", context: {} });
  await pageBack.flush(4);
  pageBack.events.length = 0;
  pageBack.sendAction({ name: "_back./posts", context: {} });
  await pageBack.flush(2);
  assert.deepEqual(pageBack.parsedLines().filter((l) => l.deleteSurface).map((l) => l.deleteSurface.surfaceId), ["p2"]);
  waits.resolve(); postWait.resolve();
  await pageBack.flush();
  pageBack.sendAction({ name: "_go./money", context: {} });
  await pageBack.flush();
  pageBack.sendAction({ name: "_go./other", context: {} });
  await pageBack.flush();
  const maxHolds = Math.max(0, ...looks.map((u) => { const h = new URLSearchParams(u.slice(6)).get("holds"); return h ? h.split(",").length : 0; }));
  assert.ok(maxHolds <= 2, `F3g: holds=${maxHolds} exceeds 2`);

  const loadTry = async () => {
    const src = fs.readFileSync(path.resolve(process.cwd(), "apps/club/clubd/page/try.js"), "utf8").replaceAll("innerHeight", "800").replaceAll("innerWidth", "390");
    return import(`data:text/javascript,${encodeURIComponent(`const addEventListener = () => {};\n${src}`)}`);
  };
  const turnWait = deferred();
  const { page: pageTry } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    const at = new URLSearchParams(url.slice(6)).get("at");
    if (url.includes("from=/nights?try=3")) await turnWait.promise;
    const comps = at.startsWith("/nights") ? [...navComponents(["/nights"]), { id: "_back", component: "Button", action: { event: { name: "_back./posts" } } }] : navComponents(["/nights"]);
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, weight: [30, 35, 400, 1000], components: comps });
  }, { location: { pathname: "/posts", search: "?try=3", origin: "https://club.example.org", reload() {}, assign() {} }, loadTry });
  await pageTry.flush();
  await drawFirst(pageTry);
  pageTry.sendAction({ name: "_go./nights", context: {} });
  await pageTry.flush(3);
  pageTry.events.length = 0;
  pageTry.sendAction({ name: "_go", context: { to: "/nights?try=3.before", turn: true } });
  turnWait.resolve();
  await pageTry.flush();
  assert.deepEqual(pageTry.parsedLines().filter((l) => l.deleteSurface).map((l) => l.deleteSurface.surfaceId), ["p1"]);
}

async function F3b_staleGetPageDoesNotHijackNewerNav() {
  const getGate = deferred();
  let reqs = 0;
  const controls = { workers: [], intercept: (msg, w) => {
    if (msg.cmd === "getPage") { getGate.promise.then((res) => w.onmessage?.({ data: { id: msg.id, result: res } })); return true; }
    if (msg.cmd === "request") {
      reqs++;
      const at = new URLSearchParams(msg.args.target.slice(6)).get("at");
      lookBody(at, "p1", "1111111111111111").then((text) => w.onmessage?.({ data: { id: msg.id, result: { status: 200, text, after: 0, requestNumber: reqs } } }));
      return true;
    }
    return false;
  } };
  const { page } = openWithWorker(async () => okResponse(200, ""), { controls });
  await page.flush();
  await drawFirst(page);
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush(2);
  page.sendAction({ name: "_go./posts", context: {} });
  await page.flush(2);
  page.events.length = 0;
  getGate.resolve({
    at: "/nights",
    page: { at: "/nights", title: "N", how: "new", surface: "p1", stamp: "1111111111111111", weight: [1, 1, 1, 0], drop: [], lines: ['{"version":"1.0","createSurface":{"surfaceId":"p1","components":[]}}'], clock: "12:00" },
    fetchedAt: 1, ageMs: 0, stale: false,
  });
  await page.flush();
  assert.equal(page.parsedLines().filter((l) => l.createSurface).length, 0);
}

async function F3c_F3d_watchdogRestartsAndThreeDeathsMatchLaneBase() {
  const controls = { workers: [], intercept: () => true };
  const directLooks = [];
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    directLooks.push(url);
    return freeLook(url, { components: navComponents(["/nights"]) });
  }, { controls, navigator: { onLine: true, connection: { saveData: true } } });
  await page.flush();
  await drawFirst(page);
  directLooks.length = 0;
  page.sendAction({ name: "_again", context: {} });
  await page.flush(2);
  for (const t of page.timers.filter((one) => !one.cleared && one.delay === 23000)) t.callback();
  await page.flush(2);
  assert.equal(controls.workers[0].terminated, false, "F3d: ping sent before killing worker");
  assert.ok(controls.workers[0].posted.some((m) => m.cmd === "ping"), "F3d: watchdog sends ping");
  for (const t of page.timers.filter((one) => !one.cleared && one.delay === 2000)) t.callback();
  await page.flush();
  assert.equal(controls.workers[0].terminated, true, "F3d: worker terminated when ping unanswered");
  assert.ok(directLooks.some((u) => u.startsWith("/look?at=/posts")), "F3d: page asks server directly after watchdog");
  const restoreMsg = controls.workers[1].posted.find((m) => m.cmd === "setState");
  assert.equal(restoreMsg?.args?.saveData, true, "F3c: restarted worker gets full state");
  assert.equal(restoreMsg?.args?.me, ME, "F3c: restarted worker gets person");
  controls.workers[1].crash();
  controls.workers[2].crash();
  await page.flush();
  assert.equal(controls.workers.length, 3, "no restart after third death");
  directLooks.length = 0;
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush();
  assert.equal(directLooks.filter((u) => u.startsWith("/look?at=/nights")).length, 1, "direct server look after 3 deaths");
  assert.equal(directLooks.filter((u) => u.includes("ahead=1")).length, 0, "no prefetch after 3 deaths");
}

async function F3e_inflightPrefetchAbortedOnUserLook() {
  for (const flag of [{ userLook: true }, { down: true }, { pressing: true }, { hidden: true }]) {
    let aborted = false;
    const gate = deferred();
    const w = makeDirectWorker(async (target, init) => {
      init.signal.addEventListener("abort", () => { aborted = true; });
      await gate.promise;
      return lookResponse("/nights", "p1", "1111111111111111", "12:00", { me: ME });
    });
    await w.ask("schedulePrefetch", { at: "/", addresses: ["/nights"], layout: LAYOUT, mark: "1" });
    await tick(2);
    await w.ask("setState", flag);
    await tick(2);
    gate.resolve();
    await tick();
    assert.equal(aborted, true, `F3e: prefetch aborted on ${JSON.stringify(flag)}`);
  }
}

async function F4_prefetchSpacingRecentMarksAndRateBudget() {
  const clock = makeFakeClockTimers(1000), stamps = [], calls = [];
  const takeLook = () => {
    while (stamps.length && clock.nowFn() - stamps[0] >= 60000) stamps.shift();
    if (stamps.length >= 30) return 429;
    stamps.push(clock.nowFn());
    return 200;
  };
  const w = makeDirectWorker(async (target) => {
    calls.push({ url: String(target), at: clock.nowFn() });
    if (takeLook() === 429) return okResponse(429, "");
    const at = new URLSearchParams(String(target).slice(6)).get("at");
    if (at === "/off") return okResponse(404, "");
    if (at === "/denied") return NO_PAGE("/denied", "p3");
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME });
  }, clock.nowFn, { workers: [], setTimeoutFn: clock.setTimeoutFn, clearTimeoutFn: clock.clearTimeoutFn });
  await w.ask("setState", { down: true });
  await w.ask("schedulePrefetch", { at: "/", lines: [JSON.stringify({ createSurface: { components: navComponents(["/nights", "/off", "/denied", "/shifts"]) } })], layout: LAYOUT, mark: "1" });
  await tick();
  assert.equal(calls.length, 0);
  await w.ask("setState", { down: false, pressing: true }); await tick(); assert.equal(calls.length, 0);
  await w.ask("setState", { pressing: false, hidden: true }); await tick(); assert.equal(calls.length, 0);
  await w.ask("setState", { hidden: false, saveData: true }); await tick(); assert.equal(calls.length, 0);
  await w.ask("setState", { saveData: false });
  await tick();
  assert.equal(calls.length, 1, "only one prefetch before the gap");
  for (let i = 0; i < 4; i++) { clock.advance(400); await tick(); }
  assert.deepEqual(calls.map((c) => new URLSearchParams(c.url.slice(6)).get("at")), ["/nights", "/off", "/denied", "/shifts"]);
  assert.ok(calls[1].at - calls[0].at >= 100, "a gap between prefetches");
  assert.equal((await w.ask("stats", {})).blocked, 2);

  calls.length = 0;
  await w.ask("noteOpened", { at: "/nights" });
  await w.ask("noteOpened", { at: "/off" });
  await w.ask("schedulePrefetch", { at: "/", addresses: ["/nights", "/off", "/shifts"], layout: LAYOUT, mark: "2", force: true });
  await tick(); clock.advance(400); await tick();
  assert.deepEqual(calls.map((c) => new URLSearchParams(c.url.slice(6)).get("at")), ["/nights"], "mark change refetches only recent unblocked opened pages");

  calls.length = 0;
  clock.advance(600001);
  await w.ask("schedulePrefetch", { at: "/", addresses: ["/nights", "/shifts"], layout: LAYOUT, mark: "3", force: true });
  await tick();
  assert.equal(calls.length, 0, "pages opened >10 min ago not refetched on mark change");
}

async function prefetchStopsOn400AheadOr429() {
  const calls400 = [];
  const w400 = makeDirectWorker(async (target) => {
    const url = String(target);
    if (url.includes("ahead=1")) { calls400.push(url); return okResponse(400, ""); }
    return lookResponse("/bar", "p1", "1111111111111111", "12:00", { me: ME });
  });
  await w400.ask("schedulePrefetch", { at: "/", addresses: ["/nights", "/shifts"], layout: LAYOUT, mark: "1" });
  await tick(8);
  assert.equal(calls400.length, 1);
  assert.equal((await w400.ask("stats", {})).aheadOk, false);
  await w400.ask("request", { target: `/look?at=/bar&${LAYOUT}`, parse: true, at: "/bar", layout: LAYOUT });
  await w400.ask("schedulePrefetch", { at: "/bar", addresses: ["/nights", "/shifts"], layout: LAYOUT, mark: "1" });
  await tick(8);
  assert.equal(calls400.length, 1, "400 stays off even after a succeeding real look");

  const calls429 = [];
  let limit = true;
  const w429 = makeDirectWorker(async (target) => {
    const url = String(target), at = new URLSearchParams(url.slice(6)).get("at");
    if (url.includes("ahead=1")) { calls429.push(at); if (limit) return okResponse(429, ""); }
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME });
  });
  await w429.ask("schedulePrefetch", { at: "/", addresses: ["/nights", "/shifts"], layout: LAYOUT, mark: "1" });
  await tick(8);
  assert.deepEqual(calls429, ["/nights"], "429 pauses immediately");
  assert.equal((await w429.ask("stats", {})).aheadOk, true, "429 keeps aheadOk true");
  await w429.ask("schedulePrefetch", { at: "/", addresses: ["/nights", "/shifts"], layout: LAYOUT, mark: "1" });
  await tick(8);
  assert.deepEqual(calls429, ["/nights"], "429 stays paused without a succeeding real look");
  limit = false;
  await w429.ask("request", { target: `/look?at=/bar&${LAYOUT}`, parse: true, at: "/bar", layout: LAYOUT });
  await w429.ask("schedulePrefetch", { at: "/bar", addresses: ["/nights", "/shifts"], layout: LAYOUT, mark: "1" });
  await tick(8);
  assert.deepEqual(calls429, ["/nights", "/nights"], "429 returns address to front and resumes on next real look");
}

async function F5_getPageAndParsedRequestOmitText() {
  const body = await lookBody("/nights", "p1", "1111111111111111", "12:00", { components: [{ id: "big", component: "Text", text: "x".repeat(5000) }] });
  const w = makeDirectWorker(async () => okResponse(200, body));
  const parsed = await w.ask("request", { target: `/look?at=/nights&${LAYOUT}`, parse: true, at: "/nights", layout: LAYOUT });
  assert.equal(parsed.text, undefined, "parsed foreground look omits text");
  assert.equal(parsed.page?.stamp, "1111111111111111");
  const kept = await w.ask("getPage", { at: "/nights", layout: LAYOUT });
  assert.equal(kept.text, undefined, "getPage omits text");
  assert.equal(kept.page?.lines.length, 1);
}

async function laterJsLateAnswersAsTodayThenActivates() {
  const gate = deferred(), looks = [];
  const controls = { workers: [] };
  const WorkerClass = makeFakeWorkerClass(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    looks.push(`w:${url}`);
    return lookResponse(new URLSearchParams(url.slice(6)).get("at"), "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/nights", "/bar"]) });
  }, () => 1000, controls);
  const jui = makeFakeJui();
  const page = makeHarness(undefined, {
    Worker: WorkerClass, OffscreenCanvas: Canvas, pagesUrl: "/app/000000000000/pages.js", localStorage: makeStorage(),
    loadLater: () => gate.promise, onFeed: (line) => jui.feed(line),
    fetch: async (target) => {
      const url = String(target);
      looks.push(`m:${url}`);
      return freeLook(url, { components: navComponents(["/nights", "/bar"]) });
    },
  });
  page.marks.push(1); page.every[0].callback();
  await page.flush();
  await drawFirst(page);
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush();
  assert.ok(looks.some((u) => u.startsWith("m:/look?at=/nights&")));
  assert.equal(controls.workers.length, 0);
  gate.resolve(loadLaterIn(page.ctx));
  await page.flush();
  assert.equal(controls.workers.length, 1);
  assert.ok(looks.some((u) => u.startsWith("w:/look?at=/bar&") && u.includes("ahead=1")));
  page.sendAction({ name: "_go./shifts", context: {} });
  await page.flush();
  assert.ok(looks.some((u) => u.startsWith("w:/look?at=/shifts&")));
}

async function laterJsNeverOrBrokenAnswersEveryTapAsToday() {
  const modes = [
    () => Promise.reject(new Error("404")),
    () => new Promise(() => {}),
    async () => ({}),
    async () => ({ open() { throw new Error("boom"); } }),
  ];
  for (const loader of modes) {
    const looks = [];
    const jui = makeFakeJui();
    const page = makeHarness(undefined, {
      OffscreenCanvas: Canvas, localStorage: makeStorage(), loadLater: loader, onFeed: (line) => jui.feed(line),
      fetch: async (target) => {
        const url = String(target);
        looks.push(url);
        return freeLook(url);
      },
    });
    await page.flush();
    await drawFirst(page);
    for (const at of ["/nights", "/shifts", "/bar"]) {
      page.sendAction({ name: `_go.${at}`, context: {} });
      await page.flush();
      assert.ok(looks.at(-1).startsWith(`/look?at=${at}&`));
      assert.equal(page.elements.get("notice").className, "gone");
    }
  }
}

async function tapInFlightWhenLaterJsArrives() {
  const gate = deferred(), tapGate = deferred(), looks = [];
  const controls = { workers: [] };
  const WorkerClass = makeFakeWorkerClass(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    looks.push(`w:${url}`);
    return lookResponse(new URLSearchParams(url.slice(6)).get("at"), "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/shifts"]) });
  }, () => 1000, controls);
  const jui = makeFakeJui();
  const page = makeHarness(undefined, {
    Worker: WorkerClass, OffscreenCanvas: Canvas, pagesUrl: "/app/000000000000/pages.js", localStorage: makeStorage(),
    loadLater: () => gate.promise, onFeed: (line) => jui.feed(line),
    fetch: async (target) => {
      const url = String(target);
      looks.push(`m:${url}`);
      if (url.includes("at=/nights")) await tapGate.promise;
      return freeLook(url, { components: navComponents(["/shifts"]) });
    },
  });
  page.marks.push(1); page.every[0].callback();
  await page.flush();
  await drawFirst(page);
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush(2);
  gate.resolve(loadLaterIn(page.ctx));
  await page.flush(3);
  assert.equal(looks.filter((u) => u.includes("ahead=1")).length, 0, "no prefetch while in-flight tap runs");
  tapGate.resolve();
  await page.flush(4);
  assert.equal(page.elements.get("notice").className, "gone");
  assert.equal(looks.filter((u) => u.includes("at=/nights") && !u.includes("ahead=1")).length, 1, "tap answered once");
  assert.ok(looks.some((u) => u.startsWith("w:/look?at=/shifts&") && u.includes("ahead=1")), "prefetch begins after tap finishes");
}

async function R2_F1_revokedPageNotRecachedAndUnblocksOnOpen() {
  const clock = { now: 1000 };
  const askGate = deferred(), prefetchGate = deferred(), holdLook = deferred();
  let blockAsk = false, revokeLook = false, prefetchStarted = false;
  const storage = makeStorage();
  storage.setItem(`was.${"1".repeat(32)}`, JSON.stringify({ t: 1000, m: ME, p: "/money", n: "Money", s: "" }));
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    const at = new URLSearchParams(url.slice(6)).get("at");
    if (blockAsk && at === "/money" && url.includes("&was=")) { blockAsk = false; await askGate.promise; return okResponse(403, ""); }
    if (at === "/money" && url.includes("&ahead=1")) {
      prefetchStarted = true; await prefetchGate.promise;
      return lookResponse("/money", "p2", "1111111111111111", "12:00", { me: ME, components: [{ id: "s", component: "Text", text: "PRIVATE_42" }] });
    }
    if (revokeLook && at === "/money") { await holdLook.promise; return okResponse(403, ""); }
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/money", "/other", "/third"]) });
  }, { location: { pathname: "/money", search: "", origin: "https://club.example.org", reload() {}, assign() {} }, localStorage: storage, Date: { now: () => clock.now }, nowFn: () => clock.now });
  await page.flush(); await drawFirst(page);
  blockAsk = true; page.hide(true); page.hide(false); await page.flush(3);
  clock.now += 6000;
  page.sendAction({ name: "_go./other", context: {} }); await page.flush(6);
  fireRenew(page); await page.flush(6);
  assert.ok(prefetchStarted);
  askGate.resolve(); await page.flush(4);
  prefetchGate.resolve(); await page.flush(4);
  page.sendAction({ name: "_go./third", context: {} }); await page.flush(4);
  revokeLook = true; page.events.length = 0;
  page.sendAction({ name: "_go./money", context: {} }); await page.flush(3);
  const drawn = page.parsedLines().filter((l) => l.createSurface).map((l) => JSON.stringify(l)).join("");
  holdLook.resolve(); await page.flush();
  assert.ok(!drawn.includes("PRIVATE_42"), "R2_F1: revoked /money never drawn from cache");
}

// The mark of a page is the one that was known when it was asked for, also when it was asked for beside the worker, with a press.
async function pageOfAPressHasTheMarkOfItsTime() {
  const page = await lookResponse("/nights", "p1", "1111111111111111", "12:00", { me: ME }).text();
  for (const [mark, now, want] of [[undefined, "2", null], ["1", "2", true], ["2", "2", false]]) {
    const w = makeDirectWorker(async () => assert.fail("nothing is asked for"), undefined, { workers: [], noMark: true });
    w.postMessage({ cmd: "setState", args: { activeMark: now } });
    await w.ask("request", { target: `/look?at=/nights&${LAYOUT}`, parse: true, at: "/nights", layout: LAYOUT, early: { status: 200, text: page, after: 0, requestNumber: 0, mark, began: 1000 } });
    assert.equal((await w.ask("getPage", { at: "/nights", layout: LAYOUT }))?.stale ?? null, want, `asked for at ${mark}, now ${now}`);
  }
}

// A page is held only when no field of it has a value of the server: a renewal leaves a field as it stands, so a held value would stay from before.
const FORM_HEAD = { title: "Form", surface: "p1", stamp: "1111111111111111", weight: [9, 9, 99, 99], drop: [], me: ME };
// A page with a form, as the server sends it. `isLater`: the values come with the data alone.
function formWorker({ at, kind, value, form = {}, more = [], isLater = false, isSplit = false, written = (text) => text }) {
  const asks = { count: 0 }, components = [{ id: "form", component: "Form", children: ["item"] }, { id: "item", component: "FormItem", child: "f" }, { id: "f", component: kind, value }, ...more];
  const parts = (given) => `${JSON.stringify({ version: "1.0", updateComponents: { surfaceId: "p1", components: given } })}\n`;
  const w = makeDirectWorker(async () => {
    asks.count++;
    const isData = isLater && asks.count > 1, model = { _: { as_of: "12:00" }, b3: { form: isLater && !isData ? {} : form } };
    const body = isData ? { updateDataModel: { surfaceId: "p1", path: "/b3/form", value: form } } : { createSurface: { surfaceId: "p1", components: isSplit ? [] : components, dataModel: model } };
    return okResponse(200, `${JSON.stringify({ ...FORM_HEAD, at, how: isData ? "stay" : "new" })}\n${written(JSON.stringify({ version: "1.0", ...body }))}\n${isSplit && !isData ? parts(components) : ""}`);
  });
  const look = () => w.ask("request", { target: `/look?at=${at}&${LAYOUT}`, parse: true, at, layout: LAYOUT, held: isLater && asks.count ? [{ at, surface: "p1", stamp: "1111111111111111", weight: [9, 9, 99, 99] }] : [] });
  return { asks, look, isHeld: async () => Boolean(await w.ask("getPage", { at, layout: LAYOUT })), ahead: async () => { await w.ask("schedulePrefetch", { at: "/", addresses: [at], layout: LAYOUT, mark: "1" }); await tick(4); } };
}

async function R2_F2_onlyEmptyFieldsAreKept() {
  const at = "/night/2026-12-04", path = { "@path": "/b3/form/sum" }, row = [{ id: "list", component: "List", children: { path: "/b3/rows", componentId: "f" } }];
  const ways = [
    ["nothing in it", path, {}, true], ["null", path, { sum: null }, true], ["empty text", path, { sum: "" }, true], ["another name has one", path, { other: "5" }, true],
    ["text", path, { sum: "5" }, false], ["nothing owed", path, { sum: 0 }, false], ["not ticked", path, { sum: false }, false], ["nothing chosen", path, { sum: [] }, false],
    ["fixed in the field", "5", {}, false], ["worked out", { "@call": "juiAdd", args: {} }, {}, false], ["no value named", undefined, {}, false], ["beside the form", { "@path": "/b3/rows" }, {}, false],
    ["in a row", { "@path": "amount" }, {}, false, row], ["a name that is not plain", { "@path": "/b3/form/s~1m" }, {}, false], ["the whole form", { "@path": "/b3/form" }, {}, false],
  ];
  for (const kind of ["TextField", "CheckBox", "DateTimeInput", "MoneyInput", "Select"]) for (const [name, value, form, isHeld, more = []] of ways) for (const isLater of [false, true]) {
    const page = formWorker({ at, kind, value, form, more, isLater });
    await page.look();
    if (isLater) await page.look();
    const says = `R2_F2: ${kind}, ${name}${isLater ? ", with the data alone" : ""}`;
    assert.equal(await page.isHeld(), isHeld, says);
    const before = page.asks.count;
    await page.ahead();
    if (!isHeld) assert.equal(page.asks.count, before, `${says}: not fetched ahead`);
  }
}

// An empty form is held only at an address that names its own night, and only when every part of the page is one that is known.
async function R2_F2_everyOtherFormIsNotKept() {
  const value = { "@path": "/b3/form/sum" }, night = "/night/2026-12-04", spaced = (text) => text.replaceAll('"component":', '"component" :  '), escaped = (text) => text.replaceAll('"component"', String.raw`"\u0063omponent"`);
  for (const at of ["/", "/nights", "/money", "/money/2026-12", "/money/2026-12/gaps", "/night", `${night}/money`, "/posts/1", "/form"]) {
    const page = formWorker({ at, kind: "TextField", value });
    await page.look();
    assert.equal(await page.isHeld(), false, `R2_F2: a form at ${at}`);
  }
  for (const kind of ["Slider", "ChoicePicker", "AutoComplete", "DateRangePicker", "Keypad", "textfield", "RichText", "Texts", "MultiSelect", "Selects", { TextField: {} }, null]) for (const form of [{}, { sum: "5" }]) {
    const page = formWorker({ at: night, kind, value, form });
    await page.look();
    assert.equal(await page.isHeld(), false, `R2_F2: a part that is not known, ${JSON.stringify(kind)}`);
  }
  for (const [form, isHeld] of [[{}, true], [{ sum: "5" }, false]]) {
    const page = formWorker({ at: night, kind: "MoneyInput", value, form, isSplit: true });
    await page.look();
    assert.equal(await page.isHeld(), isHeld, "R2_F2: the fields come in a line of their own");
  }
  for (const written of [spaced, escaped]) for (const [form, isHeld] of [[{}, true], [{ sum: "5" }, false]]) {
    const page = formWorker({ at: night, kind: "MoneyInput", value, form, written });
    await page.look();
    assert.equal(await page.isHeld(), isHeld, "R2_F2: the way it is written says nothing");
  }
}

async function R2_F2_personSwitchRefusesPress() {
  const clock = { now: 1000000 }, waits = deferred(), presses = [], controls = { workers: [] };
  const pressBtn = { id: "btn", component: "Button", action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: "1" } } } };
  const { page } = openWithWorker(async (target, init) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    if (target === "/press") { presses.push(JSON.parse(init.body)); return okResponse(200, '{"outcome":"done","words":"Done."}'); }
    if (url.includes("at=/nights") && !url.includes("ahead=1")) {
      await waits.promise;
      return lookResponse("/nights", "p1", "1111111111111111", "12:00", { me: OTHER, components: [pressBtn, ...navComponents(["/nights"])] });
    }
    return lookResponse(new URLSearchParams(url.slice(6)).get("at"), "p1", "1111111111111111", "12:00", { me: ME, components: [pressBtn, ...navComponents(["/nights"])] });
  }, { controls, Date: { now: () => clock.now }, nowFn: () => clock.now });
  await page.flush(); await drawFirst(page);
  clock.now += 400000;
  page.sendAction({ name: "_go./nights", context: {} }); await page.flush(3);
  page.events.length = 0;
  page.sendAction({ ...makePressAction(RAW(21)), sourceComponentId: "btn" }); await page.flush(2);
  waits.resolve(); await page.flush(6);
  assert.equal(presses.length, 0, "R2_F2: A's waiting press never sent as B");
  assert.equal(controls.workers[0].isStopped, true, "R2_F2: worker stopped for good on person switch");
  assert.equal(page.events.filter((e) => e === "reload").length, 1, "R2_F2: page reloads once on person switch");
  assert.equal(page.parsedLines().filter((l) => l.createSurface).length, 0, "R2_F2: nothing drawn after person switch");
}

async function R2_F3_ownPressFormAndTryEndEmptyWholeStore() {
  for (const kind of ["press", "form", "screens.keep", "screens.drop"]) {
    const clock = { now: 1000000 }, prefetchNights = deferred();
    let version = 1, failNextLook = false;
    const { page } = openWithWorker(async (target) => {
      const url = String(target);
      if (url.endsWith("/js/signs.js")) return okResponse(404, "");
      if (target === "/press") { version = 2; failNextLook = true; return okResponse(200, '{"outcome":"done","words":"Done."}'); }
      if (failNextLook && url.includes("at=/nights") && !url.includes("ahead=1")) { failNextLook = false; return okResponse(503, ""); }
      if (version === 2 && url.includes("at=/nights") && url.includes("ahead=1")) await prefetchNights.promise;
      const at = new URLSearchParams(url.slice(6)).get("at");
      return lookResponse(at, "p1", version === 1 ? "1111111111111111" : "2222222222222222", "12:00", {
        me: ME, components: [{ id: "btn", component: "Button", action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: "1" } } } }, { id: "v", component: "Text", text: `VER_${version}` }, ...navComponents(["/nights", "/other", "/third"])],
      });
    }, { Date: { now: () => clock.now }, nowFn: () => clock.now, loadForm: async () => ({ fill: async (a, tools) => { version = 2; failNextLook = true; await tools.request("/press", undefined, 0, "{}"); await tools.look(a.name.startsWith("screens.") ? "/nights" : undefined); } }) });
    await page.flush(); await drawFirst(page);
    page.sendAction({ name: "_go./nights", context: {} }); await page.flush(2);
    if (kind === "press") page.sendAction({ ...makePressAction(RAW(1)), sourceComponentId: "btn" });
    else page.sendAction({ name: kind === "form" ? "till.count" : kind, surfaceId: "p1", sourceComponentId: "b3__save", context: {} });
    await page.flush();
    page.sendAction({ name: "_go./other", context: {} }); await page.flush();
    page.sendAction({ name: "_go./third", context: {} }); await page.flush();
    page.events.length = 0; clock.now += 10000;
    page.sendAction({ name: "_go./nights", context: {} }); await page.flush(3);
    const firstDraw = page.parsedLines().filter((l) => l.createSurface).map((l) => JSON.stringify(l)).join("");
    prefetchNights.resolve(); await page.flush();
    assert.ok(!firstDraw.includes("VER_1"), `R2_F3 (${kind}): pre-change VER_1 not kept`);
  }
}

async function R2_F4_markChangeShowsOldMarkPageWithAgeAndRenews() {
  const clock = { now: 1000000 }, holdPrefetch = deferred(), renewGate = deferred(), seenLooks = [];
  let ver = 1;
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    seenLooks.push(url);
    const at = new URLSearchParams(url.slice(6)).get("at");
    if (at === "/nights" && url.includes("ahead=1") && ver === 2) await holdPrefetch.promise;
    if (at === "/nights" && !url.includes("ahead=1") && ver === 2) await renewGate.promise;
    return lookResponse(at, "p1", ver === 1 ? "1111111111111111" : "2222222222222222", "12:00", {
      me: ME, components: [{ id: "v", component: "Text", text: `VER_${ver}` }, ...navComponents(["/nights"])],
    });
  }, { Date: { now: () => clock.now }, nowFn: () => clock.now });
  page.marks.push(1); page.every[0].callback(); await page.flush(4); await drawFirst(page);
  ver = 2; page.marks.push(2); page.every[0].callback(); await page.flush(4);
  seenLooks.length = 0; page.events.length = 0;
  page.sendAction({ name: "_go./nights", context: {} }); await page.flush(3);
  fireRenew(page, 0); await page.flush(3);
  const firstDraw = page.parsedLines().filter((l) => l.createSurface).map((l) => JSON.stringify(l)).join("");
  assert.ok(firstDraw.includes("VER_1"), "R2_F4: old-mark page shown while renewing");
  assert.equal(page.elements.get("notice-text").textContent, "", "R2_F4: no words in the first second");
  page.timers.filter((t) => !t.cleared && t.delay === 1000).forEach((t) => t.callback());
  assert.equal(page.elements.get("notice-text").textContent, "From 0 minutes ago. Updating.");
  assert.ok(seenLooks.some((u) => u.includes("at=/nights") && !u.includes("ahead=1") && u.includes("&holds=") && u.includes("&from=/nights")), "R2_F4: renewal sends from and holds");
  renewGate.resolve(); holdPrefetch.resolve(); await page.flush(4);
  assert.equal(page.elements.get("notice-text").textContent, "");
}

async function R2_F6_watchdogWaitsTimeoutPlusSlackAndPings() {
  const calls = [], controls = { workers: [] };
  const readGate = deferred();
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    calls.push(url);
    if (url.includes("at=/nights")) await readGate.promise;
    return lookResponse(new URLSearchParams(url.slice(6)).get("at"), "p1", "1111111111111111", "12:00", { me: ME });
  }, { controls });
  await page.flush(); await drawFirst(page);
  calls.length = 0; page.sendAction({ name: "_go./nights", context: {} }); await page.flush(3);
  for (const t of page.timers.filter((one) => !one.cleared && one.delay === 10000)) t.callback();
  await page.flush(3);
  assert.equal(controls.workers[0].terminated, false, "R2_F6: worker stays alive at 10s");
  assert.equal(calls.filter((u) => u.includes("at=/nights")).length, 1, "R2_F6: no duplicate request at 10s");
  const watchTimer = page.timers.find((one) => !one.cleared && one.delay === 23000);
  assert.ok(watchTimer, "R2_F6: watchdog set to READ_MS + 3000");
  watchTimer.callback();
  await page.flush(4);
  assert.ok(controls.workers[0].posted.some((m) => m.cmd === "ping"), "R2_F6: ping sent after 23s");
  assert.equal(controls.workers[0].terminated, false, "R2_F6: worker answering ping stays alive");
  readGate.resolve(); await page.flush(4);
}

async function R2_F7a_waitingPressReleasedWithNoticeOnEveryExit() {
  for (const mode of ["503", "nav", "401", "watch"]) {
    const clock = { now: 1000000 }, waits = deferred();
    const pressBtn = { id: "btn", component: "Button", action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: "1" } } } };
    let presses = 0;
    const { page } = openWithWorker(async (target) => {
      const url = String(target);
      if (url.endsWith("/js/signs.js")) return okResponse(404, "");
      if (target === "/press") { presses++; return okResponse(200, '{"outcome":"done","words":"Done."}'); }
      if (url.includes("at=/nights") && !url.includes("ahead=1")) {
        await waits.promise;
        if (mode === "503") return okResponse(503, "");
        if (mode === "401") return okResponse(401, "");
      }
      return lookResponse(new URLSearchParams(url.slice(6)).get("at"), "p1", "1111111111111111", "12:00", { me: ME, components: [pressBtn, ...navComponents(["/nights", "/other"])] });
    }, { Date: { now: () => clock.now }, nowFn: () => clock.now });
    page.marks.push(1); await page.flush(); await drawFirst(page);
    if (mode === "watch") { page.every[0].callback(); await page.flush(3); }
    clock.now += 400000; page.sendAction({ name: "_go./nights", context: {} }); await page.flush(3);
    page.events.length = 0; page.sendAction({ ...makePressAction(RAW(7)), sourceComponentId: "btn" }); await page.flush(2);
    if (mode === "nav") { page.sendAction({ name: "_go./other", context: {} }); waits.resolve(); await page.flush(12); }
    else if (mode === "watch") {
      page.holdFeed(true);
      waits.resolve(); await page.flush(3);
      page.marks.push(9); page.every[0].callback(); await page.flush(4);
      page.holdFeed(false); await page.flush(12);
    } else { waits.resolve(); await page.flush(12); }
    if (mode === "401") {
      assert.equal(presses, 0, "R2_F7a (401): press never sent");
      assert.ok(page.parsedLines().some((l) => l.juiAnswered?.press === RAW(7)), "R2_F7a (401): button freed");
      assert.ok(page.elements.get("notice-text").textContent.length > 0, "R2_F7a (401): notice shown");
    } else if (mode === "503") {
      assert.equal(presses, 0, "R2_F7a (503): press waits while 503 fails");
      assert.ok(page.elements.get("notice-text").textContent.length > 0, "R2_F7a (503): connecting notice shown");
    } else {
      assert.equal(presses, 1, `R2_F7a (${mode}): matching press survives and sends`);
    }
  }
}

async function R2_F7c_workerDeathMidRevalidateStillChecksNewPage() {
  const clock = { now: 1000000 }, presses = [], controls = { workers: [] }, hang = deferred();
  const pressBtn = { id: "btn", component: "Button", action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: "1" } } } };
  const { page } = openWithWorker(async (target, init) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    if (target === "/press") { presses.push(JSON.parse(init.body)); return okResponse(200, '{"outcome":"done","words":"Done."}'); }
    if (url.includes("at=/nights") && !url.includes("ahead=1") && !controls.workers[0].terminated) await hang.promise;
    return lookResponse(new URLSearchParams(url.slice(6)).get("at"), "p1", "1111111111111111", "12:00", { me: ME, components: [pressBtn, ...navComponents(["/nights"])] });
  }, { controls, Date: { now: () => clock.now }, nowFn: () => clock.now });
  await page.flush(); await drawFirst(page);
  clock.now += 400000; page.sendAction({ name: "_go./nights", context: {} }); await page.flush(3);
  page.sendAction({ ...makePressAction(RAW(9)), sourceComponentId: "btn" }); await page.flush(2);
  controls.workers[0].crash();
  hang.resolve();
  await page.flush(6);
  assert.equal(presses.length, 1, "R2_F7c: direct fallback whole page validates and sends waiting press");
}

async function R2_F8_stayDiffPreservesFormLinesAndCapturesHere() {
  const formGate = deferred();
  let step = 0, seenHere = null;
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    if (++step === 1) {
      return lookResponse("/posts", "p1", "1111111111111111", "12:00", {
        me: ME, components: [{ id: "b3__bar", component: "FormItem", error: { "@path": "/b3/form/faults/bar" } }],
      });
    }
    if (url.includes("at=/posts")) {
      const head = JSON.stringify({ at: "/posts", title: "Article", how: "stay", surface: "p1", stamp: "1111111111111111", weight: [30, 4864, 35, 0], drop: [], me: ME });
      return okResponse(200, `${head}\n${JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: "p1", path: "/_/as_of", value: "As of 12:01" } })}\n`);
    }
    return lookResponse("/other", "p2", "2222222222222222", "12:02", { me: ME });
  }, { loadForm: async () => { await formGate.promise; return { fill: async (a, tools) => { seenHere = tools.here; } }; } });
  await page.flush(); await drawFirst(page);
  page.sendAction({ name: "_again", context: {} }); await page.flush(4);
  page.sendAction({ name: "till.count", surfaceId: "p1", sourceComponentId: "b3__save", context: { bar: 999 } });
  page.sendAction({ name: "_go./other", context: {} }); await page.flush(4);
  formGate.resolve(); await page.flush(4);
  assert.equal(seenHere?.at, "/posts", "R2_F8: here captured before await import(form.js)");
  assert.ok(seenHere?.lines.some((l) => l.includes("FormItem")), "R2_F8: stay diff preserves FormItem lines");
}

async function R2_F9_secondProbeEmojiDoesNotPrefetchEarly() {
  const emojiGate = deferred(), looks = [];
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) { await emojiGate.promise; return { ...okResponse(200, "signs"), headers: { get: () => "text/javascript" } }; }
    looks.push(url);
    return lookResponse(new URLSearchParams(url.slice(6)).get("at"), "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/nights", "/shifts"]) });
  }, { OffscreenCanvas: makeColourCanvas(), requestIdleCallback: (cb) => queueMicrotask(cb) });
  await page.flush(); await drawFirst(page);
  page.sendAction({ name: "_go./nights", context: {} }); await page.flush(4);
  assert.equal(looks.filter((u) => u.includes("ahead=1")).length, 0, "R2_F9: no prefetch before first probe finishes");
  emojiGate.resolve(); await page.flush(4);
}

async function R2_F10_abortedLookChangesNothing() {
  const abortGate = deferred();
  let calls = 0;
  const w = makeDirectWorker(async (target) => {
    calls++;
    const at = new URLSearchParams(String(target).slice(6)).get("at");
    if (at === "/nights" && calls === 2) {
      await abortGate.promise;
      const head = JSON.stringify({ at: "/nights", title: "N", how: "stay", surface: "p1", stamp: "1111111111111111", weight: [30, 4864, 35, 0], drop: [], me: ME });
      return okResponse(200, `${head}\n${JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: "p1", path: "/_/as_of", value: "As of 12:01" } })}\n`);
    }
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME });
  });
  await w.ask("request", { target: `/look?at=/nights&${LAYOUT}`, parse: true, at: "/nights", layout: LAYOUT });
  const slowLook = w.ask("request", {
    target: `/look?at=/nights&${LAYOUT}`, parse: true, at: "/nights", layout: LAYOUT,
    prevSurface: "p1", prev: { at: "/nights", surface: "p1", stamp: "1111111111111111" },
  });
  await tick(2);
  await w.ask("abort", { id: 2 });
  await w.ask("request", { target: `/look?at=/money&${LAYOUT}`, parse: true, at: "/money", layout: LAYOUT });
  abortGate.resolve();
  await slowLook;
  await tick(2);
  assert.ok(await w.ask("getPage", { at: "/nights", layout: LAYOUT }), "R2_F10: kept /nights untouched by aborted look");
}

async function R2_F12_workerOnlyGetsPagesAndViewer429StopsAhead() {
  const fetched = [];
  const w = makeDirectWorker(async (target) => { fetched.push(String(target)); return okResponse(429, ""); });
  for (const bad of ["/press", "/receipt", "/look?mark", "/ui/000000000000/js/signs.js"]) {
    assert.equal((await w.ask("request", { target: bad })).status, 0, `R2_F12: worker rejects ${bad}`);
  }
  assert.equal(fetched.length, 0);
  let aheadStatus = 429;
  const { page, controls } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    if (url.includes("ahead=1")) { fetched.push(url); return okResponse(aheadStatus, ""); }
    return lookResponse(new URLSearchParams(url.slice(6)).get("at"), "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/nights", "/shifts"]) });
  });
  await page.flush(); await drawFirst(page);
  assert.equal(fetched.length, 1, "R2_F12: first ahead=1 gets 429 and pauses");
  page.sendAction({ name: "_go./nights", context: {} }); await page.flush(4);
  assert.equal(fetched.length, 2, "R2_F12: 429 resumes on next succeeding real look");
  aheadStatus = 400;
  page.sendAction({ name: "_go./shifts", context: {} }); await page.flush(4);
  assert.equal(fetched.length, 3, "R2_F12: ahead=1 gets 400 and turns off");
  controls.workers[0].crash();
  page.sendAction({ name: "_go./nights", context: {} }); await page.flush(4);
  assert.equal(fetched.length, 3, "R2_F12: 400 stays off in session even after restart");
}

async function R3_F1_failedRenewalReleasesWaitingPressWithOneNoticeAndRetryStartsRenewal() {
  for (const status of [503, 0, 429]) {
    const clock = { now: 1000000 }, presses = [], looks = [];
    let gate = deferred();
    const btn = { id: "btn", component: "Button", action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: "1" } } } };
    let failNights = false;
    const { page } = openWithWorker(async (target) => {
      const url = String(target);
      if (url.endsWith("/js/signs.js")) return okResponse(404, "");
      if (target === "/press") { presses.push(1); return okResponse(200, '{"outcome":"done","words":"Done."}'); }
      const at = new URLSearchParams(url.slice(6)).get("at");
      if (at === "/nights" && !url.includes("ahead=1")) {
        looks.push(url);
        if (failNights) { await gate.promise; return okResponse(status, ""); }
      }
      return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: [btn, ...navComponents(["/nights"])] });
    }, { Date: { now: () => clock.now }, nowFn: () => clock.now, marks: [1] });
    await page.flush(); await drawFirst(page);
    clock.now += 120000;
    failNights = true;
    page.sendAction({ name: "_go./nights", context: {} });
    await page.flush(3);
    assert.equal(page.elements.get("notice-text").textContent, "", "under-5m kept page shows no age while renewing");
    page.events.length = 0;
    page.sendAction({ ...makePressAction(RAW(1)), sourceComponentId: "btn" });
    await page.flush(2);
    gate.resolve();
    await page.flush(12);
    if (status === 429) {
      assert.equal(presses.length, 0, "status 429: waiting press stays queued until Retry-After");
      assert.equal(page.elements.get("notice-text").textContent, "", "status 429: silent");
      failNights = false;
      const rt = page.timers.filter((t) => !t.cleared && t.delay === 10000).at(-1);
      assert.ok(rt, "status 429: retry timer scheduled");
      clock.now += 10000;
      rt.callback();
      await page.flush(12);
      assert.equal(presses.length, 1, "status 429: press sent once Retry-After succeeds");
      assert.equal(page.parsedLines().filter((l) => l.juiAnswered?.press === RAW(1)).length, 1);
    } else if (status === 503) {
      assert.equal(presses.length, 0, "status 503: waiting press waits silently under 30s");
      assert.equal(page.elements.get("notice-text").textContent, "", "status 503: silent under 30s");
      failNights = false;
      const beforeLooks = looks.length;
      const rt = page.timers.filter((t) => !t.cleared && t.delay === 1000).at(-1);
      assert.ok(rt, "status 503: 1s retry timer scheduled");
      clock.now += 2000;
      rt.callback();
      await page.flush(12);
      assert.ok(looks.length > beforeLooks, "status 503: retry restarts renewal");
      assert.equal(presses.length, 1, "status 503: waiting press sent once renewal succeeded");
      assert.equal(page.parsedLines().filter((l) => l.juiAnswered?.press === RAW(1)).length, 1);
    } else {
      assert.equal(presses.length, 0, `status ${status}: waiting press waits while offline`);
      assert.equal(page.elements.get("notice-text").textContent, "Connecting again. You see how it was at 12:00.", `status ${status}: one connection notice`);
      failNights = false;
      const beforeLooks = looks.length;
      page.events.length = 0;
      const rt = page.timers.filter((t) => !t.cleared && t.delay >= 1000 && t.delay <= 5000).at(-1);
      assert.ok(rt, `status ${status}: retry timer scheduled`);
      clock.now += Math.max(2000, rt.delay);
      rt.callback();
      await page.flush(12);
      assert.ok(looks.length > beforeLooks, `status ${status}: retry restarts renewal`);
      assert.equal(presses.length, 1, `status ${status}: waiting press sent once renewal succeeded`);
      assert.equal(page.parsedLines().filter((l) => l.juiAnswered?.press === RAW(1)).length, 1);
    }
  }
}

async function R3_F1_twoHundredRandomOrdersKeepEveryInvariant() {
  let seed = 0x51a7c3d1;
  const rand = () => {
    seed = (seed + 0x6d2b79f5) | 0;
    let t = Math.imul(seed ^ (seed >>> 15), 1 | seed);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
  const btn = { id: "btn", component: "Button", action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: "1" } } } };
  const addrs = ["/nights", "/shifts", "/bar"];
  const actions = ["go", "press", "ok", "fail", "offline", "online", "mark", "back", "hide", "show"];
  for (let run = 0; run < 200; run++) {
    const clock = { now: 1000000 }, pending = [], sentPresses = [], pressTags = [], goTags = [];
    const seenAnswers = new Map();
    let online = true, markNum = 1, nextTag = 1, nextSeen = 1;
    const { page } = openWithWorker(async (target, init) => {
      const url = String(target);
      if (url.endsWith("/js/signs.js")) return okResponse(404, "");
      if (target === "/press") {
        sentPresses.push(JSON.parse(init.body).number);
        return okResponse(200, '{"outcome":"done","words":"Done."}');
      }
      const at = new URLSearchParams(url.slice(6)).get("at");
      if (url.includes("ahead=1")) return lookResponse(at, "p1", `${markNum}`.padStart(16, "0"), "12:00", { me: ME, components: [btn, ...navComponents(addrs)] });
      const gate = deferred();
      pending.push({ gate, at, mark: markNum, seen: String(nextSeen) });
      const choice = await gate.promise;
      if (choice === "fail") return okResponse(online ? 503 : 0, "");
      return lookResponse(at, "p1", `${markNum}`.padStart(16, "0"), "12:00", {
        me: ME, components: [{ id: "btn", component: "Button", action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: choice.seen } } } }, ...navComponents(addrs)],
      });
    }, { Date: { now: () => clock.now }, nowFn: () => clock.now, marks: [1], navigator: { onLine: true },
      pressSource: PRESS_SRC.replace("return { add, resume, dropChecks, hasOn, holds: (n) => waited.has(n) };", "globalThis.__waitLen = () => q.filter((x) => x.check && !x.ok).length; return { add, resume, dropChecks, hasOn, holds: (n) => waited.has(n) };") });
    const countAnswers = () => {
      seenAnswers.clear();
      for (const l of page.parsedLines()) {
        const tag = l.juiAnswered?.press;
        if (tag) seenAnswers.set(tag, (seenAnswers.get(tag) ?? 0) + 1);
      }
    };
    const settleAll = async (mode) => {
      let guard = 0;
      while (pending.length && guard++ < 40) {
        const item = pending.shift();
        item.gate.resolve(mode === "fail" ? "fail" : { seen: item.seen });
        await page.flush(3);
      }
      await page.flush(6);
    };
    await page.flush(2);
    await settleAll("ok");
    await drawFirst(page);
    await settleAll("ok");
    for (let step = 0; step < 12; step++) {
      const act = actions[Math.floor(rand() * actions.length)];
      if (act === "go") {
        const at = addrs[Math.floor(rand() * addrs.length)];
        const tag = RAW(nextTag++);
        goTags.push(tag);
        page.sendAction({ name: `_go.${at}`, context: {}, metadata: { extensions: { org_simplesoftware_jui_press: tag } } });
      } else if (act === "press") {
        const tag = RAW(nextTag++);
        pressTags.push(tag);
        page.sendAction({ ...makePressAction(tag), sourceComponentId: "btn" });
      } else if (act === "ok" && pending.length) {
        if (rand() < 0.3) nextSeen++;
        pending.shift().gate.resolve({ seen: String(nextSeen) });
      } else if (act === "fail" && pending.length) {
        pending.shift().gate.resolve("fail");
      } else if (act === "offline") {
        online = false; page.ctx.navigator.onLine = false;
      } else if (act === "online") {
        online = true; page.ctx.navigator.onLine = true; page.online();
      } else if (act === "mark") {
        markNum++; page.marks.push(markNum); page.every[0].callback();
      } else if (act === "back") {
        const tag = RAW(nextTag++);
        goTags.push(tag);
        page.sendAction({ name: "_back./nights", context: {}, metadata: { extensions: { org_simplesoftware_jui_press: tag } } });
      } else if (act === "hide") {
        page.hide(true);
      } else if (act === "show") {
        clock.now += rand() < 0.5 ? 400000 : 1000;
        page.hide(false);
      }
      await page.flush(3);
    }
    await settleAll("ok");
    page.hide(false);
    await page.flush(3);
    for (const t of page.timers.filter((one) => !one.cleared && one.delay >= 1000 && one.delay <= 30000)) {
      t.callback();
      await page.flush(2);
      await settleAll("ok");
    }
    countAnswers();
    assert.equal(new Set(sentPresses).size, sentPresses.length, `seed run ${run}: press sent twice`);
    for (const tag of [...pressTags, ...goTags]) {
      assert.ok((seenAnswers.get(tag) ?? 0) <= 1, `seed run ${run}: tap ${tag} answered ${seenAnswers.get(tag) ?? 0} times`);
    }
    assert.equal(page.ctx.__waitLen?.() ?? 0, 0, `seed run ${run}: press waiting with nothing under way`);
    assert.equal(pending.length, 0, `seed run ${run}: all requests settled`);
  }
}

async function R3_F2_goOvertakenDuringGetPageAnswersTagOnce() {
  const getGate = deferred();
  let holdGet = false;
  const controls = { workers: [], intercept: (msg, w) => {
    if (holdGet && msg.cmd === "getPage") { getGate.promise.then((res) => w.onmessage?.({ data: { id: msg.id, result: res } })); return true; }
    return false;
  } };
  const { page } = openWithWorker(async (target) => {
    if (String(target).endsWith("/js/signs.js")) return okResponse(404, "");
    const at = new URLSearchParams(String(target).slice(6)).get("at");
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/nights"]) });
  }, { controls, marks: [1] });
  await page.flush(); await drawFirst(page);
  page.every.find((one) => one.delay === 10000).callback();
  await page.flush(3);
  holdGet = true;
  page.events.length = 0;
  page.sendAction({ name: "_go./nights", context: {}, metadata: { extensions: { org_simplesoftware_jui_press: RAW(10) } } });
  await page.flush(2);
  page.marks.push(2);
  page.every.find((one) => one.delay === 10000).callback();
  await page.flush(3);
  assert.equal(page.parsedLines().filter((l) => l.juiAnswered?.press === RAW(10)).length, 1, "overtaken go answered immediately");
  getGate.resolve(null);
  await page.flush(4);
  assert.equal(page.parsedLines().filter((l) => l.juiAnswered?.press === RAW(10)).length, 1, "overtaken go answered exactly once");
}

async function R3_F3_waitingPressChecksSameButtonSeenAndChecks() {
  const runCase = async ({ newId = "mine_button", toConfirm = false, seen = "1" }) => {
    const presses = [], gate = deferred();
    let refreshed = false;
    const makeArticle = (id, confirmVal, seenVal) => {
      const head = JSON.stringify({ at: "/knowhow/12", title: "Art", how: "new", surface: "p1", stamp: refreshed ? "2222222222222222" : "1111111111111111", weight: [1, 1, 1, 0], drop: [], me: ME });
      const btn = {
        id, component: "Button",
        "@checks": [{ condition: { "@path": "to_confirm" }, message: "You have read this version." }],
        action: { event: { name: "_press", context: { tap: { "@path": "tap" }, thing: { "@path": "thing" }, seen: { "@path": "seen" }, named: true } } },
      };
      const row = { confirm: confirmVal ? "open" : "read", to_confirm: confirmVal, tap: "knowhow.read", thing: "12", seen: seenVal };
      const line = JSON.stringify({ version: "1.0", createSurface: { surfaceId: "p1", components: [btn, ...navComponents(["/knowhow/12"])], dataModel: { _: { as_of: "12:00" }, article: { rows: [row] }, answers: [] } } });
      return okResponse(200, `${head}\n${line}\n`);
    };
    const { page } = openWithWorker(async (target) => {
      const url = String(target);
      if (url.endsWith("/js/signs.js")) return okResponse(404, "");
      if (target === "/press") { presses.push(1); return okResponse(200, '{"outcome":"done","words":"Done."}'); }
      if (refreshed && url.includes("at=/knowhow/12") && !url.includes("ahead=1")) { await gate.promise; return makeArticle(newId, toConfirm, seen); }
      const at = new URLSearchParams(url.slice(6)).get("at");
      if (at === "/knowhow/12") return makeArticle("mine_button", true, "1");
      return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/knowhow/12"]) });
    }, { marks: [1], Date: { now: () => 1000 }, nowFn: () => 1000 });
    await page.flush(); await drawFirst(page);
    refreshed = true;
    page.sendAction({ name: "_go./knowhow/12", context: {} });
    await page.flush(3);
    page.events.length = 0;
    page.sendAction({ name: "_press", sourceComponentId: "mine_button", context: { tap: "knowhow.read", thing: "12", seen: "1", named: true }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(30) } } });
    await page.flush(2);
    gate.resolve();
    await page.flush(6);
    return { presses: presses.length, notice: page.elements.get("notice-text").textContent, answered: page.parsedLines().filter((l) => l.juiAnswered?.press === RAW(30)).length };
  };
  const falseCheck = await runCase({ toConfirm: false });
  assert.equal(falseCheck.presses, 0, "to_confirm false refuses waiting press");
  assert.equal(falseCheck.notice, "The page has changed. Tap again.");
  assert.equal(falseCheck.answered, 1);
  const diffBtn = await runCase({ newId: "warn_button", toConfirm: true });
  assert.equal(diffBtn.presses, 0, "different button id refuses waiting press");
  assert.equal(diffBtn.notice, "The page has changed. Tap again.");
  const diffSeen = await runCase({ toConfirm: true, seen: "2" });
  assert.equal(diffSeen.presses, 0, "different seen refuses waiting press");
  const ok = await runCase({ toConfirm: true, seen: "1" });
  assert.equal(ok.presses, 1, "same button, same seen, to_confirm true sends waiting press");
}

async function R3_F4a_noKeepAndNoPrefetchBeforeFirstMark() {
  const gate = deferred(), calls = [];
  const w = makeDirectWorker(async (target) => {
    calls.push(String(target));
    if (String(target).includes("at=/nights")) await gate.promise;
    return lookResponse(new URLSearchParams(String(target).slice(6)).get("at"), "p1", "1111111111111111", "12:00", { me: ME });
  }, () => 1000, { workers: [], noMark: true });
  const req = w.ask("request", { target: `/look?at=/nights&${LAYOUT}`, parse: true, at: "/nights", layout: LAYOUT });
  await tick(2);
  await w.ask("setState", { activeMark: "2" });
  gate.resolve();
  await req;
  assert.equal(await w.ask("getPage", { at: "/nights", layout: LAYOUT }), null, "request started before first mark is not kept");

  calls.length = 0;
  const w2 = makeDirectWorker(async (target) => {
    calls.push(String(target));
    return lookResponse(new URLSearchParams(String(target).slice(6)).get("at"), "p1", "1111111111111111", "12:00", { me: ME });
  }, () => 1000, { workers: [], noMark: true });
  await w2.ask("schedulePrefetch", { at: "/", addresses: ["/shifts"], layout: LAYOUT });
  await tick(4);
  assert.equal(calls.length, 0, "prefetch does not start before mark is known");
  await w2.ask("setState", { activeMark: "1" });
  await tick(4);
  assert.equal(calls.length, 1, "prefetch begins once mark is known");
}

async function R3_F4c_backToPageOlderThanFiveMinutesShowsAge() {
  const clock = { now: 1000000 }, gate = deferred();
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    const at = new URLSearchParams(url.slice(6)).get("at");
    if (at === "/nights" && !url.includes("ahead=1")) await gate.promise;
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/nights", "/bar"]) });
  }, { Date: { now: () => clock.now }, nowFn: () => clock.now, marks: [1] });
  await page.flush(); await drawFirst(page);
  clock.now += 1500000;
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush(3);
  fireRenew(page, 0);
  await page.flush(3);
  assert.equal(page.elements.get("notice-text").textContent, "From 25 minutes ago. Updating.");
  page.sendAction({ name: "_go./bar", context: {} });
  await page.flush(3);
  clock.now += 2000;
  page.sendAction({ name: "_back./nights", context: {} });
  await page.flush(3);
  fireRenew(page, 0);
  await page.flush(3);
  assert.equal(page.elements.get("notice-text").textContent, "From 25 minutes ago. Updating.");
  gate.resolve();
  await page.flush(4);
  assert.equal(page.elements.get("notice-text").textContent, "");
}

async function R3_F5_missingOrDifferentMeEmptiesWorkerWholly() {
  const aheads = [], controls = { workers: [] };
  let mode = "money";
  const w = makeDirectWorker(async (target) => {
    const url = String(target);
    const at = new URLSearchParams(url.slice(6)).get("at");
    if (url.includes("ahead=1")) {
      aheads.push(at);
      if (mode === "aheadNoMe") return lookResponse(at, "p1", "1111111111111111", "12:00", {});
      return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME });
    }
    if (mode === "secret") return okResponse(403, "");
    if (mode === "noMeUnknown") {
      const head = JSON.stringify({ at, title: "Unknown", how: "new", surface: "page" });
      const line = JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: "page", value: { _: { read_at: "12:01" }, note: "This sign-in is not known here." } } });
      return okResponse(200, `${head}\n${line}\n`);
    }
    if (mode === "noMeOver") return okResponse(200, `${JSON.stringify({ at, title: "Over", how: "over", surface: "p1" })}\n`);
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/money", "/shifts"]) });
  }, () => 1000, controls);
  for (const kind of ["noMeUnknown", "noMeOver", "aheadNoMe"]) {
    controls.workers[0].events.length = 0;
    mode = "money";
    await w.ask("request", { target: `/look?at=/money&${LAYOUT}`, parse: true, at: "/money", layout: LAYOUT });
    mode = "secret";
    await w.ask("request", { target: `/look?at=/secret&${LAYOUT}`, parse: true, at: "/secret", layout: LAYOUT });
    await w.ask("schedulePrefetch", { at: "/money", addresses: ["/money", "/shifts"], layout: LAYOUT, mark: "1" });
    await tick(4);
    assert.ok(await w.ask("getPage", { at: "/money", layout: LAYOUT }));
    mode = kind;
    if (kind === "aheadNoMe") {
      await w.ask("noteOpened", { at: "/bar" });
      await w.ask("schedulePrefetch", { at: "/money", addresses: ["/bar"], layout: LAYOUT, mark: "2", force: true });
      await tick(4);
      assert.equal(await w.ask("getPage", { at: "/bar", layout: LAYOUT }), null, `${kind}: missing-me page not kept`);
    } else {
      const res = await w.ask("request", { target: `/look?at=/posts&${LAYOUT}&was=${"1".repeat(32)}`, at: "/posts", layout: LAYOUT });
      assert.equal(res.status, 0, `${kind}: missing-me answer never handed on`);
      assert.equal(res.page, undefined, `${kind}: missing-me omits page`);
    }
    assert.deepEqual(controls.workers[0].events.filter((e) => e.event === "person").map((e) => e.me), [null], `${kind}: reports person:null`);
  }
}

async function R3_F6_sameAddressNewVersionKeepsFormSurfaceAndRemapsPut() {
  for (const rename of [false, true]) {
    const formGate = deferred();
    let step = 0, loaded = 0;
    const formSrc = fs.readFileSync(path.resolve(process.cwd(), "apps/club/clubd/page/form.js"), "utf8");
    const { page } = openWithWorker(async (target) => {
      const url = String(target);
      if (url.endsWith("/js/signs.js")) return okResponse(404, "");
      if (target === "/press") { await formGate.promise; return okResponse(200, '{"outcome":"faults","words":"Fix.","faults":{"bar":"Bad"}}'); }
      step++;
      const surface = rename && step > 1 ? "p2" : "p1";
      const drop = rename && step > 1 ? ["p1"] : [];
      const head = JSON.stringify({ at: "/money", title: "Money", how: "new", surface, stamp: `${step}`.padStart(16, "0"), weight: [30, 4864, 35, 0], drop, me: ME });
      const line = JSON.stringify({ version: "1.0", createSurface: { surfaceId: surface, components: [{ id: "b3__bar", component: "FormItem", error: { "@path": "/b3/form/faults/bar" } }], dataModel: { _: { as_of: "As of 12:00" }, answers: [] } } });
      return okResponse(200, `${head}\n${line}\n`);
    }, {
      marks: [1],
      location: { pathname: "/money", search: "", origin: "https://club.example.org", reload() {}, assign() {} },
      loadForm: async () => {
        globalThis.formDevice = { document: { createElement: () => ({}), body: { append() {} } }, setTimeout: () => 0 };
        return import(`data:text/javascript,${encodeURIComponent(`const device = globalThis.formDevice, document = device.document, setTimeout = device.setTimeout;\n${formSrc}\n//${++loaded}`)}`);
      },
    });
    await page.flush(); await drawFirst(page);
    page.every.find((one) => one.delay === 10000).callback();
    await page.flush(3);
    page.events.length = 0;
    page.sendAction({ name: "till.count", surfaceId: "p1", sourceComponentId: "b3__save", context: { bar: 1 } });
    await page.flush(2);
    page.marks.push(2);
    page.every.find((one) => one.delay === 10000).callback();
    await page.flush(4);
    const deleted = page.parsedLines().filter((l) => l.deleteSurface).map((l) => l.deleteSurface.surfaceId);
    assert.deepEqual(deleted, ["p1"], `rename=${rename}: old surface dropped`);
    formGate.resolve();
    await page.flush(6);
    const puts = page.parsedLines().filter((l) => l.updateDataModel?.path === "/b3/form/faults").map((l) => l.updateDataModel.surfaceId);
    assert.deepEqual(puts, ["p2"], `rename=${rename}: form fault update targets new free surface`);
  }
}

async function R3_F7_interruptedPrefetchGoesFirstAndMarkChangeOnlyRefetchesRecent() {
  const aheads = [], menu = ["/nights", "/shifts", "/bar", "/posts"];
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    const at = new URLSearchParams(url.slice(6)).get("at");
    if (url.includes("ahead=1")) aheads.push(at);
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(menu) });
  }, { marks: [1] });
  await page.flush(); await drawFirst(page);
  page.every.find((one) => one.delay === 10000).callback();
  await page.flush(3);
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush(4);
  page.sendAction({ name: "_go./shifts", context: {} });
  await page.flush(4);
  aheads.length = 0;
  page.marks.push(2);
  page.every.find((one) => one.delay === 10000).callback();
  await page.flush(8);
  assert.deepEqual(aheads, ["/nights"], `mark change refetches only recent pages, got: ${aheads.join(",")}`);

  const calls = [], gate = deferred();
  const w = makeDirectWorker(async (target, init) => {
    const at = new URLSearchParams(String(target).slice(6)).get("at");
    calls.push(at);
    if (calls.length === 1) { await gate.promise; return okResponse(0, ""); }
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME });
  });
  await w.ask("schedulePrefetch", { at: "/", addresses: ["/nights", "/shifts"], layout: LAYOUT, mark: "1" });
  await tick(3);
  await w.ask("setState", { userLook: true });
  gate.resolve();
  await tick(3);
  await w.ask("setState", { userLook: false });
  await tick(3);
  assert.deepEqual(calls, ["/nights", "/nights"], "interrupted prefetch returns to front of line");
}

async function R3_F8_aheadFailureOrTimeoutStopsPrefetchUntilRealLookSucceeds() {
  for (const kind of ["timeout", "503"]) {
    const clock = makeFakeClockTimers(1000), calls = [];
    let failAhead = true, failReal = true;
    const w = makeDirectWorker(async (target, init) => {
      const url = String(target), at = new URLSearchParams(url.slice(6)).get("at");
      if (url.includes("ahead=1")) {
        calls.push(at);
        if (failAhead && kind === "timeout") {
          return new Promise((resolve, reject) => init.signal.addEventListener("abort", () => reject(new Error("aborted"))));
        }
        if (failAhead && kind === "503") return okResponse(503, "");
      } else if (failReal) return okResponse(503, "");
      return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME });
    }, clock.nowFn, { workers: [], setTimeoutFn: clock.setTimeoutFn, clearTimeoutFn: clock.clearTimeoutFn });
    await w.ask("schedulePrefetch", { at: "/", addresses: ["/nights", "/shifts"], layout: LAYOUT, mark: "1" });
    await tick(4);
    if (kind === "timeout") { clock.advance(25000); await tick(4); }
    assert.equal(calls.length, 1, `${kind}: stops fetching ahead immediately`);
    await w.ask("schedulePrefetch", { at: "/", addresses: ["/nights", "/shifts"], layout: LAYOUT, mark: "1" });
    await tick(4);
    assert.equal(calls.length, 1, `${kind}: stays stopped without succeeding real look`);
    await w.ask("request", { target: `/look?at=/bar&${LAYOUT}`, parse: true, at: "/bar", layout: LAYOUT });
    await w.ask("schedulePrefetch", { at: "/bar", addresses: ["/nights", "/shifts"], layout: LAYOUT, mark: "1" });
    await tick(4);
    assert.equal(calls.length, 1, `${kind}: failed real look does not resume fetching ahead`);
    failAhead = false; failReal = false;
    await w.ask("request", { target: `/look?at=/bar&${LAYOUT}`, parse: true, at: "/bar", layout: LAYOUT });
    await w.ask("schedulePrefetch", { at: "/bar", addresses: ["/nights", "/shifts"], layout: LAYOUT, mark: "1" });
    await tick(4);
    assert.equal(calls.length, 2, `${kind}: succeeding real look resumes fetching ahead`);
  }
}

async function R6_F1_F2_keptRenewalSendsFromHoldsStayAndNew() {
  const looks = [];
  let mode = "stay", serial = 1;
  const renewGate = deferred();
  let gateStay = false;
  const clock = { now: 1000 };
  const { page, jui } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    looks.push(url);
    const asked = new URLSearchParams(url.slice(6)), at = asked.get("at");
    const holds = (asked.get("holds") ?? "").split(",").filter(Boolean).map((one) => one.split(".")[0]);
    if (at === "/nights" && !url.includes("ahead=1") && holds.length && mode === "stay") {
      if (gateStay) await renewGate.promise;
      const surface = holds.at(-1);
      const head = JSON.stringify({ at, title: "Nights", how: "stay", surface, stamp: "1111111111111111", weight: [30, 35, 400, 1000], drop: [], me: ME });
      const l1 = JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: surface, path: "/_", value: { as_of: "As of 12:05" } } });
      const l2 = JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: surface, path: "/b1", value: { rows: [{ label: "Fresh" }] } } });
      return okResponse(200, `${head}\n${l1}\n${l2}\n`);
    }
    let free = 1;
    while (holds.includes(`p${free}`)) free++;
    const surface = `p${free}`;
    const stamp = mode === "new" && at === "/nights" && !url.includes("ahead=1") ? "2222222222222222" : "1111111111111111";
    const drop = mode === "new" && at === "/nights" && !url.includes("ahead=1") ? holds : [];
    const head = JSON.stringify({ at, title: at, how: "new", surface, stamp, weight: [30, 35, 400, 1000], drop, me: ME });
    const comps = [...navComponents(["/nights", "/shifts"])];
    const line = JSON.stringify({
      version: "1.0",
      createSurface: { surfaceId: surface, components: comps, dataModel: { _: { as_of: `As of 12:0${serial++}` }, b1: { rows: [{ label: "Old" }] }, answers: [] } },
    });
    const dels = drop.map((id) => JSON.stringify({ version: "1.0", deleteSurface: { surfaceId: id } }));
    return okResponse(200, `${head}\n${line}\n${dels.join("\n")}${dels.length ? "\n" : ""}`);
  }, { Date: { now: () => clock.now }, nowFn: () => clock.now });
  await page.flush(); await drawFirst(page);
  looks.length = 0; page.events.length = 0; gateStay = true; clock.now += 6000;
  page.sendAction({ name: "_go./nights", context: {}, metadata: { extensions: { org_simplesoftware_jui_press: RAW(51) } } });
  await page.flush(4);
  fireRenew(page);
  await page.flush(4);
  assert.ok(page.parsedLines().some((l) => l.createSurface?.surfaceId === "p2"), "kept page drawn first");
  const realLooks = looks.filter((u) => !u.includes("ahead=1"));
  assert.equal(realLooks.length, 1, `unexpected looks: ${looks.join(" | ")}`);
  assert.match(realLooks[0], /&from=\/nights&holds=p2\.1111111111111111\.30\.35\.400\.1000/, "F1: renewal sends from and holds");
  page.events.length = 0;
  renewGate.resolve();
  await page.flush(4);
  const renewLines = page.parsedLines();
  assert.equal(renewLines.filter((l) => l.createSurface).length, 0, "F2: same-stamp stay emits no createSurface");
  assert.equal(renewLines.filter((l) => l.deleteSurface).length, 0, "F2: same-stamp stay emits no deleteSurface");
  assert.ok(renewLines.some((l) => l.updateDataModel?.path === "/b1" && l.updateDataModel.surfaceId === "p2"), "F2: data fed onto standing surface");
  assert.deepEqual(jui.faults, [], "F1: no JUI faults on stay renewal");

  mode = "new";
  page.sendAction({ name: "_go./shifts", context: {} });
  await page.flush();
  looks.length = 0; page.events.length = 0; clock.now += 6000;
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush();
  fireRenew(page);
  await page.flush();
  assert.ok(looks[0].includes("&from=/nights&holds="), "F1: renewal sends from and holds before new stamp");
  assert.deepEqual(jui.faults, [], "F1: no JUI faults on new-stamp replacement");
  assert.equal(jui.active.size, 1, "F1: old surface dropped after replacement");
}

async function R6_F2_waitingPressCheckedOnStayOverOldData() {
  const runCase = async ({ seen = "1", thing = "12", toConfirm = true, absOk = true }) => {
    const clock = { now: 1000000 }, presses = [], gate = deferred();
    let renew = false;
    const btn = {
      id: "mine_button", component: "Button",
      "@checks": [
        { condition: { "@path": "to_confirm" }, message: "No." },
        { condition: { "@path": "/flag/ok" }, message: "No." },
      ],
      action: { event: { name: "_press", context: { tap: { "@path": "tap" }, thing: { "@path": "thing" }, seen: { "@path": "seen" }, named: true } } },
    };
    const makeRow = (s, th, tc) => ({ to_confirm: tc, tap: "knowhow.read", thing: th, seen: s });
    const { page } = openWithWorker(async (target) => {
      const url = String(target);
      if (url.endsWith("/js/signs.js")) return okResponse(404, "");
      if (target === "/press") { presses.push(1); return okResponse(200, '{"outcome":"done","words":"Done."}'); }
      const asked = new URLSearchParams(url.slice(6)), at = asked.get("at");
      const holds = (asked.get("holds") ?? "").split(",").filter(Boolean).map((one) => one.split(".")[0]);
      if (renew && at === "/knowhow/12" && !url.includes("ahead=1")) {
        await gate.promise;
        const surface = holds.at(-1) || "p2";
        const head = JSON.stringify({ at, title: "Art", how: "stay", surface, stamp: "1111111111111111", weight: [30, 35, 400, 1000], drop: [], me: ME });
        const l1 = JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: surface, path: "/_", value: { as_of: "As of 12:05" } } });
        const l2 = JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: surface, path: "/b1", value: { rows: [makeRow(seen, thing, toConfirm)] } } });
        const l3 = JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: surface, path: "/flag", value: { ok: absOk } } });
        return okResponse(200, `${head}\n${l1}\n${l2}\n${l3}\n`);
      }
      let free = 1;
      while (holds.includes(`p${free}`)) free++;
      const surface = `p${free}`;
      const head = JSON.stringify({ at, title: "Art", how: "new", surface, stamp: "1111111111111111", weight: [30, 35, 400, 1000], drop: holds, me: ME });
      const dataModel = { _: { as_of: "As of 12:00" }, b1: { rows: [makeRow("1", "12", true)] }, flag: { ok: true }, answers: [] };
      const line = JSON.stringify({ version: "1.0", createSurface: { surfaceId: surface, components: [btn, ...navComponents(["/knowhow/12"])], dataModel } });
      const dels = holds.map((id) => JSON.stringify({ version: "1.0", deleteSurface: { surfaceId: id } }));
      return okResponse(200, `${head}\n${line}\n${dels.join("\n")}${dels.length ? "\n" : ""}`);
    }, { Date: { now: () => clock.now }, nowFn: () => clock.now, marks: [1] });
    await page.flush(); await drawFirst(page);
    renew = true;
    page.sendAction({ name: "_go./knowhow/12", context: {} });
    await page.flush(3);
    page.events.length = 0;
    page.sendAction({
      name: "_press", sourceComponentId: "mine_button",
      context: { tap: "knowhow.read", thing: "12", seen: "1", named: true },
      metadata: { extensions: { org_simplesoftware_jui_press: RAW(60) } },
    });
    await page.flush(2);
    gate.resolve();
    await page.flush(6);
    return { presses: presses.length, notice: page.elements.get("notice-text").textContent };
  };
  assert.equal((await runCase({ seen: "2" })).presses, 0, "stay with changed seen refuses press");
  assert.equal((await runCase({ thing: "13" })).presses, 0, "stay with changed thing refuses press");
  assert.equal((await runCase({ toConfirm: false })).presses, 0, "stay with relative @check false refuses press");
  assert.equal((await runCase({ absOk: false })).presses, 0, "stay with absolute @check false refuses press");
  assert.equal((await runCase({})).presses, 1, "stay with matching data sends press");
}

async function R6_storeKeepsPageAfterStayAndDropsDeletesAndKeepsFormFlags() {
  let version = 1;
  const w = makeDirectWorker(async (target) => {
    const url = String(target), at = new URLSearchParams(url.slice(6)).get("at");
    if (at === "/form") {
      const head = JSON.stringify({ at, title: "F", how: version === 1 ? "new" : "stay", surface: "p1", stamp: "1111111111111111", weight: [10, 10, 100, 100], drop: [], me: ME });
      if (version === 1) return okResponse(200, `${head}\n${JSON.stringify({ version: "1.0", createSurface: { surfaceId: "p1", components: [{ id: "f", component: "TextField" }], dataModel: { _: { as_of: "12:00" } } } })}\n`);
      return okResponse(200, `${head}\n${JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: "p1", path: "/_", value: { as_of: "12:01" } } })}\n`);
    }
    if (version === 1) {
      const head = JSON.stringify({ at, title: "N", how: "new", surface: "p1", stamp: "1111111111111111", weight: [10, 10, 100, 100], drop: ["p9"], me: ME });
      const cs = JSON.stringify({ version: "1.0", createSurface: { surfaceId: "p1", components: [], dataModel: { _: { as_of: "12:00" }, b1: { v: 1 } } } });
      const dl = JSON.stringify({ version: "1.0", deleteSurface: { surfaceId: "p9" } });
      return okResponse(200, `${head}\n${cs}\n${dl}\n`);
    }
    const head = JSON.stringify({ at, title: "N", how: "stay", surface: "p2", stamp: version === 9 ? "9999999999999999" : "1111111111111111", weight: [10, 10, 100, 100], drop: [], me: ME });
    const l1 = JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: "p2", path: "/_", value: { as_of: `12:0${version}` } } });
    const l2 = JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: "p2", path: "/b1", value: { v: version } } });
    return okResponse(200, `${head}\n${l1}\n${l2}\n`);
  });
  await w.ask("request", { target: `/look?at=/nights&${LAYOUT}`, parse: true, at: "/nights", layout: LAYOUT });
  const k0 = await w.ask("getPage", { at: "/nights", layout: LAYOUT });
  assert.ok(k0.page.lines.every((l) => !l.includes('"deleteSurface"')), "store strips deleteSurface lines");
  version = 2;
  await w.ask("request", { target: `/look?at=/nights&${LAYOUT}`, parse: true, at: "/nights", layout: LAYOUT, held: [{ at: "/nights", surface: "p2", stamp: "1111111111111111", weight: [10, 10, 100, 100] }] });
  const k1 = await w.ask("getPage", { at: "/nights", layout: LAYOUT });
  assert.equal(k1.page.lines.length, 3, "stay keeps createSurface + last updateDataModel per path");
  assert.ok(k1.page.lines[0].includes('"createSurface"'));
  assert.ok(k1.page.lines[2].includes('"v":2'));
  version = 3;
  await w.ask("request", { target: `/look?at=/nights&${LAYOUT}`, parse: true, at: "/nights", layout: LAYOUT, held: [{ at: "/nights", surface: "p2", stamp: "1111111111111111", weight: [10, 10, 100, 100] }] });
  const k2 = await w.ask("getPage", { at: "/nights", layout: LAYOUT });
  assert.equal(k2.page.lines.length, 3, "second stay replaces previous updateDataModel lines");
  assert.ok(k2.page.lines[2].includes('"v":3'));
  version = 9;
  await w.ask("request", { target: `/look?at=/nights&${LAYOUT}`, parse: true, at: "/nights", layout: LAYOUT, held: [{ at: "/nights", surface: "p2", stamp: "1111111111111111", weight: [10, 10, 100, 100] }] });
  assert.equal(await w.ask("getPage", { at: "/nights", layout: LAYOUT }), null, "stay with mismatched stamp drops kept entry");

  version = 1;
  await w.ask("request", { target: `/look?at=/form&${LAYOUT}`, parse: true, at: "/form", layout: LAYOUT });
  version = 2;
  await w.ask("request", { target: `/look?at=/form&${LAYOUT}`, parse: true, at: "/form", layout: LAYOUT, held: [{ at: "/form", surface: "p1", stamp: "1111111111111111", weight: [10, 10, 100, 100] }] });
  let prefetchedForm = 0;
  const w2 = makeDirectWorker(async (t) => { prefetchedForm++; return lookResponse("/form", "p1", "1111111111111111", "12:00", { me: ME, components: [{ id: "f", component: "TextField", value: "a value of the server" }] }); });
  await w2.ask("request", { target: `/look?at=/form&${LAYOUT}`, parse: true, at: "/form", layout: LAYOUT });
  await w2.ask("request", { target: `/look?at=/form&${LAYOUT}`, parse: true, at: "/form", layout: LAYOUT, held: [{ at: "/form", surface: "p1", stamp: "1111111111111111", weight: [10, 10, 100, 100] }] });
  prefetchedForm = 0;
  await w2.ask("schedulePrefetch", { at: "/", addresses: ["/form"], layout: LAYOUT, mark: "1" });
  await tick(4);
  assert.equal(prefetchedForm, 0, "stay does not clear formPages flag");
}

async function R6_F3_heavyKeptPageDropsOldFirstAcrossAllFourLimits() {
  const cases = [
    ["components", () => ({ comps: Array.from({ length: 300 }, (_, i) => ({ id: `t${i}`, component: "Text", text: "a" })), model: { _: { as_of: "12:00" } }, weight: [300, 3, 100, 10000] })],
    ["values", () => ({ comps: [], model: { _: { as_of: "12:00" }, arr: Array.from({ length: 1100 }, () => 1) }, weight: [1, 1103, 100, 100] })],
    ["bytes", () => ({ comps: [], model: { _: { as_of: "12:00" }, big: "x".repeat(18000) }, weight: [1, 4, 18100, 100] })],
    ["kept", () => ({ comps: Array.from({ length: 26 }, (_, i) => ({ id: `b${i}`, component: "Button", label: "a".repeat(1700) })), model: { _: { as_of: "12:00" } }, weight: [26, 3, 100, 45000] })],
  ];
  for (const [name, build] of cases) {
    const heavy = build();
    const { page, jui } = openWithWorker(async (target) => {
      const url = String(target);
      if (url.endsWith("/js/signs.js")) return okResponse(404, "");
      const asked = new URLSearchParams(url.slice(6)), at = asked.get("at");
      const holds = (asked.get("holds") ?? "").split(",").filter(Boolean).map((one) => one.split(".")[0]);
      let free = 1;
      while (holds.includes(`p${free}`)) free++;
      const surface = `p${free}`;
      const head = JSON.stringify({ at, title: at, how: "new", surface, stamp: "1111111111111111", weight: heavy.weight, drop: holds, me: ME });
      const cs = JSON.stringify({ version: "1.0", createSurface: { surfaceId: surface, components: [...heavy.comps, ...navComponents(["/heavy"])], dataModel: heavy.model } });
      const dels = holds.map((id) => JSON.stringify({ version: "1.0", deleteSurface: { surfaceId: id } }));
      return okResponse(200, `${head}\n${dels.join("\n")}${dels.length ? "\n" : ""}${cs}\n`);
    });
    await page.flush(); await drawFirst(page);
    page.events.length = 0;
    page.sendAction({ name: "_go./heavy", context: {} });
    await page.flush();
    assert.deepEqual(jui.faults, [], `F3 (${name}): fake JUI accepted heavy kept page`);
    const lines = page.parsedLines();
    const delIdx = lines.findIndex((l) => l.deleteSurface?.surfaceId === "p1");
    const creIdx = lines.findIndex((l) => l.createSurface?.surfaceId === "p2");
    assert.ok(delIdx >= 0 && creIdx > delIdx, `F3 (${name}): old surface deleted before createSurface`);
  }
}

async function R6_F3_weightBoundariesAndParentKeptAndBackThroughStore() {
  const mk = (at, weight, parent) => {
    const head = JSON.stringify({ at, title: at, how: "new", surface: "p1", stamp: "1111111111111111", weight, drop: [], me: ME });
    const comps = parent ? [{ id: "_back", component: "Button", action: { event: { name: `_back.${parent}` } } }] : [];
    return okResponse(200, `${head}\n${JSON.stringify({ version: "1.0", createSurface: { surfaceId: "p1", components: comps, dataModel: { _: { as_of: "12:00" } } } })}\n`);
  };
  const limits = [[512, 0], [2047, 1], [32768, 2], [81920, 3]];
  const w = makeDirectWorker(async (t) => {
    const at = new URLSearchParams(String(t).slice(6)).get("at");
    const idx = Number(at.slice(2, 3));
    const over = at.endsWith("over");
    const weight = [0, 0, 0, 0];
    weight[idx] = over ? 101 : 100;
    return mk(at, weight, "/parent");
  });
  for (const [max, idx] of limits) {
    const baseWeight = [0, 0, 0, 0];
    baseWeight[idx] = max - 100;
    const held = [{ at: "/parent", surface: "p1", stamp: "1111111111111111", weight: baseWeight }];
    await w.ask("request", { target: `/look?at=/p${idx}fit&${LAYOUT}`, parse: true, at: `/p${idx}fit`, layout: LAYOUT });
    await w.ask("request", { target: `/look?at=/p${idx}over&${LAYOUT}`, parse: true, at: `/p${idx}over`, layout: LAYOUT });
    const fit = await w.ask("getPage", { at: `/p${idx}fit`, layout: LAYOUT, held });
    const over = await w.ask("getPage", { at: `/p${idx}over`, layout: LAYOUT, held });
    assert.equal(fit.page.dropFirst, false, `limit ${idx} exact fits beside parent`);
    assert.deepEqual([...fit.page.keep], ["p1"], `limit ${idx} exact keeps parent`);
    assert.equal(over.page.dropFirst, true, `limit ${idx} + 1 drops old first`);
    assert.deepEqual([...over.page.keep], [], `limit ${idx} + 1 drops parent`);
  }

  const looks = [], clock = makeFakeClockTimers(1000), popListeners = new Map();
  let curLoc = "/posts";
  const { page, jui } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    looks.push(url);
    const asked = new URLSearchParams(url.slice(6)), at = asked.get("at"), from = asked.get("from");
    const holds = (asked.get("holds") ?? "").split(",").filter(Boolean).map((one) => one.split(".")[0]);
    if (from === at && holds.length && !url.includes("ahead=1")) {
      const surface = holds.at(-1);
      const head = JSON.stringify({ at, title: at, how: "stay", surface, stamp: "1111111111111111", weight: [30, 35, 400, 1000], drop: [], me: ME });
      return okResponse(200, `${head}\n${JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: surface, path: "/_", value: { as_of: "12:01" } } })}\n`);
    }
    let free = 1;
    while (holds.includes(`p${free}`)) free++;
    const surface = `p${free}`;
    const parent = at === "/child" ? "/nights" : "";
    const comps = [...navComponents(["/other", "/nights", "/child", "/posts"]), ...(parent ? [{ id: "_back", component: "Button", action: { event: { name: `_back.${parent}` } } }] : [])];
    const head = JSON.stringify({ at, title: at, how: "new", surface, stamp: "1111111111111111", weight: [30, 35, 400, 1000], drop: [], me: ME });
    const line = JSON.stringify({ version: "1.0", createSurface: { surfaceId: surface, components: comps, dataModel: { _: { as_of: "12:00" }, answers: [] } } });
    return okResponse(200, `${head}\n${line}\n`);
  }, {
    nowFn: clock.nowFn, Date: { now: clock.nowFn },
    controls: { workers: [], setTimeoutFn: clock.setTimeoutFn, clearTimeoutFn: clock.clearTimeoutFn },
    location: { get pathname() { return curLoc; }, search: "", origin: "https://club.example.org", reload() {}, assign() {} },
    history: { state: null, replaceState(s, t, u) { curLoc = String(u).replace("https://club.example.org", ""); }, pushState(s, t, u) { curLoc = String(u); }, back() {} },
    addEventListener(name, fn) { popListeners.set(name, fn); },
  });
  await page.flush(); await drawFirst(page);
  for (let i = 0; i < 4; i++) { clock.advance(400); await page.flush(4); }
  page.events.length = 0;
  page.sendAction({ name: "_go./other", context: {} });
  await page.flush();
  const linesNonParent = page.parsedLines();
  const creOther = linesNonParent.findIndex((l) => l.createSurface?.surfaceId === "p2");
  const delPosts = linesNonParent.findIndex((l) => l.deleteSurface?.surfaceId === "p1");
  assert.ok(creOther >= 0 && delPosts > creOther, "kept non-parent fits: new lines first, then old dropped");
  assert.deepEqual([...jui.active.keys()], ["p2"], "no non-parent stays below kept page");

  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush();
  page.events.length = 0;
  page.sendAction({ name: "_go./child", context: {} });
  await page.flush();
  assert.equal(jui.active.size, 2, "parent stays below kept child when it fits");

  page.sendAction({ name: "_back./nights", context: {} });
  await page.flush();
  assert.equal(jui.active.size, 1, "Back to standing parent pops child");

  page.sendAction({ name: "_go./other", context: {} });
  await page.flush();
  clock.advance(6000);
  looks.length = 0; page.events.length = 0;
  page.sendAction({ name: "_back./nights", context: {} });
  await page.flush();
  fireRenew(page);
  await page.flush();
  assert.ok(page.parsedLines().some((l) => l.createSurface), "Back to dropped page served from store");
  assert.ok(looks[0].includes("at=/nights") && looks[0].includes("&holds="), "Back from store revalidates with holds");

  clock.advance(6000);
  looks.length = 0; page.events.length = 0;
  curLoc = "/posts";
  popListeners.get("popstate")?.();
  await page.flush();
  fireRenew(page);
  await page.flush();
  assert.ok(page.parsedLines().some((l) => l.createSurface), "popstate Back to dropped page served from store");
  assert.ok(looks[0].includes("at=/posts") && looks[0].includes("&holds="), "popstate Back from store revalidates with holds");
}

const FIRST_NUM = 1800000000000001;
const numbered = (answer, n) => ({ ...answer, headers: { get: (k) => (k === "request-number" ? (n ? String(n) : null) : answer.headers.get(k)) } });
const articleResp = (at, surface, stamp, row, id = "mine_button", extraLines = []) => {
  const head = JSON.stringify({ at, title: "Art", how: "new", surface, stamp, weight: [1, 1, 1, 0], drop: [], me: ME });
  const btn = {
    id, component: "Button",
    "@checks": [{ condition: { "@path": "to_confirm" }, message: "You have read this version." }],
    action: { event: { name: "_press", context: { tap: { "@path": "tap" }, thing: { "@path": "thing" }, seen: { "@path": "seen" }, named: true } } },
  };
  const create = JSON.stringify({
    version: "1.0",
    createSurface: { surfaceId: surface, components: [btn, ...navComponents([at])], dataModel: { _: { as_of: "12:00" }, article: { rows: [row] }, answers: [] } },
  });
  return okResponse(200, [head, create, ...extraLines].join("\n") + "\n");
};

async function R7_F1_aheadPersonSwitchTerminatesAndReloadsOnce() {
  const presses = [], looks = [], gate = deferred(), storage = makeStorage();
  storage.setItem(`was.${NUMBER(91)}`, JSON.stringify({ t: 1000, m: ME, p: "/posts", n: "Art", s: "" }));
  const btn = { id: "btn", component: "Button", action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: "1" } } } };
  const controls = { workers: [] };
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    if (target === "/press") { presses.push(1); return okResponse(200, '{"outcome":"done"}'); }
    looks.push(url);
    if (url.includes("ahead=1")) { await gate.promise; return lookResponse("/nights", "p2", "2222222222222222", "12:01", { me: OTHER }); }
    return lookResponse("/posts", "p1", "1111111111111111", "12:00", { me: ME, components: [btn, ...navComponents(["/nights"])] });
  }, { marks: [1], controls, localStorage: storage, Date: { now: () => 1000 }, nowFn: () => 1000 });
  await page.flush(); await drawFirst(page);
  page.every.find((one) => one.delay === 10000).callback();
  await page.flush(3);
  page.events.length = 0; looks.length = 0;
  gate.resolve();
  await page.flush(6);
  assert.equal(controls.workers[0].isStopped, true, "R7_F1: worker stopped for good");
  assert.equal(page.events.filter((e) => e === "reload").length, 1, "R7_F1: reloaded once");
  page.sendAction({ ...makePressAction(RAW(1)), sourceComponentId: "btn" });
  page.sendAction({ name: "_again", context: {} });
  await page.flush(4);
  assert.equal(presses.length, 0, "R7_F1: no press sent after switch");
  assert.equal(looks.length, 0, "R7_F1: no look sent after switch");
  assert.equal(page.parsedLines().length, 0, "R7_F1: nothing drawn after switch");
  assert.equal(page.events.filter((e) => e === "reload").length, 1, "R7_F1: still reloaded once");
  assert.equal(storage.getItem(`was.${NUMBER(91)}`) !== null, true, "R7_F1: note stays untouched under person A");
}

async function R7_F2_askPersonSwitchMidLookTerminatesWithoutDrawingA() {
  const clock = { now: 1000 }, lookGate = deferred(), storage = makeStorage(), numA = NUMBER(55);
  storage.setItem(`was.${numA}`, JSON.stringify({ t: 1000, m: ME, p: "/posts", n: "Art", s: "" }));
  let holdBar = false, barCalls = 0;
  const controls = { workers: [] };
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    const at = new URLSearchParams(url.slice(6)).get("at");
    if (at === "/bar" && holdBar) {
      if (++barCalls === 1) { await lookGate.promise; return lookResponse("/bar", "p3", "3333333333333333", "12:02", { me: ME }); }
      return lookResponse("/bar", "p2", "2222222222222222", "12:01", { me: OTHER });
    }
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/bar"]) });
  }, { marks: [1], controls, localStorage: storage, Date: { now: () => clock.now }, nowFn: () => clock.now });
  await page.flush(); await drawFirst(page);
  holdBar = true;
  clock.now += 6000;
  page.events.length = 0;
  page.sendAction({ name: "_go./bar", context: {} });
  await page.flush(4);
  fireRenew(page);
  await page.flush(2);
  page.hide(true);
  page.hide(false);
  await page.flush(4);
  lookGate.resolve();
  await page.flush(6);
  assert.equal(controls.workers[0].isStopped, true, "R7_F2: worker stopped for good");
  assert.equal(page.events.filter((e) => e === "reload").length, 1, "R7_F2: reloaded once");
  assert.equal(page.parsedLines().some((l) => l.createSurface?.surfaceId === "p3"), false, "R7_F2: A page never drawn");
  assert.equal(controls.workers[0].posted.filter((m) => m.cmd === "clear").length, 0, "R7_F2: no in-place clear");
}

async function R7_F3_aheadMissingMeReloadsAndSendsNoNotes() {
  const storage = makeStorage(), numA = NUMBER(99), looks = [], gate = deferred();
  storage.setItem(`was.${numA}`, JSON.stringify({ t: 1000, m: ME, p: "/posts", n: "Art", s: "" }));
  const controls = { workers: [] };
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    looks.push(url);
    if (url.includes("ahead=1")) { await gate.promise; return lookResponse("/nights", "p2", "2222222222222222", "12:01", {}); }
    return lookResponse("/posts", "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/nights"]) });
  }, { marks: [1], controls, localStorage: storage, Date: { now: () => 1000 }, nowFn: () => 1000 });
  await page.flush(); await drawFirst(page);
  page.events.length = 0; looks.length = 0;
  gate.resolve();
  await page.flush(6);
  page.sendAction({ name: "_again", context: {} });
  await page.flush(4);
  assert.equal(controls.workers[0].isStopped, true, "R7_F3: worker stopped for good");
  assert.equal(page.events.filter((e) => e === "reload").length, 1, "R7_F3: reloaded once");
  assert.equal(looks.some((u) => u.includes(`was=${numA}`)), false, "R7_F3: A notes never sent");
  assert.equal(storage.getItem(`was.${numA}`) !== null, true, "R7_F3: note stays under person A");
}

async function R7_D1_markPressFormAndDirectOtherMeReloadOnce() {
  for (const kind of ["mark", "press", "form", "directLook", "directNoMe"]) {
    let switchNow = false;
    const controls = { workers: [] };
    const { page } = openWithWorker(async (target) => {
      const url = String(target);
      if (url.endsWith("/js/signs.js")) return okResponse(404, "");
      if (target === "/press") return okResponse(200, JSON.stringify({ outcome: "done", me: OTHER }));
      if (switchNow && kind === "directLook") return lookResponse("/nights", "p2", "2222222222222222", "12:01", { me: OTHER });
      if (switchNow && kind === "directNoMe") return lookResponse("/nights", "p2", "2222222222222222", "12:01", {});
      return lookResponse("/posts", "p1", "1111111111111111", "12:00", { me: ME });
    }, {
      controls, marks: [1],
      loadForm: async () => ({ fill: async (a, tools) => { await tools.request("/press", undefined, 0, JSON.stringify({ tap: a.name })); } }),
    });
    await page.flush(); await drawFirst(page);
    if (kind === "directLook" || kind === "directNoMe") {
      controls.workers[0].crash();
      controls.workers[1].crash();
      controls.workers[2].crash();
      await page.flush();
    }
    page.events.length = 0; switchNow = true;
    if (kind === "mark") {
      const origFetch = page.ctx.fetch;
      page.ctx.fetch = async (t, i) => (t === "/look?mark" ? okResponse(200, JSON.stringify({ mark: 2, me: OTHER })) : origFetch(t, i));
      page.every.find((one) => one.delay === 10000).callback();
    } else if (kind === "press") {
      page.sendAction(makePressAction(RAW(1)));
    } else if (kind === "form") {
      page.sendAction({ name: "till.count", surfaceId: "p1", sourceComponentId: "b3__save", context: {} });
    } else {
      page.sendAction({ name: "_go./nights", context: {} });
    }
    await page.flush(6);
    assert.equal(page.events.filter((e) => e === "reload").length, 1, `R7_D1 (${kind}): reloaded once`);
    if (kind !== "directLook" && kind !== "directNoMe") assert.equal(controls.workers[0].isStopped, true, `R7_D1 (${kind}): worker stopped for good`);
    assert.equal(page.parsedLines().filter((l) => l.createSurface).length, 0, `R7_D1 (${kind}): nothing drawn`);
  }
}

// The timers that go on in each worker, in milliseconds. Only Safari knows its own font.
async function inSafariAWorkerInViewIsKeptAwake() {
  const open = async (extra) => {
    const controls = { workers: [], workerGlobals: (worker) => {
      worker.beats = new Map();
      return { setInterval: (call, delay) => { const id = {}; worker.beats.set(id, delay); return id; }, clearInterval: (id) => { worker.beats.delete(id); } };
    } };
    const { page } = openWithWorker(async (target) => lookResponse(new URLSearchParams(String(target).slice(6)).get("at"), "p1", "1111111111111111", "12:00", { me: ME }), { controls, ...extra });
    await page.flush(); await drawFirst(page); await page.flush(4);
    return { page, beats: () => controls.workers.map(({ terminated, beats }) => (terminated ? "gone" : [...beats.values()].join())), crash: () => controls.workers.at(-1).crash() };
  };
  const safari = await open({ CSS: { supports: (what) => what === "font:-apple-system-body" } });
  const steps = [];
  const after = async (act) => { act(); await safari.page.flush(4); steps.push(safari.beats().at(-1)); };
  await after(() => {});
  await after(() => safari.page.hide(true));
  await after(() => safari.page.hide(false));
  await after(() => safari.page.sendAction({ name: "_go./nights", context: {} }));
  await after(() => safari.crash());
  await after(() => safari.page.hide(true));
  assert.deepEqual(steps, ["500", "", "500", "500", "500", ""], "in view, hidden, back, after a tap, a worker in the place of a dead one, hidden");
  assert.deepEqual(safari.beats().slice(0, -1), ["gone"]);
  const other = await open({ CSS: { supports: () => false }, GestureEvent: class {} });
  other.page.hide(true); other.page.hide(false); other.page.sendAction({ name: "_go./nights", context: {} }); await other.page.flush(4);
  assert.deepEqual(other.beats(), [""], "no other browser has a timer for it");
}

async function theWorkerTellsWhatWasFelt() {
  const told = [];
  const w = makeDirectWorker(async (target, init) => {
    told.push([init.headers.Felt, init.headers["Felt-Links"], init.headers["X-Requested-With"]]);
    return lookResponse("/posts", "p1", "1111111111111111", "12:00", { me: ME });
  }, () => 1000, { workers: [] });
  const ask = (felt, links) => w.ask("request", { target: `/look?at=/posts&${LAYOUT}`, parse: true, at: "/posts", layout: LAYOUT, felt, links });
  await ask("1.0.12.15.140.0.0.171.1.2.0", { "Felt-Links": "4200.2.3.9.10.1014" });
  await ask(undefined);
  await ask("1.0.12.15.140.0.0.171.1.2.0");
  assert.deepEqual(told.splice(0), [["1.0.12.15.140.0.0.171.1.2.0", "4200.2.3.9.10.1014", "XMLHttpRequest"], [undefined, undefined, "XMLHttpRequest"],
    ["1.0.12.15.140.0.0.171.1.2.0", undefined, "XMLHttpRequest"]], "a page from before gives no links");
}

async function R7_F4_workerReportsPersonAndNeverHandsOnWrongPage() {
  const controls = { workers: [] };
  const w = makeDirectWorker(async (target) => {
    const at = new URLSearchParams(String(target).slice(6)).get("at");
    if (at === "/switch") return lookResponse("/switch", "p2", "2222222222222222", "12:01", { me: OTHER });
    if (at === "/bar") return lookResponse("/bar", "p2", "2222222222222222", "12:01", { me: OTHER });
    if (at === "/missing") return lookResponse("/missing", "p2", "2222222222222222", "12:01", {});
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME });
  }, () => 1000, controls);
  await w.ask("request", { target: `/look?at=/posts&${LAYOUT}`, parse: true, at: "/posts", layout: LAYOUT });
  const sw = await w.ask("request", { target: `/look?at=/switch&${LAYOUT}`, parse: true, at: "/switch", layout: LAYOUT });
  assert.equal(sw.page, undefined, "R7_F4: wrong-person response never handed on as a page");
  assert.equal(sw.status, 0, "R7_F4: wrong-person response returns empty status");
  assert.equal(await w.ask("getPage", { at: "/switch", layout: LAYOUT }), null, "R7_F4: wrong-person page not cached");
  const miss = await w.ask("request", { target: `/look?at=/missing&${LAYOUT}`, parse: true, at: "/missing", layout: LAYOUT });
  assert.equal(miss.page, undefined, "R7_F4: missing-me response never handed on as a page");
  assert.equal(miss.status, 0, "R7_F4: missing-me response returns empty status");
  assert.deepEqual(controls.workers[0].events.filter((e) => e.event !== "met").map((e) => `${e.event}:${e.me}`), [`person:${OTHER}`, "person:null"]);
}

async function R7_F5_checksRequireTrueAndUpdatesAndSourceId() {
  const run = async (renewResponse, source = "mine_button") => {
    const presses = [], felts = [], gate = deferred();
    let refreshed = false, seq = FIRST_NUM;
    const { page } = openWithWorker(async (target, init) => {
      const url = String(target);
      if (url.endsWith("/js/signs.js")) return okResponse(404, "");
      if (init?.headers?.Felt) felts.push(init.headers.Felt);
      if (target === "/press") { presses.push(1); return okResponse(200, '{"outcome":"done"}'); }
      const asked = new URLSearchParams(url.slice(6)), at = asked.get("at");
      const holds = (asked.get("holds") ?? "").split(",").filter(Boolean).map((one) => one.split(".")[0]);
      if (refreshed && at === "/knowhow/12" && !url.includes("ahead=1")) { await gate.promise; return numbered(renewResponse(holds.at(-1) || "p1"), seq++); }
      if (at === "/knowhow/12") return numbered(articleResp(at, "p1", "1111111111111111", { to_confirm: true, tap: "knowhow.read", thing: "12", seen: "1" }), seq++);
      return numbered(lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/knowhow/12"]) }), seq++);
    }, { marks: [1], performance: { timeOrigin: ORIGIN, now: () => 1000 } });
    await page.flush(); await drawFirst(page);
    page.send({ type: "felt", input: 1, down: 1, up: 1, reacted: 1, drawn: 1 });
    refreshed = true;
    page.sendAction({ name: "_go./knowhow/12", context: {} });
    await page.flush(3);
    page.sendAction({
      name: "_press", sourceComponentId: source,
      context: { tap: "knowhow.read", thing: "12", seen: "1", named: true },
      metadata: { extensions: { org_simplesoftware_jui_press: RAW(30) } },
    });
    await page.flush(2);
    const noticeBefore = page.elements.get("notice-text").textContent;
    gate.resolve();
    await page.flush(6);
    page.sendAction({ name: "_again", context: {} });
    await page.flush(4);
    return { presses: presses.length, noticeBefore, notice: page.elements.get("notice-text").textContent, felts };
  };
  const nullCheck = await run(() => articleResp("/knowhow/12", "p1", "2222222222222222", { to_confirm: null, tap: "knowhow.read", thing: "12", seen: "1" }));
  assert.equal(nullCheck.presses, 0, "R7_F5: null @check refuses");
  const missingCheck = await run(() => articleResp("/knowhow/12", "p1", "2222222222222222", { tap: "knowhow.read", thing: "12", seen: "1" }));
  assert.equal(missingCheck.presses, 0, "R7_F5: missing @check refuses");
  const numCheck = await run(() => articleResp("/knowhow/12", "p1", "2222222222222222", { to_confirm: 1, tap: "knowhow.read", thing: "12", seen: "1" }));
  assert.equal(numCheck.presses, 0, "R7_F5: non-boolean @check refuses");
  const updatedModel = await run(() => articleResp("/knowhow/12", "p1", "2222222222222222", { to_confirm: true, tap: "knowhow.read", thing: "12", seen: "1" }, "mine_button", [
    JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: "p1", path: "/article/rows", value: [{ to_confirm: false, tap: "knowhow.read", thing: "12", seen: "2" }] } }),
  ]));
  assert.equal(updatedModel.presses, 0, "R7_F5: updateDataModel refuses");
  const updatedComp = await run(() => articleResp("/knowhow/12", "p1", "2222222222222222", { to_confirm: true, tap: "knowhow.read", thing: "12", seen: "1" }, "mine_button", [
    JSON.stringify({ version: "1.0", updateComponents: { surfaceId: "p1", components: [{ id: "mine_button", component: "Button", "@checks": [{ condition: false }], action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "12", seen: "2" } } } }] } }),
  ]));
  assert.equal(updatedComp.presses, 0, "R7_F5: updateComponents refuses");
  const stayComp = await run((surface) => okResponse(200, [
    JSON.stringify({ at: "/knowhow/12", title: "Art", how: "stay", surface, stamp: "1111111111111111", weight: [1, 1, 1, 0], drop: [], me: ME }),
    JSON.stringify({ version: "1.0", updateComponents: { surfaceId: surface, components: [{ id: "mine_button", component: "Button", "@checks": [{ condition: false }], action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "12", seen: "1" } } } }] } }),
  ].join("\n") + "\n"));
  assert.equal(stayComp.presses, 0, "R7_F5: stay updateComponents refuses");
  const emptySource = await run(() => articleResp("/knowhow/12", "p1", "2222222222222222", { to_confirm: true, tap: "knowhow.read", thing: "12", seen: "1" }), "");
  assert.equal(emptySource.presses, 0, "R7_F5: empty sourceComponentId refuses");
  assert.equal(emptySource.noticeBefore, "The page has changed. Tap again.", "R7_F5: empty sourceComponentId refuses immediately");
}

async function R7_F6_watchdogFailsRequestAtLimitPlus5sDespitePing() {
  const clock = makeFakeClockTimers(1000);
  let requestCalls = 0, pings = 0;
  const controls = { workers: [], setTimeoutFn: clock.setTimeoutFn, clearTimeoutFn: clock.clearTimeoutFn, intercept: (msg, w) => {
    if (msg.cmd === "request") { requestCalls++; return true; }
    if (msg.cmd === "ping") { pings++; queueMicrotask(() => w.onmessage?.({ data: { id: msg.id, result: true } })); return true; }
    return false;
  } };
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    return lookResponse("/posts", "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/nights"]) });
  }, { marks: [1], controls, setTimeout: clock.setTimeoutFn, clearTimeout: clock.clearTimeoutFn, nowFn: clock.nowFn, Date: { now: clock.nowFn } });
  await page.flush(); await drawFirst(page);
  clock.advance(6000);
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush(3);
  clock.advance(600);
  await page.flush(3);
  clock.advance(23000);
  await page.flush(3);
  clock.advance(2000);
  await page.flush(6);
  assert.equal(controls.workers[0].terminated, true, "R7_F6: worker terminated at READ_MS + 5s despite ping");
  assert.ok(controls.workers.length >= 2, "R7_F6: worker replaced");
  const beforeAgain = requestCalls;
  page.sendAction({ name: "_again", context: {} });
  await page.flush(3);
  assert.ok(requestCalls > beforeAgain, "R7_F6: new request reaches replacement worker");
  assert.notEqual(page.elements.get("notice-text").textContent, "Still reading", "R7_F6: Still reading cleared");
  assert.ok(pings <= 1);
}

async function R7_F7_ageBannerFollowsTopPageAndBack() {
  const clock = { now: 1000000 };
  let hold = false;
  const { page: p2 } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    const at = new URLSearchParams(url.slice(6)).get("at");
    if (hold && at === "/posts" && !url.includes("ahead=1")) return new Promise(() => {});
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/bar"]) });
  }, { Date: { now: () => clock.now }, nowFn: () => clock.now, marks: [1] });
  await p2.flush(); await drawFirst(p2);
  p2.sendAction({ name: "_go./bar", context: {} });
  await p2.flush(4);
  clock.now += 600000;
  hold = true;
  p2.sendAction({ name: "_back./posts", context: {} });
  await p2.flush(3);
  assert.equal(p2.elements.get("notice-text").textContent, "From 10 minutes ago. Updating.", "R7_F7: back to 10m-old page keeps banner after look/settled");

  const clock3 = { now: 1000000 };
  let hold3 = false;
  const { page: p3 } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    const at = new URLSearchParams(url.slice(6)).get("at");
    if (hold3 && !url.includes("ahead=1")) return new Promise(() => {});
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/shifts", "/money", "/posts"]) });
  }, { Date: { now: () => clock3.now }, nowFn: () => clock3.now, marks: [1] });
  await p3.flush(); await drawFirst(p3);
  p3.sendAction({ name: "_go./shifts", context: {} });
  await p3.flush(4);
  clock3.now += 1500000;
  p3.sendAction({ name: "_go./money", context: {} });
  await p3.flush(4);
  fireRenew(p3, 0);
  await p3.flush(4);
  p3.sendAction({ name: "_go./bar", context: {} });
  await p3.flush(4);
  hold3 = true;
  p3.sendAction({ name: "_go./shifts", context: {} });
  await p3.flush(3);
  assert.match(p3.elements.get("notice-text").textContent, /From 25 minutes ago\. Updating\./);
  p3.sendAction({ name: "_go./money", context: {} });
  await p3.flush(3);
  assert.equal(p3.elements.get("notice-text").textContent, "", "R7_F7: fresh kept page clears stale banner");
}

async function R7_F8_droppedAndRefusedWaitingTapsReportLeftOrFailed() {
  const felts = [], presses = [];
  let seq = FIRST_NUM, holdGet = false, refreshed = false;
  const getGate = deferred(), renewGate = deferred();
  const controls = { workers: [], intercept: (msg, w) => {
    if (holdGet && msg.cmd === "getPage") { getGate.promise.then((r) => w.onmessage?.({ data: { id: msg.id, result: r } })); return true; }
    return false;
  } };
  const { page } = openWithWorker(async (target, init) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    if (init?.headers?.Felt) felts.push(init.headers.Felt);
    if (target === "/press") { presses.push(1); return okResponse(200, '{"outcome":"done"}'); }
    const at = new URLSearchParams(url.slice(6)).get("at");
    if (refreshed && at === "/knowhow/12" && !url.includes("ahead=1")) { await renewGate.promise; return numbered(articleResp(at, "p1", "2222222222222222", { to_confirm: false, tap: "knowhow.read", thing: "12", seen: "1" }), seq++); }
    if (at === "/knowhow/12") return numbered(articleResp(at, "p1", "1111111111111111", { to_confirm: true, tap: "knowhow.read", thing: "12", seen: "1" }), seq++);
    return numbered(lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/nights", "/knowhow/12"]) }), seq++);
  }, { controls, marks: [1], performance: { timeOrigin: ORIGIN, now: () => 1000 } });
  await page.flush(); await drawFirst(page);
  page.send({ type: "felt", input: 1, down: 1, up: 1, reacted: 1, drawn: 1 });
  page.sendAction({ name: "_go./knowhow/12", context: {} });
  await page.flush(3);
  holdGet = true;
  page.sendAction({ name: "_go./nights", context: {}, metadata: { extensions: { org_simplesoftware_jui_press: RAW(10) } } });
  await page.flush(2);
  page.marks.push(2);
  page.every.find((one) => one.delay === 10000).callback();
  await page.flush(3);
  page.send({ type: "felt", input: 10, down: ORIGIN + 920, up: ORIGIN + 995, reacted: ORIGIN + 936, drawn: ORIGIN + 1030 });
  getGate.resolve(null);
  await page.flush(3);
  holdGet = false;
  refreshed = true;
  page.sendAction({ name: "_go./knowhow/12", context: {} });
  await page.flush(3);
  page.sendAction({ name: "_press", sourceComponentId: "mine_button", context: { tap: "knowhow.read", thing: "12", seen: "1", named: true }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(30) } } });
  await page.flush(2);
  renewGate.resolve();
  await page.flush(4);
  page.send({ type: "felt", input: 30, down: ORIGIN + 920, up: ORIGIN + 995, reacted: ORIGIN + 936, drawn: ORIGIN + 1030 });
  page.sendAction({ name: "_again", context: {} });
  await page.flush(4);
  const all = felts.join(",");
  assert.equal(presses.length, 0, "R7_F8: waiting press refused");
  assert.match(all, /\.3\.2\.0/, "R7_F8: dropped go reported as left (3)");
  assert.match(all, /\.2\.1\.0/, "R7_F8: refused waiting press reported as failed (2)");

  const felts2 = [], renewGate2 = deferred(), clock2 = { now: 1000000 };
  let seq2 = FIRST_NUM, refreshed2 = false, presses2 = 0;
  const { page: p2 } = openWithWorker(async (target, init) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    if (init?.headers?.Felt) felts2.push(init.headers.Felt);
    if (target === "/press") { presses2++; return okResponse(200, '{"outcome":"done"}'); }
    const at = new URLSearchParams(url.slice(6)).get("at");
    if (refreshed2 && at === "/knowhow/12" && !url.includes("ahead=1")) { await renewGate2.promise; return okResponse(503, ""); }
    if (at === "/knowhow/12") return numbered(articleResp(at, "p1", "1111111111111111", { to_confirm: true, tap: "knowhow.read", thing: "12", seen: "1" }), seq2++);
    return numbered(lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/knowhow/12"]) }), seq2++);
  }, { marks: [1], Date: { now: () => clock2.now }, nowFn: () => clock2.now, performance: { timeOrigin: ORIGIN, now: () => 1000 } });
  await p2.flush(); await drawFirst(p2);
  p2.send({ type: "felt", input: 1, down: 1, up: 1, reacted: 1, drawn: 1 });
  refreshed2 = true;
  p2.sendAction({ name: "_go./knowhow/12", context: {} });
  await p2.flush(3);
  p2.sendAction({ name: "_press", sourceComponentId: "mine_button", context: { tap: "knowhow.read", thing: "12", seen: "1", named: true }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(31) } } });
  await p2.flush(2);
  renewGate2.resolve();
  await p2.flush(4);
  refreshed2 = false;
  clock2.now += 2000;
  p2.sendAction({ name: "_again", context: {} });
  await p2.flush(6);
  assert.equal(presses2, 1, "R7_F8: waiting press survives 503 renewal and sends once on retry");
  assert.equal(p2.elements.get("notice-text").textContent, "", "R7_F8: waiting press survives 503 renewal and clears notice on retry");
}

async function R7_F9_workerDeathMidRequestDoesNotResendFelt() {
  const felts = [];
  let seq = FIRST_NUM, crashOnce = true;
  const { page, controls } = openWithWorker(async (target, init) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    if (init?.headers?.Felt) {
      felts.push(init.headers.Felt);
      if (crashOnce) { crashOnce = false; controls.workers[0].crash(); return new Promise(() => {}); }
    }
    return numbered(freeLook(url, { components: navComponents(["/nights"]) }), seq++);
  }, { marks: [1], performance: { timeOrigin: ORIGIN, now: () => 1000 } });
  await page.flush(); await drawFirst(page);
  page.send({ type: "felt", input: 1, down: 1, up: 1, reacted: 1, drawn: 1 });
  page.sendAction({ name: "_go./nights", context: {}, metadata: { extensions: { org_simplesoftware_jui_press: RAW(5) } } });
  await page.flush(4);
  page.send({ type: "felt", input: 5, down: ORIGIN + 920, up: ORIGIN + 995, reacted: ORIGIN + 936, drawn: ORIGIN + 1030 });
  page.sendAction({ name: "_again", context: {} });
  await page.flush(6);
  assert.equal(felts.length, 1, "R7_F9: retried request after worker death does not resend Felt");
}

async function R7_F11_terminatedWorkerEventsIgnored() {
  const { page, controls } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    return lookResponse("/posts", "p1", "1111111111111111", "12:00", { me: ME });
  }, { marks: [1] });
  await page.flush(); await drawFirst(page);
  const w1 = controls.workers[0];
  w1.onmessageerror?.(new Event("messageerror"));
  const w2 = controls.workers[1];
  w1.onerror?.(new Error("late error from w1"));
  w1.onmessageerror?.(new Event("messageerror"));
  w1.onmessage?.({ data: { event: "unauthorized" } });
  w1.onmessage?.({ data: { event: "person", me: OTHER } });
  assert.equal(controls.workers.length, 2, "R7_F11: no extra worker spawned");
  assert.equal(w2.terminated, false, "R7_F11: replacement worker alive");
  assert.equal(page.elements.get("notice-text").textContent, "", "R7_F11: late event ignored");
}

const NEXT = ["/night/2027-01-16", "/night/2027-01-15", "/night/2027-01-15/money", "/night/2027-01-15/sold"];
const atOf = (url) => new URLSearchParams(String(url).slice(6)).get("at");

function nextWorker({ next = { "/": NEXT }, menu = ["/nights", "/shifts"], answer } = {}) {
  const clock = makeFakeClockTimers(1000), aheads = [], asked = [];
  const w = makeDirectWorker(async (target, init) => {
    const url = String(target), at = atOf(url);
    asked.push(at);
    if (url.includes("&ahead=1")) aheads.push(at);
    const given = answer?.(url, at, init);
    if (given) return given;
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, ...(next[at] ? { next: next[at] } : {}) });
  }, clock.nowFn, { workers: [], setTimeoutFn: clock.setTimeoutFn, clearTimeoutFn: clock.clearTimeoutFn });
  const look = (at) => w.ask("request", { target: `/look?at=${at}&${LAYOUT}`, parse: true, at, layout: LAYOUT });
  const open = async (at) => { await look(at); await w.ask("schedulePrefetch", { at, addresses: menu, layout: LAYOUT, mark: "1" }); };
  const rest = async (turns = 12) => { for (let i = 0; i < turns; i++) { clock.advance(100); await tick(4); } };
  const held = (at) => w.ask("getPage", { at, layout: LAYOUT });
  return { w, clock, aheads, asked, look, open, rest, held };
}

async function next_pagesBehindRowsComeAfterTheListsOneByOne() {
  const { aheads, asked, open, rest, held, clock } = nextWorker();
  await open("/");
  await tick();
  assert.deepEqual(aheads, ["/nights"], "one at a time");
  await rest();
  assert.deepEqual(aheads, ["/nights", ...NEXT, "/shifts"], "the list first, then the named pages in their order, then the rest of the menu");
  await rest();
  assert.equal(aheads.length, 6, "each is asked for once");
  asked.length = 0;
  for (const at of NEXT) assert.ok(await held(at), `${at} is held`);
  assert.equal(asked.length, 0, "a tap on a named page makes no request");
  clock.advance(60000);
  await open("/shifts");
  await rest();
  assert.deepEqual(asked.filter((at) => NEXT.includes(at)), [], "a page without names leaves the held ones alone");
}

// Another page of the same person has used some of the thirty looks ahead in a minute, which the server counts for both.
const refusal = () => ({ ...okResponse(429, ""), headers: { get: (name) => (name === "retry-after" ? "10" : null) } });

function limitedWorker(used, next) {
  const taken = Array(used).fill(1000), refused = [], worker = nextWorker({
    menu: ["/", "/nights", "/shifts", "/money", "/menu"], next,
    answer: (url) => {
      if (!url.includes("&ahead=1")) return null;
      const now = worker.clock.nowFn();
      while (taken.length && now - taken[0] >= 60000) taken.shift();
      if (taken.length < 30) return void taken.push(now);
      refused.push(now);
      return refusal();
    },
  });
  return { ...worker, refused, fill: () => { taken.splice(0, taken.length, ...Array(30).fill(worker.clock.nowFn())); } };
}

const OLDER = "/night/2027-01-02", MONEY = { "/": NEXT, "/nights": NEXT, [NEXT[1]]: NEXT.slice(2), [OLDER]: [`${OLDER}/money`, `${OLDER}/sold`] };

async function next_besideAnotherPageTheNightsAreHeldWhereverThePersonStarts() {
  for (const at of ["/", ...NEXT, "/shifts", OLDER]) {
    const { aheads, open, rest, held } = limitedWorker(25, MONEY);
    await open(at);
    await rest(100);
    const missing = [];
    for (const one of NEXT) if (one !== at && !(await held(one))) missing.push(one);
    assert.deepEqual(missing, NEXT.slice({ [OLDER]: 2, "/shifts": 3 }[at] ?? 4), `${at}: ten seconds later the nights are held; asked for ${aheads}`);
  }
}

// Wherever the lists stand in the menu, they go first: an early tap on them finds them.
async function next_theOrderForEachStart() {
  const lists = ["/", "/nights"], others = ["/money", "/menu"], [money, sold] = MONEY[OLDER];
  const starts = { "/": ["/nights", ...NEXT, ...others], "/nights": ["/", ...NEXT, ...others], [OLDER]: [money, ...lists, ...NEXT, sold], "/money": [...lists, ...NEXT, "/menu"] };
  for (const [at, wanted] of Object.entries(starts)) {
    const { aheads, open, rest } = nextWorker({ menu: [others[0], lists[0], others[1], lists[1]], next: MONEY });
    await open(at);
    await rest(20);
    assert.deepEqual(aheads.slice(0, wanted.length), wanted, at);
  }
}

// 22 pages that somebody opened, and two nights that nobody did: the next one takes the place of a night.
async function next_aNightThatNobodyOpenedGoesBeforeAUsedPage() {
  const used = Array.from({ length: 21 }, (_, i) => `/u${i}`), { look, open, rest, held } = nextWorker({ menu: [] });
  for (const at of used) await look(at);
  await open("/");
  await rest(40);
  await look("/u21");
  assert.equal(await held(NEXT[0]), null);
  for (const at of ["/", ...used, NEXT[1]]) assert.ok(await held(at), `${at} stays`);
}

// A full store: what is fetched of the menu takes no place of a night, nor of the list that names them.
async function next_theRestOfTheMenuPushesOutNoNight() {
  const menu = ["/nights", ...Array.from({ length: 5 }, (_, i) => `/m${i}`)], { look, open, rest, held } = nextWorker({ menu });
  for (let i = 1; i <= 16; i++) await look(`/u${i}`);
  await open("/");
  await rest(40);
  for (const at of ["/nights", ...NEXT]) assert.ok(await held(at), `${at} stays`);
}

// A night of last month: its money is the next tap, so it goes before all others.
async function next_theMoneyOfTheNightOnTheScreenComesFirst() {
  const alone = nextWorker({ menu: ["/", "/nights", "/money"], next: MONEY });
  await alone.open(OLDER);
  await alone.rest();
  assert.deepEqual(alone.aheads, [MONEY[OLDER][0], "/", "/nights", ...NEXT, MONEY[OLDER][1], "/money"]);
  const tapped = nextWorker({ menu: ["/", "/nights", "/money"], next: MONEY });
  await tapped.open("/");
  await tapped.open(OLDER);
  await tapped.rest();
  const order = tapped.aheads.slice(tapped.aheads.indexOf(MONEY[OLDER][0]));
  for (const at of NEXT.slice(1)) assert.ok(order.includes(at), `before the nights of the list: ${tapped.aheads}`);
  const beside = limitedWorker(25, MONEY);
  await beside.open(OLDER);
  await beside.rest(10);
  assert.ok(await beside.held(MONEY[OLDER][0]), "beside another page too");
  await beside.rest(900);
  for (const at of [NEXT[3], MONEY[OLDER][1]]) assert.ok(await beside.held(at), `${at} follows when there is room`);
}

async function next_aRefusedLookGoesOnByItself() {
  for (const used of [25, 27, 30]) {
    const { aheads, open, rest, refused, w } = limitedWorker(used, MONEY);
    await open(NEXT[0]);
    await rest(100);
    assert.ok(refused.length > 0, "the server refuses one");
    await rest(900);
    assert.equal((await w.ask("stats", {})).count, 9, `${used}: nobody tapped, and all are held: ${aheads}`);
    assert.ok(refused.length <= 4, `${used}: seldom refused: ${refused}`);
    const asked = aheads.length;
    await rest(600);
    assert.equal(aheads.length, asked, "and then there is rest");
  }
  const { open, rest, refused, w, clock, fill } = limitedWorker(30, MONEY);
  await open(NEXT[0]);
  await rest(1000);
  await w.ask("dropStore");
  clock.advance(60000);
  fill();
  const before = refused.length;
  await open(NEXT[0]);
  await rest(200);
  assert.ok(refused[before + 1] - refused[before] <= 10100, "a later refusal begins with the short wait");
}

async function next_theMoneyOfALeftNightIsNoLongerNamed() {
  const { aheads, open, rest, w, clock } = nextWorker({ menu: ["/", "/nights"], next: MONEY });
  await open(OLDER);
  await rest();
  assert.ok(aheads.includes(`${OLDER}/money`));
  await open("/");
  await w.ask("dropStore");
  clock.advance(60000);
  aheads.length = 0;
  await open("/");
  await rest();
  assert.deepEqual(aheads, ["/nights", ...NEXT]);
}

// A press that waits is checked against a page that nobody looks at: its money is not the next tap.
async function next_aPageThatIsOnlyCheckedNamesNone() {
  const { w, aheads, open, rest } = nextWorker({ menu: ["/", "/nights"], next: MONEY });
  await open("/");
  await rest();
  aheads.length = 0;
  assert.equal((await w.ask("judge", { at: OLDER, layout: LAYOUT })).status, 200);
  await rest();
  assert.deepEqual(aheads, []);
}

async function next_theNextPersonHasAWholeShare() {
  let isFull = true, me = ME;
  const menu = ["/nights", ...Array.from({ length: 31 }, (_, i) => `/menu/${i}`)];
  const { w, aheads, open, rest, clock } = nextWorker({ menu, answer: (url, at) => (isFull && url.includes("&ahead=1") ? refusal() : lookResponse(at, "p1", "1111111111111111", "12:00", { me })) });
  await open("/");
  await rest(900);
  await w.ask("clear");
  clock.advance(1000);
  aheads.length = 0;
  isFull = false;
  me = "another";
  await open("/");
  await rest(40);
  assert.equal(aheads.length, 28);
  isFull = true;
  await rest(660);
  assert.equal(aheads.length, 30, "refused when the minute is over, and asked again after the short wait");
  await w.ask("clear");
  clock.advance(1000);
  me = ME;
  aheads.length = 0;
  await open("/");
  await rest(105);
  assert.equal(aheads.length, 2, "nor does the next one inherit a long wait");
}

async function next_aBrokenNightHoldsBackNoOtherPage() {
  const menu = ["/", "/nights", "/shifts", "/money", "/menu"], { aheads, open, rest, w } = nextWorker({ menu, next: MONEY, answer: (url, at) => (at === NEXT[0] ? okResponse(500, "") : null) });
  await open(OLDER);
  await rest(100);
  assert.equal(aheads.filter((at) => at === NEXT[0]).length, 1);
  assert.equal((await w.ask("stats", {})).count, 11, `all but one: ${aheads}`);
}

async function next_aServerThatAlwaysRefusesIsAskedSeldom() {
  const { aheads, open, rest } = nextWorker({ menu: ["/nights"], answer: (url) => (url.includes("&ahead=1") ? refusal() : null) });
  await open("/");
  await rest(6000);
  assert.ok(aheads.length > 1 && aheads.length <= 13, `${aheads.length} in ten minutes`);
}

async function next_dataSavingAsksForNone() {
  const { w, aheads, open, rest } = nextWorker();
  await w.ask("setState", { saveData: true });
  await open("/");
  await rest();
  assert.deepEqual(aheads, []);
}

async function next_only28LooksInAMinuteAndTheRestFollows() {
  const menu = Array.from({ length: 25 }, (_, i) => `/m${i}`), { aheads, open, rest, clock } = nextWorker({ menu });
  await open("/");
  await rest(40);
  assert.deepEqual(aheads, [...NEXT, ...menu.slice(0, 24)], "28 looks in a minute");
  clock.advance(60000);
  await rest(8);
  assert.deepEqual(aheads, [...NEXT, ...menu], "the rest follows when there is room again");
}

// A club as a phone sees it: four pages in the bar, the others behind the page of all pages, and rows that lead on, as data or fixed in a part.
const BAR = ["/", "/nights", "/money", "/bar", "/menu"], BEHIND = ["/shifts", "/knowhow", "/posts"], ARTICLES = Array.from({ length: 15 }, (_, i) => `/knowhow/${i}`);
function clubWorker({ answer } = {}) {
  const going = (at, component) => ({ id: `g${at}`, component, action: { event: { name: `_go.${at}` } } });
  const club = nextWorker({
    menu: BAR,
    answer: (url, at, init) => {
      const rows = at === "/knowhow" ? ARTICLES.map((one) => ({ to_article: one })) : at === "/money" ? [{ to_month: "/money/2026-12", to_form: "/press?x=1", to: "link:site" }] : [];
      const components = [...BAR.map((one) => going(one, "NavItem")), ...(at === "/menu" ? BEHIND.map((one) => going(one, "Button")) : []), { id: "list", component: "List", rows }];
      return answer?.(url, at, init) ?? lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components, ...(at === "/" ? { next: NEXT } : {}) });
    },
  });
  const heldOf = async (list) => { const found = []; for (const at of list) if (await club.held(at)) found.push(at); return found; };
  return { ...club, heldOf };
}

async function next_aFreshOpeningHoldsAllThatTheMenuLeadsTo() {
  const { w, aheads, open, look, rest, heldOf, clock } = clubWorker(), all = ["/nights", ...NEXT, "/money", "/bar", "/menu", ...BEHIND];
  await open("/");
  await rest(40);
  assert.deepEqual(aheads, all, "what is tapped first comes first, and then there is rest");
  assert.deepEqual(await heldOf(all), all);
  await look("/knowhow");
  await w.ask("schedulePrefetch", { at: "/knowhow", addresses: BAR, layout: LAYOUT, mark: "1" });
  await rest(40);
  assert.deepEqual(aheads.slice(all.length).filter((at) => at !== "/"), ARTICLES.slice(0, 8), "rows of the page on the screen, in the same minute");
  clock.advance(60000);
  await rest(40);
  assert.deepEqual(aheads.slice(all.length).filter((at) => at.startsWith("/knowhow/")), ARTICLES.slice(0, 12), "and by the next one the first twelve");
  assert.deepEqual(await heldOf([...all, ...ARTICLES.slice(0, 12)]), [...all, ...ARTICLES.slice(0, 12)], "and none of the others had to go");
}

async function next_aRowTakesThePlaceOfOneThatNobodyOpened() {
  const { w, aheads, asked, open, look, rest, heldOf, clock } = clubWorker();
  await open("/");
  await rest(40);
  for (const at of ["/knowhow", "/p1"]) await look(at);
  await w.ask("schedulePrefetch", { at: "/knowhow", addresses: BAR, layout: LAYOUT, mark: "1" });
  await rest(640);
  assert.equal((await w.ask("stats", {})).count, 24, "all places are taken");
  await look("/money");
  await w.ask("schedulePrefetch", { at: "/money", addresses: BAR, layout: LAYOUT, mark: "1" });
  await rest(40);
  assert.equal(aheads.at(-1), "/money/2026-12", "a row of the next page");
  assert.deepEqual(await heldOf([ARTICLES[0], "/shifts", ...NEXT]), ["/shifts", ...NEXT], "in the place of a row of the page before");
  assert.ok(!asked.some((at) => at.startsWith("/press") || at.startsWith("link")), "no form and no way out");
  const count = aheads.length;
  clock.advance(60000);
  await rest(40);
  assert.equal(aheads.length, count, "what is held is not asked for again");
}

// Two phones of one person, opened at once: the server counts both, and neither is refused.
async function next_twoFreshOpeningsFitInOneMinute() {
  const taken = [], refused = [], answer = (url) => { if (url.includes("&ahead=1")) (taken.length < 30 ? taken : refused).push(url); return refused.at(-1) === url ? refusal() : null; };
  for (const one of [clubWorker({ answer }), clubWorker({ answer })]) {
    await one.open("/");
    await one.rest(40);
    assert.equal((await one.heldOf([...BAR, ...NEXT, ...BEHIND])).length, 12);
  }
  assert.deepEqual([taken.length, refused.length], [22, 0]);
}

// The server works on one look after another, so what stands before a tap is counted in looks: at most one, whatever the room, and the tap cuts it.
async function next_aBurstPutsAtMostOneLookBeforeATap() {
  let running = 0, most = 0, left = 0, cut = 0;
  const answer = (url, at, init) => {
    if (!url.includes("&ahead=1")) return void (left = Math.max(left, running));
    most = Math.max(most, ++running);
    return new Promise((resolve, reject) => init.signal.addEventListener("abort", () => { running--; cut++; reject(new Error("cut")); }));
  };
  const { w, aheads, open, look, rest } = clubWorker({ answer });
  await open("/");
  for (let turn = 0; turn < 20; turn++) {
    await rest(3);
    await w.ask("nav");
    await look(`/p${turn}`);
    await w.ask("schedulePrefetch", { at: `/p${turn}`, addresses: BAR, layout: LAYOUT, mark: "1" });
  }
  assert.deepEqual([most, left], [1, 0], "one on its way, and none any more when the tap is there");
  assert.ok(cut >= 20 && aheads.length <= 28, `${cut} cut of ${aheads.length}`);
}

async function next_aTapGoesFirstAndTheCutPageFollows() {
  let cut = 0, gate = null;
  const { w, aheads, open, look, rest, held } = nextWorker({
    menu: ["/nights"],
    answer: (url, at, init) => {
      if (!gate || at !== NEXT[0] || !url.includes("&ahead=1")) return null;
      return new Promise((resolve, reject) => init.signal.addEventListener("abort", () => { cut++; reject(new Error("cut")); }));
    },
  });
  gate = true;
  await open("/");
  await rest(3);
  assert.deepEqual(aheads, ["/nights", NEXT[0]], "the named page is on its way");
  let answered = false;
  await w.ask("nav");
  const tap = look("/shifts").then(() => { answered = true; });
  await tick();
  assert.ok(answered, "the tap does not wait behind a look ahead");
  assert.equal(cut, 1, "the look ahead is cut");
  await tap;
  gate = null;
  await w.ask("schedulePrefetch", { at: "/shifts", addresses: ["/nights"], layout: LAYOUT, mark: "1" });
  await rest();
  assert.deepEqual(aheads.slice(2), NEXT, "the cut page is asked for again, first");
  assert.ok(await held(NEXT[0]));
}

async function next_neverPushesOutAnotherPage() {
  const { aheads, open, look, rest, held, w } = nextWorker({ menu: [] });
  const mine = Array.from({ length: 22 }, (_, i) => `/p${i}`);
  for (const at of mine) await look(at);
  await open("/");
  await rest();
  assert.deepEqual(aheads, [NEXT[0]], "one place is free, so one page is asked for");
  assert.equal((await w.ask("stats", {})).count, 24, "24 places");
  for (const at of ["/", ...mine]) assert.ok(await held(at), `${at} was used and stays`);
  assert.ok(await held(NEXT[0]), "the free place is taken");
  assert.equal(await held(NEXT[1]), null, "no place for the next");
}

async function next_pastPagesGoFirst() {
  const other = ["/night/2027-01-09/money", "/night/2027-01-09/sold"], menu = ["/m1", "/m2", "/m3", "/m4"];
  const { open, look, rest, held, w, clock } = nextWorker({ menu, next: { "/": NEXT, "/night/2027-01-09": other } });
  await open("/");
  await rest();
  assert.ok(await held(NEXT[1]), "the last night is used");
  for (let i = 1; i <= 14; i++) await look(`/u${i}`);
  clock.advance(60000);
  await open("/night/2027-01-09");
  await rest();
  assert.equal((await w.ask("stats", {})).count, 24);
  for (const at of other) assert.ok(await held(at), `${at} takes the place of a page that is no longer named`);
  assert.equal(await held(NEXT[0]), null, "the past page that lay longest went");
  assert.equal(await held(NEXT[2]), null, "then the next past page");
  for (const at of ["/", NEXT[1], "/u1", "/u2", "/night/2027-01-09"]) assert.ok(await held(at), `${at} was used and stays`);
  await look("/v3");
  const kept = new Set();
  for (const at of [NEXT[3], ...menu]) if (await held(at)) kept.add(at);
  assert.deepEqual([...kept], menu, "a past page goes before one of the menu");
}

async function next_aUsedPageStaysThoughItLaysLongest() {
  const menu = ["/m1", "/m2", "/m3", "/m4"], { open, look, rest, held } = nextWorker({ menu });
  for (let i = 1; i <= 14; i++) await look(`/u${i}`);
  await open("/");
  await rest();
  for (const at of ["/v3", "/v4", "/v5"]) await look(at);
  for (const at of ["/u1", "/u2", "/", "/v3", "/v4", "/v5"]) assert.ok(await held(at), `${at} was used and stays`);
  for (const at of menu.slice(0, 2)) assert.equal(await held(at), null, `${at} was never used and goes first`);
}

async function next_aLargePageBehindARowTakesNoRoomOfAnother() {
  const large = (at, length) => lookResponse(at, "p1", "1111111111111111", "12:00", {
    me: ME, next: at === "/" ? NEXT.slice(0, 1) : undefined, components: [{ id: "t", component: "Text", text: "x".repeat(length) }] });
  const { aheads, open, look, rest, held } = nextWorker({ menu: [], answer: (url, at) => large(at, at === NEXT[0] ? 150000 : 200000) });
  await look("/u1");
  await open("/");
  await rest();
  assert.deepEqual(aheads, [NEXT[0]]);
  assert.equal(await held(NEXT[0]), null, "no room for it");
  for (const at of ["/u1", "/"]) assert.ok(await held(at), `${at} stays`);
}

async function next_onlySoundAddressesAndAtMostFour() {
  const bad = ["//evil.example", "/look?at=/x", "https://x.example/", 7, "/night/2027-01-15#a"];
  const { aheads, open, rest } = nextWorker({ menu: ["/nights"], next: { "/": [...bad, ...NEXT, "/night/2027-01-01"] } });
  await open("/");
  await rest();
  assert.deepEqual(aheads, ["/nights", ...NEXT]);
}

async function next_aRefusedOrBrokenPageIsAskedForOnce() {
  for (const status of [404, 500]) {
    const { aheads, open, rest } = nextWorker({ menu: ["/nights"], answer: (url, at) => (at === NEXT[0] ? okResponse(status, "") : null) });
    await open("/");
    await rest();
    await open("/shifts");
    await rest();
    await open("/");
    await rest();
    assert.equal(aheads.filter((at) => at === NEXT[0]).length, 1, `${status}: once`);
    for (const at of NEXT.slice(1)) assert.ok(aheads.includes(at), `${status}: ${at} follows`);
  }
}

async function next_afterAPressTheyWaitAMinuteAndComeAgain() {
  const { w, aheads, open, rest, clock } = nextWorker({ menu: ["/nights"] });
  await open("/");
  await rest();
  await w.ask("dropStore");
  aheads.length = 0;
  await open("/");
  await rest();
  assert.deepEqual(aheads, ["/nights"], "none within a minute of the press");
  clock.advance(60000);
  await open("/");
  await rest();
  assert.deepEqual(aheads, ["/nights", ...NEXT], "then each again");
}

async function next_aKeptPageNamesItsOwn() {
  const other = ["/night/2027-01-09/money"], { w, aheads, look, open, rest, held } = nextWorker({ menu: [], next: { "/": NEXT.slice(0, 1), "/night/2027-01-09": other } });
  await look("/night/2027-01-09");
  await open("/");
  await rest();
  await w.ask("nav");
  assert.ok(await held("/night/2027-01-09"));
  await w.ask("schedulePrefetch", { at: "/night/2027-01-09", addresses: [], layout: LAYOUT, mark: "1" });
  await rest();
  assert.deepEqual(aheads, [NEXT[0], ...other], "a tap on a kept night asks for its money");
}

async function next_aPageThatMayNotBeOpenedOrHasAFormIsNeverAskedForAgain() {
  const other = ["/night/2027-01-09/money", NEXT[0]], form = { me: ME, components: [{ id: "one", component: "TextField" }] };
  for (const one of [() => okResponse(404, ""), (at) => lookResponse(at, "p1", "1111111111111111", "12:00", form)]) {
    const { aheads, open, rest } = nextWorker({ menu: [], next: { "/": NEXT, "/shifts": other }, answer: (url, at) => (at === NEXT[0] ? one(at) : null) });
    for (const at of ["/", "/shifts", "/"]) {
      await open(at);
      await rest();
    }
    assert.equal(aheads.filter((at) => at === NEXT[0]).length, 1, "not when another page names it either");
    assert.ok(aheads.includes(other[0]));
  }
}

async function next_aTurnedPhoneAsksForABrokenPageOnceMore() {
  const { w, aheads, open, rest } = nextWorker({ menu: [], next: { "/": NEXT.slice(0, 1) }, answer: (url, at) => (at === NEXT[0] ? okResponse(500, "") : null) });
  const wide = "wide=800&line=73&ground=0&charts=1";
  await open("/");
  await rest();
  await w.ask("request", { target: `/look?at=/&${wide}`, parse: true, at: "/", layout: wide });
  await w.ask("schedulePrefetch", { at: "/", addresses: [], layout: wide, mark: "1" });
  await rest();
  assert.deepEqual(aheads, [NEXT[0], NEXT[0]]);
}

async function next_afterAPressABrokenPageIsAskedForOnceMore() {
  const { w, aheads, open, rest, clock } = nextWorker({ menu: [], next: { "/": NEXT.slice(0, 1) }, answer: (url, at) => (at === NEXT[0] ? okResponse(500, "") : null) });
  await open("/");
  await rest();
  await w.ask("dropStore");
  clock.advance(60000);
  await open("/");
  await rest();
  assert.deepEqual(aheads, [NEXT[0], NEXT[0]]);
}

async function next_theNightOfTheLastPersonIsForgotten() {
  let me = ME, next = { [OLDER]: MONEY[OLDER] };
  const { w, aheads, open, rest } = nextWorker({ menu: ["/nights"], answer: (url, at) => lookResponse(at, "p1", "1111111111111111", "12:00", { me, ...(next[at] ? { next: next[at] } : {}) }) });
  await open(OLDER);
  await rest();
  await w.ask("clear");
  aheads.length = 0;
  me = "another";
  next = { "/nights": NEXT.slice(0, 1) };
  await open("/");
  await rest();
  assert.deepEqual(aheads, ["/nights", NEXT[0]]);
}

async function next_theNamesOfTheLastPersonAreForgotten() {
  let named = { next: NEXT }, me = ME;
  const { w, aheads, open, rest } = nextWorker({ menu: ["/shifts"], answer: (url, at) => lookResponse(at, "p1", "1111111111111111", "12:00", { me, ...named }) });
  await open("/");
  await rest();
  await w.ask("clear");
  aheads.length = 0;
  named = {};
  me = "another";
  await open("/");
  await rest();
  assert.deepEqual(aheads, ["/shifts"], "no page that was named to somebody else");
  named = { next: [OLDER] };
  await open("/money");
  await rest();
  assert.deepEqual(aheads, ["/shifts", OLDER], "nor beside the names for this one");
}

async function next_aPageOfTheMenuAddsItsNames() {
  const { aheads, open, rest } = nextWorker({ menu: ["/nights"], next: { "/": NEXT, "/nights": ["/night/2027-01-02"] } });
  await open("/");
  await rest();
  assert.deepEqual(aheads, ["/nights", "/night/2027-01-02", ...NEXT], "first its own, then those of the page on the screen");
}

async function next_aRenewedPageThatGrewPushesOutNoOther() {
  let length = 50000;
  const large = (at) => lookResponse(at, "p1", "1111111111111111", "12:00", {
    me: ME, next: at === "/" ? NEXT.slice(0, 1) : undefined, components: [{ id: "t", component: "Text", text: "x".repeat(at === NEXT[0] ? length : 200000) }] });
  const { aheads, open, look, rest, held, clock } = nextWorker({ menu: [], answer: (url, at) => large(at) });
  await look("/u1");
  await open("/");
  await rest();
  assert.deepEqual(aheads, [NEXT[0]], "there is room for it");
  clock.advance(1800001);
  for (const at of ["/u1", "/"]) await look(at);
  length = 150000;
  await open("/");
  await rest();
  assert.deepEqual(aheads, [NEXT[0], NEXT[0]], "an old one is asked for again, once");
  for (const at of ["/u1", "/"]) assert.ok(await held(at), `${at} was used and stays`);
}

async function met_eachTapSaysWhatItFound() {
  const { w, clock, open, look, rest, held } = nextWorker({ menu: ["/m1"], next: {}, answer: (url, at) => (at.startsWith("/gone") ? okResponse(404, "") : null) });
  const met = async (at) => { const from = w.events.length; await held(at); return w.events.slice(from).filter((one) => one.event === "met").map((one) => one.met); };
  await open("/");
  await rest();
  assert.deepEqual([await met("/m1"), await met("/m2")], [[1], [3]], "held and current; not held");
  clock.advance(300001);
  assert.deepEqual(await met("/m1"), [2], "held but old");
  clock.advance(1800000);
  assert.deepEqual(await met("/m1"), [3], "too old to be shown is not held");
  await w.ask("schedulePrefetch", { at: "/", addresses: Array.from({ length: 30 }, (_, i) => (i < 10 ? `/gone${i}` : `/n${i}`)), layout: LAYOUT, mark: "1" });
  await rest(40);
  assert.deepEqual([await met("/n10"), await met("/n29")], [[5], [7]], "28 looks ahead in this minute");
  clock.advance(60001);
  await rest(4);
  await look("/");
  assert.deepEqual(await met("/n29"), [1], "the rest came when there was room");
  clock.advance(300001);
  assert.deepEqual(await met("/n29"), [2]);
}

async function met_aRefusalOfTheServerIsALimitToo() {
  const { w, open, rest, held } = nextWorker({ menu: ["/m1"], answer: (url) => (url.includes("&ahead=1") ? { ...okResponse(429, ""), headers: { get: (name) => (name === "retry-after" ? "30" : null) } } : null) });
  await open("/");
  await rest();
  await held("/m1");
  assert.equal(w.events.filter((one) => one.event === "met").at(-1).met, 7);
}

async function next_aTapOnANightAndItsMoneyMakesNoRequestOnThePage() {
  const looks = [], clock = makeFakeClockTimers(1000000), controls = { workers: [], setTimeoutFn: clock.setTimeoutFn, clearTimeoutFn: clock.clearTimeoutFn };
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    looks.push(url);
    return freeLook(url, { components: navComponents(["/nights", ...NEXT]), ...(["/", "/nights"].includes(atOf(url)) ? { next: NEXT } : {}) });
  }, { controls, nowFn: clock.nowFn, Date: { now: clock.nowFn } });
  await page.flush(); await drawFirst(page);
  for (let i = 0; i < 12; i++) { clock.advance(100); await page.flush(4); }
  for (const at of [NEXT[1], NEXT[2], NEXT[3]]) {
    looks.length = 0;
    page.sendAction({ name: `_go.${at}`, context: {} });
    await page.flush(4);
    assert.deepEqual(looks, [], `${at} is drawn from the store`);
    assert.ok(page.parsedLines().some((line) => line.createSurface), "a page is drawn");
  }
}

async function R8_P1_pressDropsStoreAndFetchesOnlyFirstThreeMenuPages() {
  const clock = makeFakeClockTimers(1000000), stamps = [], aheads = [];
  let refused = 0;
  const menu = ["/", "/nights", "/money", "/shifts", "/bar", "/knowhow", "/posts", "/system"];
  const btn = { id: "btn", component: "Button", action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: "1" } } } };
  const controls = { workers: [], setTimeoutFn: clock.setTimeoutFn, clearTimeoutFn: clock.clearTimeoutFn };
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    if (target === "/press") return okResponse(200, '{"outcome":"done","words":"Done."}');
    const at = new URLSearchParams(url.slice(6)).get("at");
    if (url.includes("ahead=1")) {
      aheads.push(at);
      while (stamps.length && clock.nowFn() - stamps[0] >= 60000) stamps.shift();
      if (stamps.length >= 10) { refused++; return okResponse(429, "{}"); }
      stamps.push(clock.nowFn());
    }
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: [btn, ...navComponents(menu)] });
  }, {
    controls, nowFn: clock.nowFn, Date: { now: clock.nowFn }, marks: [1],
    location: { pathname: "/", search: "", origin: "https://club.example.org", reload() {}, assign() {} },
    loadForm: async () => ({ fill: async (a, tools) => { await tools.request("/press", undefined, 0, "{}"); await tools.look("/"); } }),
  });
  await page.flush(); await drawFirst(page); await page.flush();
  for (let i = 0; i < 10; i++) { clock.advance(400); await page.flush(4); }
  assert.deepEqual(aheads, ["/nights", "/money", "/shifts", "/bar", "/knowhow", "/posts", "/system"], "R8_P1: initial menu fetched");
  aheads.length = 0;
  page.sendAction({ ...makePressAction(RAW(1)), sourceComponentId: "btn" });
  await page.flush(20);
  for (let i = 0; i < 10; i++) { clock.advance(400); await page.flush(4); }
  assert.equal(refused, 0, "R8_P1: press within 1 min stays inside 10/60s bucket");
  assert.deepEqual(aheads, ["/nights", "/money", "/shifts"], "R8_P1: press refetches only first three menu pages");
  aheads.length = 0;
  clock.advance(60000);
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush(20);
  fireRenew(page);
  await page.flush(20);
  for (let i = 0; i < 10; i++) { clock.advance(400); await page.flush(4); }
  assert.deepEqual(aheads, ["/", "/bar", "/knowhow", "/posts", "/system"], "R8_P1: next real page fetches the rest");

  aheads.length = 0;
  page.sendAction({ name: "till.count", surfaceId: "p1", sourceComponentId: "b3__save", context: {} });
  await page.flush(20);
  for (let i = 0; i < 10; i++) { clock.advance(400); await page.flush(4); }
  assert.deepEqual(aheads, ["/nights", "/money", "/shifts"], "R8_P1: saved form refetches only first three menu pages");

  const dClock = makeFakeClockTimers(1000), dCalls = [];
  const w = makeDirectWorker(async (target) => {
    const url = String(target), at = new URLSearchParams(url.slice(6)).get("at");
    dCalls.push(at);
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME });
  }, dClock.nowFn, { workers: [], setTimeoutFn: dClock.setTimeoutFn, clearTimeoutFn: dClock.clearTimeoutFn });
  await w.ask("dropStore", {});
  await w.ask("schedulePrefetch", { at: "/", addresses: menu, layout: LAYOUT, mark: "1" });
  for (let i = 0; i < 10; i++) { dClock.advance(400); await tick(4); }
  assert.deepEqual(dCalls, ["/nights", "/money", "/shifts"], "R8_P1: direct dropStore caps refill to first three");
  dCalls.length = 0;
  await w.ask("schedulePrefetch", { at: "/nights", addresses: menu, layout: LAYOUT, mark: "1" });
  for (let i = 0; i < 10; i++) { dClock.advance(400); await tick(4); }
  assert.deepEqual(dCalls, ["/", "/bar", "/knowhow", "/posts", "/system"], "R8_P1: next real page refills the rest even within 60s");
  dCalls.length = 0;
  await w.ask("dropStore", {});
  dClock.advance(60001);
  await w.ask("schedulePrefetch", { at: "/", addresses: menu, layout: LAYOUT, mark: "1" });
  for (let i = 0; i < 10; i++) { dClock.advance(400); await tick(4); }
  assert.equal(dCalls.length, 7, "R8_P1: after 60s dropStore cap expires");
}

async function R8_P2_failedRenewalShowsChangedNoticeAfterRetryClearsAway() {
  const clock = { now: 1000000 };
  let mode = "ok";
  const presses = [];
  const btn = { id: "btn", component: "Button", action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: "1" } } } };
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    if (target === "/press") { presses.push(1); return okResponse(200, '{"outcome":"done","words":"Done."}'); }
    if (mode === "fail" && !url.includes("ahead=1")) return okResponse(503, "");
    return lookResponse(new URLSearchParams(url.slice(6)).get("at"), "p1", "1111111111111111", "12:00", {
      me: ME, components: [btn, ...navComponents(["/nights"])],
    });
  }, { marks: [1], Date: { now: () => clock.now }, nowFn: () => clock.now });
  await page.flush(); await drawFirst(page); await page.flush(10);
  mode = "fail";
  const t0 = page.timers.length;
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush(1);
  page.sendAction({ ...makePressAction(RAW(1)), sourceComponentId: "btn" });
  await page.flush(12);
  assert.equal(presses.length, 0, "R8_P2: waiting press not sent");
  assert.equal(page.elements.get("notice-text").textContent, "", "R8_P2: silent under 30s");
  const retry1 = page.timers.slice(t0).filter((t) => !t.cleared && t.delay === 1000).at(-1);
  assert.ok(retry1, "R8_P2: first 1s retry scheduled");
  const quiet30 = page.timers.slice(t0).filter((t) => !t.cleared && t.delay === 30000).at(-1);
  assert.ok(quiet30, "R8_P2: 30s notice timer scheduled");
  clock.now += 2000;
  const t1 = page.timers.length;
  retry1.callback();
  await page.flush(12);
  assert.equal(page.elements.get("notice-text").textContent, "", "R8_P2: still silent before 30s");
  clock.now += 28000;
  quiet30.callback();
  assert.equal(page.elements.get("notice-text").textContent, "Connecting again. You see how it was at 12:00.");
  mode = "ok";
  const retry2 = page.timers.slice(t1).filter((t) => !t.cleared && t.delay >= 2000 && t.delay <= 10000).at(-1);
  assert.ok(retry2, "R8_P2: second retry scheduled");
  retry2.callback();
  await page.flush(12);
  assert.equal(presses.length, 1, "R8_P2: waiting press survives failed renewal and sends on retry");
}

async function R8_P3_stayRenewalsDoNotGrowStoredPageLines() {
  const pad = Array.from({ length: 8 }, (_, i) => ({ id: i, t: "x".repeat(40) }));
  const btn = { id: "btn", component: "Button", action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: "1" } } } };
  let count = 0;
  const controls = { workers: [] };
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    if (target === "/press") return okResponse(200, '{"outcome":"done","words":"Done."}');
    if (url.includes("ahead=1")) return okResponse(400, "{}");
    const q = new URLSearchParams(url.slice(6)), at = q.get("at");
    const holds = (q.get("holds") ?? "").split(",").filter(Boolean).map((x) => x.split(".")[0]);
    if (holds.length) {
      const s = holds.at(-1);
      count++;
      return okResponse(200, [
        JSON.stringify({ at, title: "Bar", how: "stay", surface: s, stamp: "1111111111111111", weight: [30, 35, 400, 1000], drop: [], me: ME }),
        JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: s, path: "/_", value: { as_of: "As of 12:05", count } } }),
        JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: s, path: "/b1", value: { count, rows: pad } } }),
      ].join("\n") + "\n");
    }
    return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: [btn, ...navComponents(["/nights"])] });
  }, { controls, marks: [1] });
  await page.flush(); await drawFirst(page); await page.flush();
  for (let i = 1; i <= 25; i++) {
    page.sendAction({ ...makePressAction(RAW(i)), sourceComponentId: "btn" });
    await page.flush(14);
  }
  const posted = controls.workers[0].posted.filter((m) => m.cmd === "schedulePrefetch").at(-1);
  assert.equal(posted?.args?.lines?.length, 3, `R8_P3: expected 3 lines (base + last stay), got ${posted?.args?.lines?.length}`);
}

async function R8_P4_slowStoreLookupFallsThroughAt400msWithoutKillingWorker() {
  const calls = [];
  const controls = { workers: [], intercept: (m) => m.cmd === "getPage" || m.cmd === "ping" };
  const { page } = openWithWorker(async (target) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    if (!url.includes("ahead=1")) calls.push(url);
    return lookResponse(new URLSearchParams(url.slice(6)).get("at"), "p1", "1111111111111111", "12:00", { me: ME, components: navComponents(["/nights"]) });
  }, { controls, marks: [1] });
  await page.flush(); await drawFirst(page); await page.flush();
  calls.length = 0;
  const n0 = page.timers.length;
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush(10);
  assert.equal(calls.length, 0, "R8_P4: request waits before 400ms");
  const fast = page.timers.slice(n0).filter((t) => !t.cleared && t.delay === 400);
  assert.equal(fast.length, 1, "R8_P4: 400ms lookup timeout set");
  fast[0].callback();
  await page.flush(10);
  assert.equal(calls.length, 1, "R8_P4: request goes out at 400ms");
  assert.equal(controls.workers.length, 1, "R8_P4: worker not restarted");
  assert.equal(controls.workers[0].terminated, false, "R8_P4: worker not killed");

  controls.intercept = null;
  const n1 = page.timers.length;
  page.sendAction({ name: "_go./other", context: {} });
  await page.flush(10);
  assert.equal(page.timers.slice(n1).filter((t) => !t.cleared && t.delay === 400).length, 0, "R8_P4: 400ms timer cleared on reply");
}

async function R8_P6_waitingPressKeptWithQAndForgottenWhenRefused() {
  const btn = { id: "btn", component: "Button", action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: "1" } } } };
  const btnChanged = { id: "btn", component: "Button", action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: "2" } } } };
  for (const mode of ["changed", "fail", "nav", "401", "expiredChanged", "ok"]) {
    const clock = { now: 1000000 }, gate = deferred(), storage = makeStorage(), presses = [];
    const key = `was.${NUMBER(1)}`;
    let hold = false, midNote = null;
    const { page } = openWithWorker(async (target) => {
      const url = String(target);
      if (url.endsWith("/js/signs.js")) return okResponse(404, "");
      if (target === "/press") {
        midNote = JSON.parse(storage.getItem(key) ?? "null");
        presses.push(1);
        return okResponse(200, '{"outcome":"done","words":"Done."}');
      }
      const at = new URLSearchParams(url.slice(6)).get("at");
      if (hold && !url.includes("ahead=1")) {
        await gate.promise;
        if (mode === "fail") return okResponse(503, "");
        if (mode === "401") return okResponse(401, "");
        const comp = mode === "changed" || mode === "expiredChanged" ? btnChanged : btn;
        return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: [comp, ...navComponents(["/nights", "/other"])] });
      }
      return lookResponse(at, "p1", "1111111111111111", "12:00", { me: ME, components: [btn, ...navComponents(["/nights", "/other"])] });
    }, { marks: [1], localStorage: storage, Date: { now: () => clock.now }, nowFn: () => clock.now });
    await page.flush(); await drawFirst(page); await page.flush(20);
    hold = true;
    page.sendAction({ name: "_go./nights", context: {} });
    await page.flush(2);
    page.sendAction({ ...makePressAction(RAW(1)), sourceComponentId: "btn" });
    await page.flush(4);
    const saved = JSON.parse(storage.getItem(key) ?? "null");
    assert.deepEqual(saved?.q, { tap: "knowhow.read", thing: "7", seen: "1" }, `R8_P6 (${mode}): waiting press stored with q`);
    if (mode === "nav") {
      page.sendAction({ name: "_go./other", context: {} });
      gate.resolve();
    } else {
      if (mode === "expiredChanged") clock.now += 65000;
      gate.resolve();
    }
    await page.flush(12);
    if (mode === "ok") {
      assert.equal(presses.length, 1, "R8_P6 (ok): matching press sent");
      assert.equal(midNote?.q, undefined, "R8_P6 (ok): q stripped before POST /press");
      assert.equal(storage.getItem(key), null, "R8_P6 (ok): done note forgotten after follow-up look");
    } else if (mode === "nav") {
      assert.equal(presses.length, 1, "R8_P6 (nav): matching press survives nav and sends");
      assert.equal(midNote?.q, undefined, "R8_P6 (nav): q stripped before POST /press");
      assert.equal(JSON.parse(storage.getItem(key) ?? "null")?.o, "done", "R8_P6 (nav): done note kept until opened");
    } else if (mode === "fail") {
      assert.equal(presses.length, 0, "R8_P6 (fail): waits while renewal fails");
      assert.deepEqual(JSON.parse(storage.getItem(key) ?? "null")?.q, { tap: "knowhow.read", thing: "7", seen: "1" }, "R8_P6 (fail): keeps q while waiting");
    } else {
      assert.equal(presses.length, 0, `R8_P6 (${mode}): refused press not sent`);
      assert.equal(storage.getItem(key), null, `R8_P6 (${mode}): refused waiting press forgotten`);
    }
  }
}

function makeCalmClock(start = 1000000) {
  let now = start, seq = 1;
  const timers = [];
  return {
    now: () => now,
    setTimeout: (cb, ms = 0) => { const t = { id: seq++, cb, delay: ms, at: now + Math.max(0, ms), cleared: false, fired: false }; timers.push(t); return t.id; },
    clearTimeout: (id) => { const t = timers.find((x) => x.id === id); if (t) t.cleared = true; },
    async advance(ms, flushFn) {
      if (flushFn) await flushFn(10);
      const target = now + ms;
      for (;;) {
        const next = timers.filter((t) => !t.cleared && !t.fired && t.at <= target).sort((a, b) => a.at - b.at || a.id - b.id)[0];
        if (!next) break;
        now = next.at; next.fired = true; next.cb();
        if (flushFn) await flushFn(10);
      }
      now = target;
      if (flushFn) await flushFn(10);
    },
  };
}

function makeCalmEl() {
  const listeners = new Map(), classes = new Set();
  return {
    className: "", hidden: false, inert: false, ariaHidden: null, listeners, style: { setProperty() {} },
    _text: "", seenTexts: [],
    get textContent() { return this._text; },
    set textContent(v) { this._text = v; this.seenTexts.push(v); },
    classList: { toggle(n, on) { if (on) classes.add(n); else classes.delete(n); }, contains: (n) => classes.has(n) },
    addEventListener(n, fn) { listeners.set(n, fn); },
    querySelector: () => null, getBoundingClientRect: () => ({ x: 0, y: 0, width: 400, height: 800 }),
    contains: () => false, dispatchEvent() {},
  };
}

function calmLook(at, surface, stamp, comps = []) {
  const head = JSON.stringify({ at, title: at, how: "new", surface, stamp, weight: [10, 50, 200, 200], drop: [], me: ME });
  const line = JSON.stringify({ version: "1.0", createSurface: { surfaceId: surface, components: comps, dataModel: { _: { as_of: "As of 12:00" }, answers: [] } } });
  return okResponse(200, `${head}\n${line}\n`);
}

function calmBtn(thing = "7", seen = "1") {
  return { id: "btn", component: "Button", action: { event: { name: "_press", context: { tap: "knowhow.read", thing, seen } } } };
}

function calmRetryResponse(status, body, after = 0) {
  return {
    type: "basic", ok: status >= 200 && status < 300, status, redirected: false,
    headers: { get: (k) => (String(k).toLowerCase() === "retry-after" && after ? String(after) : "text/plain; charset=utf-8") },
    text: async () => body,
  };
}

function openCalmPage(fetchFn, opts = {}) {
  const clock = opts.clock ?? makeCalmClock();
  const storage = opts.localStorage ?? makeStorage();
  const elements = new Map([["stage", makeCalmEl()], ["screen", makeCalmEl()], ["notice", makeCalmEl()], ["notice-text", makeCalmEl()], ["notice-link", makeCalmEl()], ["notice-ok", makeCalmEl()]]);
  const blobs = new Map(), listeners = new Map(), winListeners = new Map(), intervals = [], marks = [1];
  let blobId = 0, onMessage = null, seed = 1;
  const doc = {
    title: "Club", hidden: false, documentElement: { style: { setProperty() {} } },
    getElementById: (n) => elements.get(n), querySelector: () => ({ content: "/ui/000000000000/" }),
    addEventListener: (n, fn) => listeners.set(n, fn), elementFromPoint: () => null,
  };
  const navObj = { onLine: true };
  class CalmWorker {
    constructor() {
      this.terminated = false;
      const selfObj = { postMessage: (m) => { if (!this.terminated) queueMicrotask(() => !this.terminated && this.onmessage?.({ data: m })); } };
      class WorkerGlobalScope {}
      Object.setPrototypeOf(selfObj, WorkerGlobalScope.prototype);
      const wctx = vm.createContext({
        WorkerGlobalScope, self: selfObj, Date: { now: clock.now },
        setTimeout: clock.setTimeout, clearTimeout: clock.clearTimeout, AbortController, URLSearchParams, TextEncoder, fetch: fetchFn,
      });
      vm.runInContext(patchPagesSource(PAGES_SRC), wctx);
      this.self = selfObj;
    }
    postMessage(m) { if (!this.terminated) this.self.onmessage?.({ data: m }); }
    terminate() { this.terminated = true; }
  }
  const notesMod = `const { makeNotes, makeRate } = (() => {\n${NOTES_SRC.replace("export function makeNotes", "function makeNotes").replace("export function makeRate", "function makeRate")}\nreturn { makeNotes, makeRate };\n})();`;
  const pressMod = `const { makePressLine } = (() => {\n${PRESS_SRC.replace("export function makePressLine", "function makePressLine")}\nreturn { makePressLine };\n})();`;
  const patched = CLUB_SRC
    .replace('import { makeNotes, makeRate } from "./notes.js";', notesMod)
    .replace('import { makePressLine } from "./press.js";', pressMod)
    .replace('const base = uiBase(), { startJui } = await import(`${base}js/main.js`);', "const base = uiBase(), { startJui } = globalThis;")
    .replace('import("./later.js")', "loadLaterMod()");
  const loadLaterInCalm = (ctx) => vm.runInContext(`(() => {\n${LATER_SRC.replace('typeof import.meta?.url === "string" ? new URL("./pages.js", import.meta.url) : null', '"/app/000000000000/pages.js"').replace("export function open(", "function open(")}\nreturn { open };\n})()`, ctx);
  const ctx = vm.createContext({
    document: doc, location: { pathname: opts.startAt || "/", search: "", origin: "https://club.example.org", reload() {}, assign() {} },
    history: { state: null, replaceState() {}, pushState() {}, back() {} }, navigator: navObj,
    innerWidth: 412, innerHeight: 800, performance: { now: clock.now }, Date: { now: clock.now },
    matchMedia: () => ({ matches: false, addEventListener() {} }), getComputedStyle: () => ({ fontSize: "16px" }),
    addEventListener: (n, fn) => winListeners.set(n, fn), setTimeout: clock.setTimeout, clearTimeout: clock.clearTimeout,
    setInterval: (fn, ms) => { intervals.push({ fn, ms }); }, requestAnimationFrame() {}, AbortController, Worker: CalmWorker, localStorage: storage,
    OffscreenCanvas: Canvas,
    URL: { createObjectURL: (b) => { const u = `blob:${++blobId}`; blobs.set(u, b.text); return u; }, revokeObjectURL() {} },
    Blob: class { constructor(parts) { this.text = parts.join(""); } },
    crypto: { getRandomValues: (bs) => { for (let i = 0; i < bs.length; i++) { seed = (seed * 1103515245 + 12345) >>> 0; bs[i] = (seed >>> 16) & 0xff; } return bs; } },
    fetch: async (target, init) => (target === "/look?mark" ? okResponse(200, `{"mark":${marks.at(-1)}}`) : fetchFn(target, init)),
    loadLaterMod: async () => loadLaterInCalm(ctx),
    startJui: async (_c, options) => {
      onMessage = options.onMessage;
      return { protocol: { postMessage(m) {
        if (m.type === "stream") {
          if (opts.onFeed) for (const line of (blobs.get(m.url) ?? "").split("\n").filter(Boolean)) opts.onFeed(line);
          queueMicrotask(() => onMessage(null, { type: "streamed", tag: m.tag, failures: 0 }));
        }
      } } };
    },
  });
  vm.runInContext(patched, ctx);
  const flush = async (n = 12) => { for (let i = 0; i < n; i++) await new Promise((r) => setImmediate(r)); };
  const draw = async () => { elements.get("stage").querySelector = (q) => (q === "[data-id]" ? {} : null); onMessage(null, { type: "a11y" }); await flush(20); };
  const act = (action) => onMessage(null, { type: "action", json: `${JSON.stringify({ action })}\n` });
  const noticeLog = () => elements.get("notice-text").seenTexts;
  const notice = () => elements.get("notice-text").textContent;
  const online = (on) => { navObj.onLine = on; if (on) winListeners.get("online")?.(); };
  const hide = (on) => { doc.hidden = Boolean(on); listeners.get("visibilitychange")?.(); };
  const setMark = (m) => { marks.push(m); };
  const fireMark = () => intervals.find((x) => x.ms === 10000)?.fn();
  return { clock, storage, elements, flush, draw, act, noticeLog, notice, online, hide, setMark, fireMark, blobs };
}

async function calm_sixtyFourTaps200msAnd500msNoNotice() {
  const addrs = ["/a", "/b", "/c", "/d"];
  for (const [stepMs, maxLooks] of [[200, 3], [500, 3]]) {
    const clock = makeCalmClock(), looks = [];
    const p = openCalmPage(async (t) => {
      const u = String(t);
      if (u.endsWith("/js/signs.js")) return okResponse(404, "");
      if (!u.includes("ahead=1")) looks.push(u);
      return calmLook(new URLSearchParams(u.slice(6)).get("at"), "p1", "1111111111111111", navComponents(addrs));
    }, { clock, startAt: "/menu" });
    await p.flush(); await p.draw(); await clock.advance(3000, p.flush);
    looks.length = 0; p.noticeLog().length = 0;
    for (let i = 0; i < 64; i++) {
      p.act({ name: `_go.${addrs[i % 4]}`, context: {} });
      await clock.advance(stepMs, p.flush);
    }
    await clock.advance(500, p.flush);
    assert.ok(looks.length <= maxLooks, `step=${stepMs}: expected <=${maxLooks} looks, got ${looks.length}`);
    assert.ok(p.noticeLog().every((s) => s === ""), `step=${stepMs}: unexpected notices: ${JSON.stringify(p.noticeLog())}`);
  }
}

async function calm_429OnKeptAndUnkeptSilentRetryAfter() {
  const clock = makeCalmClock(), real = [];
  let mode = 200;
  const p = openCalmPage(async (t) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    const at = new URLSearchParams(u.slice(6)).get("at");
    if (!u.includes("ahead=1")) { real.push({ at, t: clock.now() }); if (mode === 429) return calmRetryResponse(429, "", 15); }
    return calmLook(at, "p1", "1111111111111111", navComponents(["/a", "/b"]));
  }, { clock, startAt: "/a" });
  await p.flush(); await p.draw(); await clock.advance(6000, p.flush);
  real.length = 0; p.noticeLog().length = 0; mode = 429;
  p.act({ name: "_go./b", context: {} });
  await clock.advance(700, p.flush);
  assert.equal(real.length, 1);
  assert.ok(p.noticeLog().every((s) => s === ""), "kept 429 is silent");
  const t0 = clock.now();
  p.act({ name: "_go./c", context: {} });
  await clock.advance(14000, p.flush);
  assert.equal(real.length, 1, "single timer never fires before Retry-After");
  assert.equal(p.elements.get("stage").classList.contains("busy"), true, "unkept 429 shows busy bar");
  mode = 200;
  await clock.advance(1500, p.flush);
  assert.deepEqual(real.map((x) => x.at), ["/b", "/c"], "only newest address fetched after Retry-After");
  assert.ok(real[1].t - t0 >= 14500, "waited full Retry-After");
  assert.ok(p.noticeLog().every((s) => s === ""), "unkept 429 is silent");
}

async function calm_pressThenMenuTapFreshAndChanged() {
  const clock1 = makeCalmClock(), log = [], gate = deferred();
  let hold = false;
  const p1 = openCalmPage(async (t, init) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    if (t === "/press") { log.push("press:" + JSON.parse(init.body).number); return okResponse(200, '{"outcome":"done","words":"Done."}'); }
    const at = new URLSearchParams(u.slice(6)).get("at");
    if (!u.includes("ahead=1") && at === "/a" && hold) { log.push("lookA"); await gate.promise; log.push("lookA:ok"); }
    return calmLook(at, "p1", "1111111111111111", [calmBtn("7", "1"), ...navComponents(["/a", "/b"])]);
  }, { clock: clock1, startAt: "/menu" });
  await p1.flush(); await p1.draw(); await clock1.advance(2000, p1.flush);
  log.length = 0; hold = true;
  p1.act({ name: "_go./a", context: {} }); await p1.flush(8);
  p1.act({ name: "_press", sourceComponentId: "btn", context: { tap: "knowhow.read", thing: "7", seen: "1" }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(1) } } });
  await p1.flush(4);
  p1.act({ name: "_go./b", context: {} }); await p1.flush(8);
  assert.equal(log.filter((x) => x.startsWith("press:")).length, 0, "waits for fresh answer of /a");
  gate.resolve(); await p1.flush(24);
  assert.ok(log.indexOf(`press:${NUMBER(1)}`) > log.indexOf("lookA:ok") && log.indexOf("lookA:ok") >= 0);
  assert.equal(log.filter((x) => x.startsWith("press:")).length, 1);

  const clock2 = makeCalmClock(), presses2 = [];
  let changed = false;
  const p2 = openCalmPage(async (t, init) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    if (t === "/press") { presses2.push(JSON.parse(init.body)); return okResponse(200, '{"outcome":"done"}'); }
    return calmLook(new URLSearchParams(u.slice(6)).get("at"), "p1", "1111111111111111", [calmBtn("7", changed ? "2" : "1"), ...navComponents(["/a", "/b"])]);
  }, { clock: clock2, startAt: "/menu" });
  await p2.flush(); await p2.draw(); await clock2.advance(2000, p2.flush);
  changed = true;
  p2.act({ name: "_go./a", context: {} }); await p2.flush(8);
  p2.act({ name: "_press", sourceComponentId: "btn", context: { tap: "knowhow.read", thing: "7", seen: "1" }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(2) } } });
  await p2.flush(4);
  p2.act({ name: "_go./b", context: {} }); await p2.flush(24);
  assert.equal(presses2.length, 0, "changed thing must never be sent");
  assert.equal(p2.notice(), "The page has changed. Tap again.");
}

async function calm_twoPressesOnTwoPagesKeepOrder() {
  const clock = makeCalmClock(), sent = [], gateA = deferred();
  let holdA = false;
  const p = openCalmPage(async (t, init) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    if (t === "/press") { sent.push(JSON.parse(init.body).thing); return okResponse(200, '{"outcome":"done"}'); }
    const at = new URLSearchParams(u.slice(6)).get("at");
    if (!u.includes("ahead=1") && at === "/a" && holdA) await gateA.promise;
    return calmLook(at, "p1", "1111111111111111", [calmBtn(at === "/a" ? "1" : "2", "1"), ...navComponents(["/a", "/b"])]);
  }, { clock, startAt: "/menu" });
  await p.flush(); await p.draw(); await clock.advance(2000, p.flush);
  holdA = true;
  p.act({ name: "_go./a", context: {} }); await p.flush(8);
  p.act({ name: "_press", sourceComponentId: "btn", context: { tap: "knowhow.read", thing: "1", seen: "1" }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(1) } } });
  await p.flush(4);
  p.act({ name: "_go./b", context: {} }); await p.flush(8);
  p.act({ name: "_press", sourceComponentId: "btn", context: { tap: "knowhow.read", thing: "2", seen: "1" }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(2) } } });
  await p.flush(8);
  assert.deepEqual(sent, [], "P2 must not overtake P1");
  gateA.resolve(); await clock.advance(2000, p.flush);
  assert.deepEqual(sent, ["1", "2"], "strict tap order kept");
}

async function calm_aFreshCheckIsGoodForOneMinute() {
  const clock = makeCalmClock(), tried = [];
  let changed = false;
  const p = openCalmPage(async (t) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    if (t === "/press") { tried.push(clock.now()); return calmRetryResponse(429, "", 20); }
    return calmLook(new URLSearchParams(u.slice(6)).get("at"), "p1", "1111111111111111", [calmBtn("7", changed ? "2" : "1"), ...navComponents(["/a", "/b"])]);
  }, { clock, startAt: "/a" });
  await p.flush(); await p.draw(); await clock.advance(2000, p.flush);
  p.act({ name: "_press", sourceComponentId: "btn", context: { tap: "knowhow.read", thing: "7", seen: "1" }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(1) } } });
  await clock.advance(90000, p.flush);
  assert.ok(tried.length >= 4, "judged again after a minute, still the same thing, tried again");
  changed = true; const at = clock.now();
  await clock.advance(200000, p.flush);
  assert.ok(tried.every((t) => t < at + 61000), "a thing that changed later is never pressed on an old check");
  assert.equal(p.notice(), "The page has changed. Tap again.");
}

async function calm_offline90sElevenMinutesAnd401() {
  const clock1 = makeCalmClock(), sent1 = [];
  let offline1 = false;
  const p1 = openCalmPage(async (t, init) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    if (offline1) return okResponse(0, "");
    if (t === "/press") { sent1.push(JSON.parse(init.body).number); return okResponse(200, '{"outcome":"done"}'); }
    return calmLook(new URLSearchParams(u.slice(6)).get("at"), "p1", "1111111111111111", [calmBtn("7", "1"), ...navComponents(["/a", "/b"])]);
  }, { clock: clock1, startAt: "/menu" });
  await p1.flush(); await p1.draw(); await clock1.advance(2000, p1.flush);
  p1.act({ name: "_go./b", context: {} }); await p1.flush(8);
  offline1 = true; p1.online(false);
  p1.act({ name: "_press", sourceComponentId: "btn", context: { tap: "knowhow.read", thing: "7", seen: "1" }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(1) } } });
  p1.act({ name: "_press", sourceComponentId: "btn", context: { tap: "knowhow.read", thing: "7", seen: "1" }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(2) } } });
  await clock1.advance(90000, p1.flush);
  assert.equal(sent1.length, 0);
  offline1 = false; p1.online(true);
  await clock1.advance(1000, p1.flush);
  assert.deepEqual(sent1, [NUMBER(1), NUMBER(2)], "both sent once after 90s offline and fresh check");

  const clock2 = makeCalmClock(), sent2 = [];
  let offline2 = false;
  const p2 = openCalmPage(async (t) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    if (offline2) return okResponse(0, "");
    if (t === "/press") { sent2.push(1); return okResponse(200, '{"outcome":"done"}'); }
    return calmLook(new URLSearchParams(u.slice(6)).get("at"), "p1", "1111111111111111", [calmBtn("7", "1"), ...navComponents(["/a", "/b"])]);
  }, { clock: clock2, startAt: "/a" });
  await p2.flush(); await p2.draw(); await clock2.advance(2000, p2.flush);
  p2.act({ name: "_go./b", context: {} }); await p2.flush();
  offline2 = true; p2.online(false);
  p2.act({ name: "_press", sourceComponentId: "btn", context: { tap: "knowhow.read", thing: "7", seen: "1" }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(1) } } });
  await clock2.advance(11 * 60000, p2.flush);
  offline2 = false; p2.online(true);
  await clock2.advance(1000, p2.flush);
  assert.equal(sent2.length, 0, "must not send after 11 minutes");
  assert.match(p2.notice(), /Not sent\. It waited too long\./);

  const clock3 = makeCalmClock(), sent3 = [];
  let mode3 = 200;
  const p3 = openCalmPage(async (t) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    if (t === "/press") { sent3.push(1); return okResponse(200, '{"outcome":"done"}'); }
    if (!u.includes("ahead=1") && mode3 !== 200) return okResponse(mode3, "");
    return calmLook(new URLSearchParams(u.slice(6)).get("at"), "p1", "1111111111111111", [calmBtn("7", "1"), ...navComponents(["/a", "/b"])]);
  }, { clock: clock3, startAt: "/a" });
  await p3.flush(); await p3.draw(); await clock3.advance(2000, p3.flush);
  p3.act({ name: "_go./b", context: {} }); await p3.flush();
  mode3 = 401;
  p3.act({ name: "_press", sourceComponentId: "btn", context: { tap: "knowhow.read", thing: "7", seen: "1" }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(1) } } });
  await p3.flush(20);
  assert.equal(p3.notice(), "Your sign-in is over.");
  assert.equal(p3.storage.data.size, 0, "waiting-check press forgotten on 401");
  mode3 = 200;
  await clock3.advance(15000, p3.flush);
  assert.equal(sent3.length, 0, "nothing sent after 401");
}

async function review1_adoptedStaleAndLegacyPressRules() {
  const shared = new Map();
  const makeShared = () => ({
    get length() { return shared.size; },
    key: (i) => [...shared.keys()][i] ?? null,
    getItem: (k) => shared.get(k) ?? null,
    setItem: (k, v) => shared.set(String(k), String(v)),
    removeItem: (k) => shared.delete(String(k)),
  });
  const clock = makeCalmClock();
  const state = { ok: true, seen: "1", lookStatus: 200, presses: [] };
  const makePage = (at, okVal, seenVal) => okResponse(200, `${JSON.stringify({ at, title: at, how: "new", surface: "p1", stamp: "1111111111111111", weight: [10, 50, 200, 200], drop: [], me: ME })}\n${JSON.stringify({ version: "1.0", createSurface: { surfaceId: "p1", components: [{ id: "btn", component: "Button", "@checks": [{ condition: { "@path": "can" } }], action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: { "@path": "s" } } } } }, ...navComponents(["/a", "/b"])], dataModel: { items: [{ s: seenVal, can: okVal }], _: { as_of: "12:00" }, answers: [] } } })}\n`);
  const fetchFn = async (t, init) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    if (u === "/press") {
      const b = JSON.parse(init.body);
      state.presses.push({ t: clock.now(), ...b });
      return okResponse(200, '{"outcome":"done"}');
    }
    const at = new URLSearchParams(u.slice(6)).get("at");
    if (state.lookStatus !== 200) return calmRetryResponse(state.lookStatus, "", 30);
    return makePage(at, state.ok, state.seen);
  };
  const p1 = openCalmPage(fetchFn, { clock, startAt: "/a", localStorage: makeShared() });
  await p1.flush(); await p1.draw();
  state.lookStatus = 429;
  p1.act({ name: "_go./b", context: {} });
  await clock.advance(700, p1.flush);
  p1.act({ name: "_press", sourceComponentId: "btn", context: { tap: "knowhow.read", thing: "7", seen: "1" }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(1) } } });
  await clock.advance(100, p1.flush);
  const saved = JSON.parse(shared.get(`was.${NUMBER(1)}`));
  assert.equal(saved.source, "btn", "stale waiting press keeps source");
  assert.equal(saved.unchecked, true, "stale waiting press keeps unchecked");

  state.ok = false; state.seen = "2"; state.lookStatus = 200;
  const p2 = openCalmPage(fetchFn, { clock, startAt: "/a", localStorage: makeShared() });
  await p2.flush(); await p2.draw(); await clock.advance(3000, p2.flush);
  assert.equal(state.presses.length, 0, "adopted unchecked stale press must not send after change");
  assert.equal(shared.has(`was.${NUMBER(1)}`), false, "refused adopted press forgotten");

  const legacyFresh = NUMBER(2), legacyOld = NUMBER(3), uncheckedNoSrc = NUMBER(4);
  const tNow = clock.now();
  shared.set(`was.${legacyFresh}`, JSON.stringify({ t: tNow - 50000, m: ME, p: "/a", n: "A", s: "", q: { tap: "knowhow.read", thing: "7", seen: "1" } }));
  shared.set(`was.${legacyOld}`, JSON.stringify({ t: tNow - 61000, m: ME, p: "/a", n: "A", s: "", q: { tap: "knowhow.read", thing: "7", seen: "1" } }));
  shared.set(`was.${uncheckedNoSrc}`, JSON.stringify({ t: tNow - 1000, m: ME, p: "/a", n: "A", s: "", unchecked: true, q: { tap: "knowhow.read", thing: "7", seen: "1" } }));
  const p3 = openCalmPage(fetchFn, { clock, startAt: "/a", localStorage: makeShared() });
  await p3.flush(); await p3.draw(); await clock.advance(500, p3.flush);
  assert.deepEqual(state.presses.map((x) => x.number), [legacyFresh], "legacy note without source sends only within 60s");
  assert.equal(JSON.parse(shared.get(`was.${legacyOld}`)).o, "unsent", "legacy note past 60s ends unsent");
  assert.equal(JSON.parse(shared.get(`was.${uncheckedNoSrc}`)).o, "unsent", "unchecked note without source ends unsent");
}

async function review2_adoptedUnsurePressKeptOn401() {
  const shared = new Map();
  const storage = {
    get length() { return shared.size; },
    key: (i) => [...shared.keys()][i] ?? null,
    getItem: (k) => shared.get(k) ?? null,
    setItem: (k, v) => shared.set(String(k), String(v)),
    removeItem: (k) => shared.delete(String(k)),
  };
  const clock = makeCalmClock();
  let lookStatus = 200, pressStatus = 0;
  const fetchFn = async (t) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    if (u === "/press") return pressStatus === 0 ? okResponse(0, "") : okResponse(pressStatus, '{"outcome":"done"}');
    return lookStatus === 200 ? calmLook(new URLSearchParams(u.slice(6)).get("at"), "p1", "1111111111111111", [calmBtn("7", "1"), ...navComponents(["/a"])]) : okResponse(lookStatus, "");
  };
  const id = NUMBER(10);
  shared.set(`was.${id}`, JSON.stringify({ t: clock.now(), m: ME, p: "/a", n: "A", s: "", source: "btn", q: { tap: "knowhow.read", thing: "7", seen: "1" } }));
  const p = openCalmPage(fetchFn, { clock, startAt: "/a", localStorage: storage });
  await p.flush(); await p.draw(); await clock.advance(200, p.flush);
  lookStatus = 401; pressStatus = 401;
  await clock.advance(3000, p.flush);
  assert.equal(shared.has(`was.${id}`), true, "adopted unsure press never dropped by 401");
}

async function review3_osSleepDuringCheckUsesStartTime() {
  const clock = makeCalmClock();
  let release = null, okNow = true, seenNow = "1";
  const presses = [];
  const makePage = (at, okVal, seenVal) => okResponse(200, `${JSON.stringify({ at, title: at, how: "new", surface: "p1", stamp: "1111111111111111", weight: [10, 50, 200, 200], drop: [], me: ME })}\n${JSON.stringify({ version: "1.0", createSurface: { surfaceId: "p1", components: [{ id: "btn", component: "Button", "@checks": [{ condition: { "@path": "can" } }], action: { event: { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: { "@path": "s" } } } } }, ...navComponents(["/a", "/b"])], dataModel: { items: [{ s: seenVal, can: okVal }], _: { as_of: "12:00" }, answers: [] } } })}\n`);
  const p = openCalmPage(async (t) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    if (u === "/press") { presses.push({ okNow, seenNow }); return okResponse(200, '{"outcome":"done"}'); }
    const at = new URLSearchParams(u.slice(6)).get("at");
    if (at === "/b" && !u.includes("ahead=1") && !release) {
      const snap = makePage("/b", true, "1");
      return new Promise((res) => { release = () => res(snap); });
    }
    return makePage(at, okNow, seenNow);
  }, { clock, startAt: "/a" });
  await p.flush(); await p.draw(); await clock.advance(6000, p.flush);
  p.act({ name: "_go./b", context: {} }); await p.flush(8);
  p.act({ name: "_press", sourceComponentId: "btn", context: { tap: "knowhow.read", thing: "7", seen: "1" }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(1) } } });
  await p.flush(8);
  okNow = false; seenNow = "2";
  await clock.advance(180000, p.flush);
  release?.();
  await clock.advance(2000, p.flush);
  assert.equal(presses.length, 0, "pre-sleep check response never authorizes post-sleep press");
}

async function review4_checkLeavesOtherTabDoneNoteAlone() {
  const { makePressLine } = await import("../page/press.js");
  const clock = makeCalmClock();
  const saved = new Map();
  let release = null;
  await withTestTime(clock, async () => {
    for (const [verdict, advanceMs] of [[{ ok: false }, 0], [{ st: 0 }, 601000]]) {
      saved.clear();
      const pl = makePressLine({
        keep: (id, n) => { saved.set(id, { ...n }); return true; },
        forget: (id) => saved.delete(id),
        read: (id) => saved.get(id) ?? null,
        cached: (id) => saved.get(id) ?? null,
        mine: () => [], parsed: JSON.parse, noted() {}, fail() {}, refused() {}, tell() {}, plan() {}, release() {}, bar() {}, felt() {},
        look: async () => false, top: () => ({ at: "/a" }), goal: () => ({ at: "/a" }), me: () => ME,
        asking: () => false, cannot: () => false, signedOut: () => false, hidden: () => false, setBusy() {},
        send: async () => ({ status: 200, text: '{"outcome":"done"}' }),
        judge: () => new Promise((res) => { release = () => res(verdict); }),
        lineMs: 1000, longMs: 10000, sureMs: 120000, busyWords: "busy", noNote: "nonote", noButton: "nobtn", unsent: "unsent",
      });
      pl.add({ tap: "act", thing: "x", seen: "1", number: "id1" }, "t1", { at: "/a", me: ME, surface: "p1", title: "A" }, { t: clock.now(), m: ME, p: "/a", n: "A", s: "" }, "btn", true);
      saved.set("id1", { t: clock.now(), m: ME, p: "/a", n: "A", s: "", o: "done", w: "Finished." });
      if (advanceMs) await clock.advance(advanceMs);
      release();
      await tick(6);
      assert.deepEqual(saved.get("id1")?.o, "done", "done note from another tab kept untouched");
    }
  });
}

async function review5_oldKeptPageRenewsAfterShortHide() {
  const clock = makeCalmClock();
  let looks = 0, counting = false;
  const p = openCalmPage(async (t) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    if (counting && !u.includes("ahead=1")) looks++;
    return calmLook(new URLSearchParams(u.slice(6)).get("at"), "p1", "1111111111111111", navComponents(["/a", "/b", "/c"]));
  }, { clock, startAt: "/a" });
  await p.flush(); await p.draw();
  p.act({ name: "_go./b", context: {} }); await clock.advance(1000, p.flush);
  p.act({ name: "_go./a", context: {} }); await clock.advance(1000, p.flush);
  p.act({ name: "_go./b", context: {} }); await clock.advance(1000, p.flush);
  p.act({ name: "_go./c", context: {} }); await clock.advance(1000, p.flush);
  await clock.advance(360000, p.flush);
  counting = true;
  p.act({ name: "_go./a", context: {} });
  p.hide(true);
  await clock.advance(10000, p.flush);
  assert.equal(looks, 0, "hidden at once: no renewal is sent");
  assert.match(p.notice(), /Updating\./);
  p.hide(false);
  await clock.advance(1500, p.flush);
  assert.equal(p.notice(), "", "old kept page renews after short hide and clears banner");
  assert.ok(looks >= 1, "returning within 20s renews old kept page");
}

async function review6_429StopsBackgroundAndAbortedLookKeepsRetryAfter() {
  const clock = makeCalmClock();
  const hits = [];
  let failU1 = true, releaseSlow = null, t429 = Infinity;
  const p = openCalmPage(async (t, init) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    hits.push({ t: clock.now(), u });
    const at = new URLSearchParams(u.slice(6)).get("at");
    if (at === "/u1" && failU1) { t429 = clock.now(); return calmRetryResponse(429, "", 30); }
    if (at === "/slow" && !releaseSlow) {
      return new Promise((res) => { releaseSlow = () => res(calmRetryResponse(429, "", 20)); init?.signal?.addEventListener("abort", () => {}); });
    }
    return calmLook(at, "p1", "1111111111111111", navComponents(["/a", "/b", "/c", "/d", "/e", "/f", "/u1"]));
  }, { clock, startAt: "/a" });
  await p.flush(); await p.draw();
  p.act({ name: "_go./u1", context: {} });
  await clock.advance(5000, p.flush);
  assert.ok(Number.isFinite(t429), "429 returned");
  assert.equal(hits.filter((h) => h.u.includes("ahead=1") && h.t > t429).length, 0, "foreground 429 stops ahead=1");
  failU1 = false;
  await clock.advance(26000, p.flush);
  p.act({ name: "_go./slow", context: {} }); await p.flush(4);
  p.act({ name: "_go./u2", context: {} }); await p.flush(4);
  const tAborted = clock.now();
  hits.length = 0;
  releaseSlow?.();
  await clock.advance(5000, p.flush);
  p.act({ name: "_go./u3", context: {} });
  await clock.advance(5000, p.flush);
  assert.equal(hits.filter((h) => h.u.includes("at=/u3") && h.t < tAborted + 20000).length, 0, "aborted 429 still enforces Retry-After");
}

async function review7_look503And409SilentFor30sThenConnectingAgain() {
  for (const st of [503, 409]) {
    const clock = makeCalmClock();
    let fail = false;
    const p = openCalmPage(async (t) => {
      const u = String(t);
      if (u.endsWith("/js/signs.js")) return okResponse(404, "");
      return fail ? okResponse(st, "") : calmLook(new URLSearchParams(u.slice(6)).get("at"), "p1", "1111111111111111", navComponents(["/a"]));
    }, { clock, startAt: "/a" });
    await p.flush(); await p.draw();
    fail = true; p.noticeLog().length = 0;
    p.act({ name: "_go./u1", context: {} });
    await clock.advance(29000, p.flush);
    assert.ok(p.noticeLog().every((s) => s === ""), `${st} silent under 30s`);
    await clock.advance(2000, p.flush);
    assert.match(p.notice(), /Connecting again\./, `${st} shows Connecting again after 30s`);
  }
  for (const [st, expected] of [[503, /Connecting again\./], [409, /This page could not be shown\./]]) {
    const clock = makeCalmClock();
    const p = openCalmPage(async (t) => (String(t).endsWith("/js/signs.js") ? okResponse(404, "") : okResponse(st, "")), { clock, startAt: "/a" });
    await p.flush();
    assert.match(p.notice(), expected, `no picture yet ${st} unchanged`);
  }
}

async function review8_goTagsAnsweredOnceAcross429AndSecondTap() {
  const clock = makeCalmClock(), answers = new Map();
  let calls = 0, signed = true;
  const p = openCalmPage(async (t) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    if (!signed) return okResponse(401, "");
    const at = new URLSearchParams(u.slice(6)).get("at");
    if (at === "/u1" && calls++ < 1) return calmRetryResponse(429, "", 10);
    return calmLook(at, "p1", "1111111111111111", navComponents(["/a"]));
  }, {
    clock, startAt: "/a",
    onFeed: (l) => {
      const m = JSON.parse(l);
      if (m.juiAnswered) answers.set(m.juiAnswered.press, (answers.get(m.juiAnswered.press) ?? 0) + 1);
    },
  });
  await p.flush(); await p.draw();
  p.act({ name: "_go./u1", context: {}, metadata: { extensions: { org_simplesoftware_jui_press: RAW(1) } } });
  await clock.advance(100, p.flush);
  p.act({ name: "_go./u2", context: {}, metadata: { extensions: { org_simplesoftware_jui_press: RAW(2) } } });
  await clock.advance(12000, p.flush);
  assert.equal(answers.get(RAW(1)), 1, "overwritten _go tag answered once");
  assert.equal(answers.get(RAW(2)), 1, "retried _go tag answered once");
  signed = false;
  p.act({ name: "_go./u3", context: {}, metadata: { extensions: { org_simplesoftware_jui_press: RAW(3) } } });
  await clock.advance(100, p.flush);
  p.act({ name: "_go./u4", context: {}, metadata: { extensions: { org_simplesoftware_jui_press: RAW(4) } } });
  await clock.advance(100, p.flush);
  assert.equal(answers.get(RAW(3)), 1, "signed-out _go tag answered once");
  assert.equal(answers.get(RAW(4)), 1, "second signed-out _go tag answered once");
}

async function review9_workerCrashOrNullJudgeIsFailedTryNotUnsent() {
  const { makePressLine } = await import("../page/press.js");
  const clock = makeCalmClock();
  const saved = new Map();
  let tries = 0, sent = 0;
  await withTestTime(clock, async () => {
    const pl = makePressLine({
      keep: (id, n) => { saved.set(id, { ...n }); return true; },
      forget: (id) => saved.delete(id),
      read: (id) => saved.get(id) ?? null,
      cached: (id) => saved.get(id) ?? null,
      mine: () => [], parsed: JSON.parse, noted() {}, fail() {}, refused() {}, tell() {}, plan() {}, release() {}, bar() {}, felt() {},
      look: async () => false, top: () => ({ at: "/a" }), goal: () => ({ at: "/a" }), me: () => ME,
      asking: () => false, cannot: () => false, signedOut: () => false, hidden: () => false, setBusy() {},
      send: async () => { sent++; return { status: 200, text: '{"outcome":"done"}' }; },
      judge: async () => (++tries === 1 ? 0 : { ok: true, began: clock.now() }),
      lineMs: 1000, longMs: 10000, sureMs: 120000, busyWords: "busy", noNote: "nonote", noButton: "nobtn", unsent: "unsent",
    });
    pl.add({ tap: "act", thing: "x", seen: "1", number: "id1" }, "t1", { at: "/a", me: ME, surface: "p1", title: "A" }, { t: clock.now(), m: ME, p: "/a", n: "A", s: "" }, "btn", true);
    await tick(4);
    assert.equal(saved.get("id1")?.o, undefined, "null/0 judge must not expire fresh press");
    assert.equal(sent, 0);
    await clock.advance(2500);
    await tick(6);
    assert.equal(sent, 1, "retried judge sends press once worker recovers");
  });
}

async function review10_oneRateGateAndSharedJudgeAndRetryAfterAll() {
  const clock = makeCalmClock(), looks = [];
  let failOnce = false, holdB = false;
  const bGate = deferred();
  const p = openCalmPage(async (t) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    if (t === "/press") return okResponse(200, '{"outcome":"done"}');
    const at = new URLSearchParams(u.slice(6)).get("at");
    if (!u.includes("ahead=1")) looks.push({ t: clock.now(), at });
    if (failOnce) { failOnce = false; return calmRetryResponse(500, "", 10); }
    if (holdB && at === "/b" && !u.includes("ahead=1")) await bGate.promise;
    return calmLook(at, "p1", "1111111111111111", [calmBtn("7", "1"), ...navComponents(["/a", "/b"])]);
  }, { clock, startAt: "/a" });
  await p.flush(); await p.draw();
  const t0 = clock.now();
  for (let i = 0; i < 45; i++) {
    p.act({ name: "_press", sourceComponentId: "btn", context: { tap: "knowhow.read", thing: "7", seen: "1" }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(i + 1) } } });
    await clock.advance(1000, p.flush);
  }
  const inMin = looks.filter((l) => l.t >= t0 && l.t < t0 + 60000).length;
  assert.ok(inMin <= 30, `expected <=30 looks in 60s, got ${inMin}`);
  await clock.advance(65000, p.flush);
  failOnce = true;
  const t500 = clock.now();
  p.act({ name: "_go./u1", context: {} });
  await clock.advance(100, p.flush);
  p.online(true);
  await clock.advance(5000, p.flush);
  assert.equal(looks.filter((l) => l.t > t500 && l.t < t500 + 10000).length, 0, "Retry-After on 500 not cut short by online");
  await clock.advance(6000, p.flush);
  p.act({ name: "_go./b", context: {} });
  await clock.advance(2000, p.flush);
  holdB = true;
  for (let i = 0; i < 5; i++) {
    p.act({ name: "_press", sourceComponentId: "btn", context: { tap: "knowhow.read", thing: "7", seen: "1" }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(100 + i) } } });
    await clock.advance(10, p.flush);
  }
  p.act({ name: "_go./a", context: {} });
  await clock.advance(50, p.flush);
  const bBefore = looks.filter((l) => l.at === "/b").length;
  await clock.advance(3000, p.flush);
  const bDuring = looks.filter((l) => l.at === "/b").length - bBefore;
  assert.ok(bDuring <= 1, `shared judge sends at most 1 off-page /b check, got ${bDuring}`);
  bGate.resolve();
  await clock.advance(5000, p.flush);
}

async function review11_smallOnesAndWaitMax60s() {
  const { makeRate } = await import("../page/notes.js");
  const clock = makeCalmClock();
  await withTestTime({ now: clock.now }, async () => {
    let calls = 0, hidden = true;
    const timers = [];
    const rt = makeRate(10000, (fn, ms) => { const t = { id: timers.length + 1, fn, ms, cleared: false }; timers.push(t); return t.id; }, (id) => { const t = timers.find((x) => x.id === id); if (t) t.cleared = true; }, (g) => (g ? calls++ : !hidden));
    rt.hold({ at: "/u1", push: true }, { at: "/a" }, false);
    rt.note(10, 429);
    const early = timers.find((t) => !t.cleared && t.ms === 10000);
    await clock.advance(9999);
    early.cleared = true;
    early.fn();
    hidden = false;
    rt.ready();
    await clock.advance(10);
    const retry = timers.find((t) => !t.cleared && t.ms === 1);
    assert.ok(retry, "early rate timer re-arms for remaining 1ms");
    retry.fn();
    assert.equal(calls, 1, "re-armed rate timer fires cleanly");
  });

  const w = makeDirectWorker(async () => lookResponse("/a", "p1", "1111111111111111", "12:00", { me: OTHER }), () => 1000);
  await w.ask("judge", { at: "/a", layout: LAYOUT, source: "btn" });
  assert.equal((await w.ask("stats", {})).count, 0, "bg judgeAt does not poison currentMe or store page");

  const clockMark = makeCalmClock(), markHits = [];
  let failMarkLook = false;
  const pm = openCalmPage(async (t) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    markHits.push({ t: clockMark.now(), u });
    if (failMarkLook && !u.includes("ahead=1")) return calmRetryResponse(429, "", 10);
    return calmLook(new URLSearchParams(u.slice(6)).get("at"), "p1", "1111111111111111", navComponents(["/a", "/b", "/c"]));
  }, { clock: clockMark, startAt: "/a" });
  await pm.flush(); await pm.draw();
  pm.act({ name: "_go./b", context: {} });
  await clockMark.advance(1000, pm.flush);
  pm.act({ name: "_go./a", context: {} });
  await clockMark.advance(1000, pm.flush);
  failMarkLook = true;
  pm.act({ name: "_go./u1", context: {} });
  await clockMark.advance(100, pm.flush);
  pm.setMark(2);
  pm.fireMark();
  await clockMark.advance(100, pm.flush);
  failMarkLook = false;
  const tAfterMark = clockMark.now();
  await clockMark.advance(12000, pm.flush);
  assert.ok(markHits.some((h) => h.t >= tAfterMark && h.u.includes("ahead=1") && h.u.includes("/b")), "mark change during 429 drops old queue and refetches after pause");
  assert.ok(!markHits.some((h) => h.t >= tAfterMark && h.u.includes("ahead=1") && h.u.includes("/c")), "mark change skips unvisited /c");

  const clockDefer = makeCalmClock(), feeds = [], gateDefer = deferred(), renewGate = deferred();
  let holdRenew = false;
  const pd = openCalmPage(async (t) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    if (t === "/press") { await gateDefer.promise; return okResponse(200, '{"outcome":"refused","words":"No."}'); }
    const at = new URLSearchParams(u.slice(6)).get("at");
    if (holdRenew && !u.includes("ahead=1") && at === "/a") await renewGate.promise;
    return calmLook(at, at === "/a" ? "p1" : "p2", "1111111111111111", [calmBtn("7", "1"), ...navComponents(["/a", "/b"])]);
  }, { clock: clockDefer, startAt: "/a", onFeed: (l) => feeds.push(JSON.parse(l)) });
  await pd.flush(); await pd.draw();
  pd.act({ name: "_press", sourceComponentId: "btn", context: { tap: "knowhow.read", thing: "7", seen: "1" }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(1) } } });
  await clockDefer.advance(10, pd.flush);
  holdRenew = true;
  pd.act({ name: "_go./a", context: {} });
  await clockDefer.advance(10, pd.flush);
  gateDefer.resolve();
  await clockDefer.advance(50, pd.flush);
  pd.act({ name: "_go./b", context: {} });
  await clockDefer.advance(100, pd.flush);
  renewGate.resolve();
  await clockDefer.advance(100, pd.flush);
  assert.ok(!feeds.some((m) => m.updateDataModel?.surfaceId === "p1" && m.updateDataModel?.path === "/answers"), "p1 release deferred while on /b");
  pd.act({ name: "_back./a", context: {} });
  await clockDefer.advance(100, pd.flush);
  assert.ok(feeds.some((m) => m.updateDataModel?.surfaceId === "p1" && m.updateDataModel?.path === "/answers"), "deferred release kept for surface p1 still in pages");
  assert.ok(feeds.some((m) => m.juiAnswered?.press === RAW(1)), "deferred juiAnswered flushed when returning to p1");

  const clock2 = makeCalmClock(), times = [];
  const p = openCalmPage(async (t) => {
    const u = String(t);
    if (u.endsWith("/js/signs.js")) return okResponse(404, "");
    if (t === "/press") { times.push(clock2.now()); return calmRetryResponse(429, "", 60); }
    return calmLook(new URLSearchParams(u.slice(6)).get("at"), "p1", "1111111111111111", [calmBtn("7", "1"), ...navComponents(["/a"])]);
  }, { clock: clock2, startAt: "/a" });
  await p.flush(); await p.draw();
  p.act({ name: "_press", sourceComponentId: "btn", context: { tap: "knowhow.read", thing: "7", seen: "1" }, metadata: { extensions: { org_simplesoftware_jui_press: RAW(1) } } });
  await clock2.advance(65000, p.flush);
  assert.ok(times.length >= 2 && times[1] - times[0] >= 60000, "WAIT_MAX 60000 honors Retry-After: 60");
}

const checks = [
  next_pagesBehindRowsComeAfterTheListsOneByOne,
  next_besideAnotherPageTheNightsAreHeldWhereverThePersonStarts,
  next_theOrderForEachStart,
  next_aNightThatNobodyOpenedGoesBeforeAUsedPage,
  next_theRestOfTheMenuPushesOutNoNight,
  next_theMoneyOfTheNightOnTheScreenComesFirst,
  next_aRefusedLookGoesOnByItself,
  next_theMoneyOfALeftNightIsNoLongerNamed,
  next_aPageThatIsOnlyCheckedNamesNone,
  next_theNextPersonHasAWholeShare,
  next_aBrokenNightHoldsBackNoOtherPage,
  next_aServerThatAlwaysRefusesIsAskedSeldom,
  next_dataSavingAsksForNone,
  next_only28LooksInAMinuteAndTheRestFollows,
  next_aFreshOpeningHoldsAllThatTheMenuLeadsTo,
  next_aRowTakesThePlaceOfOneThatNobodyOpened,
  next_twoFreshOpeningsFitInOneMinute,
  next_aBurstPutsAtMostOneLookBeforeATap,
  next_aTapGoesFirstAndTheCutPageFollows,
  next_neverPushesOutAnotherPage,
  next_pastPagesGoFirst,
  next_aUsedPageStaysThoughItLaysLongest,
  next_aLargePageBehindARowTakesNoRoomOfAnother,
  next_onlySoundAddressesAndAtMostFour,
  next_aRefusedOrBrokenPageIsAskedForOnce,
  next_afterAPressTheyWaitAMinuteAndComeAgain,
  next_aKeptPageNamesItsOwn,
  next_aPageThatMayNotBeOpenedOrHasAFormIsNeverAskedForAgain,
  next_aTurnedPhoneAsksForABrokenPageOnceMore,
  next_afterAPressABrokenPageIsAskedForOnceMore,
  next_theNightOfTheLastPersonIsForgotten,
  next_theNamesOfTheLastPersonAreForgotten,
  next_aPageOfTheMenuAddsItsNames,
  next_aRenewedPageThatGrewPushesOutNoOther,
  met_eachTapSaysWhatItFound,
  met_aRefusalOfTheServerIsALimitToo,
  next_aTapOnANightAndItsMoneyMakesNoRequestOnThePage,
  review1_adoptedStaleAndLegacyPressRules,
  review2_adoptedUnsurePressKeptOn401,
  review3_osSleepDuringCheckUsesStartTime,
  review4_checkLeavesOtherTabDoneNoteAlone,
  review5_oldKeptPageRenewsAfterShortHide,
  review6_429StopsBackgroundAndAbortedLookKeepsRetryAfter,
  review7_look503And409SilentFor30sThenConnectingAgain,
  review8_goTagsAnsweredOnceAcross429AndSecondTap,
  review9_workerCrashOrNullJudgeIsFailedTryNotUnsent,
  review10_oneRateGateAndSharedJudgeAndRetryAfterAll,
  review11_smallOnesAndWaitMax60s,
  calm_sixtyFourTaps200msAnd500msNoNotice,
  calm_429OnKeptAndUnkeptSilentRetryAfter,
  calm_pressThenMenuTapFreshAndChanged,
  calm_twoPressesOnTwoPagesKeepOrder,
  calm_aFreshCheckIsGoodForOneMinute,
  calm_offline90sElevenMinutesAnd401,
  R8_P1_pressDropsStoreAndFetchesOnlyFirstThreeMenuPages,
  R8_P2_failedRenewalShowsChangedNoticeAfterRetryClearsAway,
  R8_P3_stayRenewalsDoNotGrowStoredPageLines,
  R8_P4_slowStoreLookupFallsThroughAt400msWithoutKillingWorker,
  R8_P6_waitingPressKeptWithQAndForgottenWhenRefused,
  R7_F1_aheadPersonSwitchTerminatesAndReloadsOnce,
  R7_F2_askPersonSwitchMidLookTerminatesWithoutDrawingA,
  R7_F3_aheadMissingMeReloadsAndSendsNoNotes,
  R7_D1_markPressFormAndDirectOtherMeReloadOnce,
  inSafariAWorkerInViewIsKeptAwake,
  theWorkerTellsWhatWasFelt,
  R7_F4_workerReportsPersonAndNeverHandsOnWrongPage,
  R7_F5_checksRequireTrueAndUpdatesAndSourceId,
  R7_F6_watchdogFailsRequestAtLimitPlus5sDespitePing,
  R7_F7_ageBannerFollowsTopPageAndBack,
  R7_F8_droppedAndRefusedWaitingTapsReportLeftOrFailed,
  R7_F9_workerDeathMidRequestDoesNotResendFelt,
  R7_F11_terminatedWorkerEventsIgnored,
  R6_F1_F2_keptRenewalSendsFromHoldsStayAndNew,
  R6_F2_waitingPressCheckedOnStayOverOldData,
  R6_storeKeepsPageAfterStayAndDropsDeletesAndKeepsFormFlags,
  R6_F3_heavyKeptPageDropsOldFirstAcrossAllFourLimits,
  R6_F3_weightBoundariesAndParentKeptAndBackThroughStore,
  workerStartsAfterFirstPictureAndReceiptStaysMain,
  aKeptPageTapMakesNoRequestBeforeThePicture,
  inPlaceRefreshDoesNotJumpOrRecreate,
  staleBannerShowsMinutesClearsAndChecksPress,
  pagesOlderThanThirtyMinutesAreNotDrawnFromCache,
  lruEvictsAtTwentyFourPagesAndOneMegabyte,
  pressesStayInOrderDirectlyFromPage,
  workerDeathMidPressDoesNotAffectDirectPress,
  withoutWorkerWorksAsLaneBaseNoCacheOrPrefetch,
  F1a_revokedPageDroppedAfterNoPageAnd403And404AndEnded,
  F1b_401NotRepopulatedByInflightPrefetch,
  F1c_missingMeNeverKeptAndClearsKnown,
  F1d_inflightPrefetchFromADoesNotWipeB,
  F1e_goDuring401DoesNotDrawCachedPage,
  F2b_ownPressAndFormInvalidateOtherKeptPages,
  F2c_howOverDropsOldKeptPage,
  F2d_emojiProbeSettlesBeforePrefetchAndCachesSentLayout,
  F3a_F3f_F3g_surfaceCollisionsAndTargetHolds,
  F3b_staleGetPageDoesNotHijackNewerNav,
  F3c_F3d_watchdogRestartsAndThreeDeathsMatchLaneBase,
  F3e_inflightPrefetchAbortedOnUserLook,
  F4_prefetchSpacingRecentMarksAndRateBudget,
  prefetchStopsOn400AheadOr429,
  F5_getPageAndParsedRequestOmitText,
  laterJsLateAnswersAsTodayThenActivates,
  laterJsNeverOrBrokenAnswersEveryTapAsToday,
  tapInFlightWhenLaterJsArrives,
  R2_F1_revokedPageNotRecachedAndUnblocksOnOpen,
  pageOfAPressHasTheMarkOfItsTime,
  R2_F2_onlyEmptyFieldsAreKept,
  R2_F2_everyOtherFormIsNotKept,
  R2_F2_personSwitchRefusesPress,
  R2_F3_ownPressFormAndTryEndEmptyWholeStore,
  R2_F4_markChangeShowsOldMarkPageWithAgeAndRenews,
  R2_F6_watchdogWaitsTimeoutPlusSlackAndPings,
  R2_F7a_waitingPressReleasedWithNoticeOnEveryExit,
  R2_F7c_workerDeathMidRevalidateStillChecksNewPage,
  R2_F8_stayDiffPreservesFormLinesAndCapturesHere,
  R2_F9_secondProbeEmojiDoesNotPrefetchEarly,
  R2_F10_abortedLookChangesNothing,
  R2_F12_workerOnlyGetsPagesAndViewer429StopsAhead,
  R3_F1_failedRenewalReleasesWaitingPressWithOneNoticeAndRetryStartsRenewal,
  R3_F1_twoHundredRandomOrdersKeepEveryInvariant,
  R3_F2_goOvertakenDuringGetPageAnswersTagOnce,
  R3_F3_waitingPressChecksSameButtonSeenAndChecks,
  R3_F4a_noKeepAndNoPrefetchBeforeFirstMark,
  R3_F4c_backToPageOlderThanFiveMinutesShowsAge,
  R3_F5_missingOrDifferentMeEmptiesWorkerWholly,
  R3_F6_sameAddressNewVersionKeepsFormSurfaceAndRemapsPut,
  R3_F7_interruptedPrefetchGoesFirstAndMarkChangeOnlyRefetchesRecent,
  R3_F8_aheadFailureOrTimeoutStopsPrefetchUntilRealLookSucceeds,
];

for (const check of checks) {
  activeJuis = [];
  await check();
  for (const jui of activeJuis) assert.deepEqual(jui.faults, [], `${check.name}: fake JUI faults`);
}
console.log(`club_js_pages_test: all ${checks.length} checks passed`);
