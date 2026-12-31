import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import vm from "node:vm";

const scriptPath = path.resolve(process.cwd(), "apps/club/clubd/page/club.js");
const scriptSource = fs.readFileSync(scriptPath, "utf8");
const pressScriptPath = path.resolve(process.cwd(), "apps/club/clubd/page/press.js");
const pressScriptSource = fs.readFileSync(pressScriptPath, "utf8");
const notesScriptPath = path.resolve(process.cwd(), "apps/club/clubd/page/notes.js");
const notesScriptSource = fs.readFileSync(notesScriptPath, "utf8");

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
    weight: [30, 4864, 35, 0],
    drop: [],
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
    AbortController,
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
    loadEmoji: async () => { throw new Error("no such file"); },
    loadTry: async () => { throw new Error("no such file"); },
    loadForm: async () => { throw new Error("no such file"); },
    ...given,
    startJui: async (canvas, options) => {
      onMessage = options.onMessage;
      return {
        protocol: {
          postMessage(message) {
            if (message.type !== "stream") return;
            const lines = blobs.get(message.url).split("\n").filter(Boolean);
            for (const line of lines) events.push({ kind: "line", line });
            const fed = () => onMessage(null, { type: "streamed", tag: message.tag, failures: 0 });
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
  const pressModule = `const { makePressLine } = (() => {\n${pressScriptSource.replace("export function makePressLine", "function makePressLine")}\nreturn { makePressLine };\n})();`;
  const notesModule = `const { makeNotes } = (() => {\n${notesScriptSource.replace("export function makeNotes", "function makeNotes")}\nreturn { makeNotes };\n})();`;
  const patched = source.replace(
    'import { makeNotes } from "./notes.js";',
    notesModule,
  ).replace(
    'import { makePressLine } from "./press.js";',
    pressModule,
  ).replace(
    'const { startJui } = await import(`${base}js/main.js`);',
    "const { startJui } = globalThis;",
  ).replace('import("./emoji.js")', "loadEmoji()").replace('import("./try.js")', "loadTry()").replace('import("./form.js")', "loadForm()");
  const ctx = vm.createContext(context);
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
    [429, "", "One moment. Too many at once.", "Try now"],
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
    assert.deepEqual(lines, [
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
  for (const [after, expectedWords] of [[1, ""], [10, "One moment. Too many at once."]]) {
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
}

if (import.meta.url === `file://${process.argv[1]}`) {
  await runAll();
  console.log("club_js_press_test: all 22 checks passed");
}
