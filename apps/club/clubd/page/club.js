const LINE_MS = 1000;
const SLOW_MS = 8000;
const LONG_MS = 10000;
const DRAW_MS = 45000;
const READ_MS = 20000;
const AWAY_MS = 20000;
const BACK_MS = 2000;
const DRAWN_MS = 500;
const MANY_MS = 10000;
const TRIES_MS = [2000, 5000, 10000, 30000];
const CHANCE_MS = 5000;
const NARROW = 599;
const FLAT = 500;
const SIGN_WIDTH = 11;
const FRAMES = 60;

const LOADING = "Loading";
const SLOW = "Still loading. Keep this page open.";
const SLOWER = "This connection is very slow. Keep the page open, or try again later.";
const LONG = "Still reading";
const CANNOT = "The page could not be drawn. Load it again, or open it in a current Safari, Chrome, Edge or Firefox.";
const REFUSED = "This page could not be shown.";
const LEFT = "Some of this page could not be shown. Load it again. If it stays like this, ask Claude.";
const LOST = "The picture was lost. Tap the page to bring it back, or load it again.";
const OVER = "Your sign-in is over.";
const AWAY = "Connecting again.";
const OFFLINE = "No connection.";
const MANY = "One moment. Too many at once.";

const ORDER = ["cannot", "over", "lost", "refused", "away", "left", "wait"];
const TROUBLE = { signs: 1, unsent: 2, left: 3, other: 4, refused: 5, lost: 6, broken: 7, package: 8 };
const NOTED = [[/^Signs no font has/, "signs"], [/it is not sent$/, "unsent"], [/the rest is left out$/, "left"], [/are sorted or filtered$/, "signs"]];

const notes = {};
const troubles = new Set();
const told = new Set();
const feeding = new Map();
let ready = null;
let held = null;
let shown = false;
let asking = false;
let fresh = false;
let again = false;
let clock = "";
let after = "";
let failed = 0;
let tries = 0;
let retry = 0;
let hidden = 0;
let tags = 0;

const byId = (name) => document.getElementById(name);
const coarse = () => matchMedia("(pointer:coarse)").matches;
const reload = () => location.reload();
const seen = () => (clock ? ` You see how it was at ${clock}.` : "");

function paint() {
  const note = notes[ORDER.find((kind) => notes[kind])];
  const alone = !shown || Boolean(notes.cannot);
  const stage = byId("stage");
  byId("notice").className = note ? (alone ? "alone" : "band") : "gone";
  byId("notice-text").textContent = note?.words ?? "";
  byId("notice-link").textContent = note?.label ?? "";
  byId("notice-link").hidden = !note?.label;
  stage.inert = alone;
  stage.ariaHidden = alone ? "true" : null;
}

function say(kind, words, label, press) {
  notes[kind] = words && { words, label, press };
  paint();
}

function trouble(kind) {
  if (!told.has(kind)) troubles.add(kind);
}

function address() {
  const letter = parseFloat(getComputedStyle(document.documentElement).fontSize) / 16;
  const room = Math.round(innerWidth / letter);
  const wide = Math.min(Math.max(coarse() && innerHeight < FLAT ? Math.min(room, NARROW) : room, 200), 9999);
  const line = Math.min(Math.max(Math.round(wide / SIGN_WIDTH), 6), 80);
  const report = [...troubles].map((kind) => TROUBLE[kind]).sort().join(",");
  return `/look?at=${location.pathname}${after}&wide=${wide}&line=${line}&ground=${coarse() ? 1 : 0}${report ? `&trouble=${report}` : ""}`;
}

async function request(target) {
  try {
    const answer = await fetch(target, {
      credentials: "same-origin", redirect: "manual", cache: "no-store", headers: { "X-Requested-With": "XMLHttpRequest" }, signal: AbortSignal.timeout(READ_MS),
    });
    if (answer.type === "opaqueredirect") return { status: 401, text: "" };
    return { status: answer.status, text: await answer.text() };
  } catch {
    return { status: 0, text: "" };
  }
}

async function feed(lines) {
  const jui = await ready;
  const tag = `f${++tags}`;
  const url = URL.createObjectURL(new Blob([`${lines.join("\n")}\n`]));
  await new Promise((resolve) => {
    feeding.set(tag, resolve);
    jui.protocol.postMessage({ type: "stream", url, tag });
  });
  URL.revokeObjectURL(url);
}

const drop = () => JSON.stringify({ version: "1.0", deleteSurface: { surfaceId: "page" } });

function read(text) {
  const [head, ...lines] = text.split("\n").filter(Boolean);
  const messages = lines.map((line) => JSON.parse(line));
  const place = messages.findIndex((message) => message.updateDataModel);
  return { title: JSON.parse(head).title, lines, place, clock: /\d+:\d+/.exec(messages[place].updateDataModel.value._.read_at)?.[0] ?? "" };
}

function parted(page) {
  if (!held) return page.lines;
  const same = page.lines.map((line, index) => line === held.lines[index]);
  if (page.lines.length !== held.lines.length || same.some((equal, index) => !equal && index !== page.place)) return [drop(), ...page.lines];
  return same[page.place] ? [] : [page.lines[page.place]];
}

async function take(text) {
  const page = read(text);
  const lines = parted(page);
  document.title = page.title || document.title;
  clock = page.clock;
  held = page;
  if (lines.length > 0) await feed(lines);
}

function later(wait) {
  clearTimeout(retry);
  retry = setTimeout(() => (document.hidden ? null : look()), wait);
}

function away(words) {
  say("away", words, "Try now", look);
  if (tries < TRIES_MS.length) later(TRIES_MS[tries++] + Math.random() * CHANCE_MS);
}

function refused(status) {
  if (status === 401) return say("over", OVER, "Sign in again", reload);
  if (status === 429) return many();
  if (status === 0 && !navigator.onLine) return away(`${OFFLINE}${seen()}`);
  if (status === 0 || status >= 500) return away(`${AWAY}${seen()}`);
  return say("refused", REFUSED, "Load again", reload);
}

function many() {
  say("away", MANY, "Try now", look);
  if (tries++ === 0) later(MANY_MS);
}

function answered(asked) {
  tries = 0;
  for (const kind of asked) {
    troubles.delete(kind);
    told.add(kind);
  }
  for (const kind of ["away", "over", "refused"]) notes[kind] = null;
  paint();
}

async function look() {
  if (asking || notes.cannot) return;
  asking = true;
  clearTimeout(retry);
  const from = after;
  const asked = [...troubles];
  const line = setTimeout(() => byId("stage").classList.add("busy"), LINE_MS);
  const long = setTimeout(() => shown && say("wait", LONG), LONG_MS);
  const answer = await request(address());
  clearTimeout(line);
  clearTimeout(long);
  byId("stage").classList.remove("busy");
  if (shown) say("wait", "");
  asking = false;
  if (answer.status !== 200) return refused(answer.status);
  answered(asked);
  try {
    await take(answer.text);
  } catch {
    refused(200);
  }
  if (from !== after) look();
}

function listed(place) {
  after = place;
  look();
}

async function anew() {
  if (again) return say("left", LEFT, "Load again", reload);
  again = true;
  held = null;
  fresh = true;
  await feed([drop()]);
  fresh = false;
  look();
}

function cannot() {
  trouble("broken");
  say("cannot", CANNOT, "Load again", reload);
}

function lost() {
  if (!shown) return cannot();
  trouble("lost");
  say("lost", LOST, "Load again", reload);
}

function back() {
  if (!notes.lost) return;
  setTimeout(() => {
    say("lost", "");
    look();
  }, BACK_MS);
}

function judged(error) {
  if (error.code !== "VALIDATION_FAILED") return "other";
  return NOTED.find(([form]) => form.test(error.message))?.[1] ?? "other";
}

function acted({ action, error }) {
  if (action?.name === "_again") look();
  if (action?.name === "_next") listed(`?after=${action.context.source}.${action.context.after}`);
  if (action?.name === "_first") listed("");
  if (action?.name === "_signin") reload();
  if (action?.name === "_go./") location.assign("/");
  if (!error || error.code === "INVALID_ACTION") return;
  const kind = judged(error);
  trouble(kind);
  if (kind === "left") anew();
}

function streamed({ tag, failures }) {
  const more = failures > failed;
  failed = failures;
  feeding.get(tag)?.();
  feeding.delete(tag);
  if (!more || fresh) return;
  trouble("refused");
  anew();
}

function tint(frames) {
  const dot = new OffscreenCanvas(1, 1).getContext("2d");
  dot.drawImage(byId("screen"), 0, 0, 1, 1, 0, 0, 1, 1);
  const [red, green, blue, solid] = dot.getImageData(0, 0, 1, 1).data;
  if (solid === 255) document.documentElement.style.setProperty("--colorBgLayout", `rgb(${red} ${green} ${blue})`);
  else if (frames > 0) requestAnimationFrame(() => tint(frames - 1));
}

function pictured() {
  const stage = byId("stage");
  if (shown || !held || !stage.querySelector("[data-id]") || stage.querySelector("[aria-busy=\"true\"]")) return;
  shown = true;
  say("wait", "");
  tint(FRAMES);
}

function heard(source, message) {
  if (message.type === "a11y") pictured();
  if (message.type === "streamed") streamed(message);
  if (message.type === "error") (message.lost ? lost : cannot)();
  if (message.type === "action") message.json.split("\n").filter(Boolean).forEach((line) => acted(JSON.parse(line)));
  if (message.type === "package" && message.reason) {
    trouble("package");
    say("left", LEFT, "Load again", reload);
  }
}

async function start() {
  const base = document.querySelector("meta[name=\"jui\"]").content;
  const { startJui } = await import(`${base}js/main.js`);
  return startJui(byId("screen"), {
    core: `${base}jui.wasm`, protocol: `${base}protocol.wasm`, packages: `${base}catalogs/site.json`, layout: `${base}catalogs/site.json`,
    shader: `${base}quad.wgsl`, fonts: `${base}fonts/fonts.json`, theme: "ant", page: false, density: coarse() ? "touch" : "comfortable", onMessage: heard,
  });
}

function rolled(event) {
  const screen = byId("screen").getBoundingClientRect();
  if (!event.isTrusted || event.ctrlKey || byId("stage").contains(event.target)) return;
  const clientX = screen.x + screen.width / 2;
  const clientY = screen.y + screen.height / 2;
  const { deltaX, deltaY, deltaMode } = event;
  document.elementFromPoint(clientX, clientY)?.dispatchEvent(new WheelEvent("wheel", { deltaX, deltaY, deltaMode, clientX, clientY, bubbles: true, cancelable: true }));
}

function turned() {
  if (document.hidden) {
    hidden = Date.now();
    return;
  }
  back();
  if (notes.away || Date.now() - hidden > AWAY_MS) look();
}

function waits(words, wait) {
  setTimeout(() => (shown ? null : say("wait", words)), wait);
}

history.replaceState(null, "", `${location.origin}${location.pathname}`);
byId("notice-link").addEventListener("click", () => notes[ORDER.find((kind) => notes[kind])].press());
byId("screen").addEventListener("pointerdown", back);
matchMedia("(prefers-color-scheme: dark)").addEventListener("change", () => setTimeout(tint, DRAWN_MS, FRAMES));
document.addEventListener("visibilitychange", turned);
addEventListener("wheel", rolled, { passive: true });
addEventListener("online", () => (notes.away ? look() : null));
addEventListener("pageshow", (event) => (event.persisted ? look() : null));
say("wait", LOADING);
waits(SLOW, SLOW_MS);
waits(SLOWER, DRAW_MS);
ready = start();
ready.catch(cannot);
look();
