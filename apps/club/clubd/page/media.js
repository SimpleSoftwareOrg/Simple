"use strict";

const PART_BYTES = 1048576;
const MOST_BYTES = { image: 8 * PART_BYTES, video: 64 * PART_BYTES };
const TRIES = 4;
const WAIT_MS = 2000;
const LOOK_FIRST = "The end was not confirmed. The file may have been added: look at the case before you send it again.";
const SIGNED_OUT = "You are signed out. Load this page again.";
const REFUSALS = {
  401: SIGNED_OUT,
  403: SIGNED_OUT,
  404: "Not found, or you may not add files to this case.",
  409: "Some parts did not arrive. Send the file again.",
  413: "This file is too large.",
  415: "Only JPEG, PNG and WebP pictures and MP4 or WebM videos can be added.",
  429: "Too many requests. Wait a minute and try again.",
  503: "The server is busy. Try again in a moment.",
  507: "There is no room for more files. Tell the owner.",
};
const STYLE = `
:root { color-scheme: light dark; }
body { font: 1.05rem/1.45 system-ui, sans-serif; margin: 0; }
main { max-width: 32rem; margin: 0 auto; padding: 1rem; }
form { border: 1px solid #8886; border-radius: .75rem; padding: 0 1rem 1rem; margin: 1rem 0; }
h1 { font-size: 1.5rem; } h2 { font-size: 1.15rem; }
label { display: block; margin: .75rem 0 .25rem; }
input, button { font: inherit; box-sizing: border-box; width: 100%; min-height: 2.75rem; }
button { margin-top: 1rem; } progress { width: 100%; margin-top: 1rem; }
`;

const byId = (name) => document.getElementById(name);
const pause = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

class Refused extends Error {}

function refusal(status) {
  return new Refused(REFUSALS[status] || `Not possible (${status}). Try again later.`);
}

function numberIn(field) {
  const value = Number(byId(field).value.trim());
  return Number.isInteger(value) && value > 0 && value <= 4294967295 ? value : 0;
}

async function ask(path, options) {
  const answer = await fetch(path, { credentials: "same-origin", redirect: "manual", cache: "no-store", ...options });
  if (answer.type === "opaqueredirect") throw new Refused(SIGNED_OUT);
  return answer;
}

function send(method, path, body, json) {
  return ask(path, { method, body, headers: json ? { "Content-Type": "application/json" } : {} });
}

async function sendAgain(method, path, body, json) {
  for (let attempt = 1; ; attempt++) {
    let answer = null;
    try {
      answer = await send(method, path, body, json);
    } catch (error) {
      if (error instanceof Refused) throw error;
      if (attempt === TRIES) throw new Refused("The connection was lost. Send the file again.");
    }
    if (answer && answer.ok) return answer.json();
    if (answer && (answer.status !== 503 || attempt === TRIES)) throw refusal(answer.status);
    await pause(WAIT_MS * attempt);
  }
}

async function finish(upload) {
  for (let attempt = 1; ; attempt++) {
    let answer = null;
    try {
      answer = await send("POST", `/media/${upload}/done`, "{}", true);
      if (answer.ok) return await answer.json();
    } catch (error) {
      throw error instanceof Refused ? error : new Refused(LOOK_FIRST);
    }
    const unsure = [404, 409, 503].includes(answer.status);
    if (!unsure) throw refusal(answer.status);
    if (answer.status !== 503 || attempt === TRIES) throw new Refused(LOOK_FIRST);
    await pause(WAIT_MS * attempt);
  }
}

async function addFile(caseNumber, file) {
  const kind = file.type.startsWith("video/") ? "video" : "image";
  if (file.size === 0) throw new Refused("This file is empty.");
  if (file.size > MOST_BYTES[kind]) throw refusal(413);
  const asked = JSON.stringify({ kind, bytes: file.size, scope: "case", case: caseNumber });
  const opened = await sendAgain("POST", "/media/open", asked, true);
  for (let part = 0; part < opened.parts; part++) {
    const first = part * PART_BYTES;
    await sendAgain("PUT", `/media/${opened.upload}/${part}`, file.slice(first, first + PART_BYTES), false);
    byId("sent").value = (part + 1) / opened.parts;
  }
  return (await finish(opened.upload)).media;
}

async function openFile(number) {
  const path = `/media/${number}`;
  const answer = await ask(path, { headers: { Range: "bytes=0-0" } });
  if (answer.status === 404) throw new Refused("No such file, or you may not see it.");
  if (!answer.ok) throw refusal(answer.status);
  location.assign(path);
}

function onSubmit(form, note, work) {
  byId(form).addEventListener("submit", async (event) => {
    const button = byId(form).querySelector("button");
    event.preventDefault();
    button.disabled = true;
    byId(note).textContent = "One moment…";
    try {
      byId(note).textContent = await work();
    } catch (error) {
      byId(note).textContent = error instanceof Refused ? error.message : "The connection was lost. Try again.";
    }
    button.disabled = false;
  });
}

async function view() {
  const number = numberIn("file-number");
  if (number === 0) throw new Refused("Give the number of the file, as the case shows it.");
  await openFile(number);
  return "The file is being downloaded.";
}

async function add() {
  const caseNumber = numberIn("case-number");
  const file = byId("chosen").files[0];
  if (caseNumber === 0 || !file) throw new Refused("Give the long number of the case and choose a file.");
  byId("sent").value = 0;
  byId("sent").hidden = false;
  try {
    const media = await addFile(caseNumber, file);
    byId("chosen").value = "";
    return `Added as file ${media}.`;
  } finally {
    byId("sent").hidden = true;
  }
}

function dress() {
  if (!("adoptedStyleSheets" in document)) return;
  const sheet = new CSSStyleSheet();
  sheet.replaceSync(STYLE);
  document.adoptedStyleSheets = [sheet];
}

dress();
onSubmit("view", "view-note", view);
onSubmit("add", "add-note", add);
