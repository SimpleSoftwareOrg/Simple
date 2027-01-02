import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";

import { deferred, lookResponse, makeHarness, makePressAction, okResponse } from "./club_js_press_test.mjs";

const SOURCE = fs.readFileSync(path.resolve(process.cwd(), "apps/club/clubd/page/club.js"), "utf8");
const LATER_SOURCE = fs.readFileSync(path.resolve(process.cwd(), "apps/club/clubd/page/later.js"), "utf8");
const CLUB_SOURCE = fs.readFileSync(path.resolve(process.cwd(), "apps/club/clubd/page/club.js"), "utf8");
const ORIGIN = 1800000000000;
const FIRST = 1800000000000001;
const RAW = (input) => `0123456789abcdef-${input}`;

class Canvas {
  getContext() { return { drawImage() {}, getImageData: () => ({ data: [16, 17, 19, 255] }) }; }
}

function numberedAnswer(answer, number) {
  return { ...answer, headers: { get: (name) => (name === "request-number" ? (number ? String(number) : null) : answer.headers.get(name)) } };
}

// A page, a clock that the test moves, and a server that numbers its answers. `waits` holds an answer back until it is let go.
async function open({ numbers = true, able = true, source, laterSource, press = '{"outcome":"done"}', given = {}, pairs = true } = {}) {
  const clock = { now: 1000 };
  const asked = [];
  const server = { numbers, next: FIRST, status: 200, press: okResponse(200, press), waits: null, stamp: 0 };
  const fetch = async (target, init) => {
    const url = String(target);
    if (url.endsWith("/js/signs.js")) return okResponse(404, "");
    const number = server.numbers ? server.next++ : 0;
    asked.push({ target: url, method: init.method, felt: init.headers.Felt, links: init.headers["Felt-Links"], keepalive: init.keepalive, body: init.body, headers: init.headers, at: clock.now });
    if (pairs && target === "/press") await null; // The look that goes with it is on its way at the same time and answered with it.
    if (!pairs || !url.includes("with=press")) clock.now += 100;
    if (server.waits) await server.waits.promise;
    if (target === "/receipt") return numberedAnswer(okResponse(200, "{}"), 0);
    if (target === "/press") return numberedAnswer(server.press, number);
    if (server.old && url.includes("&was=")) return numberedAnswer(okResponse(400, "{}"), number);
    if (server.status !== 200) return numberedAnswer(okResponse(server.status, "{}"), number);
    const at = new URLSearchParams(url.slice(6)).get("at");
    server.stamp++;
    const was = pairs ? new URLSearchParams(url.slice(6)).get("was")?.split(".").map((one) => ({ number: one, outcome: "done", words: "" })) : undefined;
    return numberedAnswer(lookResponse(at, `p${server.stamp}`, String(server.stamp).padStart(16, "0"), "12:00", { ...server.extra, ...(was ? { was } : {}) }), number);
  };
  const page = makeHarness(source ?? SOURCE, {
    withLater: true, laterSource, OffscreenCanvas: Canvas,
    performance: { timeOrigin: ORIGIN, now: () => clock.now }, Date: { now: () => ORIGIN + clock.now }, fetch, ...given,
  });
  await page.flush();
  page.elements.get("stage").querySelector = (q) => (q === "[data-id]" ? {} : null);
  page.send({ type: "a11y" });
  await page.flush();
  page.marks.push(4); page.every[0].callback(); await page.flush(); // A look goes with a press once a mark is known.
  // JUI as it does: the finger came down 80 ms before the action, a picture followed 16 ms later, and the answer is drawn 30 ms after now.
  page.tap = async (name, input, context = {}) => {
    page.down = clock.now - 80;
    page.up = clock.now - 5;
    const action = name === "_press" ? makePressAction(RAW(input)) : { name, context };
    action.metadata = { extensions: { org_simplesoftware_jui_press: RAW(input) } };
    page.sendAction(action);
    await page.flush();
  };
  page.drawn = (input) => page.send({
    type: "felt", input, down: ORIGIN + page.down, up: ORIGIN + page.up, reacted: ORIGIN + page.down + 16, drawn: ORIGIN + clock.now + 30,
  });
  page.answers = () => page.parsedLines().filter((line) => line.juiAnswered).map((line) => line.juiAnswered.press);
  // Another tap, so that the last times are sent; what the server was told with it.
  page.nextLook = async () => {
    page.sendAction({ name: "_again", context: {} });
    await page.flush();
    return asked.at(-1).felt;
  };
  if (able) page.send({ type: "felt", input: 1, down: 1, up: 1, reacted: 1, drawn: 1 });
  asked.length = 0;
  page.events.length = 0;
  return Object.assign(page, { clock, asked, server });
}

async function aGoTellsItsTimesWithTheNextLook() {
  const page = await open();
  await page.tap("_go./nights", 7);
  page.drawn(7);
  assert.equal(page.asked.length, 1);
  assert.equal(page.asked[0].felt, undefined, "the first look has nothing to tell");
  assert.deepEqual(page.answers(), [RAW(7)]);
  assert.equal(await page.nextLook(), `${FIRST + 1}.0.16.5.105.0.0.135.1.2.0`);
  assert.equal(await page.nextLook(), undefined, "told once");
}

async function aPressTellsBothItsRequests() {
  const page = await open();
  await page.tap("_press", 9);
  page.drawn(9);
  assert.deepEqual(page.asked.map(({ target }) => target.split("?")[0]), ["/press", "/look"]);
  assert.deepEqual(page.answers(), [RAW(9)], "said once, with the lines of the look");
  assert.deepEqual(page.asked.map(({ at }) => at), [1100, 1100], "two requests at the same time");
  assert.equal(await page.nextLook(), `${FIRST + 1}.${FIRST + 2}.16.5.105.5.105.135.1.1.0`);
}

async function aLookThatCameTooEarlyIsNotToldAsTheAnswer() {
  const page = await open({ pairs: false });
  await page.tap("_press", 9);
  page.drawn(9);
  assert.deepEqual(page.asked.map(({ target }) => /with=press/.test(target)), [false, true, false]);
  assert.match(await page.nextLook(), new RegExp(`^${FIRST + 1}\\.${FIRST + 3}\\.`), "the press and the look that was drawn");
}

async function nextFirstAndBackHaveTheirKinds() {
  const page = await open();
  await page.tap("_next", 2, { list: "posts", after: "b1" });
  page.drawn(2);
  assert.match(await page.nextLook(), /\.1\.4\.0$/);
  await page.tap("_first", 3);
  page.drawn(3);
  assert.match(await page.nextLook(), /\.1\.4\.0$/);
  await page.tap("_back./", 4);
  page.drawn(4);
  assert.match(await page.nextLook(), /\.1\.3\.0$/);
  assert.deepEqual(page.answers(), [RAW(2), RAW(3), RAW(4)]);
}

async function theAnswerIsSaidInTheStreamOfTheLook() {
  const page = await open();
  page.holdFeed(true);
  await page.tap("_go./nights", 5);
  const lines = page.parsedLines();
  assert.ok(lines.some((line) => line.createSurface), "the page has come");
  assert.deepEqual(lines.at(-1), { version: "1.0", juiAnswered: { press: RAW(5) } });
  page.holdFeed(false);
}

async function aFailedTapIsTold() {
  const page = await open();
  page.server.status = 500;
  await page.tap("_go./nights", 5);
  page.server.status = 200;
  assert.equal(await page.nextLook(), `${FIRST + 1}.0.0.1.100.0.0.100.2.2.0`);
  page.server.press = okResponse(500, "");
  await page.tap("_press", 6);
  page.drawn(6);
  assert.match(await page.nextLook(), /\.2\.1\.0$/);
}

async function aTapLeftForAnotherIsTold() {
  const page = await open();
  page.server.waits = deferred();
  await page.tap("_go./nights", 5);
  page.clock.now += 7000;
  await page.tap("_go./knowhow", 6);
  page.server.waits.resolve();
  await page.flush();
  page.drawn(6);
  assert.equal(page.asked[1].felt, "0.0.0.1.0.0.0.7100.3.2.0", "the next tap already carries it, with how long the person waited at least");
  assert.match(await page.nextLook(), /\.1\.2\.0$/);
  assert.deepEqual(page.answers(), [RAW(5), RAW(6)], "the tap that was left is answered once before the next");
}

async function aTapLeftAfterItsAnswerHasItsNumber() {
  const page = await open();
  await page.tap("_go./nights", 5);
  page.clock.now += 3000;
  await page.tap("_go./knowhow", 6);
  assert.equal(page.asked[1].felt, `${FIRST + 1}.0.0.1.100.0.0.3100.3.2.0`);
}

// The person taps the same link again because nothing comes: the script asks once, and the wait is that of the first tap.
async function theSameTapAgainGoesOnCounting() {
  for (const [name, again] of [["_go./nights", "_go./nights"], ["_press", "_press"]]) {
    const page = await open();
    page.server.waits = deferred();
    await page.tap(name, 5);
    const first = { down: page.down, up: page.up };
    page.clock.now += 7000;
    await page.tap(again, 6);
    if (name === "_press") page.drawn(6);
    page.server.waits.resolve();
    page.server.waits = null;
    await page.flush();
    Object.assign(page, first);
    page.drawn(5);
    const told = `${await page.nextLook()},${await page.nextLook()}`.split(",").filter((one) => one !== "undefined");
    const mine = told.filter((one) => one.startsWith(`${FIRST + 1}.`));
    assert.equal(mine.length, 1, name);
    const fields = mine[0].split(".").map(Number);
    assert.ok(fields[4] >= 7100 && fields[7] >= 7100 && fields[8] === 1, `${name}: ${mine[0]}`);
    assert.ok(told.every((one) => one.split(".")[8] === "1"), `${name}: none was left`);
  }
}

async function aPressLeftForAPageThatIsStillHeldHasItsTime() {
  const page = await open();
  await page.tap("_go./nights", 5);
  page.drawn(5);
  page.server.waits = deferred();
  await page.tap("_press", 6);
  page.clock.now += 1000;
  await page.tap("_back./posts", 7);
  page.drawn(7);
  page.clock.now += 9000;
  page.server.waits.resolve();
  page.server.waits = null;
  await page.flush();
  for (let look = 0; look < 3; look++) await page.nextLook();
  const taps = page.asked.flatMap(({ felt }) => felt?.split(",") ?? []).slice(1);
  assert.deepEqual(taps.map((one) => one.split(".").slice(7).join(".")), ["1100.3.1.0", "135.1.3.0"]);
}

// The press is answered while the page asks by itself: its answer is not said, and the tap does not go on until the next one.
async function aPressAnsweredDuringALookOfThePageEnds() {
  const page = await open();
  page.server.press = okResponse(200, '{"outcome":"refused","words":"No."}');
  const answer = page.server.waits = deferred();
  await page.tap("_press", 5);
  const own = page.server.waits = deferred();
  page.marks.push(4);
  page.sendAction({ name: "_again", context: {} });
  await page.flush();
  page.clock.now += 500;
  answer.resolve();
  await page.flush();
  page.clock.now += 3600000;
  own.resolve();
  page.server.waits = null;
  await page.flush();
  await page.nextLook();
  const [tap] = page.asked.flatMap(({ felt }) => felt ?? []);
  assert.match(tap, /\.700\.3\.1\.0$/);
}

async function aTapWhoseLookThePageDropsIsLeftAtOnce() {
  const page = await open();
  page.server.waits = deferred();
  await page.tap("_go./nights", 5);
  page.clock.now += 400;
  page.sendAction({ name: "_go./knowhow", context: {} });
  await page.flush();
  page.server.waits.resolve();
  page.server.waits = null;
  await page.flush();
  page.clock.now += 3600000;
  const felt = (await page.nextLook()) ?? page.asked.find((a) => a.felt)?.felt;
  const [, , , , , , , until, end] = felt.split(".").map(Number);
  assert.ok(end === 3 && until < 1000, "the hour after it is not counted");
}

// A tap for which the script asks nothing is told once and only soon after it: not again, not after the page was hidden, not behind four others.
async function aTapWithoutARequestIsNotHeldForLong() {
  const cases = [[1, (page) => page.drawn(20)], [0, (page) => (page.hide(true), page.hide(false))], [0, async (page) => {
    for (let input = 21; input < 25; input++) await page.tap("_go./nights", input);
  }]];
  for (const [times, between] of cases) {
    const page = await open();
    page.server.waits = deferred();
    await page.tap("_go./nights", 5);
    await page.tap("_go./nights", 20);
    await between(page);
    page.server.waits.resolve();
    page.server.waits = null;
    await page.flush();
    page.asked.length = 0;
    page.drawn(20);
    page.drawn(5);
    await page.nextLook();
    await page.nextLook();
    const taps = page.asked.flatMap(({ felt }) => felt?.split(",") ?? []).filter((one) => one.startsWith("0.0."));
    assert.equal(taps.length, times);
  }
}

async function aServerThatStopsNumberingIsToldNothing() {
  const page = await open();
  page.server.numbers = false;
  await page.tap("_go./nights", 5);
  page.drawn(5);
  assert.equal(await page.nextLook(), undefined);
  page.asked.length = 0;
  page.hide(true);
  await page.flush();
  assert.deepEqual(page.asked, []);
}

async function aLookThatNoFingerCausedIsNoTap() {
  const page = await open();
  page.sendAction({ name: "_again", context: {} });
  await page.flush();
  page.marks.push(4);
  const watch = page.every.find((each) => each.delay === 10000);
  watch.callback();
  await page.flush();
  page.marks.push(5);
  watch.callback();
  await page.flush();
  page.hide(true);
  page.hide(false);
  await page.flush();
  assert.ok(page.asked.length === 2);
  assert.ok(page.asked.every(({ felt, target }) => felt === undefined && target !== "/receipt"));
  assert.deepEqual(page.answers(), []);
  assert.equal(await page.nextLook(), undefined);
}

async function anOpenTabStillTakesAKeptScreen() {
  const taps = [["_go./nights", {}], ["_back./", {}], ["_next", { list: "posts", after: "b1" }]];
  for (const [index, [name, context]] of taps.entries()) {
    const page = await open();
    const watch = page.every.find((each) => each.delay === 10000);
    page.marks.push(4);
    watch.callback();
    await page.flush();
    await page.tap(name, index + 2, context);
    page.drawn(index + 2);
    const before = page.asked.length;
    page.events.length = 0;
    page.marks.push(5);
    watch.callback();
    await page.flush();
    assert.equal(page.asked.length, before + 1, name);
    assert.ok(page.parsedLines().some((line) => line.createSurface), `${name}: the kept screen is given to JUI`);
    assert.deepEqual(page.answers(), [], `${name}: and nothing older is said`);
  }
}

async function aSlowOldAnswerReplacesNothing() {
  const page = await open();
  const slow = page.server.waits = deferred();
  await page.tap("_go./nights", 5);
  page.server.waits = null;
  await page.tap("_go./knowhow", 6);
  const lines = page.parsedLines().length;
  slow.resolve();
  await page.flush();
  assert.equal(page.parsedLines().length, lines);
  assert.deepEqual(page.answers(), [RAW(5), RAW(6)]);
}

async function aTryStaysInTheAddress() {
  const page = await open();
  await page.tap("_go", 5, { to: "/posts?try=7" });
  page.drawn(5);
  await page.tap("_next", 6, { list: "posts", after: "b1" });
  const at = page.asked.map(({ target }) => new URLSearchParams(target.slice(6)).get("at"));
  assert.deepEqual(at, ["/posts?try=7", "/posts?after=posts.b1,try=7"]);
  assert.ok(page.asked[1].felt && page.asked.every(({ target }) => !/felt|number/i.test(target)), "the times go in the header");
}

async function aHiddenPageTellsOnce() {
  const page = await open();
  await page.tap("_go./nights", 5);
  page.drawn(5);
  page.server.waits = deferred();
  await page.tap("_go./knowhow", 6);
  page.asked.length = 0;
  page.hide(true);
  await page.flush();
  assert.equal(page.asked.length, 1);
  const [{ target, method, keepalive, body, felt }] = page.asked;
  assert.deepEqual([target, method, keepalive, body], ["/receipt", "POST", true, undefined]);
  assert.match(felt, /\.4\.2\.0$/);
  page.hide(true);
  assert.equal(page.asked.length, 1);
}

async function aHiddenPageTellsAllThatWait() {
  const page = await open();
  page.server.waits = deferred();
  for (let input = 2; input < 6; input++) await page.tap("_go./nights", input);
  for (let input = 5; input > 1; input--) page.drawn(input);
  for (let input = 6; input < 8; input++) await page.tap("_go./nights", input);
  for (let input = 7; input > 5; input--) page.drawn(input);
  page.asked.length = 0;
  page.hide(true);
  await page.flush();
  assert.deepEqual(page.asked.map(({ target, felt }) => [target, felt.split(",").length]), [["/receipt", 4], ["/receipt", 2]]);
  page.hide(true);
  assert.equal(page.asked.length, 2);
}

async function aNumberThatIsNoneIsNotTold() {
  for (const wrong of [-5, 1.5, 2 ** 60, "x"]) {
    const page = await open();
    page.server.next = wrong;
    page.server.press = okResponse(500, "");
    await page.tap("_press", 5);
    page.drawn(5);
    page.server.next = FIRST;
    assert.match(await page.nextLook() ?? await page.nextLook(), /^0\.0\.16\./, String(wrong));
  }
}

async function aPageThatIsStillHeldIsDrawnWithoutARequest() {
  const page = await open();
  await page.tap("_go./nights", 5);
  page.drawn(5);
  page.events.length = 0;
  page.server.waits = deferred();
  await page.tap("_back./posts", 6);
  const lines = page.parsedLines();
  assert.ok(lines[0].deleteSurface);
  assert.deepEqual(lines[1], { version: "1.0", juiAnswered: { press: RAW(6) } });
  page.drawn(6);
  page.server.waits.resolve();
  page.server.waits = null;
  await page.flush();
  assert.match(await page.nextLook(), /(?:^|,)0\.0\.\d+\.0\.0\.0\.0\.\d+\.1\.3\.0$/);
}

// A worker that holds no page, leaves the requests to the page script, and says what the next tap met.
function makeMetWorker(says) {
  return class {
    postMessage({ id, cmd, args }) {
      const { met } = says, tell = () => {
        if (cmd === "getPage" && met) this.onmessage({ data: { event: "met", met, tap: args.tap } });
        if (id) this.onmessage({ data: { id, result: null } });
      };
      if (says.later) says.later.push(tell);
      else tell();
    }
    terminate() {}
  };
}

async function whatATapMetStandsBesideTheCountOfTheLeftOut() {
  const says = {}, given = { pagesUrl: "pages.js", Worker: makeMetWorker(says) };
  let page = await open({ given });
  const told = async (name, input, met) => {
    says.met = met;
    await page.tap(name, input);
    page.drawn(input);
    return (await page.nextLook()).split(".").slice(8).join(".");
  };
  assert.equal(await told("_go./nights", 2, 1), "1.2.100000");
  assert.equal(await told("_go./bar", 3, 7), "1.2.700000");
  assert.equal(await told("_go./menu", 4), "1.2.0", "an older worker says nothing");
  // The worker answers late, and the later tap first: each answer goes to its own tap, none to one that did not ask.
  for (const [last, code] of [["/tills", 700000], ["/menu", 0]]) {
    page = await open({ given });
    await told("_go./menu", 2, 1);
    await told("_go./bar", 3, 1);
    says.later = [];
    says.met = 1;
    await page.tap("_go./nights", 6);
    says.met = 7;
    await page.tap(`_go.${last}`, 7);
    for (const tell of says.later.splice(0).reverse()) tell();
    says.later = null;
    await page.flush();
    page.drawn(7);
    assert.ok((await page.nextLook()).endsWith(`.1.2.${code}`), `${last}: ${code}`);
  }
  page = await open({ given });
  assert.equal(await told("_press", 5, 3), "1.1.0", "a press opens no page");
}

async function eightWaitTheRestIsCountedAndFourGoAtOnce() {
  const page = await open({ able: false });
  for (let input = 2; input < 13; input++) await page.tap(`_go./p/a${input}`, input);
  assert.ok(page.asked.every(({ felt }) => felt === undefined), "nothing is told before JUI has shown that it measures");
  page.drawn(12);
  page.clock.now += 24_000; // eleven pages at once used up the room for refreshes
  await page.nextLook();
  const now = page.clock.now;
  finger(page, now + 20, 3, now + 90, 4);
  await page.tap("_go./nights", 13);
  const looks = page.asked.slice(-2);
  assert.deepEqual(looks.map((one) => [one.felt.split(",").length, one.links.split(",").length]), [[4, 4], [4, 4]]);
  assert.ok(looks.every((one) => one.felt.split(",").every((tap) => /^(?:\d+\.){10}0$/.test(tap))));
  links(page, 13, [now + 20, now + 90, now + 95, now + 96]);
  assert.match(await page.nextLook(), /\.1\.2\.3$/, "three were left out");
  assert.match(page.asked.at(-1).links, /^\d+\.3\.4\.5\.6\.4$/, "and the next one has links of its own");
}

async function withoutNumbersOrWithAnOlderJuiNothingIsTold() {
  for (const given of [{ numbers: false }, { able: false }]) {
    const page = await open(given);
    await page.tap("_go./nights", 5);
    if (given.able !== false) page.drawn(5);
    assert.equal(await page.nextLook(), undefined);
    page.hide(true);
    await page.flush();
    assert.ok(page.asked.every(({ target }) => target !== "/receipt"));
    assert.deepEqual(page.answers(), [RAW(5)]);
  }
}

async function anOlderServerIsAskedAgainForTheSameTap() {
  const page = await open();
  page.server.press = okResponse(500, "");
  await page.tap("_press", 5);
  page.drawn(5);
  assert.equal(page.asked[0].felt, undefined);
  page.server.old = true;
  page.asked.length = 0;
  page.events.length = 0;
  await page.tap("_go./nights", 6);
  page.drawn(6);
  assert.deepEqual(page.asked.map(({ target }) => target.includes("&was=")), [true, false]);
  assert.deepEqual(page.answers(), [RAW(6)]);
  assert.match(await page.nextLook(), /^\d{16}\.\d{16}\..*\.1\.2\.0$/, "one tap with two requests");
}

async function onlyALookAndAReceiptCarryTimes() {
  const page = await open();
  await page.tap("_go./nights", 5);
  page.drawn(5);
  await page.tap("_press", 6);
  assert.deepEqual(page.asked.map(({ target, felt }) => [target.split("?")[0], Boolean(felt)]), [["/look", false], ["/press", false], ["/look", true]]);
}

async function aTapFromBeforeTheFirstNumberIsNotTold() {
  const page = await open({ numbers: false });
  await page.tap("_go./nights", 5);
  page.drawn(5);
  page.server.numbers = true;
  await page.nextLook();
  assert.equal(await page.nextLook(), undefined);
}

// A finger that comes down and is lifted, each noticed by the page so long after the browser saw it. JUI says when it took the lift and gave the action.
function finger(page, down, heardDown, up, heardUp, end = "pointerup") {
  for (const [type, timeStamp, late] of [["pointerdown", down, heardDown], [end, up, heardUp]]) {
    page.clock.now = timeStamp + late;
    page.onDocument(type, { type, timeStamp, pointerId: 0, isPrimary: true });
  }
}

const links = (page, input, [down, up, taken, given]) => page.send({
  type: "felt", input, down: ORIGIN + down, up: ORIGIN + up, reacted: ORIGIN + down + 16, drawn: ORIGIN + page.clock.now + 30,
  ...(taken ? { taken: ORIGIN + taken, given: ORIGIN + given } : {}),
});

async function aTapTellsWhereItWaited() {
  const page = await open();
  finger(page, 5000, 3, 5070, 4);
  page.clock.now = 6080;
  await page.tap("_go./nights", 7);
  links(page, 7, [5000, 5070, 5079, 5081]);
  await page.nextLook();
  assert.equal(page.asked.at(-1).links, "5000.3.4.9.11.1010", "the first finger counts from the load of the page");
  finger(page, 8000, 900, 8090, 850);
  await page.tap("_go./bar", 8);
  links(page, 8, [8000, 8090.4, 8941, 8942]);
  await page.nextLook();
  assert.equal(page.asked.at(-1).links, "2930.900.850.851.852.850", "a finger that the page hears of late, after a rest since the last lift");
}

async function aTapHasTheTimesOfItsOwnFinger() {
  const page = await open();
  finger(page, 3000, 1, 3050, 2);
  finger(page, 3400, 5, 3480, 6, "pointercancel");
  finger(page, 3900, 7, 3950, 8);
  page.clock.now = 4060;
  await page.tap("_go./nights", 7);
  links(page, 7, [3000, 3050, 4052, 4053]);
  await page.tap("_go./bar", 8);
  links(page, 8, [3900, 3950, 4054, 4055]);
  await page.nextLook();
  assert.deepEqual(page.asked.flatMap((one) => one.links?.split(",") ?? []), ["3000.1.2.1002.1003.1010", "420.7.8.104.105.210"], "an action that comes after the next finger");
}

async function aTapWithoutAFingerOrWithAnOlderJuiSaysSo() {
  const page = await open();
  finger(page, 3000, 1, 3050, 2);
  page.clock.now = 9000;
  await page.tap("_go./nights", 7);
  links(page, 7, [8990, 8990, 8993, 8994]);
  await page.nextLook();
  assert.equal(page.asked.at(-1).links, "0.0.0.3.4.10", "a key has no finger");
  finger(page, 12000, 1, 12050, 2);
  await page.tap("_go./bar", 8);
  links(page, 8, [12000, 12050]);
  await page.nextLook();
  assert.equal(page.asked.at(-1).links, "8950.1.2.0.0.2", "an older JUI leaves out its two");
  for (let input = 9; input < 20; input++) {
    finger(page, 100000 + input * 100, 1, 100050 + input * 100, 1);
    await page.tap(`_go./p/a${input}`, input);
  }
  links(page, 19, [101900, 101950, 101952, 101953]);
  await page.nextLook();
  assert.ok(page.asked.at(-1).links.split(",").slice(0, 3).every((one) => one === "0.0.0.0.0.0"), "a tap that was not drawn has no place to count from");
}

// Two fingers: each tap has its own, and what is not a rest is not told as one.
async function aSecondFingerIsNoRestAndTakesNoLift() {
  const page = await open(), hand = (type, pointerId, timeStamp, late, isPrimary = true) => {
    page.clock.now = timeStamp + late;
    page.onDocument(type, { type, pointerId, timeStamp, isPrimary });
  };
  finger(page, 3000, 1, 3050, 2);
  hand("pointerdown", 1, 9000, 3); hand("pointerdown", 2, 9040, 4, false); hand("pointerup", 1, 9080, 5);
  await page.tap("_go./nights", 7);
  links(page, 7, [9000, 9080, 9087, 9088]);
  hand("pointerup", 2, 9500, 6);
  await page.tap("_go./bar", 8);
  links(page, 8, [9040, 9500, 9507, 9508]);
  hand("pointerdown", 3, 20000, 7); hand("pointerdown", 4, 30000, 8); hand("pointerup", 4, 30050, 9);
  await page.tap("_go./menu", 9);
  links(page, 9, [30000, 30050, 30060, 30061]);
  await page.nextLook();
  hand("pointerdown", 5, 40000, 1); hand("pointerdown", 6, 40010, 1, false); hand("pointerup", 6, 40020, 1);
  hand("pointerdown", 7, 40900, 2, false); hand("pointerup", 7, 40950, 3);
  await page.tap("_go./posts", 10);
  links(page, 10, [40900, 40950, 40960, 40961]);
  hand("pointerup", 5, 44000, 1); finger(page, 44100, 1, 44150, 2);
  await page.tap("_go./notes", 11);
  links(page, 11, [44100, 44150, 44160, 44161]);
  await page.nextLook();
  const told = page.asked.flatMap((one) => one.links?.split(",") ?? []).map((one) => one.split(".").slice(0, 3).join("."));
  assert.deepEqual(told, ["5950.3.5", "0.4.6", "0.8.9", "0.2.3", "100.1.2"],
    "no rest while a finger stays down or after a lift that was lost; then from the last lift of any finger");
}

// After a deploy the scripts of the page and its worker can be of two versions. Those of before hand on a text, and nothing beside it.
async function scriptsOfTwoVersionsLoseNoReport() {
  const before = (source, now) => { assert.equal(source.split(now).length, 2, now); return source.replace(now, () => ""); };
  const clubBefore = before(CLUB_SOURCE, ", ...later.links?.(said)");
  const laterBefore = before(before(LATER_SOURCE, ', links: (told) => felt("links", told)'), '    if (a.felt) a.links = felt("links", a.felt);\n');
  for (const given of [{}, { source: clubBefore }, { laterSource: laterBefore }]) {
    const page = await open(given);
    for (const input of [2, 3]) { await page.tap(`_go./p/a${input}`, input); page.drawn(input); }
    await page.nextLook();
    page.hide(true);
    await page.flush();
    const told = page.asked.filter(({ headers }) => Object.keys(headers).length > 1);
    assert.equal(told.reduce((sum, { headers }) => sum + olderServerCounts(headers), 0), 2, "each tap is told once");
    const known = /^(?:Content-Type|X-Requested-With|Felt|Felt-Links)$/;
    assert.ok(page.asked.every(({ headers }) => Object.keys(headers).every((name) => known.test(name))));
    if (given.laterSource) assert.ok(told.every(({ headers }) => headers["Felt-Links"] === undefined));
  }
}

// The worker dies under a look, and before the page asks by itself another look has told: the links of that one are not for the first.
async function linksGoOnlyWithTheirOwnReport() {
  const call = "if (dead || !spawnWorker()) return null;";
  assert.equal(LATER_SOURCE.split(call).length, 2);
  for (const [between, want] of [["", true], ["felt(\"told\"); ", false]]) {
    const page = await open({ laterSource: LATER_SOURCE.replace(call, `if (a.felt || dead || !spawnWorker()) { ${between}return null; }`) });
    for (let input = 2; input < 8; input++) await page.tap(`_go./p/a${input}`, input);
    page.drawn(7);
    await page.nextLook();
    assert.deepEqual([Boolean(page.asked.at(-1).felt), "Felt-Links" in page.asked.at(-1).headers], [true, want]);
  }
}

// What the server of before the links does with a header: the taps of Felt, each of eleven numbers, all or none. It knows no Felt-Links.
function olderServerCounts(headers) {
  const number = "(?:0|[1-9]\\d*)", tap = `(?:${number}\\.){10}${number}`;
  return new RegExp(`^${tap}(?:,${tap}){0,3}$`).test(headers.Felt ?? "") ? headers.Felt.split(",").length : 0;
}

async function noReportIsLostWithAnOlderServer() {
  const page = await open();
  let drawn = 0;
  for (let input = 2; input < 8; input++) {
    finger(page, page.clock.now + 50, 2, page.clock.now + 90, 3);
    await page.tap(`_go./p/a${input}`, input);
    page.drawn(input);
    drawn++;
  }
  await page.nextLook();
  page.hide(true);
  await page.flush();
  const told = page.asked.filter(({ headers }) => headers.Felt || headers["Felt-Links"]);
  assert.equal(told.reduce((sum, { headers }) => sum + olderServerCounts(headers), 0), drawn, "the older server counts every tap");
  assert.ok(told.every(({ felt, links: own }) => own.split(",").length === felt.split(",").length && /^(?:\d+\.){5}\d+(?:,(?:\d+\.){5}\d+)*$/.test(own)), "six numbers for each tap");
  assert.equal(olderServerCounts({ Felt: `${told[0].felt}.1.2.3.4.5.6` }), 0, "numbers behind those of Felt would have cost the report");
}

async function aReceiptThatFailsIsNotHeard() {
  for (const answer of [() => Promise.reject(new Error("dead")), () => new Promise(() => {}), async () => okResponse(500, "")]) {
    const page = await open();
    await page.tap("_go./nights", 5);
    page.drawn(5);
    const notice = () => `${page.elements.get("notice").className} ${page.elements.get("notice-text").textContent}`;
    const before = notice();
    page.server.waits = { promise: answer() };
    page.server.waits.promise.catch?.(() => {});
    page.hide(true);
    await page.flush();
    page.server.waits = null;
    page.hide(false);
    await page.flush();
    assert.equal(notice(), before);
    assert.equal(page.asked.filter(({ target }) => target === "/receipt").length, 1, "no second try");
  }
}

// Measuring never costs a tap: whatever breaks in it, every request, line and word of the page is as without it.
async function anErrorInTheMeasuringCostsNothing() {
  const steps = ["heard", "begin", "turns", "sent", "answered", "numbers", "broke", "ended", "drawn", "hide", "told"];
  const walk = async (laterSource) => {
    const page = await open({ laterSource });
    finger(page, 1100, 1, 1150, 1);
    await page.tap("_go./nights", 2);
    page.drawn(2);
    await page.tap("_press", 3);
    page.drawn(3);
    page.server.status = 503;
    await page.tap("_go./knowhow", 4);
    page.hide(true);
    page.hide(false);
    await page.flush();
    return JSON.stringify([page.asked.filter(({ target }) => target !== "/receipt").map(({ target, method }) => [method, target.replace(/&was=\w+/, "")]), page.answers(), page.elements.get("notice-text").textContent]);
  };
  const whole = await walk(LATER_SOURCE);
  const call = "return taps?.[step](...given);";
  assert.ok(LATER_SOURCE.includes(call));
  for (const step of steps) assert.equal(await walk(LATER_SOURCE.replace(call, `if (step === "${step}") throw new Error("planted"); ${call}`)), whole, step);
}

const checks = [
  aGoTellsItsTimesWithTheNextLook,
  aPressTellsBothItsRequests,
  aLookThatCameTooEarlyIsNotToldAsTheAnswer,
  nextFirstAndBackHaveTheirKinds,
  theAnswerIsSaidInTheStreamOfTheLook,
  aFailedTapIsTold,
  aTapLeftForAnotherIsTold,
  aTapLeftAfterItsAnswerHasItsNumber,
  theSameTapAgainGoesOnCounting,
  aPressLeftForAPageThatIsStillHeldHasItsTime,
  aPressAnsweredDuringALookOfThePageEnds,
  aTapWhoseLookThePageDropsIsLeftAtOnce,
  aTapWithoutARequestIsNotHeldForLong,
  aServerThatStopsNumberingIsToldNothing,
  aLookThatNoFingerCausedIsNoTap,
  anOpenTabStillTakesAKeptScreen,
  aSlowOldAnswerReplacesNothing,
  aTryStaysInTheAddress,
  aHiddenPageTellsOnce,
  aHiddenPageTellsAllThatWait,
  aNumberThatIsNoneIsNotTold,
  aPageThatIsStillHeldIsDrawnWithoutARequest,
  whatATapMetStandsBesideTheCountOfTheLeftOut,
  eightWaitTheRestIsCountedAndFourGoAtOnce,
  withoutNumbersOrWithAnOlderJuiNothingIsTold,
  anOlderServerIsAskedAgainForTheSameTap,
  onlyALookAndAReceiptCarryTimes,
  aTapFromBeforeTheFirstNumberIsNotTold,
  aTapTellsWhereItWaited,
  aTapHasTheTimesOfItsOwnFinger,
  aTapWithoutAFingerOrWithAnOlderJuiSaysSo,
  noReportIsLostWithAnOlderServer,
  aSecondFingerIsNoRestAndTakesNoLift,
  scriptsOfTwoVersionsLoseNoReport,
  linksGoOnlyWithTheirOwnReport,
  aReceiptThatFailsIsNotHeard,
  anErrorInTheMeasuringCostsNothing,
];

for (const check of checks) await check();
console.log(`club_js_felt_test: all ${checks.length} checks passed`);
