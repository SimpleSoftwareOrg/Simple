const UNSURE = "Not known whether it was done. Look at the page before you press again.";
const NOT_SENT = "Nothing was sent. Try again.";
const ENDED = { "screens.keep": "Kept. Whoever may open it sees it now.", "screens.drop": "Discarded. You see what everybody has now." };
const LATER_MS = 1500;
let busy = false;

function element(tag, text, inside = []) {
  const el = document.createElement(tag);
  if (text) el.textContent = text;
  el.append(...inside);
  return el;
}
function asked(card) {
  return new Promise((done) => {
    const no = element("button", String(card.no ?? "Not now"));
    const yes = element("button", String(card.yes ?? "Yes"));
    const lines = [...(card.lines ?? []), ...(card.more ?? [])].map((l) => element("p", String(l)));
    const box = element("dialog", "", [element("h2", String(card.title ?? "")), element("div", "", lines), no, yes]);
    const end = (a) => (box.remove(), done(a));
    yes.disabled = true;
    setTimeout(() => (yes.disabled = false), Number(card.wait_ms) || LATER_MS);
    yes.addEventListener("click", () => end(true));
    no.addEventListener("click", () => end(false));
    box.addEventListener("cancel", () => end(false));
    document.body.append(box);
    box.showModal();
  });
}

async function send(body, { request, here }) {
  const { status, text } = await request("/press", new AbortController(), 0, JSON.stringify(here.me ? { ...body, who: here.me } : body));
  if (status === 413) return { status, outcome: "refused", words: "Too much to send. Nothing changed." };
  try { return { status, ...JSON.parse(text) }; } catch { return { status, outcome: "lost" }; }
}

function pressed({ name, context }) {
  const [, tap, number] = /^([a-z]+\.[a-z_]+)\.(\d+)$/.exec((name === "note.press" && context?.press) || "") ?? [];
  return tap ? { tap, fields: { number } } : { tap: name, fields: context ?? {} };
}

async function through(action, tools, put) {
  let data = await send({ ...pressed(action), number: tools.hex() }, tools);
  let sure = NOT_SENT;
  let card = null;
  await put("/faults", data.faults ?? {});
  while (data.outcome === "ask" || data.outcome === "early") {
    if (data.outcome === "ask") card = data;
    const yes = await asked(card);
    sure = yes ? UNSURE : "";
    data = await send(yes ? { yes: card.number } : { no: card.number }, tools);
  }
  return data.outcome === "lost" ? { ...data, words: sure } : data;
}

function unseen(data, id, block, lines) {
  if (data.outcome !== "faults" || !data.faults || !Array.isArray(lines)) return "";
  const pre = `/${block}/form/faults/`;
  const has = new Set();
  for (const line of lines) {
    let m;
    try { m = JSON.parse(line); } catch { continue; }
    const b = m.createSurface ?? m.updateComponents;
    if (b?.surfaceId === id) for (const p of b.components ?? []) {
      const a = p?.error?.["@path"];
      if (p?.component === "FormItem" && a?.startsWith?.(pre)) has.add(a.slice(pre.length));
    }
  }
  return Object.entries(data.faults).filter(([k, v]) => v && !has.has(k)).map(([k, v]) => `${k}: ${v}`).join(" ");
}

export async function fill(action, tools) {
  if (busy || pressed(action).tap === "note.press") return;
  busy = true;
  const block = String(action.sourceComponentId).split("__")[0];
  const put = (p, v) =>
    tools.feed([JSON.stringify({ version: "1.0", updateDataModel: { surfaceId: action.surfaceId, path: `/${block}/form${p}`, value: v } })]);
  try {
    const data = await through(action, tools, put);
    if (data.outcome === "done") await put("", {});
    const ended = data.outcome === "done" ? ENDED[pressed(action).tap] : undefined;
    if (data.outcome === "done") await tools.look(ended ? tools.here.at.replace(/[?,]try=[\w.]+$/, "") : undefined);
    const words = [data.words, unseen(data, action.surfaceId, block, tools.here?.lines)].filter(Boolean).join(" ");
    if (data.status === 401) tools.over(data.status);
    else if (ended) tools.noted("left", ended);
    else if (words && data.outcome !== "closed") tools.noted("refused", words.slice(0, 400));
  } finally { busy = false; }
}
