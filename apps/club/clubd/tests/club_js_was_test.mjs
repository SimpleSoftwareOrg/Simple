import assert from "node:assert/strict";

import { deferred, makeHarness, makePressAction, okResponse, lookResponse } from "./club_js_press_test.mjs";

const ME = "aaaaaaaaaaaaaaaa";
const OTHER = "bbbbbbbbbbbbbbbb";
const ASKING = "Not known yet. Asking again.";
const UNSURE = "Not known whether it was done. Look at the page.";
const UNSURE_HERE = "Not known whether it was done. If the button is still here, press it again.";
const NO_NOTE = "Not sent: this browser cannot note it. Nothing was changed.";
const RAW = "0123456789abcdef-1";
const NUMBER = "0123456789abcdef0000000000000001";
const DONE = { outcome: "done", words: "Done.", address: "/knowhow/7", title: "Closing" };

function makeStorage(blocked = false) {
  const data = new Map();
  return {
    data,
    get length() { return data.size; },
    key(index) { return [...data.keys()][index]; },
    getItem(key) { return data.get(key) ?? null; },
    setItem(key, value) {
      if (blocked) throw new Error("blocked");
      data.set(key, String(value));
    },
    removeItem(key) { data.delete(key); },
  };
}

function makeServer() {
  return {
    me: ME,
    ends: new Map(),
    older: false,
    lookStatus: 200,
    looks: [],
    presses: [],
    press: async () => okResponse(200, '{"outcome":"done","words":"Done."}'),
  };
}

function asked(target) {
  return new URLSearchParams(target.slice(target.indexOf("?"))).get("was")?.split(".") ?? [];
}

async function serve(server, target, init) {
  if (target === "/press") {
    server.presses.push(JSON.parse(init.body));
    return server.press();
  }
  server.looks.push(target);
  if (server.older && target.includes("&was=")) return okResponse(400, "");
  if (server.lookStatus !== 200) return okResponse(server.lookStatus, "");
  const at = new URLSearchParams(target.slice(target.indexOf("?"))).get("at");
  const was = asked(target).filter((number) => server.ends.has(number)).map((number) => ({ number, ...server.ends.get(number) }));
  return lookResponse(at, "p1", "1111111111111111", "12:00", { me: server.me, ...(was.length ? { was } : {}) });
}

async function open(server, storage, clock = { now: 1000000 }) {
  const fetch = async (target, init) => serve(server, String(target), init);
  const harness = makeHarness(undefined, { localStorage: storage, Date: { now: () => clock.now }, fetch, OffscreenCanvas: Canvas });
  await harness.flush();
  harness.server = server;
  harness.clock = clock;
  harness.words = () => harness.elements.get("notice-text").textContent.replace(/^Loading$/, "");
  harness.label = () => harness.elements.get("notice-link").textContent;
  harness.later = async (millis) => {
    clock.now += millis;
    harness.timers.filter((timer) => timer.callback.name === "ask").at(-1)?.callback();
    await harness.flush();
  };
  harness.press = async (raw = RAW) => {
    harness.sendAction(makePressAction(raw));
    await harness.flush();
  };
  return harness;
}

async function drawn(page) {
  page.elements.get("stage").querySelector = (words) => (words === "[data-id]" ? {} : null);
  page.send({ type: "a11y" });
  await page.flush();
}

function note(storage, number, extra = {}) {
  storage.setItem(`was.${number}`, JSON.stringify({ t: 1000000, m: ME, p: "/posts", ...extra }));
}

class Canvas {
  getContext() { return { drawImage() {}, getImageData: () => ({ data: [16, 17, 19, 255] }) }; }
}

const numbered = (index) => String(index).padStart(32, "0");

async function leftWhileUnderWay() {
  const server = makeServer();
  const storage = makeStorage();
  const page = await open(server, storage);
  const gate = deferred();
  server.press = () => gate.promise;
  await page.press();
  assert.equal(JSON.parse(storage.getItem(`was.${NUMBER}`)).m, ME);
  assert.equal(server.presses[0].who, ME);
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush();
  server.ends.set(NUMBER, DONE);
  gate.resolve(okResponse(200, '{"outcome":"done","words":"Done."}'));
  await page.flush();
  assert.equal(page.words(), "Closing: Done.");
  assert.equal(page.label(), "Open");
  page.clickNotice();
  await page.flush();
  assert.equal(storage.data.size, 0);
  assert.equal(page.words(), "");
}

async function reloadedBeforeTheAnswer() {
  const server = makeServer();
  const storage = makeStorage();
  const first = await open(server, storage);
  server.press = () => deferred().promise;
  await first.press();
  server.ends.set(NUMBER, { outcome: "refused", words: "Not marked as read.", address: "/knowhow/7", title: "Closing" });
  const page = await open(server, storage);
  assert.ok(server.looks.at(-1).includes(`&was=${NUMBER}`));
  assert.equal(page.words(), "Closing: Not marked as read.");
  assert.equal(page.label(), "Open");
  assert.equal(storage.data.size, 1);
  page.clickNotice();
  assert.equal(storage.data.size, 0);
}

async function hiddenWhileTheAnswerComes() {
  const server = makeServer();
  const storage = makeStorage();
  const page = await open(server, storage);
  const gate = deferred();
  server.press = () => gate.promise;
  await page.press();
  page.hide(true);
  server.ends.set(NUMBER, DONE);
  gate.resolve(okResponse(200, '{"outcome":"done","words":"Done."}'));
  await page.flush();
  assert.equal(storage.data.size, 1);
  page.hide(false);
  await page.flush();
  assert.equal(storage.data.size, 0);
  assert.equal(page.words(), "");
}

async function doneAndSeenOnTheSamePage() {
  const server = makeServer();
  const storage = makeStorage();
  const page = await open(server, storage);
  server.ends.set(NUMBER, DONE);
  await page.press();
  assert.equal(storage.data.size, 0);
  assert.equal(page.words(), "");
}

async function theLookAfterDoneFails() {
  const server = makeServer();
  const storage = makeStorage();
  const page = await open(server, storage);
  server.lookStatus = 500;
  await page.press();
  assert.equal(JSON.parse(storage.getItem(`was.${NUMBER}`)).o, "done");
  assert.match(page.words(), /^Connecting again/);
  server.lookStatus = 200;
  page.clickNotice();
  await page.flush();
  assert.equal(storage.data.size, 0);
  assert.equal(page.words(), "");
}

async function twoNotesStandOneAfterTheOther() {
  const server = makeServer();
  const storage = makeStorage();
  note(storage, numbered(1), { t: 999000 });
  note(storage, numbered(2));
  server.ends.set(numbered(1), { outcome: "refused", words: "First." });
  server.ends.set(numbered(2), { outcome: "refused", words: "Second." });
  const page = await open(server, storage);
  assert.equal(page.words(), "First. (1 of 2)");
  page.clickNotice();
  assert.equal(page.words(), "Second.");
  page.clickNotice();
  assert.equal(page.words(), "");
}

async function answeredAfterFiveSecondsAndBeforeSixty() {
  const server = makeServer();
  const storage = makeStorage();
  const page = await open(server, storage);
  server.press = async () => okResponse(0, "");
  await page.press();
  assert.equal(page.words(), ASKING);
  server.ends.set(NUMBER, { outcome: "unknown", words: "x" });
  const before = server.looks.length;
  await page.later(5000);
  assert.equal(server.looks.length, before + 1);
  assert.ok(!server.looks.at(-1).includes("&trouble="));
  assert.equal(page.words(), ASKING);
  server.ends.set(NUMBER, DONE);
  await page.later(10000);
  assert.equal(page.words(), "Closing: Done.");
  assert.equal(page.label(), "Open");
}

async function theClockChoosesTheWordsOnly() {
  const server = makeServer();
  const storage = makeStorage();
  const page = await open(server, storage);
  server.press = async () => okResponse(500, "");
  await page.press();
  server.lookStatus = 503;
  await page.later(125000);
  assert.equal(page.words(), UNSURE_HERE);
  server.lookStatus = 200;
  server.ends.set(NUMBER, DONE);
  page.hide(true);
  page.hide(false);
  await page.flush();
  assert.equal(page.words(), "Closing: Done.");
}

async function anUnknownAfterTwoMinutesIsFinal() {
  const server = makeServer();
  const storage = makeStorage();
  note(storage, NUMBER);
  server.ends.set(NUMBER, { outcome: "unknown", words: "x" });
  const clock = { now: 1000000 + 121000 };
  const page = await open(server, storage, clock);
  assert.equal(page.words(), UNSURE);
  assert.equal(JSON.parse(storage.getItem(`was.${NUMBER}`)).o, "unknown");
  server.ends.set(NUMBER, { outcome: "open", words: "x" });
  await page.later(1);
  assert.equal(page.words(), UNSURE);
}

async function aWaitingPressIsNotUnknownByAge() {
  const server = makeServer();
  const storage = makeStorage();
  note(storage, NUMBER, { t: 0 });
  server.ends.set(NUMBER, { outcome: "waits", words: "On its way." });
  const page = await open(server, storage);
  assert.equal(page.words(), "On its way.");
  assert.equal(JSON.parse(storage.getItem(`was.${NUMBER}`)).o, "waits");
}

async function anOpenPressIsNotUnknownByAge() {
  const server = makeServer();
  const storage = makeStorage();
  note(storage, NUMBER);
  server.ends.set(NUMBER, { outcome: "open", words: "Still at work." });
  const clock = { now: 1000000 + 121000 };
  const page = await open(server, storage, clock);
  assert.equal(page.words(), "Still at work.");
  server.ends.set(NUMBER, { outcome: "refused", words: "Not marked." });
  page.hide(true);
  page.hide(false);
  await page.flush();
  assert.equal(page.words(), "Not marked.");
}

async function theFirstWordsGoWhenTheEndIsKnown() {
  const server = makeServer();
  server.press = async () => okResponse(200, '{"outcome":"unknown","words":"Not known. Load the page again."}');
  const page = await open(server, makeStorage());
  await page.press();
  assert.equal(page.words(), ASKING);
  server.press = async () => ({ ...okResponse(503, '{"outcome":"busy","words":"One moment."}'), headers: { get: (name) => (String(name).toLowerCase() === "retry-after" ? "5" : "application/json") } });
  await page.press("0123456789abcdef-2");
  assert.equal(page.words(), "One moment.");
  for (const number of server.presses.map((sent) => sent.number)) server.ends.set(number, { outcome: "refused", words: "Not marked." });
  await page.later(5000);
  assert.match(page.words(), /^Not marked\./);
}

async function anOlderServerEndsTheAsking() {
  const server = makeServer();
  server.older = true;
  server.me = undefined;
  server.press = async () => okResponse(0, "");
  const clock = { now: 1000000 };
  const page = await open(server, makeStorage(), clock);
  await page.press();
  assert.equal(page.words(), ASKING);
  await page.later(5000);
  assert.equal(page.words(), ASKING);
  await page.later(125000);
  assert.equal(page.words(), UNSURE_HERE);
}

async function aPageWithoutAMarkKeepsItsNote() {
  const server = makeServer();
  const page = await open(server, makeStorage());
  const before = surfaces(page);
  server.me = undefined;
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush();
  assert.equal(page.events.filter((event) => event === "reload").length, 1);
  assert.equal(surfaces(page), before);
  await page.press();
  assert.equal(server.presses.length, 0);
}

const surfaces = (page) => page.parsedLines().filter((line) => line.createSurface).length;

async function theMarkBelongsToThePageThatIsDrawn() {
  const server = makeServer();
  const page = await open(server, makeStorage());
  server.press = async () => okResponse(500, "");
  await page.press();
  server.me = OTHER;
  server.lookStatus = 500;
  await page.later(5000);
  await page.press("0123456789abcdef-2");
  assert.deepEqual(server.presses.map((sent) => sent.who), [ME, ME]);
  server.lookStatus = 200;
  const before = surfaces(page);
  page.hide(true);
  page.hide(false);
  await page.flush();
  assert.equal(page.events.filter((event) => event === "reload").length, 1);
  assert.equal(surfaces(page), before);
  await page.press("0123456789abcdef-3");
  assert.equal(server.presses.length, 2);
}

async function whatWasNotDoneStaysUntilPressed() {
  for (const [status, body, words] of [[200, '{"outcome":"not_done","words":"This page is old."}', "This page is old."], [403, "", "This button does not work now. Look at the page."]]) {
    const server = makeServer();
    const storage = makeStorage();
    const page = await open(server, storage);
    const gate = deferred();
    server.press = () => gate.promise;
    server.ends.set(NUMBER, { outcome: "unknown", words: "x" });
    await page.press();
    page.hide(true);
    gate.resolve(okResponse(status, body));
    await page.flush();
    page.clock.now += 130000;
    page.hide(false);
    await page.flush();
    page.sendAction({ name: "_go./nights", context: {} });
    await page.flush();
    assert.equal(page.words(), `Article: ${words}`);
    assert.equal(page.label(), "Open");
    page.clickNotice();
    assert.equal(storage.data.size, 0);
  }
}

async function nothingIsCalledUnknownBeforeItIsAsked() {
  for (const away of [20000, 300000]) {
    const server = makeServer();
    const storage = makeStorage();
    const page = await open(server, storage);
    server.press = () => deferred().promise;
    await page.press();
    page.clock.now += 300000 - away;
    page.hide(true);
    page.clock.now += away;
    server.ends.set(NUMBER, { outcome: "refused", words: "Not marked." });
    page.hide(false);
    assert.equal(page.words(), "");
    await page.flush();
    assert.equal(page.words(), "Not marked.");
  }
}

async function aNinthNoteIsNotCalledUnknown() {
  const server = makeServer();
  const storage = makeStorage();
  for (let index = 1; index <= 9; index++) note(storage, numbered(index), { t: 990000 + index });
  server.lookStatus = 500;
  const page = await open(server, storage, { now: 2000000 });
  assert.equal(page.elements.get("notice-text").textContent.startsWith("Connecting again"), true);
  server.lookStatus = 200;
  page.clickNotice();
  await page.flush();
  assert.equal(page.words(), `${UNSURE} (1 of 8)`);
}

async function anOldPageEndsNoNote() {
  const server = makeServer();
  const storage = makeStorage();
  const page = await open(server, storage);
  const gate = deferred();
  server.press = () => gate.promise;
  await page.press();
  page.holdFeed(true);
  server.ends.set(NUMBER, { outcome: "open", words: "x" });
  page.sendAction({ name: "_again" });
  await page.flush();
  server.lookStatus = 500;
  gate.resolve(okResponse(200, '{"outcome":"done","words":"Done."}'));
  await page.flush();
  page.holdFeed(false);
  await page.flush();
  assert.equal(JSON.parse(storage.getItem(`was.${NUMBER}`)).o, "done");
}

async function aClockSetBackCountsFromNow() {
  const storage = makeStorage();
  note(storage, NUMBER, { t: 90000000 });
  await open(makeServer(), storage, { now: 90000000 - 86400000 });
  assert.equal(JSON.parse(storage.getItem(`was.${NUMBER}`)).t, 90000000 - 86400000);
}

async function aSecondPressIsToldToWait() {
  const server = makeServer();
  const storage = makeStorage();
  const page = await open(server, storage);
  const first = deferred();
  const second = deferred();
  let call = 0;
  server.press = () => (++call === 1 ? first : second).promise;
  await page.press();
  await page.press("0123456789abcdef-2");
  assert.equal(server.presses.length, 1);
  assert.equal(page.words(), "");
  assert.equal(storage.data.size, 2);
  assert.deepEqual(page.parsedLines().filter((line) => line.juiAnswered), []);
  first.resolve(okResponse(200, '{"outcome":"done","words":"Done."}'));
  await page.flush();
  assert.equal(server.presses.length, 2);
  second.resolve(okResponse(200, '{"outcome":"done","words":"Done."}'));
  await page.flush();
  assert.deepEqual(page.parsedLines().filter((line) => line.juiAnswered).map((line) => line.juiAnswered.press), [
    "0123456789abcdef-1",
    "0123456789abcdef-2",
  ]);
}

async function thePhoneLayInThePocket() {
  const server = makeServer();
  const storage = makeStorage();
  note(storage, NUMBER, { p: "/knowhow/7" });
  const page = await open(server, storage);
  page.hide(true);
  const before = server.looks.length;
  await page.later(600000);
  assert.equal(server.looks.length, before);
  server.ends.set(NUMBER, DONE);
  page.hide(false);
  await page.flush();
  assert.equal(page.words(), "Closing: Done.");
}

async function anOlderServerIsAskedWithoutIt() {
  const server = makeServer();
  server.older = true;
  const storage = makeStorage();
  note(storage, NUMBER);
  note(storage, "damaged");
  storage.setItem(`was.${numbered(5)}`, "{not json");
  const page = await open(server, storage);
  assert.equal(server.looks.length, 2);
  assert.ok(server.looks[0].includes(`&was=${NUMBER}`));
  assert.ok(!server.looks[1].includes("&was="));
  assert.deepEqual([...storage.data.keys()], [`was.${NUMBER}`]);
  assert.ok(page.parsedLines().some((line) => line.createSurface));
}

async function theNinthNoteWaits() {
  const server = makeServer();
  const storage = makeStorage();
  for (let index = 1; index <= 9; index++) note(storage, numbered(index), { t: 990000 + index });
  await open(server, storage);
  assert.equal(asked(server.looks[0]).length, 8);
}

async function anotherPersonSignedIn() {
  const server = makeServer();
  server.me = OTHER;
  const storage = makeStorage();
  note(storage, NUMBER, { o: "refused", w: "Theirs." });
  note(storage, numbered(2), { t: -3000000000 });
  const page = await open(server, storage);
  assert.equal(page.words(), "");
  assert.equal(storage.data.size, 0);
}

async function theLookOnlyLoginAsksNothing() {
  const server = makeServer();
  server.me = "";
  const storage = makeStorage();
  note(storage, NUMBER, { o: "refused", w: "Theirs." });
  const page = await open(server, storage);
  page.sendAction({ name: "_again" });
  await page.flush();
  assert.ok(!server.looks.at(-1).includes("&was="));
  assert.equal(page.words(), "");
}

async function aBrowserThatCannotNote() {
  const server = makeServer();
  const page = await open(server, makeStorage(true));
  page.sendAction({ name: "_press", context: { tap: "posting.approve", thing: "7", seen: "1" } });
  await page.flush();
  assert.equal(server.presses.length, 0);
  assert.equal(page.words(), NO_NOTE);
  page.server.ends.set(NUMBER, DONE);
  await page.press();
  assert.equal(server.presses.length, 1);
  assert.equal(server.presses[0].tap, "knowhow.read");
}

async function aPressThatNeverArrivedIsToldAtOnce() {
  const server = makeServer();
  const storage = makeStorage();
  const first = await open(server, storage);
  server.press = () => deferred().promise;
  await first.press();
  assert.equal(JSON.parse(storage.getItem(`was.${NUMBER}`)).n, "Article");
  note(storage, NUMBER, { p: "/knowhow/9?after=list.3", n: "Closing the bar" });
  server.ends.set(NUMBER, { outcome: "unknown", words: "x" });
  const page = await open(server, storage);
  assert.equal(page.words(), `Closing the bar: ${ASKING}`);
  assert.equal(page.label(), "OK");
  page.clickNotice();
  assert.equal(page.words(), "");
  assert.equal(storage.data.size, 1);
  await page.later(5000);
  assert.equal(page.words(), "");
  await page.later(125000);
  assert.equal(page.words(), `Closing the bar: ${UNSURE}`);
  assert.equal(page.label(), "Open");
  page.clickNotice();
  await page.flush();
  assert.ok(server.looks.at(-1).startsWith("/look?at=/knowhow/9&"));
  assert.equal(storage.data.size, 0);
}

async function whatIsKnownIsNotCalledUnknown() {
  const server = makeServer();
  const storage = makeStorage();
  const page = await open(server, storage);
  server.press = () => deferred().promise;
  server.ends.set(NUMBER, { outcome: "unknown", words: "x" });
  await page.press();
  page.sendAction({ name: "_again" });
  await page.flush();
  assert.equal(page.words(), "");
  server.ends.set(NUMBER, { outcome: "open", words: "Still at work." });
  const other = await open(server, storage);
  assert.equal(other.words(), "Still at work.");
  server.ends.set(NUMBER, { outcome: "refused", words: "Not marked." });
  await other.later(5000);
  assert.equal(other.words(), "Not marked.");
}

async function aNoteWithoutAnAddressIsDropped() {
  const storage = makeStorage();
  note(storage, NUMBER, { p: undefined });
  const page = await open(makeServer(), storage);
  assert.equal(page.words(), "");
  assert.equal(storage.data.size, 0);
}

async function theNameIsKeptOnlyWhenTheButtonSaysSo() {
  for (const [context, held, told] of [
    [{ named: true }, "Article", "Article: "],
    [{ kind: "The case you had open" }, "The case you had open", "The case you had open: "],
    [{}, "", "The page you had open: "],
    [{ named: "true" }, "", "The page you had open: "],
    [{ kind: "K".repeat(100) }, "K".repeat(80), `${"K".repeat(80)}: `],
  ]) {
    const server = makeServer();
    const storage = makeStorage();
    const page = await open(server, storage);
    server.press = async () => okResponse(0, "");
    page.sendAction({ name: "_press", context: { tap: "knowhow.read", thing: "7", seen: "1", ...context } });
    await page.flush();
    const [key] = storage.data.keys();
    assert.equal(JSON.parse(storage.getItem(key)).n, held);
    assert.equal(storage.getItem(key).includes("Article"), context.named === true);
    page.sendAction({ name: "_go./nights", context: {} });
    await page.flush();
    assert.equal(page.words(), told + ASKING);
  }
}

async function anEndedSignInTakesTheNamesAndLeavesTheNotes() {
  const server = makeServer();
  const storage = makeStorage();
  note(storage, NUMBER, { n: "Closing the bar", p: "/knowhow/9" });
  const page = await open(server, storage);
  assert.equal(page.words(), `Closing the bar: ${ASKING}`);
  server.lookStatus = 401;
  page.sendAction({ name: "_again" });
  await page.flush();
  assert.equal(page.words(), "Your sign-in is over.");
  assert.deepEqual(JSON.parse(storage.getItem(`was.${NUMBER}`)), { t: 1000000, m: ME, p: "/knowhow/9", n: "" });
}

async function aNoteIsKeptForSevenDays() {
  for (const [age, kept] of [[604799000, 1], [604801000, 0]]) {
    const storage = makeStorage();
    note(storage, NUMBER);
    await open(makeServer(), storage, { now: 1000000 + age });
    assert.equal(storage.data.size, kept);
  }
}

async function anUnsureHarmlessPressSaysWhatToDoHere() {
  for (const [extra, words, label] of [
    [{ p: "/posts", s: "7" }, UNSURE_HERE, "OK"], [{ p: "/posts" }, UNSURE, "OK"], [{ p: "/posts", s: "" }, UNSURE, "OK"],
    [{ p: "/knowhow/7", s: "7", n: "Closing the bar" }, `Closing the bar: ${UNSURE}`, "Open"],
    [{ p: "/posts", s: "7", o: "refused", w: "Not marked." }, "Not marked.", "OK"], [{ p: "/posts", s: "7", o: "refused", w: undefined }, UNSURE, "OK"],
  ]) {
    const storage = makeStorage();
    note(storage, NUMBER, { o: "unknown", w: UNSURE, ...extra });
    const page = await open(makeServer(), storage);
    assert.equal(page.words(), words);
    assert.equal(page.label(), label);
    assert.equal(page.elements.get("notice-ok").hidden, label !== "Open");
    await drawn(page);
    assert.equal(page.elements.get("notice").className, words === UNSURE_HERE ? "band under" : "band over");
  }
}

async function okBesideOpenStaysOnThePage() {
  const storage = makeStorage();
  note(storage, NUMBER, { p: "/knowhow/7", o: "refused", w: "Not marked." });
  const page = await open(makeServer(), storage);
  await drawn(page);
  const looks = page.server.looks.length;
  assert.equal(page.label(), "Open");
  page.clickOk();
  await page.flush();
  assert.equal(page.words(), "");
  assert.equal(page.elements.get("notice").className, "gone");
  assert.equal(page.server.looks.length, looks);
  assert.equal(storage.data.size, 0);
}

async function onALaterPartADonePressIsShownInPlace() {
  const server = makeServer();
  const storage = makeStorage();
  const page = await open(server, storage);
  page.sendAction({ name: "_next", context: { source: "list", after: 3 } });
  await page.flush();
  assert.ok(server.looks.at(-1).startsWith("/look?at=/posts?after=list.3&"));
  server.press = () => Promise.reject(new TypeError("gone"));
  server.ends.set(NUMBER, { ...DONE, address: "/posts" });
  await page.press();
  await page.later(5000);
  assert.equal(page.words(), "Closing: Done.");
  assert.equal(page.label(), "Show");
  page.clickNotice();
  await page.flush();
  assert.ok(server.looks.at(-1).startsWith("/look?at=/posts?after=list.3&"));
}

async function aSecondPressThatWorkedEndsTheFirst() {
  for (const [first, left] of [
    [{ s: "7" }, 0], [{ s: "7", o: "unknown", w: UNSURE }, 0], [{ s: "8" }, 1], [{ s: "" }, 1], [{}, 1], [{ s: "7", o: "refused", w: "Not marked." }, 1],
  ]) {
    const server = makeServer();
    const storage = makeStorage();
    note(storage, numbered(5), { p: "/posts", ...first });
    const page = await open(server, storage);
    server.ends.set(NUMBER, DONE);
    await page.press();
    assert.equal(storage.data.size, left);
    assert.equal(storage.data.has(`was.${numbered(5)}`), left === 1);
  }
}

async function aPressThatCountsTwiceEndsNoOther() {
  const server = makeServer();
  const storage = makeStorage();
  note(storage, numbered(5), { s: "" });
  const page = await open(server, storage);
  server.ends.set(NUMBER, DONE);
  const action = makePressAction(RAW);
  action.context.tap = "posting.approve";
  page.sendAction(action);
  await page.flush();
  assert.equal(server.presses[0].tap, "posting.approve");
  assert.equal(storage.data.has(`was.${numbered(5)}`), true);
  assert.equal(page.words(), ASKING);
}

async function onlyWhatPassesByItselfStandsUnderTheMenu() {
  const server = makeServer();
  const storage = makeStorage();
  const page = await open(server, storage);
  await drawn(page);
  const place = () => page.elements.get("notice").className;
  server.lookStatus = 500;
  page.sendAction({ name: "_again" });
  await page.flush();
  assert.equal(place(), "band under");
  server.lookStatus = 401;
  page.clickNotice();
  await page.flush();
  assert.equal(place(), "band over");
  server.lookStatus = 200;
  page.sendAction({ name: "_again" });
  await page.flush();
  page.sendAction({ name: "_again" });
  page.timers.filter((timer) => timer.delay === 10000).at(-1).callback();
  assert.equal(page.words(), "Still reading");
  assert.equal(place(), "band under");
}

export async function runAll() {
  await leftWhileUnderWay();
  await reloadedBeforeTheAnswer();
  await hiddenWhileTheAnswerComes();
  await doneAndSeenOnTheSamePage();
  await theLookAfterDoneFails();
  await twoNotesStandOneAfterTheOther();
  await answeredAfterFiveSecondsAndBeforeSixty();
  await theClockChoosesTheWordsOnly();
  await anUnknownAfterTwoMinutesIsFinal();
  await aWaitingPressIsNotUnknownByAge();
  await anOpenPressIsNotUnknownByAge();
  await theFirstWordsGoWhenTheEndIsKnown();
  await anOlderServerEndsTheAsking();
  await aPageWithoutAMarkKeepsItsNote();
  await theMarkBelongsToThePageThatIsDrawn();
  await whatWasNotDoneStaysUntilPressed();
  await nothingIsCalledUnknownBeforeItIsAsked();
  await aNinthNoteIsNotCalledUnknown();
  await anOldPageEndsNoNote();
  await aClockSetBackCountsFromNow();
  await aSecondPressIsToldToWait();
  await thePhoneLayInThePocket();
  await anOlderServerIsAskedWithoutIt();
  await theNinthNoteWaits();
  await anotherPersonSignedIn();
  await theLookOnlyLoginAsksNothing();
  await aBrowserThatCannotNote();
  await aPressThatNeverArrivedIsToldAtOnce();
  await whatIsKnownIsNotCalledUnknown();
  await aNoteWithoutAnAddressIsDropped();
  await theNameIsKeptOnlyWhenTheButtonSaysSo();
  await anEndedSignInTakesTheNamesAndLeavesTheNotes();
  await aNoteIsKeptForSevenDays();
  await anUnsureHarmlessPressSaysWhatToDoHere();
  await okBesideOpenStaysOnThePage();
  await onALaterPartADonePressIsShownInPlace();
  await aSecondPressThatWorkedEndsTheFirst();
  await aPressThatCountsTwiceEndsNoOther();
  await onlyWhatPassesByItselfStandsUnderTheMenu();
}

if (import.meta.url === `file://${process.argv[1]}`) {
  await runAll();
  console.log("club_js_was_test: all 39 checks passed");
}
