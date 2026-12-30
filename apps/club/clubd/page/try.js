const LOW = 500;

const opened = new Set();
let here = null;
let feed = null;
let all = true;

const low = () => innerHeight < LOW;
const model = (surfaceId, path, value) => JSON.stringify({ version: "1.0", updateDataModel: { surfaceId, path, value } });

function resized() {
  const page = here();
  if (!page?.stamp || !page.at.includes("try=")) return;
  const now = !low() || opened.has(page.surface);
  if (now !== all) feed([model(page.surface, "/try/all", now)]);
  all = now;
}

function fitted({ surface, how }) {
  if (how === "stay") return [];
  opened.delete(surface);
  all = !low();
  return all ? [] : [model(surface, "/try/all", false)];
}

function turned(page, pages, drop) {
  const { surface } = pages.pop();
  const lower = pages.splice(0, pages.length, page);
  const { components, dataModel } = page.lines.map((line) => JSON.parse(line).createSurface).find(Boolean);
  const values = Object.entries(dataModel).filter(([name]) => name !== "try" && name !== "answers");
  page.surface = surface;
  const update = JSON.stringify({ version: "1.0", updateComponents: { surfaceId: surface, components } });
  return [...values.map(([name, value]) => model(surface, `/${name}`, value)), update, ...lower.map(drop)];
}

function listed(open) {
  const { surface } = here();
  if (open) opened.delete(surface);
  else opened.add(surface);
  all = !open || !low();
  feed([model(surface, "/try", { open: !open, all })]);
}

export function begin(top, send) {
  if (!feed) addEventListener("resize", resized);
  here = top;
  feed = send;
  return { fitted, turned, listed };
}
