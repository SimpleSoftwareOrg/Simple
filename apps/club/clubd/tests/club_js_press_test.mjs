import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import vm from "node:vm";

import { makePressLine } from "../page/press.js";

const scriptPath = path.resolve(process.cwd(), "apps/club/clubd/page/club.js");
const scriptSource = fs.readFileSync(scriptPath, "utf8");
const pressScriptPath = path.resolve(process.cwd(), "apps/club/clubd/page/press.js");
const pressScriptSource = fs.readFileSync(pressScriptPath, "utf8");
const notesScriptPath = path.resolve(process.cwd(), "apps/club/clubd/page/notes.js");
const notesScriptSource = fs.readFileSync(notesScriptPath, "utf8");
const laterScriptPath = path.resolve(process.cwd(), "apps/club/clubd/page/later.js");
const laterScriptSource = fs.readFileSync(laterScriptPath, "utf8");
const pagesScriptPath = path.resolve(process.cwd(), "apps/club/clubd/page/pages.js");
const pagesScriptSource = fs.readFileSync(pagesScriptPath, "utf8");
const lineScriptPath = path.resolve(process.cwd(), "apps/club/clubd/page/line.js");
const lineScriptSource = fs.readFileSync(lineScriptPath, "utf8");
const typedScriptSource = fs.readFileSync(path.resolve(process.cwd(), "apps/club/clubd/page/typed.js"), "utf8");

export function patchPagesSource(source = pagesScriptSource, lineSource = lineScriptSource) {
  const lineMod = `const { makeLine } = (() => {\n${lineSource.replace("export function makeLine", "function makeLine")}\nreturn { makeLine };\n})();\nconst { makeTyped, withLeft, withValue } = (() => {\n${typedScriptSource.replace(/^export /gm, "")}\nreturn { makeTyped, withLeft, withValue };\n})();`;
  return source.replace('import { makeLine } from "./line.js";\nimport { makeTyped, withLeft, withValue } from "./typed.js";', lineMod);
}

export function loadLaterIn(ctx, source = laterScriptSource) {
  const body = source
    .replace('typeof import.meta?.url === "string" ? new URL("./pages.js", import.meta.url) : null', "globalThis.pagesUrl ?? null")
    .replace("export function open(", "function open(");
  return vm.runInContext(`(() => {\n${body}\nreturn { open };\n})()`, ctx);
}

export const TEST_NOW = 1798000000000;

export async function withTestTime(clock, run) {
  const given = { Date: { now: clock.now } };
  for (const name of ["setTimeout", "clearTimeout"]) if (clock[name]) given[name] = clock[name];
  const saved = Object.fromEntries(Object.keys(given).map((name) => [name, globalThis[name]]));
  Object.assign(globalThis, given);
  try { return await run(); } finally { Object.assign(globalThis, saved); }
}

export function startPagesWorker(selfObj, env = {}, source = pagesScriptSource) {
  class WorkerGlobalScope {}
  Object.setPrototypeOf(selfObj, WorkerGlobalScope.prototype);
  const ctx = vm.createContext({
    WorkerGlobalScope, self: selfObj, Date: { now: () => TEST_NOW }, setTimeout: () => 0, clearTimeout() {}, AbortController, URLSearchParams, TextEncoder, ...env,
  });
  vm.runInContext(patchPagesSource(source), ctx);
  return ctx;
}

function makeElement(tagName) {
  const classes = new Set();
  return {
    tagName,
    className: "",
    textContent: "",
    hidden: false,
    inert: false,
    ariaHidden: null,
    listeners: new Map(),
    style: { setProperty() {} },
    classList: {
      add(name) { classes.add(name); },
      remove(name) { classes.delete(name); },
      toggle(name, on) { if (on) classes.add(name); else classes.delete(name); },
      contains(name) { return classes.has(name); },
    },
    addEventListener(name, handler) { this.listeners.set(name, handler); },
    querySelector() { return null; },
    getBoundingClientRect() { return { x: 0, y: 0, width: 400, height: 800 }; },
    contains() { return false; },
    dispatchEvent() {},
  };
}

function makeLookBody(pagePath, surface, stamp, mark, extra = {}) {
  const head = JSON.stringify({
    ...extra,
    at: pagePath,
    title: "Article",
    how: "new",
    surface,
    stamp,
    weight: extra.weight ?? [30, 4864, 35, 0],
    drop: extra.drop ?? [],
  });
  const line = JSON.stringify({
    version: "1.0",
    createSurface: {
      surfaceId: surface,
      catalogId: "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json",
      components: extra.components ?? [],
      dataModel: { _: { as_of: `As of ${mark}` }, answers: [] },
    },
  });
  return `${head}\n${line}\n`;
}

export function makeHarness(source = scriptSource, given = {}) {
  const elements = new Map([
    ["stage", makeElement("main")],
    ["screen", makeElement("canvas")],
    ["notice", makeElement("section")],
    ["notice-text", makeElement("p")],
    ["notice-link", makeElement("button")],
    ["notice-ok", makeElement("button")],
  ]);
  const blobs = new Map();
  let blobCount = 0;
  let randomSeed = 1;
  const events = [];
  const presses = [];
  const looks = [];
  let onMessage = null;
  let held = null;
  let fetchHandler = async (target) => {
    if (String(target).startsWith("/look?")) {
      looks.push(String(target));
      return {
        type: "basic",
        ok: true,
        status: 200,
        redirected: false,
        headers: { get: () => "text/plain; charset=utf-8" },
        text: async () => makeLookBody("/posts", "p1", "1111111111111111", `12:0${looks.length}`),
      };
    }
    throw new Error(`unexpected fetch: ${target}`);
  };
  const timers = [];
  const every = [];
  const marks = [];
  const listeners = new Map();
  const windowListeners = new Map();
  const doc = {
    title: "Club",
    hidden: false,
    documentElement: { style: { setProperty() {} } },
    getElementById(name) { return elements.get(name); },
    querySelector() { return { content: "/ui/000000000000/" }; },
    addEventListener(name, handler) { listeners.set(name, handler); },
    elementFromPoint() { return null; },
  };
  const context = {
    document: doc,
    location: { pathname: "/posts", search: "", origin: "https://club.example.org", reload() { events.push("reload"); }, assign() {} },
    history: { state: null, replaceState() {}, pushState() {}, back() {} },
    navigator: { onLine: true },
    innerWidth: 412,
    innerHeight: 800,
    performance: { now: () => 0 },
    Date: { now: () => TEST_NOW },
    matchMedia: () => ({ matches: false, addEventListener() {} }),
    getComputedStyle: () => ({ fontSize: "16px" }),
    addEventListener(name, handler) { windowListeners.set(name, handler); },
    setTimeout(callback, delay) {
      const id = timers.length + 1;
      timers.push({ id, callback, delay });
      return id;
    },
    clearTimeout(id) {
      const index = timers.findIndex((timer) => timer.id === id);
      if (index >= 0) timers[index].cleared = true;
    },
    setInterval(callback, delay) { every.push({ callback, delay }); },
    requestAnimationFrame() {},
    AbortController, queueMicrotask,
    URL: {
      createObjectURL(blob) {
        const url = `blob:${++blobCount}`;
        blobs.set(url, blob.text);
        return url;
      },
      revokeObjectURL() {},
    },
    Blob: class FakeBlob {
      constructor(parts) { this.text = parts.join(""); }
    },
    crypto: {
      getRandomValues(bytes) {
        for (let index = 0; index < bytes.length; index++) {
          randomSeed = (randomSeed * 1103515245 + 12345) >>> 0;
          bytes[index] = (randomSeed >>> 16) & 0xff;
        }
        return bytes;
      },
    },
    fetch: async (target, init) => {
      if (target === "/press") presses.push(JSON.parse(init.body));
      return fetchHandler(target, init);
    },
    loadTry: async () => { throw new Error("no such file"); },
    loadForm: async () => { throw new Error("no such file"); },
    loadLater: async () => { throw new Error("no such file"); },
    ...given,
    startJui: async (canvas, options) => {
      onMessage = options.onMessage;
      let failCount = 0;
      return {
        protocol: {
          postMessage(message) {
            if (message.type !== "stream") return;
            const lines = blobs.get(message.url).split("\n").filter(Boolean);
            for (const line of lines) { events.push({ kind: "line", line }); if (given.onFeed?.(line)) failCount++; }
            const fed = () => onMessage(null, { type: "streamed", tag: message.tag, failures: failCount });
            if (held) held.push(fed);
            else queueMicrotask(fed);
          },
        },
      };
    },
  };
  const answering = context.fetch;
  context.fetch = async (target, init) => {
    if (target !== "/look?mark") return answering(target, init);
    return okResponse(200, marks.length ? `{"mark":${marks.at(-1)}}` : "{}");
  };
  const pressModule = `const { makePressLine } = (() => {\n${(given.pressSource ?? pressScriptSource).replace("export function makePressLine", "function makePressLine")}\nreturn { makePressLine };\n})();`;
  const notesModule = `const { makeNotes, makeRate } = (() => {\n${notesScriptSource.replace("export function makeNotes", "function makeNotes").replace("export function makeRate", "function makeRate")}\nreturn { makeNotes, makeRate };\n})();`;
  const patched = source.replace(
    'import { makeNotes, makeRate } from "./notes.js";',
    notesModule,
  ).replace(
    'import { makePressLine } from "./press.js";',
    pressModule,
  ).replace(
    'const base = uiBase(), { startJui } = await import(`${base}js/main.js`);',
    "const base = uiBase(), { startJui } = globalThis;",
  ).replace('import("./try.js")', "loadTry()").replace('import("./form.js")', "loadForm()").replace('import("./later.js")', "loadLaterMod()");
  const ctx = vm.createContext(context);
  context.loadLaterMod = given.withLater ? async () => loadLaterIn(ctx, given.laterSource) : context.loadLater;
  vm.runInContext(patched, ctx);

  async function flush(turns = 12) {
    for (let index = 0; index < turns; index++) await new Promise((resolve) => setImmediate(resolve));
  }

  function sendAction(action) {
    onMessage(null, { type: "action", json: `${JSON.stringify({ action })}\n` });
  }

  return {
    elements,
    events,
    presses,
    looks,
    flush,
    ctx,
    sendAction,
    send(message) { onMessage(null, message); },
    setFetch(handler) { fetchHandler = handler; },
    timers,
    every,
    marks,
    holdFeed(on) {
      const waiting = held ?? [];
      held = on ? [] : null;
      for (const fed of waiting) fed();
    },
    hide(hidden) {
      doc.hidden = hidden;
      listeners.get("visibilitychange")?.();
    },
    onDocument(name, event) { listeners.get(name)?.(event); },
    online() { windowListeners.get("online")?.(); },
    storage(event) { windowListeners.get("storage")?.(event); },
    clickNotice() { elements.get("notice-link").listeners.get("click")(); },
    clickOk() { elements.get("notice-ok").listeners.get("click")(); },
    parsedLines() {
      return events.filter((entry) => entry.kind === "line").map((entry) => JSON.parse(entry.line));
    },
  };
}

export function makePressAction(numberValue, mode = "with") {
  const action = { name: "_press", context: { tap: "knowhow.read", thing: "7", seen: "1", named: true } };
  if (mode === "with") action.metadata = { extensions: { org_simplesoftware_jui_press: numberValue } };
  if (mode === "no_extensions") action.metadata = {};
  if (mode === "null_metadata") action.metadata = null;
  if (mode === "null_extensions") action.metadata = { extensions: null };
  return action;
}

export function okResponse(status, body) {
  return {
    type: "basic",
    ok: status >= 200 && status < 300,
    status,
    redirected: false,
    headers: { get: () => "application/json" },
    text: async () => body,
  };
}

export function lookResponse(pagePath, surface, stamp, mark, extra) {
  return {
    type: "basic",
    ok: true,
    status: 200,
    redirected: false,
    headers: { get: () => "text/plain; charset=utf-8" },
    text: async () => makeLookBody(pagePath, surface, stamp, mark, extra),
  };
}

export function deferred() {
  let resolve;
  const promise = new Promise((res) => { resolve = res; });
  return { promise, resolve };
}

async function testValidNumbers(source) {
  const cases = [
    ["0123456789abcdef-7", "0123456789abcdef0000000000000007"],
    ["0000000000000000-1", "00000000000000000000000000000001"],
    ["ffffffffffffffff-4294967295", "ffffffffffffffff00000000ffffffff"],
  ];
  for (const [raw, expected] of cases) {
    const harness = makeHarness(source);
    await harness.flush();
    harness.events.length = 0;
    harness.setFetch(async (target) => {
      if (target === "/press") return okResponse(200, '{"outcome":"done","words":"Done."}');
      return lookResponse("/posts", "p2", "2222222222222222", "12:02");
    });
    harness.sendAction(makePressAction(raw));
    await harness.flush();
    assert.equal(harness.presses.length, 1);
    assert.equal(harness.presses[0].number, expected);
    const lines = harness.parsedLines();
    const answered = lines.filter((line) => line.juiAnswered);
    assert.equal(answered.length, 1);
    assert.deepEqual(answered[0], { version: "1.0", juiAnswered: { press: raw } });
    assert.equal(lines.at(-1).juiAnswered.press, raw);
    assert.ok(lines.findIndex((line) => line.createSurface) < lines.findIndex((line) => line.juiAnswered));
  }
}

async function testInvalidNumbersFallBackToHex(source) {
  const cases = [
    ["0123456789abcde-7", "with"],
    ["0123456789abcdef0-7", "with"],
    ["0123456789ABCDEf-7", "with"],
    ["0123456789abcdef-0", "with"],
    ["0123456789abcdef-07", "with"],
    ["0123456789abcdef-4294967296", "with"],
    ["0123456789abcdef-7\n", "with"],
    [" 0123456789abcdef-7", "with"],
    [12345, "with"],
    [null, "with"],
    [true, "with"],
    [{}, "with"],
    [["0123456789abcdef-7"], "with"],
    [undefined, "none"],
    [undefined, "no_extensions"],
    [undefined, "null_metadata"],
    [undefined, "null_extensions"],
  ];
  for (const [value, mode] of cases) {
    const harness = makeHarness(source);
    await harness.flush();
    harness.events.length = 0;
    harness.setFetch(async (target) => {
      if (target === "/press") return okResponse(200, '{"outcome":"done","words":"Done."}');
      return lookResponse("/posts", "p2", "2222222222222222", "12:02");
    });
    harness.sendAction(makePressAction(value, mode));
    await harness.flush();
    assert.equal(harness.presses.length, 1);
    assert.match(harness.presses[0].number, /^[0-9a-f]{32}$/);
    const answered = harness.parsedLines().filter((line) => line.juiAnswered);
    assert.equal(answered.length, 0);
  }
  const symbolHarness = makeHarness(source);
  await symbolHarness.flush();
  symbolHarness.events.length = 0;
  symbolHarness.setFetch(async (target) => {
    if (target === "/press") return okResponse(200, '{"outcome":"done","words":"Done."}');
    return lookResponse("/posts", "p2", "2222222222222222", "12:02");
  });
  symbolHarness.sendAction(makePressAction(Symbol("press")));
  await symbolHarness.flush();
  assert.equal(symbolHarness.presses.length, 1);
  assert.match(symbolHarness.presses[0].number, /^[0-9a-f]{32}$/);
  assert.equal(symbolHarness.parsedLines().filter((line) => line.juiAnswered).length, 0);
}

async function testTwoPressesAndNoTryAgain(source) {
  const harness = makeHarness(source);
  await harness.flush();
  harness.setFetch(async (target) => {
    if (target === "/press") return okResponse(200, '{"outcome":"done","words":"Done."}');
    return lookResponse("/posts", "p2", "2222222222222222", "12:02");
  });
  harness.sendAction(makePressAction("0123456789abcdef-1"));
  await harness.flush();
  harness.sendAction(makePressAction("0123456789abcdef-2"));
  await harness.flush();
  assert.equal(harness.presses.length, 2);
  assert.notEqual(harness.presses[0].number, harness.presses[1].number);

  const retry = makeHarness(source);
  await retry.flush();
  retry.events.length = 0;
  retry.setFetch(async () => okResponse(500, ""));
  retry.sendAction(makePressAction("0123456789abcdef-9"));
  await retry.flush();
  assert.equal(retry.presses.length, 1);
  assert.equal(retry.elements.get("notice-text").textContent, "Not known yet. Asking again.");
  assert.equal(retry.elements.get("notice-link").textContent, "OK");
  assert.equal(retry.parsedLines().filter((line) => line.juiAnswered).length, 1);
  retry.clickNotice();
  await retry.flush();
  assert.equal(retry.presses.length, 1);
  assert.notEqual(retry.elements.get("notice-text").textContent, "Not known yet. Asking again.");
  assert.equal(retry.parsedLines().filter((line) => line.juiAnswered).length, 1);
}

async function testRefusalsFreeSurface(source) {
  const cases = [
    [401, "", "Your sign-in is over.", "Sign in again"],
    [403, "", "This button does not work now. Look at the page.", "Load again"],
    [404, "", "This button does not work now. Look at the page.", "Load again"],
    [429, "", "Loading", ""],
    [0, "", "Not known yet. Asking again.", "OK"],
    [200, '{"outcome":"refused","words":"Already changed."}', "Already changed.", "OK"],
  ];
  for (const [status, body, words, label] of cases) {
    const harness = makeHarness(source);
    await harness.flush();
    harness.events.length = 0;
    harness.setFetch(async () => okResponse(status, body));
    harness.sendAction(makePressAction("0123456789abcdef-3"));
    await harness.flush();
    assert.equal(harness.elements.get("notice-text").textContent, words);
    assert.equal(harness.elements.get("notice-link").textContent, label);
    const lines = harness.parsedLines();
    assert.deepEqual(lines, status === 429 ? [] : [
      { version: "1.0", updateDataModel: { surfaceId: "p1", path: "/answers", value: [] } },
      { version: "1.0", juiAnswered: { press: "0123456789abcdef-3" } },
    ]);
  }
}

async function testNavigationSuppressesAnswer(source) {
  for (const outcome of ["done", "refused"]) {
    const harness = makeHarness(source);
    await harness.flush();
    harness.events.length = 0;
    const gate = deferred();
    harness.setFetch(async (target) => {
      if (target === "/press") return gate.promise;
      return lookResponse("/nights", "p2", "2222222222222222", "12:03");
    });
    harness.sendAction(makePressAction("0123456789abcdef-4"));
    await harness.flush(2);
    harness.sendAction({ name: "_go./nights", context: {} });
    await harness.flush();
    gate.resolve(outcome === "done" ? okResponse(200, '{"outcome":"done"}') : okResponse(403, ""));
    await harness.flush();
    assert.equal(harness.parsedLines().filter((line) => line.juiAnswered).length, 0);
    assert.equal(harness.parsedLines().filter((line) => line.updateDataModel).length, 0);
  }

  const duringLook = makeHarness(source);
  await duringLook.flush();
  duringLook.events.length = 0;
  const lookGate = deferred();
  let lookCalls = 0;
  duringLook.setFetch(async (target) => {
    if (target === "/press") return okResponse(200, '{"outcome":"done"}');
    lookCalls++;
    if (lookCalls === 1) return lookGate.promise;
    return lookResponse("/nights", "p2", "2222222222222222", "12:04");
  });
  duringLook.sendAction(makePressAction("0123456789abcdef-5"));
  await duringLook.flush(4);
  duringLook.sendAction({ name: "_go./nights", context: {} });
  await duringLook.flush();
  lookGate.resolve(lookResponse("/posts", "p3", "3333333333333333", "12:05"));
  await duringLook.flush();
  assert.equal(duringLook.parsedLines().filter((line) => line.juiAnswered).length, 0);
}

async function testBusyBlocksSecondPress(source) {
  const harness = makeHarness(source);
  await harness.flush();
  harness.events.length = 0;
  const first = deferred();
  const second = deferred();
  let call = 0;
  harness.setFetch(async (target) => {
    if (target === "/press") return (++call === 1 ? first : second).promise;
    return lookResponse("/posts", "p2", "2222222222222222", "12:06");
  });
  harness.sendAction(makePressAction("0123456789abcdef-6"));
  harness.sendAction(makePressAction("0123456789abcdef-7"));
  await harness.flush(4);
  assert.equal(harness.presses.length, 1);
  assert.equal(harness.elements.get("notice-text").textContent.replace(/^Loading$/, ""), "");
  assert.equal(harness.parsedLines().filter((line) => line.juiAnswered).length, 0);
  first.resolve(okResponse(200, '{"outcome":"done"}'));
  await harness.flush(4);
  assert.equal(harness.presses.length, 2);
  assert.deepEqual(harness.presses.map((sent) => sent.number), [
    "0123456789abcdef0000000000000006",
    "0123456789abcdef0000000000000007",
  ]);
  second.resolve(okResponse(200, '{"outcome":"done"}'));
  await harness.flush();
  assert.deepEqual(harness.parsedLines().filter((line) => line.juiAnswered).map((line) => line.juiAnswered.press), [
    "0123456789abcdef-6",
    "0123456789abcdef-7",
  ]);
}

function makeFakeStorage() {
  const data = new Map();
  return {
    data,
    get length() { return data.size; },
    key(index) { return [...data.keys()][index]; },
    getItem(key) { return data.get(key) ?? null; },
    setItem(key, value) { data.set(key, String(value)); },
    removeItem(key) { data.delete(key); },
  };
}

function retryResponse(status, body, retryAfter) {
  return {
    type: "basic",
    ok: status >= 200 && status < 300,
    status,
    redirected: false,
    headers: { get: (name) => (String(name).toLowerCase() === "retry-after" ? String(retryAfter) : "application/json") },
    text: async () => body,
  };
}

function makeQuickAction(index, thing = String(index), seen = "1") {
  return {
    name: "_press",
    context: { tap: "knowhow.read", thing, seen, named: true },
    metadata: { extensions: { org_simplesoftware_jui_press: `0123456789abcdef-${index}` } },
  };
}

async function testFiveQuickPressesInOrderWithOneLook(source) {
  const clock = { now: 1000000 };
  const harness = makeHarness(source, { Date: { now: () => clock.now }, localStorage: makeFakeStorage() });
  await harness.flush();
  harness.looks.length = 0;
  harness.events.length = 0;
  const gates = [deferred(), deferred(), deferred(), deferred(), deferred()];
  let sentIndex = 0;
  harness.setFetch(async (target) => {
    if (target === "/press") return gates[sentIndex++].promise;
    harness.looks.push(String(target));
    return lookResponse("/posts", "p2", "2222222222222222", "12:07");
  });
  for (let index = 1; index <= 5; index++) {
    clock.now += 20;
    harness.sendAction(makeQuickAction(index));
  }
  await harness.flush();
  assert.equal(harness.presses.length, 1);
  assert.equal(harness.elements.get("notice-text").textContent.replace(/^Loading$/, ""), "");
  for (let index = 0; index < 5; index++) {
    clock.now += 20;
    gates[index].resolve(okResponse(200, '{"outcome":"done"}'));
    await harness.flush();
    assert.equal(harness.presses.length, Math.min(index + 2, 5));
    assert.equal(harness.elements.get("notice-text").textContent.replace(/^Loading$/, ""), "");
  }
  assert.deepEqual(harness.presses.map((sent) => sent.thing), ["1", "2", "3", "4", "5"]);
  assert.deepEqual(harness.presses.map((sent) => sent.number), [1, 2, 3, 4, 5].map((n) => `0123456789abcdef000000000000000${n}`));
  assert.equal(harness.looks.length, 1, "one look after the last done press");
  assert.deepEqual(harness.parsedLines().filter((line) => line.juiAnswered).map((line) => line.juiAnswered.press), [1, 2, 3, 4, 5].map((n) => `0123456789abcdef-${n}`));
}

async function testSlowServerBatchesLooksAndKeepsOrder(source) {
  const clock = { now: 1000000 };
  const harness = makeHarness(source, { Date: { now: () => clock.now }, localStorage: makeFakeStorage() });
  await harness.flush();
  harness.looks.length = 0;
  const gates = [deferred(), deferred(), deferred(), deferred(), deferred()];
  let sentIndex = 0;
  harness.setFetch(async (target) => {
    if (target === "/press") return gates[sentIndex++].promise;
    harness.looks.push(String(target));
    return lookResponse("/posts", "p2", "2222222222222222", "12:08");
  });
  for (let index = 1; index <= 5; index++) harness.sendAction(makeQuickAction(index));
  for (let index = 0; index < 5; index++) {
    clock.now += 3000;
    gates[index].resolve(okResponse(200, '{"outcome":"done"}'));
    await harness.flush();
  }
  assert.deepEqual(harness.presses.map((sent) => sent.thing), ["1", "2", "3", "4", "5"]);
  assert.equal(harness.looks.length, 3, "at most one look per second plus final look");
}

async function testFailureInMiddleContinuesLine(source) {
  const harness = makeHarness(source, { localStorage: makeFakeStorage() });
  await harness.flush();
  const gates = [deferred(), deferred(), deferred(), deferred(), deferred()];
  let sentIndex = 0;
  harness.setFetch(async (target) => {
    if (target === "/press") return gates[sentIndex++].promise;
    return lookResponse("/posts", "p2", "2222222222222222", "12:09");
  });
  for (let index = 1; index <= 5; index++) harness.sendAction(makeQuickAction(index));
  gates[0].resolve(okResponse(200, '{"outcome":"done"}'));
  await harness.flush();
  gates[1].resolve(okResponse(200, '{"outcome":"done"}'));
  await harness.flush();
  gates[2].resolve(okResponse(200, '{"outcome":"refused","words":"Bad state."}'));
  await harness.flush();
  assert.equal(harness.elements.get("notice-text").textContent, "Bad state.");
  gates[3].resolve(okResponse(200, '{"outcome":"done"}'));
  await harness.flush();
  gates[4].resolve(okResponse(200, '{"outcome":"done"}'));
  await harness.flush();
  assert.deepEqual(harness.presses.map((sent) => sent.thing), ["1", "2", "3", "4", "5"]);
}

async function testNavigationKeepsQueuedPresses(source) {
  const storage = makeFakeStorage();
  const harness = makeHarness(source, { localStorage: storage });
  await harness.flush();
  harness.events.length = 0;
  const gates = [deferred(), deferred(), deferred()];
  let sentIndex = 0;
  harness.setFetch(async (target) => {
    if (target === "/press") return gates[sentIndex++].promise;
    return lookResponse("/nights", "p2", "2222222222222222", "12:10");
  });
  for (let index = 1; index <= 3; index++) harness.sendAction(makeQuickAction(index));
  await harness.flush(4);
  harness.sendAction({ name: "_go./nights", context: {} });
  await harness.flush();
  for (const gate of gates) {
    gate.resolve(okResponse(200, '{"outcome":"done"}'));
    await harness.flush();
  }
  assert.deepEqual(harness.presses.map((sent) => sent.thing), ["1", "2", "3"]);
  assert.equal(harness.parsedLines().filter((line) => line.juiAnswered).length, 0);
  const saved = [...storage.data.values()].map((text) => JSON.parse(text));
  assert.ok(saved.every((note) => note.p === "/posts"));
}

async function testReloadResumesFreshAndReportsOldAndUsesKnownAnswer(source) {
  const storage = makeFakeStorage();
  const clock = { now: 1000000 };
  const first = makeHarness(source, { Date: { now: () => clock.now }, localStorage: storage });
  await first.flush();
  const hold = deferred();
  first.setFetch(async (target) => (target === "/press" ? hold.promise : lookResponse("/posts", "p1", "1111111111111111", "12:00", { me: "aaaaaaaaaaaaaaaa" })));
  first.sendAction(makeQuickAction(1));
  first.sendAction(makeQuickAction(2));
  first.sendAction(makeQuickAction(3));
  await first.flush(4);
  const num2 = "0123456789abcdef0000000000000002";
  const num3 = "0123456789abcdef0000000000000003";
  assert.ok(JSON.parse(storage.getItem(`was.${num2}`)).q);
  assert.ok(JSON.parse(storage.getItem(`was.${num3}`)).q);
  assert.equal(JSON.parse(storage.getItem("was.0123456789abcdef0000000000000001")).q, undefined);

  const oldNote = JSON.parse(storage.getItem(`was.${num3}`));
  oldNote.t = clock.now - 61000;
  oldNote.p = "/knowhow/9";
  oldNote.n = "Bar guide";
  storage.setItem(`was.${num3}`, JSON.stringify(oldNote));
  const freshNote = JSON.parse(storage.getItem(`was.${num2}`));
  freshNote.m = "aaaaaaaaaaaaaaaa";
  storage.setItem(`was.${num2}`, JSON.stringify(freshNote));
  const oldRef = JSON.parse(storage.getItem(`was.${num3}`));
  oldRef.m = "aaaaaaaaaaaaaaaa";
  storage.setItem(`was.${num3}`, JSON.stringify(oldRef));
  storage.removeItem("was.0123456789abcdef0000000000000001");

  const known = new Map([[num2, '{"outcome":"refused","words":"Already known."}']]);
  const second = makeHarness(source, {
    Date: { now: () => clock.now },
    localStorage: storage,
    fetch: async (target, init) => {
      if (target === "/press") {
        const sent = JSON.parse(init.body);
        second.presses.push(sent);
        return okResponse(200, known.get(sent.number) ?? '{"outcome":"done"}');
      }
      return lookResponse("/posts", "p1", "1111111111111111", "12:00", { me: "aaaaaaaaaaaaaaaa" });
    },
  });
  await second.flush();
  assert.deepEqual(second.presses.map((sent) => sent.number), [num2]);
  assert.equal(second.elements.get("notice-text").textContent, "Bar guide: Not sent. It waited too long. (1 of 2)");
  assert.equal(second.elements.get("notice-link").textContent, "Open");
  second.clickOk();
  await second.flush();
  assert.equal(second.elements.get("notice-text").textContent, "Already known.");
}

async function testOfflinePausesAndResumesOnOnlineAndVisibilityAndTimer(source) {
  for (const wake of ["online", "visible", "timer"]) {
    const harness = makeHarness(source, { localStorage: makeFakeStorage() });
    await harness.flush();
    let offline = true;
    harness.setFetch(async (target) => {
      if (target === "/press") return offline ? okResponse(0, "") : okResponse(200, '{"outcome":"done"}');
      return lookResponse("/posts", "p2", "2222222222222222", "12:11");
    });
    harness.sendAction(makeQuickAction(1));
    harness.sendAction(makeQuickAction(2));
    await harness.flush();
    assert.deepEqual(harness.presses.map((sent) => sent.thing), ["1"]);
    offline = false;
    if (wake === "online") harness.online();
    else if (wake === "visible") { harness.hide(true); harness.hide(false); }
    else harness.timers.find((timer) => !timer.cleared && timer.delay === 2000).callback();
    await harness.flush();
    assert.deepEqual(harness.presses.map((sent) => sent.thing), ["1", "1", "2"], wake);
    assert.equal(harness.presses[0].number, harness.presses[1].number, wake);
  }
}

async function testAuth401KeepsQueueAndStops(source) {
  const storage = makeFakeStorage();
  const harness = makeHarness(source, { localStorage: storage });
  await harness.flush();
  harness.setFetch(async (target) => (target === "/press" ? okResponse(401, "") : lookResponse("/posts", "p1", "1111111111111111", "12:00")));
  harness.sendAction(makeQuickAction(1));
  harness.sendAction(makeQuickAction(2));
  await harness.flush();
  assert.equal(harness.presses.length, 1);
  assert.equal(harness.elements.get("notice-text").textContent, "Your sign-in is over.");
  assert.equal(storage.data.size, 2);
  harness.online();
  await harness.flush();
  assert.equal(harness.presses.length, 1);
}

async function testWhatA401DidNotTakeIsSentAfterSigningIn(source) {
  for (const lost of [false, true]) {
    const storage = makeFakeStorage();
    const first = makeHarness(source, { localStorage: storage });
    await first.flush();
    const answers = lost ? [0, 401] : [401];
    first.setFetch(async (target) => (target === "/press" ? okResponse(answers.shift(), "") : lookResponse("/posts", "p1", "1111111111111111", "12:00")));
    first.sendAction(makeQuickAction(1));
    first.sendAction(makeQuickAction(2));
    await first.flush();
    if (lost) first.timers.find((timer) => !timer.cleared && timer.delay === 2000).callback();
    await first.flush();
    assert.equal(first.elements.get("notice-text").textContent, "Your sign-in is over.");
    const second = makeHarness(source, {
      localStorage: storage,
      fetch: async (target, init) => {
        if (target !== "/press") return lookResponse("/posts", "p1", "1111111111111111", "12:00");
        second.presses.push(JSON.parse(init.body));
        return okResponse(200, '{"outcome":"done"}');
      },
    });
    await second.flush();
    assert.deepEqual(second.presses.map((sent) => sent.number), first.presses.slice(0, lost ? 0 : 1).map((sent) => sent.number).concat("0123456789abcdef0000000000000002"));
  }
}

async function testRateLimit429WaitsSilentlyUnder3sAndShowsOver3s(source) {
  for (const [after, expectedWords] of [[1, ""], [10, ""]]) {
    const harness = makeHarness(source, { localStorage: makeFakeStorage() });
    await harness.flush();
    let limited = true;
    harness.setFetch(async (target) => {
      if (target === "/press") return limited ? retryResponse(429, "", after) : okResponse(200, '{"outcome":"done"}');
      return lookResponse("/posts", "p2", "2222222222222222", "12:12");
    });
    harness.sendAction(makeQuickAction(1));
    harness.sendAction(makeQuickAction(2));
    await harness.flush();
    assert.equal(harness.presses.length, 1);
    assert.equal(harness.elements.get("notice-text").textContent.replace(/^Loading$/, ""), expectedWords);
    limited = false;
    const due = harness.timers.filter((timer) => !timer.cleared && timer.delay === after * 1000);
    if (due.length > 1) {
      due[0].callback();
      await harness.flush();
      assert.equal(harness.presses.length, 1, "look does not cut server pause short");
    }
    due.at(-1).callback();
    await harness.flush();
    assert.deepEqual(harness.presses.map((sent) => sent.thing), ["1", "1", "2"]);
  }
}

async function testLineCapAndControlIsolation(source) {
  const harness = makeHarness(source, { localStorage: makeFakeStorage() });
  await harness.flush();
  harness.events.length = 0;
  const gates = [];
  harness.setFetch(async (target) => {
    if (target === "/press") {
      const gate = deferred();
      gates.push(gate);
      return gate.promise;
    }
    return lookResponse("/posts", "p2", "2222222222222222", "12:13");
  });
  for (let index = 1; index <= 50; index++) harness.sendAction(makeQuickAction(index));
  await harness.flush(4);
  assert.equal(harness.elements.get("notice-text").textContent.replace(/^Loading$/, ""), "");
  harness.sendAction(makeQuickAction(51));
  await harness.flush(4);
  assert.equal(harness.elements.get("notice-text").textContent, "One moment. Your last press is still at work.");
  assert.deepEqual(harness.parsedLines(), [{ version: "1.0", juiAnswered: { press: "0123456789abcdef-51" } }]);
  harness.events.length = 0;
  gates[0].resolve(okResponse(200, '{"outcome":"refused","words":"No."}'));
  await harness.flush(4);
  assert.deepEqual(harness.parsedLines(), [{ version: "1.0", juiAnswered: { press: "0123456789abcdef-1" } }]);
}

async function testLinksGoToEveryAddressOfOurs(source) {
  const good = ["/knowhow/105", "/knowhow/105.41", "/knowhow/105.41.2", "/knowhow/4294967295.4294967295.4294967295", "/p/a-new-page",
    "/a-new-page", "/p/a-new-page?try=12", "/nights?after=nights.2026-01-01,try=3"];
  const bad = ["//elsewhere", "https://club.example.org/nights", "nights", "/Nights", "/a new page", "/nights?of=1", "/nights?try=",
    "/nights?try=1&to=2", "/nights%2f", `/${"a".repeat(400)}`];
  for (const to of [...good, ...bad]) {
    const harness = makeHarness(source);
    await harness.flush();
    const asked = [];
    harness.setFetch(async (target) => {
      asked.push(String(target));
      return lookResponse(to, "p2", "2222222222222222", "12:07");
    });
    harness.sendAction({ name: "_go", context: { to } });
    await harness.flush();
    if (good.includes(to)) assert.ok(asked.length === 1 && asked[0].startsWith(`/look?at=${to}&`), `${to}: ${asked}`);
    else assert.deepEqual(asked, [], to);
  }
}

async function testKeptScreensAreSeenWithoutReload(source) {
  const harness = makeHarness(source);
  await harness.flush();
  const watch = harness.every.find((each) => each.delay === 10000);
  const asked = [];
  harness.setFetch(async (target) => {
    asked.push(String(target));
    return lookResponse("/posts", "p1", "1111111111111111", "12:07");
  });
  const turn = async (mark) => {
    if (mark) harness.marks.push(mark);
    watch.callback();
    await harness.flush();
    return asked.length;
  };
  assert.equal(await turn(0), 0, "a server without a mark");
  assert.equal(await turn(4), 0, "the first mark is only noted");
  assert.equal(await turn(4), 0, "nothing was kept");
  assert.equal(await turn(5), 1, "something was kept");
  assert.equal(await turn(5), 1, "seen once");
  harness.hide(true);
  assert.equal(await turn(6), 1, "nobody looks");
  harness.hide(false);
  assert.ok(await turn(6) >= 2, "seen on coming back");
  assert.equal(harness.events.filter((event) => event === "reload").length, 0);
}

async function testAListOfATryStaysInTheTry(source) {
  const harness = makeHarness(source);
  await harness.flush();
  const asked = [];
  harness.setFetch(async (target) => {
    asked.push(new URLSearchParams(String(target).slice(6)).get("at"));
    return lookResponse("/posts?try=7", "p2", "2222222222222222", "12:07");
  });
  harness.sendAction({ name: "_go", context: { to: "/posts?try=7" } });
  await harness.flush();
  harness.sendAction({ name: "_next", context: { list: "posts", after: "b1" } });
  await harness.flush();
  harness.sendAction({ name: "_first", context: {} });
  await harness.flush();
  assert.deepEqual(asked, ["/posts?try=7", "/posts?after=posts.b1,try=7", "/posts?try=7"]);
}

async function testChartsThatDoNotLoadComeAsText(source) {
  const harness = makeHarness(source);
  await harness.flush();
  assert.ok(harness.looks.length === 1 && harness.looks[0].includes("&charts=1"));
  harness.send({ type: "package", catalog: "io.github.simplesoftwareorg.jui.chart.v1", loaded: false, reason: "fetch" });
  await harness.flush();
  assert.ok(harness.looks.length === 2 && !harness.looks[1].includes("&charts=") && harness.looks[1].includes("&trouble=8"));
  assert.notEqual(harness.elements.get("notice-link").textContent, "Load again");
  harness.sendAction({ name: "_again" });
  await harness.flush();
  assert.ok(harness.looks.length === 3 && !harness.looks[2].includes("&charts=") && !harness.looks[2].includes("&trouble="));
  harness.send({ type: "package", catalog: "io.github.simplesoftwareorg.jui.table.v1", loaded: false, reason: "fetch" });
  await harness.flush();
  assert.equal(harness.looks.length, 3);
  assert.equal(harness.elements.get("notice-link").textContent, "Load again");
}

async function testAServerThatDoesNotKnowChartsIsAskedWithout(source) {
  const harness = makeHarness(source);
  await harness.flush();
  const asked = [];
  harness.setFetch(async (target) => {
    asked.push(String(target));
    const good = !String(target).includes("&charts=");
    return {
      type: "basic", ok: good, status: good ? 200 : 400, redirected: false, headers: { get: () => "text/plain; charset=utf-8" },
      text: async () => (good ? makeLookBody("/posts", "p1", "1111111111111111", "12:00") : ""),
    };
  });
  harness.sendAction({ name: "_again" });
  await harness.flush();
  assert.ok(asked.length === 2 && asked[0].includes("&charts=1") && !asked[1].includes("&charts="), `${asked}`);
}

function makeCountedStorage() {
  const data = new Map();
  let getCount = 0;
  let setCount = 0;
  let failSet = false;
  return {
    data,
    get stats() { return { getCount, setCount }; },
    resetStats() { getCount = 0; setCount = 0; },
    setFailSet(on) { failSet = on; },
    get length() { return data.size; },
    key(index) { return [...data.keys()][index]; },
    getItem(key) { getCount++; return data.get(key) ?? null; },
    setItem(key, value) {
      setCount++;
      if (failSet) throw new Error("quota");
      data.set(key, String(value));
    },
    removeItem(key) { data.delete(key); },
  };
}

function makeQuickTap(index, thing = String(index), tap = "knowhow.read") {
  return {
    name: "_press",
    context: { tap, thing, seen: "1", named: true },
    metadata: { extensions: { org_simplesoftware_jui_press: `0123456789abcdef-${index}` } },
  };
}

async function testBusy409And503AndRetryAfterClampAndPauseHolds(source) {
  for (const [status, body, after, expectedWords] of [
    [409, '{"outcome":"busy","words":"One moment, the first is still running."}', 1, ""],
    [503, '{"outcome":"busy","words":"One moment."}', 1, ""],
    [503, '{"outcome":"busy","words":"No press can be taken just now."}', 60, ""],
  ]) {
    const clock = { now: 1000000 };
    const storage = makeCountedStorage();
    const harness = makeHarness(source, { Date: { now: () => clock.now }, localStorage: storage });
    await harness.flush();
    let busy = true;
    harness.setFetch(async (target) => (target === "/press"
      ? (busy ? retryResponse(status, body, after) : okResponse(200, '{"outcome":"done"}'))
      : lookResponse("/posts", "p1", "1111111111111111", "12:00")));
    harness.sendAction(makeQuickTap(1));
    await harness.flush();
    const saved = JSON.parse(storage.getItem("was.0123456789abcdef0000000000000001"));
    assert.ok(saved.q, `${status} keeps q`);
    assert.equal(saved.o, undefined);
    assert.equal(harness.elements.get("notice-text").textContent.replace(/^Loading$/, ""), expectedWords);
    busy = false;
    const pause = Math.min(after, 60) * 1000;
    clock.now += pause;
    harness.timers.filter((timer) => !timer.cleared && timer.delay === pause).at(-1).callback();
    await harness.flush();
    assert.equal(harness.presses.length, 2);
    assert.equal(harness.presses[0].number, harness.presses[1].number);
    assert.equal(storage.getItem("was.0123456789abcdef0000000000000001"), null);
  }

  const clock = { now: 1000000 };
  const harness = makeHarness(source, { Date: { now: () => clock.now }, localStorage: makeCountedStorage() });
  await harness.flush();
  let count = 0;
  harness.setFetch(async (target) => (target === "/press" ? (++count <= 4 ? okResponse(503, '{"words":"Busy."}') : okResponse(200, '{"outcome":"done"}')) : lookResponse("/posts", "p1", "1111111111111111", "12:00")));
  harness.sendAction(makeQuickTap(1));
  await harness.flush();
  for (const delay of [1000, 2000, 5000, 10000]) {
    const timer = harness.timers.filter((one) => !one.cleared && one.delay === delay).at(-1);
    assert.ok(timer, `expected backoff ${delay}`);
    clock.now += delay;
    timer.callback();
    await harness.flush();
  }
  assert.equal(harness.presses.length, 5);

  const clamped = makeHarness(source, { localStorage: makeCountedStorage() });
  await clamped.flush();
  clamped.setFetch(async (target) => (target === "/press" ? retryResponse(429, "", 3000000) : lookResponse("/posts", "p1", "1111111111111111", "12:00")));
  clamped.sendAction(makeQuickTap(1));
  await clamped.flush();
  assert.ok(clamped.timers.some((timer) => !timer.cleared && timer.delay === 60000));
  assert.ok(!clamped.timers.some((timer) => timer.delay > 60000));
  clamped.online();
  clamped.hide(true);
  clamped.hide(false);
  await clamped.flush();
  assert.equal(clamped.presses.length, 1, "resume does not cut clamped server pause short");
}

async function testThrowsAndHungLookOrFeedNeverStallLine(source) {
  const sent = [];
  let failSend = true;
  const line = makePressLine({
    keep: () => true, forget() {}, mine: () => [], parsed: (text) => JSON.parse(text),
    noted() {}, fail() {}, refused() {}, tell() {}, plan() {}, release() {}, bar() {}, felt() {},
    look: async () => false, top: () => ({ at: "/posts", surface: "p1" }), goal: () => ({ at: "/posts" }),
    me: () => "aa", asking: () => false, cannot: () => false, signedOut: () => false, setBusy() {},
    send: async (item) => {
      if (failSend) { failSend = false; throw new Error("boom"); }
      sent.push(item.sent.number);
      return { status: 200, text: '{"outcome":"done"}', after: 0 };
    },
    onDone() {}, lineMs: 1000, longMs: 20, busyWords: "busy", noNote: "no", noButton: "no", unsent: "unsent",
  });
  await withTestTime({ now: () => TEST_NOW }, async () => {
    line.add({ tap: "t", thing: "1", seen: "1", number: "n1" }, null, { at: "/posts", surface: "p1" }, { t: TEST_NOW, m: "aa", p: "/posts", n: "", s: "1" });
    await new Promise((resolve) => setImmediate(resolve));
    line.add({ tap: "t", thing: "2", seen: "1", number: "n2" }, null, { at: "/posts", surface: "p1" }, { t: TEST_NOW, m: "aa", p: "/posts", n: "", s: "1" });
    line.resume();
    await new Promise((resolve) => setImmediate(resolve));
  });
  assert.deepEqual(sent, ["n1", "n2"]);

  for (const mode of ["throw", "hang"]) {
    let fakeNow = 1000;
    const waits = new Set();
    const time = {
      now: () => fakeNow, clearTimeout: (wait) => waits.delete(wait),
      setTimeout: (callback, delay) => { const wait = { callback, due: fakeNow + delay }; waits.add(wait); return wait; },
    };
    await withTestTime(time, async () => {
      const gates = [deferred(), deferred(), deferred()];
      let index = 0;
      const seen = [];
      const line2 = makePressLine({
        keep: () => true, forget() {}, mine: () => [], parsed: (text) => JSON.parse(text),
        noted() {}, fail() {}, refused() {}, tell() {}, plan() {}, release() {}, bar() {}, felt() {},
        look: mode === "throw" ? async () => { throw new Error("look boom"); } : () => deferred().promise,
        top: () => ({ at: "/posts", surface: "p1" }), goal: () => ({ at: "/posts" }),
        me: () => "aa", asking: () => false, cannot: () => false, signedOut: () => false, setBusy() {},
        send: async (item) => { seen.push(item.sent.number); return gates[index++].promise; },
        onDone() {}, lineMs: 1000, longMs: 20, busyWords: "busy", noNote: "no", noButton: "no", unsent: "unsent",
      });
      line2.add({ tap: "t", thing: "1", seen: "1", number: "n1" }, "t1", { at: "/posts", surface: "p1" }, { t: 1000, m: "aa", p: "/posts", n: "", s: "1" });
      line2.add({ tap: "t", thing: "2", seen: "1", number: "n2" }, "t2", { at: "/posts", surface: "p1" }, { t: 1000, m: "aa", p: "/posts", n: "", s: "1" });
      line2.add({ tap: "t", thing: "3", seen: "1", number: "n3" }, "t3", { at: "/posts", surface: "p1" }, { t: 1000, m: "aa", p: "/posts", n: "", s: "1" });
      gates[0].resolve({ status: 200, text: '{"outcome":"done"}', after: 0 });
      await new Promise((resolve) => setImmediate(resolve));
      fakeNow += 2000;
      gates[1].resolve({ status: 200, text: '{"outcome":"done"}', after: 0 });
      await new Promise((resolve) => setImmediate(resolve));
      fakeNow += 50;
      for (const wait of [...waits]) if (wait.due <= fakeNow && waits.delete(wait)) wait.callback();
      await new Promise((resolve) => setImmediate(resolve));
      assert.deepEqual(seen, ["n1", "n2", "n3"], mode);
    });
  }

  const feedHarness = makeHarness(source, { localStorage: makeCountedStorage() });
  await feedHarness.flush();
  feedHarness.holdFeed(true);
  feedHarness.setFetch(async (target) => (target === "/press" ? okResponse(200, '{"outcome":"done"}') : lookResponse("/posts", "p2", "2222222222222222", "12:00")));
  feedHarness.sendAction(makeQuickTap(1));
  feedHarness.sendAction(makeQuickTap(2));
  await feedHarness.flush(4);
  const feedTimer = feedHarness.timers.filter((timer) => !timer.cleared && timer.delay === 10000).at(-1);
  assert.ok(feedTimer, "feed has LONG_MS timeout");
  feedTimer.callback();
  await feedHarness.flush();
  assert.deepEqual(feedHarness.presses.map((one) => one.thing), ["1", "2"]);
}

async function testAgeLimitsUnsent60sAndUnsure120sHidden(source) {
  const clock = { now: 1000000 };
  const storage = makeCountedStorage();
  const harness = makeHarness(source, { Date: { now: () => clock.now }, localStorage: storage });
  await harness.flush();
  let offline = true;
  harness.setFetch(async (target) => (target === "/press"
    ? (offline ? okResponse(0, "") : okResponse(200, '{"outcome":"done"}'))
    : lookResponse("/nights", "p2", "2222222222222222", "12:00")));
  harness.sendAction(makeQuickTap(1));
  harness.sendAction(makeQuickTap(2));
  await harness.flush();
  assert.equal(harness.presses.length, 1);
  harness.hide(true);
  clock.now += 30000;
  harness.timers.filter((timer) => !timer.cleared && timer.delay === 2000).at(-1)?.callback();
  await harness.flush();
  assert.equal(harness.presses.length, 1, "does not retry status 0 while hidden");
  clock.now += 3 * 3600 * 1000;
  offline = false;
  harness.hide(false);
  await harness.flush();
  assert.equal(harness.presses.length, 1, "neither >120s unsure nor >60s unsent is sent");
  const n2 = JSON.parse(storage.getItem("was.0123456789abcdef0000000000000002"));
  assert.equal(n2.o, "unsent");
  assert.equal(n2.w, "Not sent. It waited too long.");
  harness.sendAction({ name: "_go./nights", context: {} });
  await harness.flush();
  assert.equal(harness.elements.get("notice-link").textContent, "Open");

  const c2 = { now: 1000000 };
  const h2 = makeHarness(source, { Date: { now: () => c2.now }, localStorage: makeCountedStorage() });
  await h2.flush();
  h2.setFetch(async () => okResponse(0, ""));
  h2.sendAction(makeQuickTap(1, "7", "posting.approve"));
  await h2.flush();
  c2.now += 125000;
  h2.timers.filter((timer) => !timer.cleared && timer.delay === 2000).at(-1)?.callback();
  await h2.flush();
  assert.equal(h2.presses.length, 1, "stops retrying status 0 past 120 s");
  assert.equal(h2.elements.get("notice-text").textContent, "Not known whether it was done. Look at the page.");
}

async function testChecksStorageBeforeTryAndNeverOverwritesNewerNote(source) {
  const storage = makeCountedStorage();
  const clock = { now: 1000000 };
  const harness = makeHarness(source, { Date: { now: () => clock.now }, localStorage: storage });
  await harness.flush();
  let learned = false;
  harness.setFetch(async (target) => {
    if (target === "/press") return okResponse(0, "");
    const was = learned ? [{ number: "0123456789abcdef0000000000000001", outcome: "refused", words: "Version changed." }] : [];
    return lookResponse("/posts", "p1", "1111111111111111", "12:00", { me: "aaaaaaaaaaaaaaaa", ...(was.length ? { was } : {}) });
  });
  harness.sendAction({ name: "_again" });
  await harness.flush();
  harness.sendAction(makeQuickTap(1));
  await harness.flush();
  learned = true;
  clock.now += 5000;
  harness.timers.filter((timer) => !timer.cleared && timer.callback.name === "ask").at(-1).callback();
  await harness.flush();
  assert.equal(JSON.parse(storage.getItem("was.0123456789abcdef0000000000000001")).o, "refused");
  harness.timers.filter((timer) => !timer.cleared && timer.delay === 2000).at(-1)?.callback();
  await harness.flush();
  assert.equal(harness.presses.length, 1);
  assert.equal(JSON.parse(storage.getItem("was.0123456789abcdef0000000000000001")).o, "refused");
}

async function testTwoTabsAdoptOnceAndDropTakenOverPress(source) {
  const storage = makeCountedStorage();
  const clock = { now: 1000000 };
  const makeFetch = (handler) => async (target, init) => {
    if (target === "/press") return handler(JSON.parse(init.body));
    return lookResponse("/posts", "p1", "1111111111111111", "12:00", { me: "aaaaaaaaaaaaaaaa" });
  };
  const aGate = deferred();
  const a = makeHarness(source, { Date: { now: () => clock.now }, localStorage: storage });
  a.setFetch(makeFetch(() => aGate.promise));
  a.sendAction({ name: "_again" });
  await a.flush();
  a.sendAction(makeQuickTap(1));
  a.sendAction(makeQuickTap(2));
  await a.flush(2);
  const b = makeHarness(source, { Date: { now: () => clock.now }, localStorage: storage });
  b.setFetch(makeFetch(() => okResponse(200, '{"outcome":"done"}')));
  await b.flush();
  assert.deepEqual(b.presses.map((one) => one.thing), ["2"]);
  aGate.resolve(okResponse(200, '{"outcome":"done"}'));
  await a.flush();
  assert.deepEqual(a.presses.map((one) => one.thing), ["1"], "Tab A drops press taken over by Tab B");
  assert.equal(a.elements.get("notice-text").textContent.replace(/^Loading$/, ""), "");

  const p3 = "was.0123456789abcdef0000000000000003";
  storage.setItem(p3, JSON.stringify({ t: clock.now, m: "aaaaaaaaaaaaaaaa", p: "/posts", n: "Article", s: "3", q: { tap: "knowhow.read", thing: "3", seen: "1" } }));
  b.storage({ key: p3 });
  b.online();
  await b.flush();
  assert.deepEqual(b.presses.map((one) => one.thing), ["2"], "Tab B does not adopt new q notes after first look");

  const s2 = makeCountedStorage();
  const c2 = { now: 1000000 };
  let limited = true;
  const t1 = makeHarness(source, { Date: { now: () => c2.now }, localStorage: s2 });
  t1.setFetch(makeFetch(() => (limited ? retryResponse(429, "", 10) : okResponse(200, '{"outcome":"done"}'))));
  t1.sendAction({ name: "_again" });
  await t1.flush();
  t1.sendAction(makeQuickTap(4));
  await t1.flush();
  c2.now += 61000;
  const t2 = makeHarness(source, { Date: { now: () => c2.now }, localStorage: s2 });
  t2.setFetch(makeFetch(() => okResponse(200, '{"outcome":"done"}')));
  await t2.flush();
  assert.equal(t2.elements.get("notice-text").textContent, "Not sent. It waited too long.");
  limited = false;
  t1.timers.filter((timer) => !timer.cleared && timer.delay === 10000).at(-1).callback();
  await t1.flush();
  assert.equal(t1.presses.length, 1, "Tab A does not send press Tab B marked unsent");
}

async function testOtherPersonDropsEmptyM(source) {
  const storage = makeCountedStorage();
  let lookMe = null;
  let lookStatus = 500;
  const harness = makeHarness(source, { localStorage: storage });
  await harness.flush();
  const gate = deferred();
  let calls = 0;
  harness.setFetch(async (target) => {
    if (target === "/press") return (++calls === 1 ? gate.promise : okResponse(200, '{"outcome":"done"}'));
    if (lookStatus !== 200) return okResponse(lookStatus, "");
    return lookResponse("/posts", "p1", "1111111111111111", "12:00", { me: lookMe });
  });
  harness.sendAction(makeQuickTap(1));
  harness.sendAction(makeQuickTap(2));
  await harness.flush(2);
  assert.equal(JSON.parse(storage.getItem("was.0123456789abcdef0000000000000002")).m, "");
  lookStatus = 200;
  lookMe = "bbbbbbbbbbbbbbbb";
  harness.hide(true);
  harness.hide(false);
  await harness.flush();
  gate.resolve(okResponse(200, '{"outcome":"done"}'));
  await harness.flush();
  assert.equal(harness.presses.length, 1, "empty-m queued press dropped for other user");
}

async function testHasOnIncludesActiveAndReleaseReplayed(source) {
  const storage = makeCountedStorage();
  const h1 = makeHarness(source, { localStorage: storage });
  await h1.flush();
  h1.events.length = 0;
  const gate = deferred();
  h1.setFetch(async (target) => (target === "/press" ? gate.promise : lookResponse("/posts", "p1", "1111111111111111", "12:00")));
  h1.sendAction(makeQuickTap(1, "7", "knowhow.read"));
  await h1.flush(2);
  storage.setFailSet(true);
  h1.sendAction(makeQuickTap(2, "8", "posting.approve"));
  await h1.flush(2);
  assert.equal(h1.parsedLines().filter((line) => line.updateDataModel?.path === "/answers").length, 0);

  const h2 = makeHarness(source, { localStorage: makeCountedStorage() });
  await h2.flush();
  h2.events.length = 0;
  const pressGate = deferred();
  const lookGate = deferred();
  h2.setFetch(async (target) => (target === "/press" ? pressGate.promise : lookGate.promise));
  h2.sendAction(makeQuickTap(1));
  await h2.flush(2);
  h2.sendAction({ name: "_again" });
  await h2.flush(2);
  pressGate.resolve(okResponse(403, ""));
  await h2.flush(2);
  lookGate.resolve(okResponse(500, ""));
  await h2.flush();
  assert.equal(h2.parsedLines().filter((line) => line.updateDataModel?.path === "/answers").length, 1);
  assert.equal(h2.parsedLines().filter((line) => line.juiAnswered).length, 1);

  const h3 = makeHarness(source, { localStorage: makeCountedStorage() });
  await h3.flush();
  h3.events.length = 0;
  const gates = [deferred(), deferred()];
  let index = 0;
  h3.setFetch(async (target) => (target === "/press" ? gates[index++].promise : okResponse(500, "")));
  h3.sendAction({ name: "_press", context: { tap: "knowhow.read", thing: "1", seen: "1", named: true } });
  h3.sendAction({ name: "_press", context: { tap: "knowhow.read", thing: "2", seen: "1", named: true } });
  await h3.flush(2);
  gates[0].resolve(okResponse(200, '{"outcome":"refused","words":"No."}'));
  await h3.flush(2);
  gates[1].resolve(okResponse(200, '{"outcome":"done"}'));
  await h3.flush();
  assert.equal(h3.parsedLines().filter((line) => line.updateDataModel?.path === "/answers").length, 1);
}

async function testShutCodesUnknown200OutcomeAndEmptyWords(source) {
  for (const status of [400, 405, 413, 415]) {
    const storage = makeCountedStorage();
    const harness = makeHarness(source, { localStorage: storage });
    await harness.flush();
    harness.setFetch(async () => okResponse(status, "{}"));
    harness.sendAction(makeQuickTap(1));
    await harness.flush();
    assert.equal(JSON.parse(storage.getItem("was.0123456789abcdef0000000000000001")).o, "not_done");
    assert.equal(harness.elements.get("notice-text").textContent, "This button does not work now. Look at the page.");
    assert.equal(harness.elements.get("notice-link").textContent, "Load again");
  }
  const s2 = makeCountedStorage();
  const h2 = makeHarness(source, { localStorage: s2 });
  await h2.flush();
  h2.setFetch(async () => okResponse(200, '{"outcome":"ask","words":"Approve first."}'));
  h2.sendAction(makeQuickTap(1, "7", "posting.approve"));
  await h2.flush();
  assert.equal(JSON.parse(s2.getItem("was.0123456789abcdef0000000000000001")).o, "not_done");
  assert.equal(h2.elements.get("notice-text").textContent, "Approve first.");

  const s3 = makeCountedStorage();
  const h3 = makeHarness(source, { localStorage: s3 });
  await h3.flush();
  h3.setFetch(async () => okResponse(200, '{"outcome":"unknown","words":"x"}'));
  h3.sendAction(makeQuickTap(1));
  await h3.flush();
  assert.equal(JSON.parse(s3.getItem("was.0123456789abcdef0000000000000001")).o, undefined);
  assert.equal(h3.elements.get("notice-text").textContent, "Not known yet. Asking again.");

  const s4 = makeCountedStorage();
  const h4 = makeHarness(source, { localStorage: s4 });
  await h4.flush();
  h4.setFetch(async () => okResponse(200, '{"outcome":"refused","words":""}'));
  h4.sendAction(makeQuickTap(1));
  await h4.flush();
  assert.equal(h4.elements.get("notice-text").textContent, "Not known whether it was done. Look at the page.");
  assert.equal(h4.elements.get("notice-link").textContent, "OK");
}

async function testSpareWinsOverStaleStorageAndOnDoneSparesQ(source) {
  const storage = makeCountedStorage();
  const harness = makeHarness(source, { localStorage: storage });
  await harness.flush();
  const gate1 = deferred();
  const gate2 = deferred();
  let calls = 0;
  harness.setFetch(async (target) => (target === "/press" ? (++calls === 1 ? gate1 : gate2).promise : lookResponse("/posts", "p1", "1111111111111111", "12:00")));
  harness.sendAction(makeQuickTap(1, "7", "knowhow.read"));
  harness.sendAction(makeQuickTap(2, "8", "knowhow.read"));
  await harness.flush(2);
  storage.setFailSet(true);
  gate1.resolve(okResponse(200, '{"outcome":"done"}'));
  await harness.flush(4);
  gate2.resolve(okResponse(0, ""));
  await harness.flush(4);
  assert.ok(JSON.parse(storage.getItem("was.0123456789abcdef0000000000000002")).q);
  assert.equal(harness.elements.get("notice-text").textContent, "Done.");
  harness.clickNotice();
  await harness.flush();
  assert.equal(harness.elements.get("notice-text").textContent, "Not known yet. Asking again.");

  const s2 = makeCountedStorage();
  const h2 = makeHarness(source, { localStorage: s2 });
  await h2.flush();
  const g1 = deferred();
  const g2 = deferred();
  let c = 0;
  h2.setFetch(async (target) => (target === "/press" ? (++c === 1 ? g1 : g2).promise : lookResponse("/posts", "p1", "1111111111111111", "12:00", { me: "aaaaaaaaaaaaaaaa" })));
  h2.sendAction({ name: "_again" });
  await h2.flush();
  h2.sendAction(makeQuickTap(1, "7", "knowhow.read"));
  await h2.flush(2);
  h2.sendAction(makeQuickTap(2, "7", "knowhow.read"));
  await h2.flush(2);
  const k3 = "was.0123456789abcdef0000000000000003";
  s2.setItem(k3, JSON.stringify({ t: TEST_NOW, m: "aaaaaaaaaaaaaaaa", p: "/posts", n: "Article", s: "7", q: { tap: "knowhow.read", thing: "7", seen: "1" } }));
  h2.storage({ key: k3 });
  g1.resolve(okResponse(200, '{"outcome":"done"}'));
  await h2.flush(2);
  assert.equal(s2.data.has(k3), true, "onDone spares queued notes");
}

async function testPauseClearsWaitedRunsOwedLookAndResumeTellsExpired(source) {
  const clock = { now: 1000000 };
  const harness = makeHarness(source, { Date: { now: () => clock.now }, localStorage: makeCountedStorage() });
  await harness.flush();
  let calls = 0;
  harness.setFetch(async (target) => {
    if (target === "/press") return (++calls === 1 ? okResponse(200, '{"outcome":"done"}') : okResponse(0, ""));
    return lookResponse("/nights", "p2", "2222222222222222", "12:01");
  });
  harness.sendAction(makeQuickTap(1));
  harness.sendAction(makeQuickTap(2));
  await harness.flush();
  harness.sendAction({ name: "_go./nights", context: {} });
  await harness.flush();
  assert.notEqual(harness.elements.get("notice-text").textContent, "Article: Not known yet. Asking again.");

  const s2 = makeCountedStorage();
  const c2 = { now: 1000000 };
  const h2 = makeHarness(source, {
    Date: { now: () => c2.now },
    localStorage: s2,
    fetch: async () => lookResponse("/posts", "p1", "1111111111111111", "12:00", { me: "aaaaaaaaaaaaaaaa" }),
  });
  await h2.flush();
  const oldKey = "was.0123456789abcdef000000000000000a";
  s2.setItem(oldKey, JSON.stringify({ t: c2.now - 70000, m: "aaaaaaaaaaaaaaaa", p: "/posts", n: "Article", s: "10", q: { tap: "knowhow.read", thing: "10", seen: "1" } }));
  h2.storage({ key: oldKey });
  h2.online();
  await h2.flush();
  assert.equal(JSON.parse(s2.getItem(oldKey)).o, "unsent");
  assert.equal(h2.elements.get("notice-text").textContent, "Not sent. It waited too long.");

  const s3 = makeCountedStorage();
  const c3 = { now: 1000000 };
  const h3 = makeHarness(source, { Date: { now: () => c3.now }, localStorage: s3 });
  await h3.flush();
  h3.looks.length = 0;
  let step = 0;
  h3.setFetch(async (target) => {
    if (target === "/press") return (++step === 1 ? okResponse(200, '{"outcome":"done"}') : retryResponse(429, "", 1));
    h3.looks.push(String(target));
    return lookResponse("/posts", "p2", "2222222222222222", "12:02");
  });
  h3.sendAction(makeQuickTap(1));
  h3.sendAction(makeQuickTap(2));
  await h3.flush();
  const k2 = "was.0123456789abcdef0000000000000002";
  const taken = JSON.parse(s3.getItem(k2));
  delete taken.q;
  s3.setItem(k2, JSON.stringify(taken));
  h3.storage({ key: k2 });
  assert.equal(h3.looks.length, 0);
  c3.now += 1000;
  h3.timers.filter((timer) => !timer.cleared && timer.delay === 1000).at(-1).callback();
  await h3.flush();
  assert.equal(h3.looks.length, 1, "owed look runs when pause ends even if next press was dropped");
}

async function testDraining50PressesUsesAtMost200GetItems(source) {
  const clock = { now: 1000000 };
  const storage = makeCountedStorage();
  const harness = makeHarness(source, { Date: { now: () => clock.now }, localStorage: storage });
  await harness.flush();
  const gates = [];
  harness.setFetch(async (target) => {
    if (target === "/press") {
      const gate = deferred();
      gates.push(gate);
      return gate.promise;
    }
    return lookResponse("/posts", "p2", "2222222222222222", "12:00");
  });
  for (let index = 1; index <= 50; index++) {
    clock.now += 10;
    harness.sendAction(makeQuickTap(index));
  }
  await harness.flush(2);
  storage.resetStats();
  for (let index = 0; index < 50; index++) {
    clock.now += 10;
    gates[index].resolve(okResponse(200, '{"outcome":"done"}'));
    await harness.flush(2);
  }
  assert.ok(storage.stats.getCount <= 200, `expected <= 200 getItem, got ${storage.stats.getCount}`);
}

function partedResponse(surface, mark, text) {
  const head = JSON.stringify({ title: "Article", surface, me: "aaaaaaaaaaaaaaaa", was: [] });
  const create = JSON.stringify({ version: "1.0", createSurface: { surfaceId: surface, catalogId: "basic", components: [] } });
  const data = JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: surface, value: { _: { read_at: mark }, text } } });
  return {
    type: "basic", ok: true, status: 200, redirected: false,
    headers: { get: () => "text/plain; charset=utf-8" },
    text: async () => `${head}\n${create}\n${data}\n`,
  };
}

async function testOnePressAtATimeAcrossABatchedLook(source) {
  const clock = { now: 1000000 };
  const h = makeHarness(source, { Date: { now: () => clock.now }, localStorage: makeCountedStorage() });
  await h.flush();
  let inFlight = 0, maxInFlight = 0;
  const gates = [0, 1, 2, 3].map(() => deferred());
  let idx = 0;
  h.setFetch(async (target) => {
    if (target === "/press") {
      inFlight++;
      maxInFlight = Math.max(maxInFlight, inFlight);
      const r = await gates[idx++].promise;
      inFlight--;
      return r;
    }
    return lookResponse("/posts", "p2", "2222222222222222", "12:08");
  });
  for (let i = 1; i <= 4; i++) h.sendAction(makeQuickTap(i));
  await h.flush();
  clock.now += 2000;
  gates[0].resolve(okResponse(200, '{"outcome":"done"}'));
  await h.flush();
  clock.now += 2000;
  gates[1].resolve(okResponse(200, '{"outcome":"done"}'));
  await h.flush();
  assert.equal(maxInFlight, 1, `maxInFlight=${maxInFlight} sent=${h.presses.map((p) => p.thing).join(",")}`);
}

async function testOnePressAtATimeWhenTappedDuringALook(source) {
  const h = makeHarness(source, { localStorage: makeCountedStorage() });
  await h.flush();
  let inFlight = 0, maxInFlight = 0;
  const lookGate = deferred();
  const pressGates = [deferred(), deferred()];
  let pIdx = 0;
  h.setFetch(async (target) => {
    if (target === "/press") {
      if (pIdx === 0) { pIdx++; return okResponse(200, '{"outcome":"done"}'); }
      inFlight++;
      maxInFlight = Math.max(maxInFlight, inFlight);
      const r = await pressGates[pIdx++ - 1].promise;
      inFlight--;
      return r;
    }
    return lookGate.promise;
  });
  h.sendAction(makeQuickTap(1));
  await h.flush(4);
  h.sendAction(makeQuickTap(2));
  h.sendAction(makeQuickTap(3));
  await h.flush(4);
  lookGate.resolve(lookResponse("/posts", "p2", "2222222222222222", "12:02"));
  await h.flush(4);
  assert.equal(maxInFlight, 1, `maxInFlight=${maxInFlight} sent=${h.presses.map((p) => p.thing).join(",")}`);
}

async function testOldBusyWordsDoNotHideAsking(source) {
  const clock = { now: 1000000 };
  const h = makeHarness(source, { Date: { now: () => clock.now }, localStorage: makeCountedStorage() });
  await h.flush();
  let step = 0;
  h.setFetch(async () => (++step === 1 ? retryResponse(503, '{"words":"Server busy."}', 5) : okResponse(200, '{"outcome":"unknown"}')));
  h.sendAction(makeQuickTap(1, "7", "posting.approve"));
  await h.flush();
  clock.now += 5000;
  h.timers.filter((t) => !t.cleared && t.delay === 5000).at(-1).callback();
  await h.flush();
  assert.equal(h.elements.get("notice-text").textContent, "Not known yet. Asking again.");
}

async function testAnAnswerDuringAChangedLookIsGiven(source) {
  const h = makeHarness(source, { localStorage: makeCountedStorage() });
  await h.flush();
  h.setFetch(async () => partedResponse("p1", "12:00", "v1"));
  h.sendAction({ name: "_again" });
  await h.flush();
  h.events.length = 0;
  const lookGate = deferred();
  let pCount = 0;
  h.setFetch(async (target) => {
    if (target === "/press") return ++pCount === 1 ? okResponse(200, '{"outcome":"done"}') : okResponse(200, '{"outcome":"refused","words":"No."}');
    return lookGate.promise;
  });
  h.sendAction(makeQuickTap(1));
  await h.flush(4);
  h.sendAction(makeQuickTap(2));
  await h.flush(4);
  lookGate.resolve(partedResponse("p1", "12:01", "v2"));
  await h.flush(4);
  const answered = h.parsedLines().filter((l) => l.juiAnswered).map((l) => l.juiAnswered.press);
  assert.ok(answered.includes("0123456789abcdef-2"), `tag 2 dropped; answered=${JSON.stringify(answered)}`);
}

async function testDoneWithoutWordsSaysDone(source) {
  const h = makeHarness(source, { localStorage: makeCountedStorage() });
  await h.flush();
  const lookGate = deferred();
  let lookCalls = 0;
  h.setFetch(async (target) => {
    if (target === "/press") return okResponse(200, '{"outcome":"done","words":""}');
    return ++lookCalls === 1 ? lookGate.promise : lookResponse("/nights", "p2", "2222222222222222", "12:02");
  });
  h.sendAction(makeQuickTap(1, "7", "posting.approve"));
  await h.flush(4);
  h.sendAction({ name: "_go./nights", context: {} });
  await h.flush();
  assert.notEqual(h.elements.get("notice-text").textContent, "Article: Not known whether it was done. Look at the page.");
}

async function testAWaitingPressKeepsItsButtonLocked(source) {
  for (const status of [429, 503]) {
    const clock = { now: 1000000 };
    const h = makeHarness(source, { Date: { now: () => clock.now }, localStorage: makeCountedStorage() });
    await h.flush();
    h.events.length = 0;
    let limited = true;
    h.setFetch(async (target) => {
      if (target === "/press") return limited ? retryResponse(status, '{"words":"Busy."}', 10) : okResponse(200, '{"outcome":"refused","words":"No."}');
      return lookResponse("/posts", "p1", "1111111111111111", "12:00");
    });
    h.sendAction(makeQuickTap(1));
    await h.flush();
    const freed = () => h.parsedLines().filter((l) => l.juiAnswered || l.updateDataModel?.path === "/answers").length;
    assert.equal(freed(), 0, `${status} keeps the button locked while the press waits`);
    limited = false;
    clock.now += 10000;
    h.timers.filter((t) => !t.cleared && t.delay === 10000).at(-1).callback();
    await h.flush();
    assert.equal(h.presses.length, 2);
    assert.equal(freed(), 2, `${status} frees the button with the answer`);
  }
}

export async function runAll(source = scriptSource) {
  await testValidNumbers(source);
  await testInvalidNumbersFallBackToHex(source);
  await testTwoPressesAndNoTryAgain(source);
  await testRefusalsFreeSurface(source);
  await testNavigationSuppressesAnswer(source);
  await testBusyBlocksSecondPress(source);
  await testFiveQuickPressesInOrderWithOneLook(source);
  await testSlowServerBatchesLooksAndKeepsOrder(source);
  await testFailureInMiddleContinuesLine(source);
  await testNavigationKeepsQueuedPresses(source);
  await testReloadResumesFreshAndReportsOldAndUsesKnownAnswer(source);
  await testOfflinePausesAndResumesOnOnlineAndVisibilityAndTimer(source);
  await testAuth401KeepsQueueAndStops(source);
  await testWhatA401DidNotTakeIsSentAfterSigningIn(source);
  await testRateLimit429WaitsSilentlyUnder3sAndShowsOver3s(source);
  await testLineCapAndControlIsolation(source);
  await testLinksGoToEveryAddressOfOurs(source);
  await testKeptScreensAreSeenWithoutReload(source);
  await testAListOfATryStaysInTheTry(source);
  await testChartsThatDoNotLoadComeAsText(source);
  await testAServerThatDoesNotKnowChartsIsAskedWithout(source);
  await testBusy409And503AndRetryAfterClampAndPauseHolds(source);
  await testThrowsAndHungLookOrFeedNeverStallLine(source);
  await testAgeLimitsUnsent60sAndUnsure120sHidden(source);
  await testChecksStorageBeforeTryAndNeverOverwritesNewerNote(source);
  await testTwoTabsAdoptOnceAndDropTakenOverPress(source);
  await testOtherPersonDropsEmptyM(source);
  await testHasOnIncludesActiveAndReleaseReplayed(source);
  await testShutCodesUnknown200OutcomeAndEmptyWords(source);
  await testSpareWinsOverStaleStorageAndOnDoneSparesQ(source);
  await testPauseClearsWaitedRunsOwedLookAndResumeTellsExpired(source);
  await testDraining50PressesUsesAtMost200GetItems(source);
  await testOnePressAtATimeAcrossABatchedLook(source);
  await testOnePressAtATimeWhenTappedDuringALook(source);
  await testOldBusyWordsDoNotHideAsking(source);
  await testAnAnswerDuringAChangedLookIsGiven(source);
  await testDoneWithoutWordsSaysDone(source);
  await testAWaitingPressKeepsItsButtonLocked(source);
}

if (import.meta.url === `file://${process.argv[1]}`) {
  await runAll();
  console.log("club_js_press_test: all 38 checks passed");
}
