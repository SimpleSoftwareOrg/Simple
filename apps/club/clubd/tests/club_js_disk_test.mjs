import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import vm from "node:vm";

import { loadLaterIn, makeHarness, startPagesWorker, TEST_NOW } from "./club_js_press_test.mjs";

const PAGES = fs.readFileSync(path.resolve(process.cwd(), "apps/club/clubd/page/pages.js"), "utf8");
const ME = "aaaaaaaaaaaaaaaa", OTHER = "bbbbbbbbbbbbbbbb", LAYOUT = "wide=390&line=38";
const DAY_MS = 86400000, MENU = ["/", "/nights", "/money", "/knowhow"];
const turn = () => new Promise((done) => setImmediate(done));

// A browser's store for one site: every tab has the same one. Transactions run one after the other, and one that fails leaves nothing behind.
function makeSite() {
  const site = { rows: new Map(), made: false, deals: 0, mode: "", open: null, log: [] };
  const later = (fn) => setImmediate(fn);
  let last = Promise.resolve();
  const isIn = (key, range) => (typeof range === "string" ? key === range : key >= range.low && key <= range.high);
  const transaction = () => {
    if (site.mode === "closed once") { site.mode = ""; throw new Error("InvalidStateError"); }
    if (site.mode === "closed") throw new Error("InvalidStateError");
    const deal = {}, mine = Promise.all([last, site.gate]);
    let rows = null, waiting = 0, isOver = false, release;
    last = new Promise((done) => { release = done; });
    const finish = (isGood) => { if (isOver) return; isOver = true; if (isGood) { site.rows = rows; deal.oncomplete?.(); } else deal.onabort?.(); release(); };
    const during = (answer, isWrite) => {
      const one = {};
      waiting++;
      mine.then(() => later(() => {
        if (isOver) return;
        rows ??= new Map(site.rows);
        if (isWrite && site.mode === "full") return finish(false);
        one.result = answer();
        one.onsuccess?.({ target: one });
        if (--waiting === 0) later(() => waiting === 0 && finish(true));
      }));
      return one;
    };
    const store = {
      get: (key) => during(() => structuredClone(rows.get(key))),
      put: (value, key) => { site.log.push(["put", key, structuredClone(value)]); return during(() => rows.set(key, structuredClone(value)), true); },
      delete: (range) => { site.log.push(["delete", range]); return during(() => { for (const key of [...rows.keys()]) if (isIn(key, range)) rows.delete(key); }, true); },
      clear: () => { site.log.push(["clear"]); return during(() => rows.clear(), true); },
      openCursor: () => {
        const one = {};
        let keys = null;
        const step = () => {
          const next = during(() => {
            keys ??= [...rows.keys()].sort();
            const key = keys.shift();
            return key === undefined ? null : { key, value: structuredClone(rows.get(key)), delete: () => store.delete(key), continue: step };
          });
          next.onsuccess = (event) => one.onsuccess?.(event);
        };
        step();
        return one;
      },
    };
    site.deals++;
    return Object.assign(deal, { objectStore: () => store, abort: () => finish(false) });
  };
  site.factory = {
    open: () => {
      if (site.mode === "throws") throw new Error("SecurityError");
      const one = {};
      if (site.mode === "hangs") return one;
      later(() => {
        if (site.mode === "refused") return one.onerror?.();
        one.result = { transaction, createObjectStore() { site.made = true; }, close() {} };
        if (!site.made) one.onupgradeneeded?.();
        one.onsuccess?.();
      });
      return one;
    },
  };
  site.frames = () => [...site.rows.entries()].filter(([key]) => key !== "");
  return site;
}

function makeClock() {
  const clock = { now: TEST_NOW, waits: [] };
  clock.setTimeout = (fn, ms = 0) => { const one = { fn, at: clock.now + ms }; clock.waits.push(one); return one; };
  clock.clearTimeout = (one) => { clock.waits = clock.waits.filter((other) => other !== one); };
  clock.pass = async (ms) => {
    const end = clock.now + ms;
    for (let step = 0; step < 400; step++) {
      for (let round = 0; round < 60; round++) await turn();
      const next = clock.waits.filter((one) => one.at <= end).sort((one, two) => one.at - two.at)[0];
      if (!next) break;
      clock.clearTimeout(next);
      clock.now = Math.max(clock.now, next.at);
      next.fn();
    }
    clock.now = end;
  };
  return clock;
}

const words = (at) => `planted words of ${at}`;
const kindOf = (at) => at.replace(/^\/(night|money|knowhow)\/[^/]+/, "/$1/*");

// The server of these tests: it answers as `pageblocks` does, the values of a page apart from its parts.
function makeServer() {
  const server = { me: ME, asks: [], stamps: {}, parts: {}, status: {}, gate: null, title: {} };
  const parts = (at) => [
    { id: "root", component: "Column", children: ["say", ...MENU.map((to) => `go_${to}`)] },
    { id: "say", component: "Text", text: { "@path": "/b1/say" } },
    ...MENU.map((to) => ({ id: `go_${to}`, component: "NavItem", action: { event: { name: `_go.${to}` } } })),
    ...(server.parts[kindOf(at)]?.(at) ?? []),
  ];
  server.answer = (target) => {
    const query = new URLSearchParams(target.slice(target.indexOf("?") + 1)), at = query.get("at"), stamp = server.stamps[at] ?? server.stamps[kindOf(at)] ?? "1".repeat(16);
    const held = (query.get("holds") ?? "").split("."), isStay = query.get("from") === at && held[1] === stamp && !server.parts[kindOf(at)]?.isNew;
    const surface = isStay ? held[0] : "p1";
    const head = { at, title: server.title[at] ?? `Title of ${at}`, how: isStay ? "stay" : "new", surface, stamp, live: "5", late: false, weight: [9, 9, 99, 99], drop: [], me: server.me, next: at === "/" ? ["/night/2027-01-16", "/night/2027-01-09"] : undefined };
    const data = { _: { as_of: "12:00", title: head.title }, page: { today: at }, b1: { say: words(at) } };
    const lines = isStay
      ? Object.entries(data).map(([key, value]) => ({ version: "1.0", updateDataModel: { surfaceId: surface, path: `/${key}`, value } }))
      : [{ version: "1.0", createSurface: { surfaceId: surface, catalogId: "https://a2ui.org/c.json", components: parts(at), dataModel: { ...data, nav: { route: server.parts.route ?? "/nights" }, answers: [] } } }];
    return `${[head, ...lines].map((one) => JSON.stringify(one)).join("\n")}\n`;
  };
  server.fetch = async (target) => {
    server.asks.push(target);
    if (server.gate) await server.gate;
    const at = new URLSearchParams(target.slice(target.indexOf("?") + 1)).get("at"), status = server.status[at] ?? server.status.all ?? 200;
    return { status, type: "basic", headers: { get: () => null }, text: async () => (status === 200 ? server.answer(target) : "") };
  };
  return server;
}

// One opening of the application: a worker that has nothing in its memory. `first` is the page that the page's own thread has fetched.
async function openTab({ site, server, clock, source = PAGES, me = ME, first = "/", env = {}, jui = "/ui/1/", files = "/app/1/pages.js", layout = LAYOUT, wait = 15000, during = null }) {
  const replies = new Map(), events = [], self = {};
  let number = 0;
  self.postMessage = (message) => { if (message.id) replies.get(message.id)?.(message.result); else events.push(message); };
  startPagesWorker(self, {
    Date: { now: () => clock.now }, setTimeout: clock.setTimeout, clearTimeout: clock.clearTimeout, setInterval: () => 0, clearInterval() {},
    fetch: server.fetch, location: { pathname: files }, ...(site ? { indexedDB: site.factory, IDBKeyRange: { bound: (low, high) => ({ low, high }) } } : {}), ...env,
  }, source);
  const tab = { events, self };
  tab.send = (cmd, args) => self.onmessage({ data: { cmd, args } });
  tab.call = (cmd, args) => new Promise((done) => { replies.set(++number, done); self.onmessage({ data: { id: number, cmd, args } }); });
  tab.look = (at) => tab.call("request", { target: `/look?at=${at}&${layout}`, parse: true, at, layout });
  tab.kept = (at) => tab.call("getPage", { at, layout, held: [] });
  const text = server.answer(`/look?at=${first}&${layout}`), [head, ...lines] = text.split("\n").filter(Boolean);
  await tab.send("setState", { me, jui, layout, activeAt: first, shownLive: "5", activeMark: "m1" });
  await tab.send("schedulePrefetch", { at: first, layout, mark: "m1", lines, next: JSON.parse(head).next, stamp: JSON.parse(head).stamp });
  await during?.(tab);
  await clock.pass(wait);
  return tab;
}

const isData = (target) => target.includes("&holds=");
const world = (more = {}) => ({ site: makeSite(), server: makeServer(), clock: makeClock(), ...more });
async function held(given, more) { // An opening, all pages fetched, and what was asked for.
  const from = given.server.asks.length, tab = await openTab({ ...given, ...more });
  return { tab, asks: given.server.asks.slice(from) };
}
const textOf = (kept) => JSON.stringify(kept.page.lines);

async function theFramesAreThereAfterClosingAndOpening() {
  const given = world(), one = await held(given), two = await held(given);
  assert.equal(one.asks.length, 5);
  assert.deepEqual(one.asks.map(isData), [false, false, true, false, false], "the second night has the frame of the first one");
  assert.deepEqual(two.asks.map((ask) => ask.split("&")[0]), one.asks.map((ask) => ask.split("&")[0]), "the same looks in the same order");
  assert.ok(two.asks.every(isData), "each page that did not change comes as data alone");
  for (const at of ["/nights", "/night/2027-01-16", "/night/2027-01-09", "/money", "/knowhow"]) {
    const [was, is] = [await one.tab.kept(at), await two.tab.kept(at)];
    const model = (kept) => kept.page.lines.reduce((all, line) => {
      const { createSurface, updateDataModel } = JSON.parse(line);
      return createSurface ? { ...createSurface.dataModel, parts: createSurface.components } : { ...all, [updateDataModel.path.slice(1)]: updateDataModel.value };
    }, {});
    assert.deepEqual(model(is), model(was), `the same page as a whole one: ${at}`);
    assert.ok(textOf(is).includes(words(at)) && is.page.title === `Title of ${at}`);
  }
}

async function nothingOfAPageButItsFrameIsWritten() {
  const given = world();
  await held(given);
  const all = JSON.stringify(given.site.log);
  assert.ok(given.site.frames().length >= 5);
  for (const word of ["planted", "Title of", "2027-01", "12:00", ...MENU.map(words)]) assert.ok(!all.includes(word), word);
  assert.deepEqual([...given.site.rows.keys()].filter((key) => key !== "" && !/^\/[a-z/*]*\nwide=390&line=38$/.test(key)), [], "a key names a kind and a layout");
  for (const [, row] of given.site.frames()) assert.deepEqual(Object.keys(row).sort(), ["since", "stamp", "text"]);
}

async function aFrameWithAValueInItIsNotStored() {
  const spoils = {
    "the address of the page": (at) => [{ id: "x", action: { event: { name: `_back.${at}` } } }],
    "a day": () => [{ id: "x", text: "On 2026-12-25" }],
    "an address of a person": () => [{ id: "x", text: "Write to one@example.org" }],
    "a long number": () => [{ id: "x", text: "Call 0888123" }],
    "an address outside": () => [{ id: "x", action: { functionCall: { "@call": "openUrl", args: { url: "https://example.org/a" } } } }],
    "a way to one product": () => [{ id: "x", action: { event: { name: "_go./bar/104" } } }],
    "a sum": () => [{ id: "x", text: "Income 1,234.50" }],
    "a field with a value": () => [{ id: "x", component: "TextField", value: "a value" }],
    "a field in a row": () => [{ id: "x", component: "MoneyInput", value: { "@path": "amount" } }],
    "a part that is not known": () => [{ id: "x", component: "Slider", value: { "@path": "/b1/form/amount" } }],
    "the reason of a try": () => [{ id: "_try__why", component: "Text", text: "Somebody asked for it" }],
  };
  for (const [name, spoil] of Object.entries(spoils)) {
    const given = world();
    given.server.parts["/night/*"] = spoil;
    const { asks } = await held(given), again = await held(given);
    assert.ok(!given.site.frames().some(([key]) => key.startsWith("/night/*")), name);
    assert.ok([...asks, ...again.asks].filter((ask) => ask.includes("/night/")).every((ask) => !isData(ask)), name);
    const first = world(); // The first page is not held by the worker, and its frame is taken all the same.
    first.server.parts["/night/*"] = spoil;
    await held(first, { first: "/night/2027-01-02" });
    assert.ok(!first.site.frames().some(([key]) => key.startsWith("/night/*")), `${name}, on the first page`);
  }
  const sizes = world();
  sizes.server.parts["/system"] = () => [{ id: "x", text: "${juiDivide(a: file_bytes_count, b: 1000000)} MB", "@if": { a: { "@path": "away_ms_count" }, b: 120000 } }];
  await held(sizes, { first: "/system" });
  assert.ok(sizes.site.rows.has(`/system\n${LAYOUT}`), "a number that the page divides by is no value");
  const given = world();
  given.server.parts.route = "/own/anna";
  await held(given);
  assert.equal(given.site.frames().length, 0, "the place in the menu is one of the program's own");
}

async function aFrameThatNamesItsOwnPageIsNotStored() {
  const given = world();
  given.server.parts["/knowhow/*"] = (at) => [{ id: "x", text: `Article ${at.split("/")[2]}` }];
  const { tab } = await held(given);
  await tab.look("/knowhow/417");
  await given.clock.pass(1000);
  assert.ok(!given.site.rows.has(`/knowhow/*\n${LAYOUT}`), "its number stands in the frame");
  given.server.parts["/knowhow/*"] = () => [{ id: "x", text: "The 4175 is another number" }];
  await tab.look("/knowhow/417");
  await given.clock.pass(1000);
  assert.ok(given.site.rows.has(`/knowhow/*\n${LAYOUT}`));
}

// The browser may empty the store by itself. A tab that slept since writes nothing beside the frames of the next person.
async function aTabFromBeforeTheStoreWasEmptiedWritesNothing() {
  const given = world(), one = await held(given);
  given.site.rows = new Map();
  given.server.me = OTHER;
  await held(given, { me: OTHER });
  Object.assign(given.server, { me: ME, stamps: { "/money": "9".repeat(16) } });
  await one.tab.look("/money");
  await given.clock.pass(1000);
  assert.ok(given.site.rows.get("").who.startsWith(OTHER));
  assert.equal(given.site.rows.get(`/money\n${LAYOUT}`).stamp, "1".repeat(16));
}

// What a person types is in the open page only. So the frame of a night with a form is that of the next one, and what the server says of a field is in no frame.
async function aFormOfOnePageIsTheFrameOfTheNextAndEmpty() {
  const given = world(), { answer } = given.server, next = "/night/2027-01-16";
  const amount = (at) => ({ [next]: null, "/night/2027-01-09": 451 })[at];
  given.server.parts["/night/*"] = () => [{ id: "x", component: "MoneyInput", value: { "@path": "/b1/form/amount" } }];
  given.server.answer = (target) => {
    const at = new URLSearchParams(target.slice(target.indexOf("?") + 1)).get("at");
    return answer(target).replace(`"say":"${words(at)}"`, `"say":"${words(at)}","form":{"amount":${amount(at) ?? null}}`);
  };
  const { tab, asks } = await held(given, { first: "/night/2027-01-02" }), again = await held(given);
  for (const at of [next, "/night/2027-01-09"]) await tab.look(at);
  assert.ok([...asks, ...again.asks].some((ask) => ask.includes(next) && isData(ask)), "the data alone");
  for (const one of [tab, again.tab]) {
    assert.ok(textOf(await one.kept(next)).includes(String.raw`\"form\":{\"amount\":null}`));
    assert.equal(await one.kept("/night/2027-01-09"), null, "the server gave this one a value: it is not held");
  }
  const frames = JSON.stringify(given.site.log);
  assert.ok(given.site.rows.has(`/night/*\n${LAYOUT}`) && !frames.includes("451") && !frames.includes('\\"amount\\":'));
}

async function anAnswerWithoutOneOfTheValuesIsNotShown() {
  const given = world(), plain = given.server.answer;
  await held(given);
  given.server.answer = (target) => (isData(target) && target.includes("at=/money&") ? plain(target).split("\n").filter((line) => !line.includes('"/b1"')).join("\n") : plain(target));
  const { tab, asks } = await held(given);
  assert.equal(asks.filter((ask) => ask.includes("at=/money&")).length, 2, "once more, whole");
  assert.ok(textOf(await tab.kept("/money")).includes(words("/money")));
}

async function aFirstPageThatIsGoneDeletesAll() {
  const given = world();
  await held(given);
  given.server.parts["/money"] = () => [{ id: "x", text: "There is no such page for you." }];
  const { asks } = await held(given, { first: "/money" });
  assert.equal(given.site.frames().length, 0);
  assert.ok(asks.length >= 5 && !asks.some((ask) => isData(ask) && !ask.includes("/night/")));
}

async function aDeletingBeforeTheReadingIsDoneLeavesNothing() {
  const given = world();
  await held(given);
  given.server.status["/bar"] = 403;
  let go;
  given.site.gate = new Promise((done) => { go = done; });
  const { asks } = await held(given, { during: async (tab) => { await tab.look("/bar"); go(); } });
  assert.equal(given.site.frames().length, 0);
  assert.deepEqual(asks.filter((ask) => !ask.includes("/bar")).map(isData), [false, false, true, false, false], "only what this opening has fetched itself");
}

async function aBrokenFrameIsFetchedAnewOnce() {
  const given = world(), key = `/money\n${LAYOUT}`, count = (asks) => asks.filter((ask) => ask.includes("at=/money&")).length;
  for (const text of ["{", "{}", '{"version":"1.0","createSurface":{"surfaceId":"p1","dataModel":[]}}', 7]) {
    await held(given);
    given.site.rows.set(key, { ...given.site.rows.get(key), text });
    const broken = await held(given), again = await held(given);
    assert.ok(textOf(await broken.tab.kept("/money")).includes(words("/money")), String(text));
    assert.deepEqual([count(again.asks), again.asks.every(isData)], [1, true], `${text}: the whole page has put a good one in its place`);
  }
}

async function aPageOutsideTheListIsNotStored() {
  const given = world(), { tab } = await held(given);
  for (const at of ["/people", "/staff", "/own/plan", "/night/2027-01-16/money", "/night/2027-01-16?after=b2.7"]) await tab.look(at);
  await given.clock.pass(1000);
  assert.deepEqual(given.site.frames().map(([key]) => key.split("\n")[0]).sort(), ["/", "/knowhow", "/money", "/night/*", "/nights"]);
}

async function anotherPersonFindsNothing() {
  const given = world();
  await held(given);
  given.server.me = OTHER;
  const { asks } = await held(given, { me: OTHER });
  assert.deepEqual(asks.map(isData), [false, false, true, false, false]);
  assert.ok(given.site.rows.get("").who.startsWith(OTHER));
}

async function beforeTheServerNamedThePersonNothingIsRead() {
  const given = world();
  await held(given);
  let open;
  given.server.gate = new Promise((done) => { open = done; });
  const before = given.site.deals, { tab, asks } = await held(given, { me: null });
  assert.equal(given.site.deals, before);
  assert.deepEqual(asks.map(isData), [false]);
  given.server.gate = null;
  open();
  await given.clock.pass(15000);
  assert.ok(await tab.kept("/money"));
}

async function aFrameIsNoPageBeforeTheServerConfirmedIt() {
  const given = world();
  await held(given);
  let open;
  given.server.gate = new Promise((done) => { open = done; });
  const { tab } = await held(given);
  for (const at of ["/nights", "/night/2027-01-16", "/money"]) assert.equal(await tab.kept(at), null, at);
  open();
}

async function signOutDeletesForAllTabs() {
  const ways = {
    "a 401": async (tab, server) => { server.status.all = 401; await tab.look("/money"); },
    "a stop": (tab) => tab.send("setState", { stopped: true }),
    "the end of the sign-in": (tab) => tab.send("clear"),
    "another person in an answer": async (tab, server) => { server.me = OTHER; await tab.look("/money"); },
  };
  for (const [name, way] of Object.entries(ways)) {
    const given = world(), one = await held(given), two = await held(given);
    await way(one.tab, given.server);
    await given.clock.pass(1000);
    assert.equal(given.site.frames().length, 0, name);
    Object.assign(given.server, { me: ME, status: {}, stamps: { "/money": "9".repeat(16) } });
    await two.tab.look("/money");
    await given.clock.pass(1000);
    assert.equal(given.site.frames().length, 0, `${name}: the other tab writes nothing back`);
  }
}

async function aPageThatIsTakenAwayDeletesAll() {
  const gone = (given) => { given.server.parts["/money"] = () => [{ id: "n", name: "no_page", text: "There is no such page for you." }]; given.server.parts["/money"].isNew = true; };
  for (const [name, way] of Object.entries({ 403: (given) => { given.server.status["/money"] = 403; }, 404: (given) => { given.server.status["/money"] = 404; }, gone })) {
    for (const isAhead of [false, true]) {
      const given = world(), one = await held(given), two = await held(given);
      way(given);
      const tab = isAhead ? (await held(given)).tab : one.tab;
      if (!isAhead) await tab.look("/money");
      await given.clock.pass(1000);
      assert.equal(given.site.frames().length, 0, name);
      assert.equal(await tab.kept("/money"), null);
      Object.assign(given.server, { status: {}, parts: {}, stamps: { "/money": "9".repeat(16), "/nights": "9".repeat(16) } });
      for (const other of [tab, two.tab]) for (const at of ["/money", "/nights"]) await other.look(at);
      await given.clock.pass(1000);
      assert.equal(given.site.frames().length, 0, "no tab writes anything back");
      const { asks } = await held(given);
      assert.ok(!isData(asks[0]) && given.site.frames().length >= 5, "the next opening begins anew");
    }
  }
}

// A row leads to a page that is not this person's: that row is left out, and all that is held stays.
async function aRowThatIsNotAllowedDeletesNothingElse() {
  for (const status of [403, 404]) {
    const given = world(), ROW = "/money/2026-12";
    given.server.parts["/money"] = () => [{ id: "rows", component: "List", rows: [{ to_month: ROW }] }];
    given.server.status[ROW] = status;
    const { tab } = await held(given), before = given.site.frames().length, asked = () => given.server.asks.filter((ask) => ask.includes(`at=${ROW}&`)).length;
    for (let turn = 0; turn < 2; turn++) {
      await tab.look("/money");
      await tab.send("schedulePrefetch", { at: "/money", layout: LAYOUT, mark: "m1" });
      await given.clock.pass(61000);
    }
    assert.equal(asked(), 1, "asked for once");
    assert.ok(before >= 4 && given.site.frames().length >= before, `${status}: ${before} frames stay, ${given.site.frames().length}`);
    for (const at of ["/money", "/nights"]) assert.ok(await tab.kept(at), `${at} stays`);
  }
}

async function aDeletingDuringTheReadingStopsNothing() {
  const given = world();
  await held(given);
  const tab = openTab(given), now = await Promise.race([tab, turn()]);
  assert.equal(now, undefined);
  given.server.status["/bar"] = 403;
  const open = openTab({ ...given, first: "/nights" });
  await Promise.all([tab, open]);
  given.site.mode = "hangs";
  given.server.stamps = {};
  const slow = await held(given);
  assert.equal(slow.asks.length, 5, "looks ahead wait for a store for a second at most");
}

async function aDeletingIsTriedAgainOnANewConnection() {
  const given = world(), { tab } = await held(given);
  given.site.mode = "closed once";
  given.server.status.all = 401;
  await tab.look("/money");
  await given.clock.pass(1000);
  assert.equal(given.site.frames().length, 0);
}

async function whatDoesNotFitIsDeleted() {
  const spoils = {
    "no text": ({ text, ...row }) => row, "no record": () => 7, "too old": (row) => ({ ...row, since: TEST_NOW - 8 * DAY_MS }), "from tomorrow": (row) => ({ ...row, since: TEST_NOW + 9 * DAY_MS }),
  };
  for (const [name, spoil] of Object.entries(spoils)) {
    const given = world(), key = `/money\n${LAYOUT}`;
    await held(given);
    given.site.rows.set(key, spoil(given.site.rows.get(key)));
    given.site.log.length = 0;
    const { asks } = await held(given);
    assert.ok(given.site.log.some(([what, at]) => what === "delete" && at === key), name);
    assert.deepEqual(asks.filter((ask) => !isData(ask)).map((ask) => ask.split("&")[0]), ["/look?at=/money"], name);
  }
  for (const [name, more] of Object.entries({ jui: { jui: "/ui/2/" }, files: { files: "/app/2/pages.js" } })) {
    const given = world();
    await held(given);
    const { asks } = await held(given, more);
    assert.deepEqual(asks.map(isData), [false, false, true, false, false], `another version of ${name}`);
  }
}

async function aChangedFrameIsFetchedOnceAndStored() {
  const given = world();
  await held(given);
  given.server.stamps["/money"] = "7".repeat(16);
  const two = await held(given), three = await held(given);
  assert.equal(two.asks.length, 5, "a stamp that changed costs no look more");
  assert.ok(two.asks.every(isData) && three.asks.every(isData));
  assert.equal(given.site.rows.get(`/money\n${LAYOUT}`).stamp, "7".repeat(16));
  given.site.log.length = 0;
  await held(given);
  assert.deepEqual(given.site.log.map(([what, key]) => `${what} ${key}`), [], "nothing changed: nothing is written");
  given.clock.now += 8 * DAY_MS;
  const old = await held(given);
  assert.ok(!isData(old.asks[0]) && given.site.log.some(([what]) => what === "put"), "after a week each is fetched whole once");
}

async function aStoreThatIsNoUseChangesNothing() {
  const plain = world({ site: null }), { asks } = await held(plain);
  assert.equal(asks.length, 5);
  for (const mode of ["throws", "refused", "hangs", "closed", "full"]) {
    const given = world();
    given.site.mode = mode;
    const one = await held(given);
    assert.deepEqual(one.asks, asks, mode);
    assert.ok(await one.tab.kept("/money"), mode);
    given.server.status.all = 401;
    await one.tab.look("/money");
    assert.ok(one.tab.events.some(({ event }) => event === "unauthorized"), mode);
  }
}

async function nothingIsWrittenWhileATapWaits() {
  const given = world(), { tab } = await held(given);
  let open;
  given.server.stamps = { "/money": "8".repeat(16), "/bar": "8".repeat(16) };
  await tab.look("/money");
  given.server.gate = new Promise((done) => { open = done; });
  const before = given.site.log.length, tap = tab.look("/bar");
  await given.clock.pass(1000);
  assert.equal(given.site.log.length, before);
  open();
  await tap;
  assert.equal(given.site.log.length, before, "not before the answer");
  await given.clock.pass(1000);
  assert.ok(given.site.log.length > before);
}

async function theLimitsHold() {
  const given = world();
  const parts = (size) => () => [{ id: "big", component: "Text", text: "word ".repeat(size / 5) }], size = (site) => site.frames().reduce((sum, [, row]) => sum + row.text.length, 0);
  for (const kind of ["/", "/nights", "/money", "/knowhow"]) given.server.parts[kind] = parts(90000);
  for (let wide = 0; wide < 5; wide++) await held(given, { layout: `wide=${300 + wide}&line=38`, wait: 70000 });
  assert.ok(size(given.site) > 900000 && size(given.site) <= 1048576, String(size(given.site)));
  const big = world();
  big.server.parts["/money"] = parts(1048600);
  await held(big);
  assert.ok(size(big.site) > 0 && size(big.site) <= 100000 && !big.site.rows.has(`/money\n${LAYOUT}`));
}

async function twoTabsAskNoMoreThanBefore() {
  const given = world(), one = openTab(given), two = openTab({ ...given });
  await Promise.all([one, two]);
  const asks = given.server.asks.length, plain = world({ site: null });
  await Promise.all([openTab(plain), openTab(plain)]);
  assert.equal(asks, plain.server.asks.length);
  assert.ok(given.site.frames().length >= 5);
  for (const [, row] of given.site.frames()) assert.ok(JSON.parse(row.text).createSurface.components.length > 3);
}

async function theSwitchDeletesWhatIsStored() {
  const given = world(), off = PAGES.replace("const ON_DISK = true;", "const ON_DISK = false;");
  assert.notEqual(off, PAGES);
  await held(given);
  const { asks } = await held(given, { source: off });
  assert.equal(given.site.frames().length, 0);
  assert.deepEqual(asks.map(isData), [false, false, true, false, false]);
}

async function aFrameThatIsNotForTheAnswerIsDeleted() {
  const given = world();
  await held(given);
  const plain = given.server.answer;
  given.server.answer = (target) => (target.includes("at=/money&") && isData(target) ? plain(target).replaceAll('"surfaceId":"p1"', '"surfaceId":"p5"') : plain(target));
  const { tab, asks } = await held(given);
  assert.equal(asks.filter((ask) => ask.includes("at=/money&")).length, 2, "once more, whole");
  assert.ok(textOf(await tab.kept("/money")).includes(words("/money")));
}

// The page's own thread ends its worker by a word, so that it can delete; only one that hangs is ended at once.
async function aPageThatStopsLetsItsWorkerDelete() {
  const made = [];
  class Worker {
    constructor() { this.sent = []; made.push(this); }
    postMessage(message) { this.sent.push(message); }
    terminate() { this.isEnded = true; }
  }
  const ctx = vm.createContext({
    OffscreenCanvas: class { getContext() { return { drawImage() {}, clearRect() {}, fillText() {}, measureText: () => ({ width: 0 }), getImageData: () => ({ data: [] }) }; } },
    requestAnimationFrame: () => 0, addEventListener() {}, removeEventListener() {}, Worker, pagesUrl: "/app/1/pages.js", document: { hidden: false, addEventListener() {}, getElementById: () => ({ style: { setProperty() {} } }), querySelector: () => ({ content: "/ui/1/" }) },
    navigator: {}, Date: { now: () => TEST_NOW }, setTimeout: () => 0, clearTimeout() {}, URL, URLSearchParams, console,
  });
  const later = loadLaterIn(ctx);
  const top = { at: "/", lines: [], stamp: "1".repeat(16), me: ME, surface: "p1" };
  const tab = later.open({
    pages: () => [top], layout: () => LAYOUT, emoji: () => "", setEmoji() {}, event() {}, renew() {}, net: () => new Promise(() => {}), rate: { note() {} }, press: { dropChecks() {} },
    snap: () => ({ me: ME, activeMark: "m1", stopped: false, shown: true }), noted() {},
  });
  assert.equal(made[0].sent[0].args.jui, "/ui/1/");
  tab.state("clear", "stop");
  assert.ok(!made[0].isEnded);
  assert.equal(JSON.stringify(made[0].sent.at(-1)), JSON.stringify({ cmd: "setState", args: { stopped: true } }));
  assert.equal(made.length, 1);
  assert.equal(tab.ask({ target: "/look?at=/" }), null);
  later.open();
  assert.equal(JSON.stringify(made[1].sent), JSON.stringify([{ cmd: "setState", args: { stopped: true } }]), "without a worker one is started to delete");
}

async function aSignInThatIsOverBeforeTheFirstPageDeletesToo() {
  for (const status of [401, 403, 404, 503]) {
    const opened = [], page = makeHarness(undefined, {
      fetch: async () => ({ type: "basic", ok: false, status, redirected: false, headers: { get: () => null }, text: async () => "" }), loadLater: async () => ({ open: (host) => { opened.push(host); } }),
    });
    await page.flush(40);
    assert.deepEqual(opened, status === 503 ? [] : [undefined], String(status));
  }
}

// The first picture is there, and the file with the worker is still on its way.
async function aSignInThatEndsWhileTheWorkerIsOnItsWayDeletesToo() {
  const opened = [];
  let go, status = 200;
  const way = new Promise((done) => { go = done; });
  const page = makeHarness(undefined, {
    fetch: async (target) => ({ type: "basic", ok: status === 200, status, redirected: false, headers: { get: () => null }, text: async () => (status === 200 ? makeServer().answer(String(target)) : "") }),
    loadLater: async () => { await way; return { open: (host) => { opened.push(typeof host); return { state() {}, kept: async () => null, ask: () => null, felt() {} }; } }; },
  });
  await page.flush(40);
  page.elements.get("stage").querySelector = (words) => (words === "[data-id]" ? {} : null);
  page.send({ type: "a11y" });
  await page.flush(10);
  status = 401;
  page.sendAction({ name: "_go./money", context: {} });
  await page.flush(40);
  go();
  await page.flush(40);
  assert.deepEqual(opened, ["object", "undefined"]);
}

const checks = [
  theFramesAreThereAfterClosingAndOpening, nothingOfAPageButItsFrameIsWritten, aFrameWithAValueInItIsNotStored, aFrameThatNamesItsOwnPageIsNotStored, aTabFromBeforeTheStoreWasEmptiedWritesNothing, aFormOfOnePageIsTheFrameOfTheNextAndEmpty,
  anAnswerWithoutOneOfTheValuesIsNotShown, aPageOutsideTheListIsNotStored,
  anotherPersonFindsNothing, beforeTheServerNamedThePersonNothingIsRead, aFrameIsNoPageBeforeTheServerConfirmedIt, signOutDeletesForAllTabs, aPageThatIsTakenAwayDeletesAll, aRowThatIsNotAllowedDeletesNothingElse,
  aFirstPageThatIsGoneDeletesAll, aDeletingBeforeTheReadingIsDoneLeavesNothing, aBrokenFrameIsFetchedAnewOnce,
  aDeletingDuringTheReadingStopsNothing, aDeletingIsTriedAgainOnANewConnection,
  whatDoesNotFitIsDeleted, aChangedFrameIsFetchedOnceAndStored, aStoreThatIsNoUseChangesNothing, nothingIsWrittenWhileATapWaits, theLimitsHold,
  twoTabsAskNoMoreThanBefore, theSwitchDeletesWhatIsStored, aFrameThatIsNotForTheAnswerIsDeleted, aPageThatStopsLetsItsWorkerDelete,
  aSignInThatIsOverBeforeTheFirstPageDeletesToo, aSignInThatEndsWhileTheWorkerIsOnItsWayDeletesToo,
];
const only = process.env.ONLY;
let failed = 0;
for (const check of checks) {
  if (only && !check.name.includes(only)) continue;
  try { await check(); } catch (error) { failed++; console.log(`FAILED ${check.name}: ${error.stack.split("\n").slice(0, process.env.LONG ? 40 : 3).join(" | ").slice(0, 2400)}`); }
}
assert.equal(failed, 0, `Error: ${failed} checks failed`);
console.log(`club_js_disk_test: all ${checks.length} checks passed`);
