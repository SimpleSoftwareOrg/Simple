const NAME_MOST = 40;
const ACT_NUM = /^[1-9][0-9]{0,18}$/;
const INVITE_CODE = /^[A-Za-z0-9_-]{43}$/;
const BASE64URL = /^[A-Za-z0-9_-]+$/;
const PLACE = /^\/(?![/\\])[\x21-\x7e]*$/;
const ENCODER = new TextEncoder();

const WORDS = {
  none: "This browser cannot use passkeys. Open this page in a current Safari, Chrome, Edge or Firefox.",
  stopped: "You stopped, so nothing was done. You can try again.",
  late: "That took too long, so nothing was done. Try again.",
  known: "This device already has a passkey for you.",
  other: "The passkey could not be used. Nothing was done.",
  changed: "This question has changed. Read it again before you agree.",
  agreed: "You agreed. There is nothing more to do here.",
  refused: "You refused. It will not be done.",
  nothing: "Nothing waits for you.",
  badcode: "This invitation link is not complete. Ask for a new one.",
  longname: "This is empty, or it has the wrong length.",
  copied: "The link is copied.",
  copy: "Copying did not work. The link is selected: copy it yourself.",
  bad: "This was not accepted. It may be wrong, used or over. Nothing was done.",
  signin: "Sign in first.",
  forbidden: "You may not do this.",
  gone: "This question is over, or it does not exist. Nothing more can be done here.",
  many: "Too many tries. Wait 10 minutes, then try again.",
  later: "The server cannot do this now. Wait a minute, then try again.",
  noanswer: "No answer came. Check your connection and try again.",
  afterfinish: "No answer came, so it is not known whether it counted. Load this page again and look.",
  afteradd: "No answer came, so it is not known whether the passkey was made. Try to sign in. If that does not work, open this page or your link again.",
  nolink: "The invitation may have been made, but its link cannot be shown. If it is in the list of invitations, withdraw it. Then make a new one.",
};

const byId = (name) => document.getElementById(name);
const byteLen = (text) => ENCODER.encode(text).length;
const isObj = (val) => Boolean(val) && typeof val === "object" && !Array.isArray(val);
const isStr = (val) => typeof val === "string";
const isInt = (val) => typeof val === "number" && Number.isSafeInteger(val);
const isB64 = (val) => isStr(val) && BASE64URL.test(val);
const isStrList = (val) => Array.isArray(val) && val.every(isStr);
const isB64List = (val) => Array.isArray(val) && val.every(isB64);
const withAct = (start, act) => start + ',"act":' + act + "}";
const safe = (next) => (typeof next === "string" && PLACE.test(next) ? next : "/");
const fill = (node, words) => { node.textContent = words; };
const put = (name, words) => fill(byId(name), words);
const keyList = (ids) => ids.map((id) => ({ type: "public-key", id: bytes(id) }));
const untilText = (sec) => new Date(sec * 1000).toLocaleString("en-GB");
const shown = (body) => JSON.stringify([body.text, body.beside, body.asker, body.until]);
const isNext = (body) => isObj(body) && (body.next === undefined || isStr(body.next));
const isBegin = (body) => isObj(body) && isB64(body.challenge) && isStr(body.rpId) && body.rpId !== "" && isInt(body.timeout) && body.timeout > 0 && isB64List(body.allow);
const isAct = (body) => isBegin(body) && isStr(body.text) && isStrList(body.beside) && isStr(body.asker) && isInt(body.until);
const isAdd = (body) => isObj(body) && isB64(body.challenge) && isStr(body.rpId) && body.rpId !== "" && isObj(body.user) && isB64(body.user.id) && isStr(body.user.name) && isB64List(body.exclude);
const isActRow = (row) => isObj(row) && isStr(row.act) && ACT_NUM.test(row.act) && isStr(row.text) && isStr(row.asker) && isInt(row.until);
const isList = (body) => isObj(body) && Array.isArray(body.acts) && body.acts.every(isActRow);

function bytes(text) {
  const raw = atob(text.replace(/-/g, "+").replace(/_/g, "/"));
  const out = new Uint8Array(raw.length);
  for (let idx = 0; idx < raw.length; idx++) out[idx] = raw.charCodeAt(idx);
  return out;
}

function signs(buffer) {
  const view = new Uint8Array(buffer);
  let raw = "";
  for (let idx = 0; idx < view.length; idx++) raw += String.fromCharCode(view[idx]);
  return btoa(raw).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/g, "");
}

function faultWords(fault, spent, limit) {
  if (fault && fault.name === "InvalidStateError") return WORDS.known;
  if (!fault || fault.name !== "NotAllowedError") return WORDS.other;
  return spent >= limit ? WORDS.late : WORDS.stopped;
}

const asAct = (text) => BigInt(text);
function compareAct(left, right) {
  const first = asAct(left.act);
  const second = asAct(right.act);
  return first < second ? -1 : first > second ? 1 : 0;
}

function ownInviteLink(link) {
  try {
    const parsed = new URL(link);
    return parsed.origin === location.origin && parsed.pathname === "/door/add";
  } catch { return false; }
}

const noted = new Map();
const buttons = Array.from(document.querySelectorAll("button"));
for (const button of buttons) noted.set(button.id, !button.disabled);
let working = false;

function may(name, yes) {
  noted.set(name, yes);
  const button = byId(name);
  if (button) button.disabled = working || !yes;
}

function busy(on) {
  working = on;
  for (const button of buttons) button.disabled = on || !noted.get(button.id);
}

function say(words, href = "", show = false) {
  put("say", words);
  const link = byId("next");
  if (show) link.href = safe(href);
  link.hidden = !show;
}

async function runWork(work) {
  if (working) return;
  busy(true);
  try { await work(); }
  catch (fault) { say(fault && fault.name === "TypeError" ? WORDS.none : WORDS.later); }
  finally { busy(false); }
}

async function request(method, path, text) {
  const opt = { method, credentials: "same-origin", redirect: "error", cache: "no-store", referrerPolicy: "same-origin", signal: AbortSignal.timeout(30000) };
  if (method === "POST") { opt.headers = { "Content-Type": "application/json" }; opt.body = text; }
  try {
    const res = await fetch(path, opt);
    let body = res.status === 200 ? null : {};
    try { const json = await res.json(); body = isObj(json) ? json : body; } catch {}
    return { status: res.status, body };
  } catch { return { status: 0, body: {} }; }
}

const post = (path, text) => request("POST", path, text);

function report(status, body, zero = "noanswer") {
  if (status === 0) return say(WORDS[zero], "/door", zero === "afteradd");
  if (status === 400) return say(WORDS.bad);
  if (status === 401) return say(WORDS.signin, "/door", true);
  if (status === 403) return say(isObj(body) && isStr(body.text) && body.text ? body.text : WORDS.forbidden);
  if (status === 404) return say(WORDS.gone);
  if (status === 409) return say(WORDS.changed);
  if (status === 429) return say(WORDS.many);
  return say(WORDS.later);
}

async function call(path, text, check, zero = "noanswer", closeOn404 = false) {
  const res = await post(path, text);
  if (res.status !== 200) {
    if (closeOn404 && res.status === 404) { may("go", false); may("refuse", false); }
    report(res.status, res.body, zero);
    return null;
  }
  if (!check(res.body)) { say(WORDS.later); return null; }
  return res.body;
}

function finishBody(key) {
  const res = key.response;
  return JSON.stringify({ id: key.id, clientData: signs(res.clientDataJSON), authData: signs(res.authenticatorData), signature: signs(res.signature), user: res.userHandle ? signs(res.userHandle) : "" });
}

async function touch(create, publicKey, limit) {
  const started = performance.now();
  try {
    const key = await (create ? navigator.credentials.create({ publicKey }) : navigator.credentials.get({ publicKey }));
    return { key, words: "" };
  } catch (fault) {
    return { key: null, words: faultWords(fault, performance.now() - started, limit) };
  }
}

const getTouch = (body, allow) => touch(false, { challenge: bytes(body.challenge), rpId: body.rpId, timeout: body.timeout, userVerification: "required", allowCredentials: allow }, body.timeout);
const createTouch = (body) => touch(true, { challenge: bytes(body.challenge), rp: { id: body.rpId, name: body.rpId }, user: { id: bytes(body.user.id), name: body.user.name, displayName: body.user.name }, pubKeyCredParams: [{ type: "public-key", alg: -7 }], authenticatorSelection: { residentKey: "required", requireResidentKey: true, userVerification: "required" }, attestation: "none", timeout: 300000, excludeCredentials: keyList(body.exclude) }, 300000);

function showAct(body) {
  put("text", body.text);
  const list = byId("beside");
  list.replaceChildren();
  for (const line of body.beside) { const item = document.createElement("li"); fill(item, line); list.appendChild(item); }
  put("asker", body.asker);
  put("until", untilText(body.until));
  byId("act").hidden = false;
}

async function startSignin(able) {
  if (!able) return say(WORDS.none);
  may("go", true);
  byId("go").addEventListener("click", () => runWork(async () => {
    say("");
    const began = await call("/door/begin", JSON.stringify({ for: "signin" }), isBegin);
    if (!began) return;
    const got = await getTouch(began, []);
    if (!got.key) return say(got.words);
    const done = await call("/door/finish", finishBody(got.key), isNext, "afterfinish");
    if (done) location.replace(safe(done.next));
  }));
}

async function startAct(able) {
  const prefix = "/door/act/";
  const act = location.pathname.startsWith(prefix) ? location.pathname.slice(prefix.length) : "";
  if (!ACT_NUM.test(act)) return say(WORDS.gone);
  let last = await call("/door/begin", withAct('{"for":"act"', act), isAct);
  if (!last) return;
  showAct(last);
  may("refuse", true);
  if (able) may("go", true); else say(WORDS.none);
  byId("go").addEventListener("click", () => runWork(async () => {
    say("");
    const now = await call("/door/begin", withAct('{"for":"act"', act), isAct, "noanswer", true);
    if (!now) return;
    if (shown(now) !== shown(last)) { last = now; showAct(last); return say(WORDS.changed); }
    if (now.allow.length === 0) return say(WORDS.later);
    const got = await getTouch(now, keyList(now.allow));
    if (!got.key) return say(got.words);
    const done = await call("/door/finish", finishBody(got.key), isNext, "afterfinish", true);
    if (!done) return;
    may("go", false); may("refuse", false);
    say(WORDS.agreed, done.next || "", isStr(done.next));
  }));
  byId("refuse").addEventListener("click", () => runWork(async () => {
    say("");
    const done = await call(prefix + act + "/refuse", "{}", isObj, "afterfinish", true);
    if (!done) return;
    may("go", false); may("refuse", false);
    say(WORDS.refused);
  }));
}

function readAddPlan() {
  const fragment = location.hash.slice(1);
  if (fragment !== "") {
    history.replaceState(null, "", "/door/add");
    return { way: "invite", code: fragment, act: "" };
  }
  const params = new URLSearchParams(location.search);
  if (params.has("act")) return { way: "second", code: "", act: params.get("act") || "" };
  if (params.get("for") === "second") return { way: "second_ask", code: "", act: "" };
  return { way: "code", code: "", act: "" };
}

function checkAdd(plan) {
  const name = byId("name").value.trim();
  const address = byId("address").value.trim();
  const code = byId("code").value.trim();
  if (plan.way !== "second_ask" && (byteLen(name) < 1 || byteLen(name) > NAME_MOST)) return null;
  if (plan.way === "code") {
    if (byteLen(address) < 1 || byteLen(address) > 254 || code.length !== 8) return null;
    return { body: JSON.stringify({ way: "code", address, code }), name };
  }
  if (plan.way === "invite") return { body: JSON.stringify({ way: "invite", code: plan.code }), name };
  if (plan.way === "second") return { body: withAct('{"way":"second"', plan.act), name };
  return { body: JSON.stringify({ way: "second" }), name: "" };
}

async function startAdd(able) {
  const plan = readAddPlan();
  window.addEventListener("hashchange", () => location.reload());
  if (!able) return say(WORDS.none);
  if (plan.way === "invite" && !INVITE_CODE.test(plan.code)) return say(WORDS.badcode);
  if (plan.way === "second" && !ACT_NUM.test(plan.act)) return say(WORDS.gone);
  if (plan.way === "second_ask") byId("device").hidden = true;
  else if (plan.way === "code") byId("by-code").hidden = false;
  may("go", true);
  byId("form").addEventListener("submit", (event) => {
    event.preventDefault();
    runWork(async () => {
      say("");
      const checked = checkAdd(plan);
      if (!checked) return say(WORDS.longname);
      const isSecondAsk = plan.way === "second_ask";
      const began = await call("/door/add/begin", checked.body, isSecondAsk ? (body) => isObj(body) && isStr(body.act) && ACT_NUM.test(body.act) : isAdd);
      if (!began) return;
      if (isSecondAsk) return location.assign("/door/act/" + began.act);
      const got = await createTouch(began);
      if (!got.key) return say(got.words);
      const res = got.key.response;
      const done = await call("/door/add/finish", JSON.stringify({ id: got.key.id, clientData: signs(res.clientDataJSON), authData: signs(res.getAuthenticatorData()), name: checked.name }), isNext, "afteradd");
      if (done) location.replace(safe(done.next));
    });
  });
}

async function loadWaiting() {
  say("");
  const res = await request("GET", "/door/waiting/list", "");
  if (res.status !== 200) return report(res.status, res.body);
  if (!isList(res.body)) return say(WORDS.later);
  const list = byId("list");
  list.replaceChildren();
  for (const row of res.body.acts.slice().sort(compareAct)) {
    const item = document.createElement("li");
    const link = document.createElement("a");
    link.href = "/door/act/" + row.act;
    fill(link, row.text);
    const meta = document.createElement("span");
    meta.className = "meta";
    fill(meta, row.asker + " · " + untilText(row.until));
    item.append(link, meta);
    list.appendChild(item);
  }
  if (res.body.acts.length === 0) say(WORDS.nothing);
}

async function startWaiting() {
  byId("go").addEventListener("click", () => runWork(loadWaiting));
  await loadWaiting();
}

async function startInvite() {
  const linkInput = byId("link");
  window.addEventListener("pagehide", () => { linkInput.value = ""; });
  byId("copy").addEventListener("click", () => runWork(async () => {
    try { await navigator.clipboard.writeText(linkInput.value); say(WORDS.copied); }
    catch { linkInput.focus(); linkInput.select(); say(WORDS.copy); }
  }));
  byId("form").addEventListener("submit", (event) => {
    event.preventDefault();
    runWork(async () => {
      say("");
      const address = byId("address").value.trim();
      const name = byId("name").value.trim();
      if (byteLen(address) < 1 || byteLen(address) > 254 || byteLen(name) > 128) return say(WORDS.longname);
      const res = await post("/door/invite", JSON.stringify({ address, name }));
      if (res.status !== 200) return report(res.status, res.body, "nolink");
      if (!isObj(res.body) || !isStr(res.body.link) || !ownInviteLink(res.body.link)) return say(WORDS.nolink);
      linkInput.value = res.body.link;
      byId("form").hidden = true;
      byId("made").hidden = false;
    });
  });
}

const starters = { signin: startSignin, act: startAct, add: startAdd, waiting: startWaiting, invite: startInvite };
const starter = starters[document.body.dataset.page];
if (starter) await runWork(() => starter(Boolean(window.PublicKeyCredential)));
