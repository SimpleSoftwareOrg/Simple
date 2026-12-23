"use strict";

const LIST_MS = 20000;
const CHANGE_MS = 30000;
const MOST_CHARACTERS = 1024;
const WHEN = { day: "numeric", month: "short", year: "numeric", hour: "2-digit", minute: "2-digit" };
const ORDER = { test: 0, live: 1, none: 2 };
const PLACES = { test: "Test (practice)", live: "Live (real posts)", none: "Other (no test or live)" };

const RUNNER = "tell the person who runs the server";
const REPLACING = "Saving replaces the live key. The next live post uses the new one. "
  + "If it is wrong, live posts stop until a working key is set and the channel is switched on again.";
const IN_USE = "The next post uses it. If the channel was stopped, switch it on again in Claude.";
const STOPPING = "Posts stop. To start again, set a new key and switch the channel on again in Claude.";
const NOT_CHANGED = "Nothing was changed. ";
const WRONG_REQUEST = `The server refused the way this page sent it. Load this page again; if it happens again, ${RUNNER}.`;
const REFUSALS = {
  400: "The server could not read what was sent. Load this page again and try once more.",
  401: `Your sign-in has ended. Sign in again, then try once more. If this comes back, ${RUNNER}.`,
  403: "This sign-in is not allowed to change keys. Sign in with an owner’s account.",
  404: "The server does not know this key. Load this page again.",
  405: WRONG_REQUEST,
  411: WRONG_REQUEST,
  413: "What you pasted is longer than any key. Copy only the key and paste it again.",
  415: WRONG_REQUEST,
  422: "The server says this does not have the form of this key. Copy it again at the service and paste it.",
  429: "Too many tries in a short time. Wait 10 minutes, then try again.",
  431: WRONG_REQUEST,
};
const BUSY_SERVER = `The server cannot change keys just now. Wait a minute and try again. If it stays, ${RUNNER}.`;
const UNKNOWN = "It is not known whether the change was saved. This key is out of use until the server is started again, so posts that need it stop. "
  + "Ask the person who runs the server to restart it. Then set or remove this key again.";
const NO_ANSWER = "No clear answer came, so it is not known whether the change was saved. Check your connection.";
const SIGNED_AWAY = "Your sign-in has ended. It is not known whether anything changed. Sign in again, then look at this key before you try again.";
const OFFLINE = "You are offline, so nothing was sent. Connect, then try again.";
const LIST_FAILURES = {
  401: "Your sign-in has ended. Sign in again to see the keys.",
  403: "This sign-in is not allowed to see the keys. Sign in with an owner’s account.",
  503: `The server cannot show the keys just now. Wait a minute and read the list again. If it stays, ${RUNNER}. Posts that need a key from this page stop until then.`,
  redirect: "Your sign-in has ended. Sign in again to see the keys.",
  none: "The list could not be read: no answer came. Check your connection and read the list again. You may need to sign in again.",
  other: `The list could not be read. Read it again; if it stays, ${RUNNER}.`,
};
const SIGN_IN_AGAIN = [401, 403, "redirect", "none"];

let listed = null;
let busy = false;

const byId = (name) => document.getElementById(name);

function make(tag, words, look) {
  const node = document.createElement(tag);
  if (words) node.textContent = words;
  if (look) node.className = look;
  return node;
}

function press(words, look, work) {
  const button = make("button", words, look);
  button.type = "button";
  button.addEventListener("click", work);
  return button;
}

function lowered(title) {
  return /^[A-Z][a-z]/.test(title) ? title[0].toLowerCase() + title.slice(1) : title;
}

function shortName(key) {
  const account = key.account === "none" ? "" : `${key.account} `;
  return `${account}${key.service} ${lowered(key.title)}`;
}

function fullName(key) {
  const words = shortName(key);
  return words[0].toUpperCase() + words.slice(1);
}

function stateWord(key) {
  if (key.set) return "Set";
  return key.removed ? "Removed" : "Not saved here";
}

function stampWords(key) {
  const when = key.at > 0 ? `on ${new Date(key.at * 1000).toLocaleString("en-GB", WHEN)}` : "";
  return key.you ? `by you ${when}` : `${when}, not by you`;
}

function facts(key) {
  if (key.set) return `Set ${stampWords(key)}`;
  if (key.removed) return `Removed ${stampWords(key)}`;
  return key.hint;
}

function kindWord(key) {
  return key.account === "none" ? "" : `${key.account} `;
}

function missingWords(key) {
  return key.removed ? `${fullName(key)}: removed. ${STOPPING}` : `${fullName(key)}: no key saved here.`;
}

function formProblem(form, value) {
  if (/^[A-Z][A-Z0-9]*_[A-Z0-9_]*=/.test(value)) return "It starts with a name and “=”. Paste only what comes after the “=”.";
  if (/\s/.test(value)) return "It has a space or a line break in it. Copy only the key.";
  if (!/^[\x21-\x7e]+$/.test(value)) return "It has a character that no key has. Copy it again.";
  if (value.length > MOST_CHARACTERS) return "It is longer than any key.";
  if (form === "bot_token" && !/^\d{6,12}:[A-Za-z0-9_-]{30,64}$/.test(value)) return "A bot token is digits, then “:”, then 30 or more characters.";
  if (form === "number" && !/^\d{1,32}$/.test(value)) return "This one is digits only, 32 at most.";
  if (form === "long_key" && value.length < 16) return "This key is at least 16 characters.";
  if (form === "short_secret" && (value.length < 12 || value.length > 256)) return "This secret is 12 to 256 characters.";
  return "";
}

function hintFor(key, value) {
  const problem = formProblem(key.form, value);
  const count = [...value].length;
  const size = `${count} ${count === 1 ? "character" : "characters"}.`;
  if (value === "") return { words: key.hint, wrong: false };
  return { words: `${size} ${problem || "The form fits."}`, wrong: problem !== "" };
}

function setHint(key, field, hint, words, wrong) {
  hint.textContent = words;
  hint.classList.toggle("wrong", wrong);
  field.setAttribute("aria-invalid", String(wrong));
}

function tidy(card) {
  const field = card.querySelector("input");
  field.value = "";
  field.dispatchEvent(new Event("input"));
  card.querySelector(".confirm").hidden = true;
  card.querySelector(".actions").hidden = false;
}

function emptyAll() {
  for (const card of byId("list").querySelectorAll(".key")) tidy(card);
}

function say(words, signIn) {
  const answer = byId("answer");
  const end = words.indexOf(". ") + 1 || words.length;
  answer.replaceChildren();
  if (words) answer.append(make("strong", words.slice(0, end)), words.slice(end));
  byId("signin").hidden = !signIn;
  if (words) answer.focus();
}

function setBusy(now) {
  busy = now;
  for (const button of document.querySelectorAll("button")) button.disabled = now;
}

async function request(path, options, limit) {
  try {
    const answer = await fetch(path, {
      credentials: "same-origin", redirect: "manual", cache: "no-store", referrerPolicy: "same-origin", signal: AbortSignal.timeout(limit), ...options,
    });
    if (answer.type === "opaqueredirect") return { status: "redirect", body: null };
    const text = await answer.text();
    return { status: answer.status, body: parsed(text) };
  } catch {
    return { status: "none", body: null };
  }
}

function parsed(text) {
  try {
    return JSON.parse(text);
  } catch {
    return null;
  }
}

function isRow(row) {
  return Boolean(row) && Number.isInteger(row.number) && Number.isInteger(row.change) && typeof row.set === "boolean"
    && [row.service, row.title, row.hint, row.account, row.form].every((word) => typeof word === "string") && row.account in ORDER;
}

function isList(body) {
  return Boolean(body) && typeof body.run === "string" && /^[0-9a-f]{32}$/.test(body.run) && Array.isArray(body.keys) && body.keys.every(isRow);
}

async function readList() {
  const answer = await request("/keys/list", {}, LIST_MS);
  if (answer.status === 200 && isList(answer.body)) {
    listed = answer.body;
    draw();
    return { read: true, signIn: false, words: "" };
  }
  listed = null;
  draw();
  const words = LIST_FAILURES[answer.status] || LIST_FAILURES.other;
  return { read: false, signIn: SIGN_IN_AGAIN.includes(answer.status), words };
}

function drawSummary() {
  const missing = listed.keys.filter((key) => !key.set).sort((left, right) => Number(right.account === "live") - Number(left.account === "live"));
  const all = listed.keys.length;
  byId("summary-title").textContent = `${all - missing.length} of ${all} keys saved here`;
  byId("missing").replaceChildren(...missing.map((key) => make("li", missingWords(key))));
}

function drawHead(key) {
  const head = make("div", "", "head");
  const name = make("p", "", "name");
  if (key.account !== "none") name.append(make("span", key.account, "badge"));
  name.append(make("span", `${key.service} `, "hidden-words"), key.title);
  const state = make("span", stateWord(key), key.set ? "state" : "state gone");
  head.append(name, state, make("p", facts(key), "facts soft"));
  return head;
}

function drawField(key, body) {
  const label = make("label", `Paste the ${shortName(key)}`);
  const field = make("input");
  const hint = make("p", key.hint, "hint soft");
  const keeper = make("p", "If your browser offers to save it, say no.", "soft");
  field.id = `value-${key.number}`;
  field.type = "password";
  field.autocomplete = "off";
  field.spellcheck = false;
  field.setAttribute("autocapitalize", "off");
  field.setAttribute("autocorrect", "off");
  hint.id = `hint-${key.number}`;
  hint.setAttribute("aria-live", "polite");
  keeper.id = `keeper-${key.number}`;
  field.setAttribute("aria-describedby", `${hint.id} ${keeper.id}`);
  label.htmlFor = field.id;
  field.addEventListener("input", () => {
    const told = hintFor(key, field.value);
    setHint(key, field, hint, told.words, told.wrong);
  });
  body.append(label, field, hint, keeper);
  return { field, hint };
}

function save(key, field, hint) {
  const value = field.value;
  if (value === "" || formProblem(key.form, value)) {
    setHint(key, field, hint, value === "" ? "Nothing was sent: paste the key first." : `Nothing was sent. ${formProblem(key.form, value)}`, true);
    field.focus();
    return;
  }
  field.value = "";
  change(key, "set", value);
}

function ask(card, opener, question, yes, work) {
  const box = card.querySelector(".confirm");
  const actions = card.querySelector(".actions");
  const words = make("p", question);
  const close = () => {
    box.hidden = true;
    actions.hidden = false;
    opener.focus();
  };
  const keep = press(`Keep the ${opener.dataset.kind}key as it is`, "", close);
  const row = make("div", "", "row");
  tidy(card);
  words.id = `${opener.id}-question`;
  box.setAttribute("aria-labelledby", words.id);
  row.append(keep, press(yes, "danger", work));
  box.replaceChildren(words, row);
  box.onkeydown = (event) => {
    if (event.key === "Escape") close();
  };
  actions.hidden = true;
  box.hidden = false;
  keep.focus();
}

function backQuestion(key) {
  const posts = `${kindWord(key)}post`;
  return `Go back to the previous ${shortName(key)}? The next ${posts} uses it. `
    + `If it no longer works, ${posts}s stop until a working key is set and the channel is switched on again.`;
}

function opener(key, deed, words, work) {
  const button = press(words, "", work);
  button.id = `${deed}-${key.number}`;
  button.dataset.kind = kindWord(key);
  button.setAttribute("aria-label", `${words}: ${shortName(key)}`);
  return button;
}

function drawOthers(key, card, actions) {
  if (!key.set) return;
  const row = make("div", "", "row");
  const kind = kindWord(key);
  actions.append(make("p", `Mark of the ${kind}key in use (not the key): ${key.fingerprint}`, "soft"), row);
  if (key.has_previous) {
    const back = opener(key, "back", `Use previous ${kind}key`, () => ask(card, back, backQuestion(key),
      `Yes, use the previous ${kind}key`, () => change(key, "back", "")));
    row.append(back);
  }
  const remove = opener(key, "remove", `Remove ${kind}key`, () => ask(card, remove,
    `Remove the ${shortName(key)}? ${STOPPING} The previous value is removed too. This does not cancel the key at the service itself.`,
    `Yes, remove the ${shortName(key)}`, () => change(key, "remove", "")));
  row.append(remove);
}

function drawBody(key, card) {
  const body = make("div", "", "body");
  const actions = make("div", "", "actions");
  const confirm = make("div", "", "confirm");
  body.id = `body-${key.number}`;
  body.hidden = true;
  confirm.hidden = true;
  confirm.setAttribute("role", "group");
  body.append(actions, confirm);
  const { field, hint } = drawField(key, actions);
  if (key.set && key.account === "live") actions.append(make("p", REPLACING));
  const verb = key.set ? "Replace" : "Save";
  actions.append(press(`${verb} ${shortName(key)}`, "save", () => save(key, field, hint)));
  drawOthers(key, card, actions);
  return body;
}

function closedWords(key) {
  return `${key.set ? "Change" : "Set"} ${kindWord(key)}key`;
}

function showCard(key, card, open) {
  const toggle = card.querySelector(".toggle");
  const words = open ? "Close" : closedWords(key);
  if (!open) tidy(card);
  card.querySelector(".body").hidden = !open;
  toggle.textContent = words;
  toggle.setAttribute("aria-expanded", String(open));
  toggle.setAttribute("aria-label", `${words}: ${shortName(key)}`);
}

function flip(key, card) {
  const open = card.querySelector(".body").hidden;
  for (const other of byId("list").querySelectorAll(".key")) {
    if (other !== card && !other.querySelector(".body").hidden) other.querySelector(".toggle").click();
  }
  showCard(key, card, open);
}

function drawCard(key) {
  const card = make("div", "", `key ${key.account}`);
  const toggle = press("", "toggle", () => flip(key, card));
  toggle.setAttribute("aria-controls", `body-${key.number}`);
  card.append(drawHead(key), toggle);
  card.append(drawBody(key, card));
  showCard(key, card, false);
  return card;
}

function drawService(service) {
  const section = make("section");
  const keys = listed.keys.filter((key) => key.service === service).sort((left, right) => ORDER[left.account] - ORDER[right.account]);
  let place = "";
  section.append(make("h2", service));
  for (const key of keys) {
    if (key.account !== place) section.append(make("h3", PLACES[key.account]));
    place = key.account;
    section.append(drawCard(key));
  }
  return section;
}

function draw() {
  emptyAll();
  byId("summary").hidden = !listed;
  byId("again").hidden = false;
  byId("who").textContent = listed ? `Signed in as ${listed.email}` : "";
  if (!listed) return byId("list").replaceChildren();
  drawSummary();
  byId("list").replaceChildren(...[...new Set(listed.keys.map((key) => key.service))].map(drawService));
  setBusy(busy);
}

function current(number) {
  return listed && listed.keys.find((key) => key.number === number);
}

function nowWords(number) {
  const key = current(number);
  if (!key) return "";
  const stamp = key.set || key.removed ? `, ${stampWords(key)}` : "";
  return `${fullName(key)} is now: ${stateWord(key).toLowerCase()}${stamp}.`;
}

function doneWords(key, deed, logged) {
  const did = { set: `Saved. ${IN_USE}`, back: `The previous key is back. ${IN_USE}`, remove: `Removed. ${STOPPING}` }[deed];
  const late = logged ? "" : " Changed, but not yet in the log: the server writes it there at its next start. You do not need to do anything.";
  return `${fullName(key)}: ${did}${late}`;
}

async function conflict(key, run) {
  const list = await readList();
  const after = current(key.number);
  if (!list.read) return say(`${NOT_CHANGED}The list had changed. ${list.words}`, list.signIn);
  if (after && listed.run === run && after.change === key.change) {
    return say(`${NOT_CHANGED}The ${kindWord(key)}key is as it was before.`, false);
  }
  return say(`${NOT_CHANGED}The list was out of date (someone saved, or the server started again) and has been read again. `
    + `${nowWords(key.number)} Look before you try again.`, false);
}

async function lost(key, first) {
  const list = await readList();
  if (!list.read) return say(`${first} The list could not be read either. Load this page again, sign in if asked, and look at this key first.`, true);
  return say(`${first} The list has been read again. ${nowWords(key.number)} `
    + "If that does not show your change, wait a minute and read the list again before you try again.", true);
}

async function settle(key, deed, run, answer) {
  const body = answer.body;
  if (answer.status === 200 && isRow(body) && body.number === key.number && typeof body.logged === "boolean") {
    listed.keys = listed.keys.map((row) => (row.number === body.number ? body : row));
    draw();
    return say(doneWords(body, deed, body.logged), false);
  }
  if (answer.status === 409) return conflict(key, run);
  if (answer.status === 503 && body && body.unknown === true) {
    listed = null;
    draw();
    return say(`${fullName(key)}: ${UNKNOWN}`, false);
  }
  const refused = answer.status === 503 && body && Object.keys(body).length === 0 ? BUSY_SERVER : REFUSALS[answer.status];
  if (refused) return say(`${fullName(key)}: ${NOT_CHANGED}${refused}`, answer.status === 401 || answer.status === 403);
  if (answer.status === "redirect") {
    listed = null;
    draw();
    return say(`${fullName(key)}: ${SIGNED_AWAY}`, true);
  }
  return lost(key, `${fullName(key)}: ${NO_ANSWER}`);
}

async function change(key, deed, value) {
  if (busy || !listed) return;
  const run = listed.run;
  const tail = deed === "set" ? "" : `/${deed}`;
  emptyAll();
  if (!navigator.onLine) return say(`${fullName(key)}: ${OFFLINE}`, false);
  setBusy(true);
  say(`${fullName(key)}: sending. Keep this page open.`, false);
  const answer = await request(`/keys/${run}/${key.number}/${key.change}${tail}`, {
    method: deed === "set" ? "PUT" : "POST", headers: { "Content-Type": "text/plain" }, body: value,
  }, CHANGE_MS);
  await settle(key, deed, run, answer);
  setBusy(false);
}

async function refresh(asked) {
  if (busy) return;
  setBusy(true);
  say("", false);
  byId("answer").textContent = asked ? "Reading the list…" : "";
  const list = await readList();
  say(list.words || (asked ? "The list was read again." : ""), list.signIn);
  setBusy(false);
}

byId("again").addEventListener("click", () => refresh(true));
window.addEventListener("pagehide", emptyAll);
window.addEventListener("pageshow", (event) => {
  if (event.persisted) refresh(false);
});
refresh(false);
