import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";

const source = fs.readFileSync(path.resolve(process.cwd(), "apps/club/clubd/page/form.js"), "utf8");
const ACTION = { name: "till.count", surfaceId: "p1", sourceComponentId: "b3__save", context: { date: "2027-01-13", bar: 700 } };
const ASK = { outcome: "ask", number: "ab", title: "Save the count?", lines: ["Date: 2027-01-13"], more: [], yes: "Save the count", no: "Not now", wait_ms: 1500 };
let loaded = 0;

class Fake {
  constructor(name) {
    Object.assign(this, { name, children: [], heard: {}, textContent: "", disabled: false });
  }
  append(...children) { this.children.push(...children); }
  addEventListener(name, told) { this.heard[name] = told; }
  remove() { this.gone = true; }
  showModal() { this.shown = true; }
}

async function run(answers, presses, action = ACTION, lines, clearFn) {
  const seen = { sent: [], fed: [], said: [], boxes: [], looks: 0, cleared: [] };
  const waits = [];
  globalThis.formDevice = {
    document: { createElement: (name) => new Fake(name), body: { append: (box) => {
      seen.boxes.push(box);
      const [no, yes] = box.children.slice(-2);
      seen.early = yes.disabled;
      queueMicrotask(() => {
        waits.splice(0).forEach((told) => told());
        const press = presses.shift();
        if (press === "cancel") box.heard.cancel();
        else (press === "yes" ? yes : no).heard.click();
      });
    } } },
    setTimeout: (told) => waits.push(told),
  };
  const head = "const device = globalThis.formDevice, document = device.document, setTimeout = device.setTimeout;\n";
  const { fill } = await import(`data:text/javascript,${encodeURIComponent(`${head}${source}\n//${++loaded}`)}`);
  await fill(action, {
    request: async (target, stop, full, body) => {
      seen.sent.push(JSON.parse(body));
      const answer = answers.shift();
      if (typeof answer === "number") return { status: answer, text: "" };
      if (answer && "rawStatus" in answer) return { status: answer.rawStatus, text: answer.rawText };
      return { status: 200, text: JSON.stringify(answer) };
    },
    feed: async (lines) => seen.fed.push(...lines.map((line) => JSON.parse(line).updateDataModel)),
    noted: (kind, words) => seen.said.push(kind === "left" ? `stays: ${words}` : words),
    look: async (at) => (seen.at = at, seen.looks++), over: (status) => (seen.over = status), hex: () => "cd",
    clear: clearFn ? async (sent) => (seen.cleared.push(sent), clearFn(sent)) : undefined,
    here: { me: "7", at: "/shifts?after=b7.120,try=12.before", lines },
  });
  return seen;
}

const done = await run([ASK, { outcome: "done", words: "Done." }], ["yes"]);
assert.deepEqual(done.sent, [{ tap: "till.count", fields: ACTION.context, number: "cd", who: "7" }, { yes: "ab", who: "7" }]);
assert.equal(done.early, true);
assert.equal(done.boxes[0].children[0].textContent, "Save the count?");
assert.deepEqual(done.fed.map((one) => one.path), ["/b3/form/faults", "/b3/form"]);
assert.equal(done.looks, 1);
assert.equal(done.at, undefined);
assert.ok(done.boxes[0].gone);

assert.deepEqual((await run([ASK, { outcome: "unknown" }], ["yes"])).said, ["Not known whether it was done. Look at the page before you press again."]);
const faulty = await run([{ outcome: "faults", words: "Look.", faults: { bar: "Too much." } }], []);
assert.deepEqual(faulty.fed, [{ surfaceId: "p1", path: "/b3/form/faults", value: { bar: "Too much." } }]);
assert.deepEqual(faulty.said, ["Look."]);
assert.equal(faulty.looks, 0);

const surface = (surfaceId, components, kind = "createSurface") => JSON.stringify({ version: "1.0", [kind]: { surfaceId, components } });
const barLines = [surface("p1", [
  { id: "b3__bar", component: "FormItem", error: { "@path": "/b3/form/faults/bar" } },
  { id: "b30__date", component: "FormItem", error: { "@path": "/b30/form/faults/date" } },
])];
const hiddenFault = await run([{ outcome: "faults", words: "Look.", faults: { date: "Bad date.", bar: "Too much." } }], [], ACTION, barLines);
assert.deepEqual(hiddenFault.fed, [{ surfaceId: "p1", path: "/b3/form/faults", value: { date: "Bad date.", bar: "Too much." } }]);
assert.deepEqual(hiddenFault.said, ["Look. date: Bad date."]);
assert.deepEqual((await run([{ outcome: "faults", words: "Look.", faults: { bar: "Too much." } }], [], ACTION, barLines)).said, ["Look."]);
const otherSurface = [surface("p2", [{ id: "b3__date", component: "FormItem", error: { "@path": "/b3/form/faults/date" } }], "updateComponents")];
assert.deepEqual((await run([{ outcome: "faults", words: "", faults: { date: "Bad date." } }], [], ACTION, otherSurface)).said, ["date: Bad date."]);
const afterBad = ["{", surface("p1", [{ id: "b3__date", component: "FormItem", error: { "@path": "/b3/form/faults/date" } }], "updateComponents")];
assert.deepEqual((await run([{ outcome: "faults", words: "Look.", faults: { date: "Bad date." } }], [], ACTION, afterBad)).said, ["Look."]);

for (const press of ["no", "cancel"]) {
  const closed = await run([ASK, { outcome: "closed" }], [press]);
  assert.deepEqual(closed.sent[1], { no: "ab", who: "7" });
  assert.deepEqual(closed.said, []);
}

const early = await run([ASK, { outcome: "early", words: "Wait." }, { outcome: "refused", words: "Not done." }], ["yes", "yes"]);
assert.equal(early.boxes.length, 2);
assert.deepEqual(early.said, ["Not done."]);

assert.deepEqual((await run([0], [])).said, ["Nothing was sent. Try again."]);
assert.deepEqual((await run([413], [])).said, ["Too much to send. Nothing changed."]);
assert.match((await run([ASK, 0], ["yes"])).said[0], /^Not known whether it was done/);
assert.equal((await run([401], [])).over, 401);

const LIST_ACTION = {
  name: "money.answer_cost_gap",
  surfaceId: "p1",
  sourceComponentId: "b3__save",
  context: { month: "2027-06-01", gap: "crew-02", answers: [{ id: 1, label: "Bar", unit: "people", number: ["2"], amount: null }] },
};
const listSent = await run([ASK, { outcome: "done" }], ["yes"], LIST_ACTION);
assert.deepEqual(listSent.sent[0], { tap: "money.answer_cost_gap", fields: LIST_ACTION.context, number: "cd", who: "7" });

const keep = (press) => ({ name: "note.press", surfaceId: "p1", sourceComponentId: "_note__button", context: { note: "try", press } });
const kept = await run([ASK, { outcome: "done" }], ["yes"], keep("screens.keep.12"));
assert.deepEqual(kept.sent[0], { tap: "screens.keep", fields: { number: "12" }, number: "cd", who: "7" });
assert.equal(kept.looks, 1);
assert.equal(kept.at, "/shifts?after=b7.120");
assert.deepEqual(kept.said, ["stays: Kept. Whoever may open it sees it now."]);

const strip = (name) => ({ name, surfaceId: "p1", sourceComponentId: "_try__drop", context: { number: 12 } });
const dropped = await run([ASK, { outcome: "done", words: "Done." }], ["yes"], strip("screens.drop"));
assert.equal(dropped.at, "/shifts?after=b7.120");
assert.deepEqual(dropped.said, ["stays: Discarded. You see what everybody has now."]);
assert.equal((await run([ASK, { outcome: "closed" }], ["no"], strip("screens.drop"))).looks, 0);
for (const press of ["screens.keep", "keep.12", "screens.keep.12.3", ""]) assert.deepEqual((await run([], [], keep(press))).sent, []);

for (const doubleAction of [
  { name: "money.set_income", surfaceId: "p1", sourceComponentId: "b3__save", context: { date: "2027-01-13", bar: 700, door: 300 } },
  keep("screens.keep.12"),
]) {
  const sent = [];
  let release;
  const gate = new Promise((resolve) => { release = resolve; });
  globalThis.formDevice = {
    document: { createElement: (name) => new Fake(name), body: { append() {} } },
    setTimeout: () => {},
  };
  const head = "const device = globalThis.formDevice, document = device.document, setTimeout = device.setTimeout;\n";
  const { fill } = await import(`data:text/javascript,${encodeURIComponent(`${head}${source}\n//${++loaded}`)}`);
  const tools = {
    request: async (target, stop, full, body) => {
      sent.push(JSON.parse(body));
      await gate;
      return { status: 200, text: JSON.stringify({ outcome: "refused", words: "Stop." }) };
    },
    feed: async () => {},
    noted: () => {},
    look: async () => {},
    over: () => {},
    hex: () => "ef",
    here: { me: "7", at: "/money" },
  };
  const first = fill(doubleAction, tools);
  const second = fill(doubleAction, tools);
  release();
  await Promise.all([first, second]);
  assert.equal(sent.length, 1, `double tap on ${doubleAction.name} sends once`);
}

const NIGHTS_ACTION = {
  name: "money.save_nights",
  surfaceId: "p1",
  sourceComponentId: "b3__save",
  context: {
    rows: [
      { id: "n1", day: "2027-01-01", number_1: "4", amount: 500 },
      {},
      { id: "n2", day: "2027-01-02", number_1: "7", amount: null },
    ],
  },
};
const clearOut = [JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: "p1", path: "/b3/nights/rows/0/number_1", value: "" } })];
const nightsDone = await run([ASK, { outcome: "done" }], ["yes"], NIGHTS_ACTION, undefined, () => clearOut);
assert.deepEqual(
  nightsDone.sent[0].fields.rows.map((r) => r.id),
  ["n1", "n2"],
  "tombstone rows without id are stripped before send",
);
assert.equal(nightsDone.cleared.length, 1, "clear called once on done");
assert.deepEqual(nightsDone.cleared[0].context.rows.map((r) => r.id), ["n1", "n2"], "clear sees stripped action");
assert.deepEqual(
  nightsDone.fed.map((u) => [u.path, u.value]),
  [
    ["/b3/form/faults", {}],
    ["/b3/nights/rows/0/number_1", ""],
  ],
  "done feeds clear result instead of clearing /b3/form",
);
const emptyClear = await run([ASK, { outcome: "done" }], ["yes"], NIGHTS_ACTION, undefined, () => []);
assert.deepEqual(emptyClear.fed.map((u) => u.path), ["/b3/form/faults"], "empty clear array does not fall back to clearing /b3/form");
const nullClear = await run([ASK, { outcome: "done" }], ["yes"], NIGHTS_ACTION, undefined, () => null);
assert.deepEqual(nullClear.fed.map((u) => u.path), ["/b3/form/faults", "/b3/form"], "null clear falls back to clearing /b3/form");
for (const refusedAns of [{ outcome: "refused", words: "No." }, { outcome: "faults", words: "Fix.", faults: {} }, { outcome: "closed" }, 413, 0, 401]) {
  const refusedRun = await run([refusedAns], [], NIGHTS_ACTION, undefined, () => clearOut);
  assert.equal(refusedRun.cleared.length, 0, `refused ${JSON.stringify(refusedAns)} never clears`);
}
const silent400 = await run([{ rawStatus: 400, rawText: "{}" }], [], NIGHTS_ACTION, undefined, () => clearOut);
assert.deepEqual(silent400.said, ["The server could not read this. Nothing changed. Load the page again."]);
assert.equal(silent400.cleared.length, 0, "silent 400 keeps typed values");
const silent500 = await run([{ rawStatus: 500, rawText: "{}" }], [], NIGHTS_ACTION, undefined, () => clearOut);
assert.deepEqual(silent500.said, ["Nothing changed. Try again."]);
assert.equal(silent500.cleared.length, 0, "silent 500 keeps typed values");
const silentRefused = await run([{ outcome: "refused" }], [], NIGHTS_ACTION, undefined, () => clearOut);
assert.deepEqual(silentRefused.said, ["Nothing changed. Try again."]);
assert.equal(silentRefused.cleared.length, 0, "silent refused keeps typed values");
console.log("club_js_form_test: all checks passed");
