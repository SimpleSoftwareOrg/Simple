import { openShell, read, reload, request, say, set } from "/keys/shell.js";

const LIST_MS = 20000;
const CHANGE_MS = 30000;
const MOST_CHARACTERS = 1024;
const WHEN = { day: "numeric", month: "short", year: "numeric", hour: "2-digit", minute: "2-digit" };
const ACCOUNTS = ["test", "live", "staff", "none"];

const RUNNER = "tell the person who runs the server";
const REPLACING = "Saving replaces the live key. The next live post uses the new one. "
  + "If it is wrong, live posts stop until a working key is set and the channel is switched on again.";
const IN_USE = "The next post uses it. If the channel was stopped, switch it on again in Claude.";
const STOPPING = "Posts stop. To start again, set a new key and switch the channel on again in Claude.";
const STAFF_IN_USE = "The next message to your staff group uses it.";
const STAFF_STOPPING = "Messages to your staff group stop. Set a new key, then ask Claude whether they are on. Posts go on.";
const NOT_CHANGED = "Nothing was changed. ";
const WRONG_REQUEST = `The server refused the way this page sent it. Load this page again; if it happens again, ${RUNNER}.`;
const REFUSALS = {
  400: "The server could not read what was sent. Load this page again and try once more.",
  401: `Your sign-in has ended. Sign in again, then try once more. If this comes back, ${RUNNER}.`,
  403: "This sign-in is not allowed to change keys. Sign in with an owner’s account.",
  404: "The server does not know this key. Load this page again.",
  405: WRONG_REQUEST,
  411: WRONG_REQUEST,
  412: "The live bot, the test bot and the staff bot must be three different bots. This key belongs to a bot that already has another task here.",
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

const AGAIN = "/keys/screen/again";

let rows = [];
let run = "";
let drawn = false;
let busy = false;
let asked = null;

const byId = (name) => document.getElementById(name);

const inUse = (key) => (key.account === "staff" ? STAFF_IN_USE : IN_USE);
const stopping = (key) => (key.account === "staff" ? STAFF_STOPPING : STOPPING);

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

function kindWord(key) {
  return key.account === "none" ? "" : `${key.account} `;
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

function current(number) {
  return rows.find((key) => key.number === number);
}

function named(number, title) {
  const key = current(number);
  return key ? fullName(key) : title;
}

function setHint(words, wrong) {
  const hint = byId("hint");
  hint.textContent = words;
  hint.classList.toggle("wrong", wrong);
  byId("value").setAttribute("aria-invalid", String(wrong));
}

function tell(words, signIn) {
  const end = words.indexOf(". ") + 1 || words.length;
  return say(words.slice(0, end), words.slice(end).trim(), signIn);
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
    && [row.service, row.title, row.hint, row.account, row.form].every((word) => typeof word === "string") && ACCOUNTS.includes(row.account);
}

function isList(body) {
  return Boolean(body) && typeof body.run === "string" && /^[0-9a-f]{32}$/.test(body.run) && Array.isArray(body.keys) && body.keys.every(isRow);
}

function failure(status) {
  return { read: false, signIn: SIGN_IN_AGAIN.includes(status), words: LIST_FAILURES[status] || LIST_FAILURES.other };
}

async function readList() {
  const answer = await request("/keys/list", {}, LIST_MS);
  const body = parsed(answer.text);
  if (answer.status !== 200 || !isList(body)) return failure(answer.status);
  rows = body.keys;
  run = body.run;
  return { read: true, signIn: false, words: "" };
}

async function redraw() {
  const status = await read(drawn ? AGAIN : "/keys/screen");
  if (status !== 200) return failure(status);
  drawn = true;
  return { read: true, signIn: false, words: "" };
}

async function refresh(again) {
  if (busy) return;
  busy = true;
  if (again) await say("Reading the list…", "", false);
  await readList();
  const screen = await redraw();
  await tell(screen.words || (again ? "The list was read again." : ""), screen.signIn);
  busy = false;
}

function nowWords(number) {
  const key = current(number);
  if (!key) return "";
  const stamp = key.set || key.removed ? `, ${stampWords(key)}` : "";
  return `${fullName(key)} is now: ${stateWord(key).toLowerCase()}${stamp}.`;
}

function doneWords(key, deed, logged) {
  const did = { set: `Saved. ${inUse(key)}`, back: `The previous key is back. ${inUse(key)}`, remove: `Removed. ${stopping(key)}` }[deed];
  const late = logged ? "" : " Changed, but not yet in the log: the server writes it there at its next start. You do not need to do anything.";
  return `${fullName(key)}: ${did}${late}`;
}

async function conflict(sent) {
  const list = await readList();
  const after = current(sent.number);
  if (!list.read) return [`${NOT_CHANGED}The list had changed. ${list.words}`, list.signIn];
  if (after && run === sent.run && after.change === sent.change) {
    return [`${NOT_CHANGED}The ${kindWord(after)}key is as it was before.`, false];
  }
  return [`${NOT_CHANGED}The list was out of date (someone saved, or the server started again) and has been read again. `
    + `${nowWords(sent.number)} Look before you try again.`, false];
}

async function lost(sent, first) {
  const list = await readList();
  if (!list.read) return [`${first} The list could not be read either. Load this page again, sign in if asked, and look at this key first.`, true];
  return [`${first} The list has been read again. ${nowWords(sent.number)} `
    + "If that does not show your change, wait a minute and read the list again before you try again.", true];
}

async function outcome(sent, answer) {
  const body = parsed(answer.text);
  if (answer.status === 200 && isRow(body) && body.number === sent.number && typeof body.logged === "boolean") {
    rows = rows.map((row) => (row.number === body.number ? body : row));
    return [doneWords(body, sent.deed, body.logged), false];
  }
  if (answer.status === 409) return conflict(sent);
  if (answer.status === 503 && body && body.unknown === true) return [`${sent.name}: ${UNKNOWN}`, false];
  const refused = answer.status === 503 && body && Object.keys(body).length === 0 ? BUSY_SERVER : REFUSALS[answer.status];
  if (refused) return [`${sent.name}: ${NOT_CHANGED}${refused}`, answer.status === 401 || answer.status === 403];
  if (answer.status === "redirect") {
    await set("/keys", []);
    return [`${sent.name}: ${SIGNED_AWAY}`, true];
  }
  return lost(sent, `${sent.name}: ${NO_ANSWER}`);
}

async function change(sent, value) {
  if (busy) return;
  if (!navigator.onLine) {
    await tell(`${sent.name}: ${OFFLINE}`, false);
    return;
  }
  busy = true;
  const tail = sent.deed === "set" ? "" : `/${sent.deed}`;
  const sending = request(`/keys/${sent.run}/${sent.number}/${sent.change}${tail}`, {
    method: sent.deed === "set" ? "PUT" : "POST", headers: { "Content-Type": "text/plain" }, body: value,
  }, CHANGE_MS);
  await say("Saving…", "Keep this page open.", false);
  const [words, signIn] = await outcome(sent, await sending);
  await redraw();
  await tell(words, signIn);
  busy = false;
}

function leave() {
  byId("value").value = "";
  if (byId("sheet").open) byId("sheet").close();
}

function openSheet(context) {
  const key = current(context.number);
  const live = Boolean(key) && key.set && key.account === "live";
  asked = { run: context.run, number: context.number, change: context.change, deed: "set", form: context.form, hint: key ? key.hint : "" };
  asked.name = named(context.number, context.title);
  byId("sheet-title").textContent = `Paste the ${key ? shortName(key) : context.title}`;
  byId("field-name").textContent = `Paste the ${key ? shortName(key) : context.title} here`;
  byId("sheet-note").textContent = live ? REPLACING : context.note;
  byId("save").textContent = key ? `${key.set ? "Replace" : "Save"} ${shortName(key)}` : "Save key";
  byId("value").value = "";
  setHint(asked.hint, false);
  byId("sheet").showModal();
  byId("value").focus();
}

function send(event) {
  event.preventDefault();
  const field = byId("value");
  const value = field.value;
  if (value === "" || formProblem(asked.form, value)) {
    setHint(value === "" ? "Nothing was sent: paste the key first." : `Nothing was sent. ${formProblem(asked.form, value)}`, true);
    field.focus();
    return;
  }
  field.value = "";
  byId("sheet").close();
  change(asked, value);
}

function typed() {
  const told = hintFor(asked, byId("value").value);
  setHint(told.words, told.wrong);
}

function closed() {
  byId("value").value = "";
  byId("screen").focus();
}

function raise() {
  const view = window.visualViewport;
  byId("sheet").style.setProperty("--keyboard", `${Math.max(0, window.innerHeight - view.height - view.offsetTop)}px`);
}

const deeds = {
  paste: (context) => {
    if (!busy) openSheet(context);
  },
  show: ({ at, ...value }) => {
    if (!busy) set(at, { open: true, ...value });
  },
  change: ({ run: sentRun, number, change: revision, deed }) => {
    if (busy) return;
    set("/ask", { open: false });
    change({ run: sentRun, number, change: revision, deed, name: named(number, "This key") }, "");
  },
  reload: () => refresh(true),
  signin: () => reload(),
};

byId("value").addEventListener("input", typed);
byId("cancel").addEventListener("click", () => byId("sheet").close());
byId("sheet").addEventListener("close", closed);
byId("paste").addEventListener("submit", send);
window.visualViewport.addEventListener("resize", raise);
window.addEventListener("pagehide", leave);
window.addEventListener("pageshow", (event) => {
  if (event.persisted) refresh(false);
});

await openShell("keys", deeds, byId("value"), ["keys", "ask"]);
await refresh(false);
