import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";

import { deferred, lookResponse, makeHarness, okResponse } from "./club_js_press_test.mjs";
import "./club_js_form_test.mjs";
import "./club_js_felt_test.mjs";
import "./club_js_try_test.mjs";

const source = fs.readFileSync(path.resolve(process.cwd(), "apps/club/clubd/page/emoji.js"), "utf8");
const FROM_TEST = "const { performance, OffscreenCanvas, requestIdleCallback, setTimeout, addEventListener } = globalThis.emojiDevice;\n";
let loaded = 0;

function makeCanvas(device) {
  return class FakeCanvas {
    getContext() {
      let sign = "";
      return {
        drawImage() {},
        clearRect() {},
        fillText(text) { sign = text; },
        measureText(text) { return { width: text === device.wide ? 40 : 20 }; },
        getImageData(left, top, wide, high) {
          const red = sign !== "A" && device.colour ? 255 : 0;
          return { data: Uint8ClampedArray.from({ length: wide * high * 4 }, (_, index) => [red, 0, 0, 255][index % 4]) };
        },
      };
    }
  };
}

async function load(device) {
  globalThis.emojiDevice = {
    performance: { now: () => device.now },
    OffscreenCanvas: makeCanvas(device),
    requestIdleCallback: device.idle ? (callback) => queueMicrotask(callback) : undefined,
    setTimeout: (callback) => queueMicrotask(callback),
    addEventListener() {},
  };
  return import(`data:text/javascript,${encodeURIComponent(`${FROM_TEST}${source}\n//${++loaded}`)}`);
}

function makeDevice(extra = {}) {
  return { colour: true, idle: true, now: 0, wide: "", signs: 200, type: "text/javascript", refuses: false, looks: [], files: 0, signsAsked: 0, ...extra };
}

function answerOf(device, target) {
  if (target === "/ui/000000000000/js/signs.js") {
    device.signsAsked++;
    return { ...okResponse(device.signs, "signs"), headers: { get: () => device.type } };
  }
  device.looks.push(target);
  if (device.refuses && target.includes("&emoji=1")) return okResponse(400, "");
  return lookResponse("/posts", "p1", "1111111111111111", "12:00");
}

async function open(device, loadEmoji) {
  const page = makeHarness(undefined, {
    OffscreenCanvas: makeCanvas(device),
    fetch: async (target) => answerOf(device, String(target)),
    loadEmoji: () => {
      device.files++;
      return loadEmoji();
    },
  });
  await page.flush();
  page.draw = async () => {
    page.elements.get("stage").querySelector = (words) => (words === "[data-id]" ? {} : null);
    page.send({ type: "a11y" });
    await page.flush();
  };
  page.again = async () => {
    page.sendAction({ name: "_again", context: {} });
    await page.flush();
    return device.looks.at(-1).includes("&emoji=1");
  };
  page.calm = () => {
    assert.equal(page.elements.get("notice").className, "gone");
    assert.equal(page.elements.get("notice-text").textContent, "");
    assert.equal(page.elements.get("stage").inert, false);
  };
  return page;
}

async function theClaimComesAfterTheFirstPicture(idle) {
  const device = makeDevice({ idle });
  const page = await open(device, () => load(device));
  assert.equal(await page.again(), false);
  assert.equal(device.files, 0);
  await page.draw();
  assert.equal(device.files, 1);
  assert.equal(await page.again(), true);
  assert.equal(await page.again(), true);
  assert.equal(device.files, 1);
  assert.equal(device.signsAsked, 1);
  page.calm();
}

async function theFileComesLate() {
  const device = makeDevice();
  const gate = deferred();
  const page = await open(device, () => gate.promise);
  await page.draw();
  const before = device.looks.length;
  assert.equal(await page.again(), false);
  page.sendAction({ name: "_go./nights", context: {} });
  await page.flush();
  assert.ok(device.looks.at(-1).startsWith("/look?at=/nights&"));
  assert.equal(await page.again(), false);
  assert.equal(device.looks.length, before + 3);
  page.calm();
  gate.resolve(await load(device));
  await page.flush();
  assert.equal(device.signsAsked, 1);
  assert.equal(await page.again(), true);
  page.calm();
}

async function theFileNeverComes(loadEmoji, asked) {
  const device = makeDevice();
  const page = await open(device, loadEmoji);
  await page.draw();
  for (let round = 0; round < 6; round++) {
    assert.equal(await page.again(), false);
    page.calm();
  }
  assert.equal(device.files, asked);
  assert.equal(device.signsAsked, 0);
  assert.equal(device.looks.length, 7);
}

async function theFileComesAtTheSecondTry() {
  const device = makeDevice();
  const page = await open(device, () => (device.files === 1 ? Promise.reject(new Error("lost")) : load(device)));
  await page.draw();
  assert.equal(await page.again(), false);
  assert.equal(await page.again(), true);
  page.calm();
}

async function withoutTheSignsNothingIsClaimed(extra) {
  const device = makeDevice(extra);
  const emoji = await load(device);
  const page = await open(device, async () => emoji);
  await page.draw();
  assert.equal(await page.again(), false);
  assert.equal(device.signsAsked, 1);
  for (let round = 0; round < 6; round++) {
    device.now += 60000;
    assert.equal(await page.again(), false);
  }
  assert.equal(device.signsAsked, 3);
  page.calm();
}

async function aDeviceWithoutColoursClaimsNothing(extra) {
  const device = makeDevice(extra);
  const page = await open(device, () => load(device));
  await page.draw();
  for (let round = 0; round < 3; round++) assert.equal(await page.again(), false);
  assert.equal(device.files, 1);
  page.calm();
}

async function aRefusedClaimIsDropped() {
  const device = makeDevice({ refuses: true });
  const page = await open(device, () => load(device));
  await page.draw();
  const before = device.looks.length;
  assert.equal(await page.again(), false);
  assert.ok(device.looks[before].includes("&emoji=1"));
  assert.equal(device.looks.length, before + 2);
  assert.equal(await page.again(), false);
  assert.equal(device.files, 1);
  page.calm();
}

const checks = [
  () => theClaimComesAfterTheFirstPicture(true),
  () => theClaimComesAfterTheFirstPicture(false),
  theFileComesLate,
  () => theFileNeverComes(() => Promise.reject(new Error("404")), 3),
  () => theFileNeverComes(() => new Promise(() => {}), 7),
  () => theFileNeverComes(async () => ({}), 3),
  theFileComesAtTheSecondTry,
  () => withoutTheSignsNothingIsClaimed({ signs: 404 }),
  () => withoutTheSignsNothingIsClaimed({ type: "text/html" }),
  () => aDeviceWithoutColoursClaimsNothing({ colour: false }),
  () => aDeviceWithoutColoursClaimsNothing({ wide: "\u{1F1E7}\u{1F1EC}" }),
  aRefusedClaimIsDropped,
];

for (const check of checks) await check();
console.log(`club_js_emoji_test: all ${checks.length} checks passed`);
