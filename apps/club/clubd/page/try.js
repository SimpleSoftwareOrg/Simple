const LOW = 500;
const REST = 400;
const LINE = 24;
const GAP = 8;
const LETTER = 8;
const SIDES = 64;
const PAGE = ["_scroll", "_wide"];
const SHARES = { _try: 2, _try__list: 1, _try__lines: 1 };
const PARTS = ["root", ...Object.keys(SHARES)];
const FULL = "";

const held = new Map();
let here = null;
let feed = null;

const low = () => innerHeight < LOW;
const model = (surfaceId, path, value) => JSON.stringify({ version: "1.0", updateDataModel: { surfaceId, path, value } });
const update = (surfaceId, components) => JSON.stringify({ version: "1.0", updateComponents: { surfaceId, components } });
const created = (page) => page.lines.map((line) => JSON.parse(line).createSurface).find(Boolean);
const named = (components) => PARTS.map((id) => components.find((one) => one.id === id)).filter(Boolean);

function began(page) {
  const { components, dataModel } = created(page);
  const why = components.find(({ id }) => id === "_try__why");
  return { form: FULL, parts: named(components), texts: [...(dataModel._?.try ?? []), why ?? { text: "" }].map(({ text }) => text) };
}

function shaped([root, ...list], form) {
  const children = root.children.filter((id) => form !== "alone" || !PAGE.includes(id));
  return [{ ...root, children }, ...list.map((one) => (form === FULL ? one : { ...one, weight: SHARES[one.id] }))];
}

function shape({ open, texts }) {
  const lines = texts.map((text) => Math.ceil((text.length * LETTER) / (innerWidth - SIDES)) * LINE + GAP);
  if (!open) return FULL;
  if (low()) return "alone";
  return lines.reduce((sum, line) => sum + line, REST) > innerHeight ? "half" : FULL;
}

function settled(surface) {
  const one = held.get(surface);
  const lines = [];
  if (!one) return lines;
  const all = !low() || one.open;
  const form = shape(one);
  if (all !== one.all) lines.push(model(surface, "/try/all", all));
  if (form !== one.form && one.parts.length === PARTS.length) lines.push(update(surface, shaped(one.parts, form)));
  Object.assign(one, { all, form });
  return lines;
}

function resized() {
  const lines = settled(here()?.surface);
  if (lines.length) feed(lines);
}

function fitted(page) {
  if (page.how !== "stay") held.set(page.surface, { open: false, all: true, ...began(page) });
  return settled(page.surface);
}

function turned(page, pages, drop) {
  const { surface } = pages.pop();
  const lower = pages.splice(0, pages.length, page);
  const { components, dataModel } = created(page);
  const values = Object.entries(dataModel).filter(([name]) => name !== "try" && name !== "answers");
  page.surface = surface;
  held.set(surface, { open: false, all: true, ...held.get(surface), ...began(page) });
  const lines = values.map(([name, value]) => model(surface, `/${name}`, value));
  return [...lines, update(surface, components), ...settled(surface), ...lower.map(drop)];
}

function listed(open) {
  const { surface } = here();
  const one = held.get(surface);
  if (!one) return;
  one.open = !open;
  feed([model(surface, "/try/open", !open), ...settled(surface)]);
}

export function begin(top, send) {
  if (!feed) addEventListener("resize", resized);
  here = top;
  feed = send;
  return { fitted, turned, listed };
}
