const DRAW_MS = 45000;
const SLOW_MS = 8000;
const READ_MS = 20000;
const CANNOT = "The page could not be drawn. Load it again, or open it in a current Safari, Chrome, Edge or Firefox.";
const PARTLY = "This page could not be shown whole. Load it again. If it stays like this, ask Claude.";
const SLOW = "Still loading. Keep this page open.";
const SIGNS = "Signs no font has";
const SEEN_MS = 500;
const DRAWN_MS = 2000;
const TAP_PX = 10;
const BLOCK_MS = 10000;

const feeds = [];
const waiting = new Map();
const moving = new Set();
const list = {};
let ui = null;
let surface = "";
let deeds = {};
let field = null;
let watched = [];
let outcome = [];
let fed = false;
let shown = false;
let told = false;
let tags = 0;
let timer = 0;
let changed = -Infinity;
let undrawn = false;
let pressed = 0;
let stale = false;
let drops = 0;
let blocked = 0;
let said = 0;
let keying = false;
const HELD_KEYS = ["Control", "Alt", "Shift", "Meta", "CapsLock", "Insert"];
let saying = "";
let from = null;

const byId = (name) => document.getElementById(name);

export async function request(path, options, limit) {
  try {
    const answer = await fetch(path, {
      credentials: "same-origin", redirect: "manual", cache: "no-store", referrerPolicy: "same-origin", signal: AbortSignal.timeout(limit), ...options,
    });
    if (answer.type === "opaqueredirect") return { status: "redirect", text: "" };
    return { status: answer.status, text: await answer.text() };
  } catch {
    return { status: "none", text: "" };
  }
}

function closeStage(closed) {
  const stage = byId("stage");
  stage.inert = closed;
  if (closed) stage.setAttribute("aria-hidden", "true");
  else stage.removeAttribute("aria-hidden");
}

function tell(words) {
  told = true;
  closeStage(true);
  field.closest("dialog")?.close();
  byId("notice").classList.remove("gone");
  byId("notice-text").textContent = words;
  byId("notice-link").hidden = false;
}

function cannot() {
  if (!told) tell(CANNOT);
}

function partly() {
  if (!told) tell(PARTLY);
}

function slow() {
  if (!shown && !told) byId("notice-text").textContent = SLOW;
}

function differs(name, value) {
  const text = JSON.stringify(value);
  if (value === undefined || (list[name] === text && value?.open !== true)) return false;
  list[name] = text;
  return true;
}

function moves(line) {
  const data = JSON.parse(line).updateDataModel;
  if (!data) return false;
  const part = data.path?.slice(1);
  const value = data.path ? { [part]: data.value } : data.value;
  return watched.map((part) => differs(part, value[part])).includes(true);
}

function feed(lines) {
  const tag = `f${++tags}`;
  if (lines.split("\n").filter(Boolean).map(moves).includes(true)) moving.add(tag);
  const url = URL.createObjectURL(new Blob([lines]));
  return new Promise((resolve) => {
    const finish = () => {
      URL.revokeObjectURL(url);
      resolve();
    };
    waiting.set(tag, finish);
    feeds.push(() => ui.protocol.postMessage({ type: "stream", url, tag }));
    if (feeds.length === 1) feeds[0]();
  });
}

function unsettled(since) {
  return blocked > 0 || moving.size > 0 || (undrawn && performance.now() - changed < DRAWN_MS) || changed >= since - SEEN_MS;
}

function down(event) {
  from = { x: event.clientX, y: event.clientY };
  pressed = Math.min(event.timeStamp, performance.now());
  stale = unsettled(pressed);
}

function up(event) {
  stale = stale || unsettled(pressed + SEEN_MS);
  if (stale && from && Math.hypot(event.clientX - from.x, event.clientY - from.y) <= TAP_PX) held();
}

function drawn() {
  if (said === blocked) blocked = 0;
  if (!undrawn) return;
  undrawn = false;
  changed = performance.now();
}

function streamed(tag, failures) {
  if (failures > 0) partly();
  if (tag === saying) said = blocked;
  if (moving.delete(tag)) {
    changed = performance.now();
    undrawn = true;
  }
  const finish = waiting.get(tag);
  if (!finish) return;
  waiting.delete(tag);
  finish();
  feeds.shift();
  if (feeds.length > 0) feeds[0]();
}

export function set(path, value) {
  return feed(`${JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: surface, path, value } })}\n`);
}

export function say(head, words, signIn) {
  outcome = head ? [{ id: "answer", head, text: words, signin: signIn ? [{ id: "signin" }] : [] }] : [];
  if (shown) return set("/answers", outcome);
  if (head) tell(`${head} ${words}`.trim());
  return null;
}

function held() {
  if (!shown) return;
  const count = ++drops;
  blocked = count;
  saying = `f${tags + 1}`;
  set("/answers", [...outcome, { id: `held${count}`, head: "This page has just changed.", text: "Your press was not sent. Look at it again.", signin: [] }]);
  setTimeout(() => { if (blocked === count) blocked = 0; }, BLOCK_MS);
}

export async function read(path) {
  const answer = await request(path, {}, READ_MS);
  if (answer.status !== 200) return answer.status;
  fed = true;
  await feed(answer.text);
  return 200;
}

export function reload() {
  byId("notice-link").click();
}

function acted(line) {
  const { action, error } = JSON.parse(line);
  if (error?.code === "INVALID_ACTION") return void (blocked || held());
  if (error && !error.message?.startsWith(SIGNS)) partly();
  if (told || blocked || !action || !Object.hasOwn(deeds, action.name)) return;
  if (!stale && changed >= pressed) {
    stale = true;
    held();
  }
  if (!stale) deeds[action.name](action.context);
}

function picture() {
  if (shown || !fed || told || byId("stage").querySelector("[aria-busy=\"true\"]")) return;
  shown = true;
  clearTimeout(timer);
  byId("notice").classList.add("gone");
  closeStage(false);
}

function heard(source, message) {
  if (message.type === "a11y") {
    drawn();
    picture();
  }
  if (message.type === "streamed") streamed(message.tag, message.failures);
  if (message.type === "error") cannot();
  if (message.type === "action") message.json.split("\n").filter(Boolean).forEach(acted);
}

function keyed(event) {
  if (event.repeat || HELD_KEYS.includes(event.key)) return;
  keying = true;
  stale = false;
  pressed = Math.min(event.timeStamp, performance.now());
  if (unsettled(pressed)) pressed = 0;
}

function released(event) {
  if (!HELD_KEYS.includes(event.key)) keying = false;
}

function activated(event) {
  if (keying || !event.target.closest?.("[data-jui-a11y]")) return;
  pressed = performance.now();
  stale = unsettled(pressed);
  if (stale) held();
}

function guard(event) {
  if (event.target === field) return;
  event.stopImmediatePropagation();
  event.preventDefault();
}

export async function openShell(name, table, keeps, lists) {
  surface = name;
  deeds = table;
  field = keeps;
  watched = [...lists, "answers"];
  window.addEventListener("paste", guard, true);
  window.addEventListener("drop", guard, true);
  byId("screen").addEventListener("pointerdown", down);
  byId("screen").addEventListener("pointerup", up);
  window.addEventListener("keydown", keyed, true);
  window.addEventListener("keyup", (event) => setTimeout(released, 0, event), true);
  window.addEventListener("blur", released);
  window.addEventListener("click", activated, true);
  timer = setTimeout(cannot, DRAW_MS);
  setTimeout(slow, SLOW_MS);
  const base = document.querySelector("meta[name=\"jui\"]").content;
  try {
    const { startJui } = await import(`${base}js/main.js`);
    ui = await startJui(byId("screen"), {
      core: `${base}jui.wasm`, protocol: `${base}protocol.wasm`, packages: `${base}catalogs/site.json`, layout: `${base}catalogs/site.json`,
      shader: `${base}quad.wgsl`, fonts: `${base}fonts/fonts.json`, theme: "ant", page: false,
      density: matchMedia("(pointer:coarse)").matches ? "touch" : "comfortable", onMessage: heard,
    });
  } catch (error) {
    cannot();
    throw error;
  }
}
