import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";

import { lookResponse, makeHarness, okResponse } from "./club_js_press_test.mjs";

const source = fs.readFileSync(path.join(import.meta.dirname, "..", "page", "try.js"), "utf8");
const FROM_TEST = "const addEventListener = (name, heard) => globalThis.tryScreen.heard.set(name, heard);\n";
const OVER = "This try is not here any more, or it is not yours. You see what everybody has now.";

let loaded = 0;

async function open(at, given = {}) {
  const [pathname, search] = at.split("?");
  const screen = { high: 800, heard: new Map() };
  const seen = { looks: [], place: at, urls: [], back: null, screen, status: 200, extra: { components: given.components, ...given.extra }, mark: 1 };
  const move = (how) => (state, title, to) => {
    seen.place = to.replace("https://club.example.org", "");
    seen.urls.push([how, to]);
  };
  const file = source.replaceAll("innerHeight", "globalThis.tryScreen.high").replaceAll("innerWidth", "390");
  let part = null;
  const loadTry = () => (part ??= import(`data:text/javascript,${encodeURIComponent(`${FROM_TEST}${file}\n//${++loaded}`)}`));
  globalThis.tryScreen = screen;
  const location = { pathname, search: search ? `?${search}` : "", origin: "https://club.example.org", reload() {}, assign: (to) => seen.urls.push(["assign", to]) };
  const history = { state: null, back() {}, pushState: move("push"), replaceState: move("place") };
  const addEventListener = (name, heard) => name === "popstate" && (seen.back = heard);
  const loadForm = async () => ({ fill: async (action, tools) => (seen.filled = action, tools.look("/nights")) });
  const fetch = async (target) => {
    if (target === "/press") return okResponse(200, JSON.stringify(given.press));
    const asked = new URLSearchParams(String(target).slice(String(target).indexOf("?"))).get("at");
    seen.looks.push(String(target));
    if (seen.status !== 200) return okResponse(seen.status, "");
    const extra = seen.extra;
    seen.extra = {};
    return lookResponse(asked, `p${seen.looks.length}`, String(seen.looks.length).padStart(16, "0"), "12:00", extra);
  };
  const page = makeHarness(undefined, { location, history, addEventListener, fetch, loadTry, loadForm, ...given });
  await page.flush(30);
  return Object.assign(page, {
    seen,
    at: () => new URLSearchParams(seen.looks.at(-1).slice(seen.looks.at(-1).indexOf("?"))).get("at"),
    words: () => page.elements.get("notice-text").textContent.replace(/^Loading$/, ""),
    does: async (name, context) => {
      page.events.length = 0;
      page.sendAction({ name, context, surfaceId: "p1" });
      await page.flush(30);
    },
    popped: async (to) => {
      [location.pathname, location.search] = [to.split("?")[0], to.includes("?") ? `?${to.split("?")[1]}` : ""];
      seen.place = to;
      seen.back({ state: null });
      await page.flush(30);
    },
  });
}

async function everyWayStaysInTheMode() {
  const page = await open("/nights?try=3");
  assert.equal(page.at(), "/nights?try=3");
  await page.does("_go", { to: "/shifts" });
  assert.equal(page.at(), "/shifts?try=3");
  assert.deepEqual(page.seen.urls.at(-1), ["push", "/shifts?try=3"]);
  await page.does("_go./bar", {});
  assert.equal(page.at(), "/bar?try=3");
  await page.does("_next", { source: "b1", after: "20" });
  assert.equal(page.at(), "/bar?after=b1.20,try=3");
  await page.does("_go", { to: "/shifts?after=b1.7" });
  assert.equal(page.at(), "/shifts?after=b1.7,try=3");
  await page.does("_go", { to: "/bar?try=9" });
  assert.equal(page.at(), "/bar?try=9");
}

async function noOtherSiteHearsOfIt() {
  const page = await open("/nights?try=3");
  await page.does("_go", { to: "https://example.org/bar" });
  await page.does("_go", { to: "//example.org/bar" });
  assert.equal(page.seen.looks.length, 1);
  assert.deepEqual(page.seen.urls.filter(([, to]) => to.includes("//example.org")), []);
}

async function withoutATryNothingIsCarried() {
  let asked = 0;
  const page = await open("/nights", { loadTry: async () => asked++ });
  await page.does("_go", { to: "/shifts" });
  assert.equal(page.at(), "/shifts");
  assert.equal(asked, 0);
}

async function aTurnKeepsThePlace() {
  const page = await open("/nights?try=3");
  await page.does("_go", { to: "/nights?try=3.before", turn: true });
  assert.equal(page.at(), "/nights?try=3.before");
  assert.doesNotMatch(page.seen.looks.at(-1), /&(from|holds)=/);
  assert.deepEqual(page.seen.urls.at(-1), ["place", "/nights?try=3.before"]);
  const lines = page.parsedLines();
  assert.deepEqual(lines.map((line) => Object.keys(line)[1]), ["updateDataModel", "updateComponents"]);
  assert.deepEqual(lines.map((line) => Object.values(line)[1].surfaceId), ["p1", "p1"]);
  assert.equal(lines[0].updateDataModel.path, "/_");
  await page.does("_go", { to: "/shifts" });
  assert.equal(page.at(), "/shifts?try=3.before");
  assert.match(page.seen.looks.at(-1), /&from=\/nights\?try=3\.before&holds=p1\./);
}

async function aTurnDropsThePageBelow() {
  const page = await open("/nights?try=3");
  await page.does("_go", { to: "/shifts" });
  await page.does("_go", { to: "/shifts?try=3.before", turn: true });
  assert.deepEqual(page.parsedLines().map((line) => line.deleteSurface?.surfaceId).filter(Boolean), ["p1"]);
  await page.does("_go", { to: "/bar" });
  assert.match(page.seen.looks.at(-1), /&holds=p2\.[^,]*(&|$)/);
}

async function theOpenPageSaysWhichSideAnEarlierPageShows() {
  const page = await open("/nights?try=3");
  await page.does("_go", { to: "/shifts" });
  await page.does("_go", { to: "/shifts?try=3.before", turn: true });
  await page.popped("/nights?try=3");
  assert.equal(page.at(), "/nights?try=3.before");
  assert.equal(page.seen.place, "/nights?try=3.before");
}

async function onlyAnAnswerEndsTheMode() {
  const page = await open("/nights?try=3");
  for (const status of [0, 500, 503]) {
    page.seen.status = status;
    await page.does("_go", { to: "/shifts" });
    assert.equal(page.seen.place, "/nights?try=3");
  }
  page.seen.status = 200;
  await page.does("_go", { to: "/bar" });
  assert.equal(page.at(), "/bar?try=3");
  page.seen.extra = { ended: OVER };
  await page.does("_go", { to: "/shifts" });
  assert.equal(page.words(), OVER);
  assert.equal(page.seen.place, "/shifts");
  await page.does("_go", { to: "/bar" });
  assert.equal(page.at(), "/bar");
  await page.popped("/nights?try=3");
  assert.equal(page.at(), "/nights");
}

async function theEndReachesThePageBelow() {
  const page = await open("/nights?try=3");
  page.seen.extra = { ended: OVER };
  await page.does("_go", { to: "/shifts" });
  const looks = page.seen.looks.length;
  await page.does("_go", { to: "/nights" });
  assert.equal(page.seen.place, "/nights");
  assert.deepEqual(page.seen.looks.slice(looks).filter((target) => /at=[^&]*try=/.test(target)), []);
  assert.match(page.seen.looks.at(-1), /&from=\/nights&holds=p1\.[^,]*(&|$)/);
  const back = await open("/nights?try=3");
  back.seen.extra = { ended: OVER };
  await back.does("_go", { to: "/shifts" });
  back.seen.status = 500;
  await back.popped("/nights?try=3");
  assert.equal(back.at(), "/nights");
  assert.equal(back.seen.place, "/nights");
}

async function theAnswerToAnUnreadableNumberEndsTheMode() {
  for (const odd of ["abc", "0", "1x", "99999999999", "1.after"]) {
    const page = await open(`/nights?try=${odd}`, { extra: { ended: OVER } });
    assert.match(page.seen.looks[0], new RegExp(`at=/nights\\?try=${odd}&`));
    assert.equal(page.words(), OVER);
    assert.equal(page.seen.place, "/nights");
    await page.does("_go", { to: "/shifts" });
    assert.equal(page.at(), "/shifts");
  }
}

async function aPressOnTheStripLeadsOutOfIt() {
  const page = await open("/nights?try=3");
  await page.does("screens.drop", { number: 3 });
  assert.equal(page.seen.filled.name, "screens.drop");
  assert.equal(page.at(), "/nights");
  assert.equal(page.seen.place, "/nights");
}

const form = fs.readFileSync(path.join(import.meta.dirname, "..", "page", "form.js"), "utf8");
const freshForm = () => import(`data:text/javascript,${encodeURIComponent(`${form}\n//${++loaded}`)}`);

async function endedByAPress(tap) {
  const page = await open("/nights?try=3", { loadForm: freshForm, press: { outcome: "done", words: "Done." } });
  page.marks.push(4);
  page.every[0].callback();
  await page.flush(30);
  await page.does(tap, { number: 3 });
  assert.equal(page.at(), "/nights");
  return page;
}

async function whatWasDoneStaysToRead() {
  for (const [tap, words] of [["screens.keep", "Kept. Whoever may open it sees it now."], ["screens.drop", "Discarded. You see what everybody has now."]]) {
    const page = await endedByAPress(tap);
    const looks = page.seen.looks.length;
    page.marks.push(5);
    page.every[0].callback();
    await page.flush(30);
    assert.equal(page.seen.looks.length, looks + 1);
    assert.equal(page.words(), words);
    await page.does("_go", { to: "/bar" });
    assert.equal(page.words(), "");
    const closed = await endedByAPress(tap);
    closed.clickNotice();
    assert.equal(closed.words(), "");
    const back = await endedByAPress(tap);
    await back.popped("/shifts");
    assert.equal(back.words(), "");
  }
}

async function aKeepThatWasNotDoneIsNeverToldAsKept() {
  const words = "Something newer stands meanwhile. Nothing changed.";
  for (const tap of ["screens.keep", "screens.drop"]) {
    for (const outcome of ["not_done", "refused", "unknown", "waits"]) {
      const page = await open("/nights?try=3", { loadForm: freshForm, press: { outcome, words } });
      await page.does(tap, { number: 3 });
      assert.equal(page.words(), words, `${tap} ${outcome}`);
      assert.equal(page.seen.place, "/nights?try=3");
      await page.does("_go", { to: "/bar" });
      assert.equal(page.at(), "/bar?try=3");
    }
  }
}

const PARTS = [
  { id: "root", component: "Column", children: ["_scroll", "_try", "_menu"] },
  { id: "_try", component: "Card", child: "_try__in" },
  { id: "_try__list", component: "Column", children: ["_try__lines"] },
  { id: "_try__lines", component: "List" },
  { id: "_try__why", component: "Text", text: "Why: ".padEnd(400, "nights ") },
];

const told = (page) => page.parsedLines().map(({ updateDataModel: data, updateComponents: parts }) => (data ? [data.path, data.value] : parts.components));

async function high(page, height) {
  page.seen.screen.high = height;
  page.events.length = 0;
  page.seen.screen.heard.get("resize")();
  await page.flush();
  return told(page);
}

async function theListOpensAndALowScreenHidesTheRest() {
  const page = await open("/nights?try=3");
  await page.does("_try", { open: false });
  assert.deepEqual(told(page), [["/try/open", true]]);
  assert.deepEqual(await high(page, 420), []);
  await page.does("_try", { open: true });
  assert.deepEqual(told(page), [["/try/open", false], ["/try/all", false]]);
  await page.does("_go", { to: "/shifts" });
  assert.deepEqual(page.parsedLines().slice(1).map((line) => line.updateDataModel), [{ surfaceId: "p2", path: "/try/all", value: false }]);
  assert.deepEqual(await high(page, 800), [["/try/all", true]]);
}

async function anOpenListNeverPushesTheStripOut() {
  const page = await open("/nights?try=3", { components: PARTS });
  const [root, card, list, lines] = PARTS;
  const whole = PARTS.slice(0, -1);
  const grown = [{ ...card, weight: 2 }, { ...list, weight: 1 }, { ...lines, weight: 1 }];
  await page.does("_try", { open: false });
  assert.deepEqual(told(page), [["/try/open", true]]);
  assert.deepEqual(await high(page, 600), [[root, ...grown]]);
  assert.deepEqual(await high(page, 420), [[{ ...root, children: ["_try", "_menu"] }, ...grown]]);
  page.seen.extra = { components: PARTS };
  await page.does("_go", { to: "/nights?try=3.before", turn: true });
  assert.deepEqual(told(page).slice(-2), [PARTS, [{ ...root, children: ["_try", "_menu"] }, ...grown]]);
  await page.does("_try", { open: true });
  assert.deepEqual(told(page), [["/try/open", false], ["/try/all", false], whole]);
}

async function aLostFileCostsOnlyThePlace() {
  const page = await open("/nights?try=3", { loadTry: async () => { throw new Error("no such file"); } });
  await page.does("_try", { open: false });
  await page.does("_go", { to: "/nights?try=3.before", turn: true });
  assert.equal(page.at(), "/nights?try=3.before");
  assert.ok(page.parsedLines()[0].createSurface);
  assert.equal(page.words(), "");
}

await everyWayStaysInTheMode();
await noOtherSiteHearsOfIt();
await withoutATryNothingIsCarried();
await aTurnKeepsThePlace();
await aTurnDropsThePageBelow();
await theOpenPageSaysWhichSideAnEarlierPageShows();
await onlyAnAnswerEndsTheMode();
await theEndReachesThePageBelow();
await theAnswerToAnUnreadableNumberEndsTheMode();
await aPressOnTheStripLeadsOutOfIt();
await whatWasDoneStaysToRead();
await aKeepThatWasNotDoneIsNeverToldAsKept();
await theListOpensAndALowScreenHidesTheRest();
await anOpenListNeverPushesTheStripOut();
await aLostFileCostsOnlyThePlace();
console.log("club_js_try_test: all 15 checks passed");
