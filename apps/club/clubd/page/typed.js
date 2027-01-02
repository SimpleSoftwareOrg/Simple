// What a person is typing stays while the values around it are renewed: the fields of a form (/<block>/form/...) and the fields inside
// the rows of a list (/<block>/<source>/rows/<place>/<field>), which belong to the `id` of their row and not to its place.
const LEFT_MOST = 64, LEFT_BYTES = 64;
const PHONES_OWN = new Set(["nav", "answers", "try"]), TYPED = "form";
const TYPED_IN = /"@path":"\/([^"\/]+)\/form\//g;
const ROW_LIST = /^\/([^/]+)\/([^/]+)\/rows$/;
const FIELDS = new Set(["TextField", "MoneyInput", "Select", "CheckBox", "DateTimeInput"]);
const HAS_ROW = { "@call": "required", args: { value: { "@path": "id" } } };

const isObject = (value) => Boolean(value && typeof value === "object" && !Array.isArray(value));
const escaped = (name) => String(name).replace(/~/g, "~0").replace(/\//g, "~1");
const plain = (name) => name.replace(/~1/g, "/").replace(/~0/g, "~");
const namesOf = (path) => path.slice(1).split("/").map(plain);
const isSame = (first, second) => JSON.stringify(first) === JSON.stringify(second);
const valueLine = (surfaceId, path, value = null) => JSON.stringify({ version: "1.0", updateDataModel: { surfaceId, path, value } });
const idOf = (row) => (isObject(row) && (typeof row.id === "string" || typeof row.id === "number") && row.id !== "" ? String(row.id) : null);
const valueAt = (model, path) => namesOf(path).reduce((at, name) => (at && typeof at === "object" ? at[name] : undefined), model);

export function withValue(model, path, value) {
  if (!path || path === "/") return value;
  const names = namesOf(path);
  if (names.some((name) => ["__proto__", "constructor", "prototype"].includes(name))) return model;
  const whole = model && typeof model === "object" ? model : {};
  let at = whole;
  for (const name of names.slice(0, -1)) at = at[name] && typeof at[name] === "object" ? at[name] : (at[name] = {});
  at[names.at(-1)] = value;
  return whole;
}

export const withLeft = (weight, left = []) => weight?.map((one, index) => one + (index === 0 ? left.length : index === 3 ? left.length * LEFT_BYTES : 0));

// The fields of one row: `fields` by name, `inner` the same for a list inside the row, `starts` the components that draw a row, `ids` all of them.
function joined(spec, more) {
  const both = spec ?? { starts: new Set(), fields: new Set(), ids: new Set(), inner: more.inner ? new Map() : null };
  for (const part of ["starts", "fields", "ids"]) for (const one of more[part]) both[part].add(one);
  for (const [name, one] of more.inner ?? []) both.inner.set(name, joined(both.inner.get(name), one));
  return both;
}

function specOf(start, components, goesInside) {
  const ids = new Set(), fields = new Set(), inner = new Map(), open = [start];
  while (open.length) {
    const id = open.pop(), one = ids.has(id) ? null : components.get(id);
    if (!id) continue;
    ids.add(id);
    if (!one) continue;
    const path = FIELDS.has(one.component) && one.value?.["@path"], list = one.children;
    if (typeof path === "string" && path && path[0] !== "/") fields.add(path);
    if (typeof one.child === "string") open.push(one.child);
    if (Array.isArray(list)) open.push(...list);
    else if (goesInside && isObject(list) && typeof list.path === "string" && typeof list.componentId === "string" && list.path && list.path[0] !== "/") {
      const found = specOf(list.componentId, components, false);
      if (found.fields.size) inner.set(list.path, joined(inner.get(list.path), found));
    }
  }
  return { starts: new Set([start]), fields, ids, inner };
}

// The rows of before by id. An id that stands twice names no row.
function byId(rows) {
  const found = new Map(), twice = new Set();
  rows.forEach((row, place) => {
    const id = idOf(row);
    if (id === null || twice.has(id)) return;
    if (found.has(id)) { found.delete(id); twice.add(id); } else found.set(id, { place, row });
  });
  return found;
}

// `job` is { surface, put: the messages so far, hidden: the components whose rows may stand empty }. What comes back is the value as it is then.
function renewRow(job, base, old, fresh, spec) {
  const now = { ...old };
  for (const [name, value] of Object.entries(fresh)) {
    if (spec.fields.has(name)) continue;
    const inner = spec.inner?.get(name), path = `${base}/${escaped(name)}`;
    if (inner) now[name] = renewRows(job, path, old[name], value, inner);
    else if (!Object.hasOwn(old, name) || !isSame(old[name], value)) { job.put.push(valueLine(job.surface, path, value)); now[name] = value; }
  }
  for (const name of Object.keys(old)) {
    if (spec.fields.has(name) || Object.hasOwn(fresh, name)) continue;
    job.put.push(valueLine(job.surface, `${base}/${escaped(name)}`));
    delete now[name];
  }
  return now;
}

// A row keeps its place, so that its fields keep what is typed: a new row takes the place of one that is gone, else that place is empty and not drawn.
function renewRows(job, base, old, fresh, spec) {
  const whole = (value) => { if (!isSame(old, value)) job.put.push(valueLine(job.surface, base, value)); return value; };
  if (!Array.isArray(fresh)) return whole(fresh ?? null);
  if (!Array.isArray(old) || !old.length || !fresh.length) return whole(fresh);
  const before = byId(old), after = byId(fresh);
  if (![...before.keys()].some((id) => after.has(id))) return whole(fresh);
  const more = fresh.filter((row) => { const id = idOf(row); return id === null || !before.has(id) || !after.has(id); });
  const place = (at, row) => { job.put.push(valueLine(job.surface, `${base}/${at}`, row)); return row; };
  const now = old.map((row, at) => {
    const id = idOf(row);
    if (id !== null && before.get(id)?.place === at && after.has(id)) return renewRow(job, `${base}/${at}`, row, after.get(id).row, spec);
    if (more.length) return place(at, more.shift());
    for (const one of spec.starts) job.hidden.add(one);
    return isObject(row) && !Object.keys(row).length ? {} : place(at, {});
  });
  for (const row of more) now.push(place(now.length, row));
  return now;
}

// A component that draws a row is shown only where there is one.
function shownWithRow(one) {
  const shown = one.juiShown;
  if (shown && JSON.stringify(shown).includes(JSON.stringify(HAS_ROW.args).slice(1, -1))) return one;
  return { ...one, juiShown: shown ? { "@call": "and", args: { values: [shown, HAS_ROW] } } : HAS_ROW };
}

// An object written name by name. `own(name)`: stays as it is; `deeper(name)`: how that name is written, null as a whole; `gone`: the names of before.
function renewNames(job, base, old, fresh, { own, gone, deeper, always }) {
  const was = isObject(old) ? old : {}, will = isObject(fresh) ? fresh : {}, now = { ...was };
  for (const [name, value] of Object.entries(will)) {
    if (own(name)) continue;
    const write = deeper(name);
    if (write) now[name] = write(was[name], value);
    else if (always || !Object.hasOwn(was, name) || !isSame(was[name], value)) { job.put.push(valueLine(job.surface, `${base}/${escaped(name)}`, value)); now[name] = value; }
  }
  for (const name of gone ?? Object.keys(was)) {
    if (own(name) || Object.hasOwn(will, name)) continue;
    const write = deeper(name);
    if (write) now[name] = write(was[name], undefined);
    else { job.put.push(valueLine(job.surface, `${base}/${escaped(name)}`)); delete now[name]; }
  }
  return now;
}

function renewSource(job, block, source, old, fresh, spec) {
  const base = `/${escaped(block)}/${escaped(source)}`;
  const rows = (was, will) => (will === undefined ? was : renewRows(job, `${base}/rows`, was, will, spec));
  return renewNames(job, base, old, fresh, { own: () => false, gone: null, deeper: (name) => (name === "rows" ? rows : null), always: false });
}

export function makeTyped({ tryJson, createdIn, renameSurface, stripDeletes, roomFits }) {
  const formBlocks = (lines) => new Set((lines ?? []).flatMap((line) => [...line.matchAll(TYPED_IN)].map((hit) => hit[1])));

  function partsById(lines) {
    const parts = new Map();
    for (const line of lines ?? []) {
      const made = tryJson(line);
      for (const one of made?.createSurface?.components ?? made?.updateComponents?.components ?? []) if (one?.id) parts.set(one.id, one);
    }
    return parts;
  }

  // Block -> source -> the fields of its rows, for the lists that have any.
  function rowFields(lines, into = new Map()) {
    const parts = partsById(lines);
    for (const { children } of parts.values()) {
      const hit = isObject(children) && typeof children.path === "string" && typeof children.componentId === "string" && ROW_LIST.exec(children.path);
      const spec = hit && specOf(children.componentId, parts, true);
      if (!spec || (!spec.fields.size && !spec.inner.size)) continue;
      const block = plain(hit[1]), source = plain(hit[2]), sources = into.get(block) ?? new Map();
      into.set(block, sources.set(source, joined(sources.get(source), spec)));
    }
    return into;
  }

  function modelOf(lines) {
    let model = {};
    for (const line of lines ?? []) {
      const { createSurface: made, updateDataModel: news } = tryJson(line) ?? {};
      if (made && Object.hasOwn(made, "dataModel")) model = made.dataModel ?? {};
      else if (news) model = withValue(model, news.path, Object.hasOwn(news, "value") ? news.value : null);
    }
    return isObject(model) ? model : {};
  }

  // The names below each value that the open page has been given: what a newer answer no longer names has to go one by one.
  function namesGiven(lines) {
    const given = new Map();
    const add = (key, names) => given.set(key, new Set([...(given.get(key) ?? []), ...names]));
    const under = (value) => (isObject(value) ? Object.keys(value) : []);
    for (const [key, value] of Object.entries(createdIn(lines)?.dataModel ?? {})) add(key, under(value));
    for (const line of lines ?? []) {
      const { path, value } = tryJson(line)?.updateDataModel ?? {}, [, key, name] = (path ?? "").split("/");
      if (key) add(key, name ? [name] : under(value));
    }
    return given;
  }

  // What is on the screen, and how a block of it is written. `now` is the model as it is after the messages.
  function screenOf(lines, { forms, rows }, now, surface) {
    const model = modelOf(lines), given = namesGiven(lines), job = { surface, put: [], hidden: new Set() };
    const isTyped = (block) => forms.has(block) || rows.has(block);
    function renewBlock(block, value) {
      const sources = rows.get(block);
      const deeper = (name) => { const spec = sources?.get(name); return spec ? (was, will) => renewSource(job, block, name, was, will ?? {}, spec) : null; };
      now[block] = renewNames(job, `/${escaped(block)}`, model[block], value, { own: (name) => forms.has(block) && name === TYPED, gone: given.get(block) ?? [], deeper, always: true });
    }
    function put(block, value) {
      if (PHONES_OWN.has(block) && given.has(block)) return;
      if (isTyped(block)) return renewBlock(block, value);
      job.put.push(valueLine(job.surface, `/${escaped(block)}`, value));
      now[block] = value;
    }
    function drop(block) {
      if (PHONES_OWN.has(block)) return;
      if (isTyped(block)) return renewBlock(block, {});
      job.put.push(valueLine(job.surface, `/${escaped(block)}`));
      delete now[block];
    }
    return { job, model, now, isTyped, renewBlock, put, dropAllBut: (values) => { for (const block of given.keys()) if (!Object.hasOwn(values, block)) drop(block); } };
  }

  const isField = (spec, names) => spec.fields.has(names[4]) || (names.length >= 7 && Boolean(spec.inner?.get(names[4])?.fields.has(names[6])));

  // One message for a value: what touches a typed field is left out, all else goes its way.
  function renewOne(screen, { forms, rows }, line, { path, value }) {
    const { job, model, now } = screen, names = namesOf(path), [block, source, part, place] = names, spec = rows.get(block)?.get(source);
    const as = (made) => { withValue(now, path, made); };
    const whole = () => { job.put.push(line); as(value); };
    if (names.length === 1) return screen.isTyped(block) ? screen.renewBlock(block, value) : whole();
    if (source === TYPED && forms.has(block)) return undefined;
    if (!spec || (names.length > 2 && part !== "rows")) return whole();
    const old = model[block]?.[source];
    if (names.length === 2) { now[block] = { ...(isObject(now[block]) ? now[block] : {}), [source]: renewSource(job, block, source, old, value, spec) }; return undefined; }
    if (names.length === 3) return as(renewRows(job, path, old?.rows, value, spec));
    if (names.length > 4) return isField(spec, names) ? undefined : whole();
    const row = /^\d+$/.test(place) ? old?.rows?.[+place] : null, id = idOf(row);
    return id !== null && id === idOf(value) ? as(renewRow(job, path, row, value, spec)) : whole();
  }

  // `merged`: the open page as one message, as it is then. Only where rows with fields stand: else the lines are enough.
  function stayBesideTyped(lines, shown) {
    const typed = { forms: formBlocks(shown), rows: rowFields(shown) };
    if (!typed.forms.size && !typed.rows.size) return { lines, merged: null };
    const screen = screenOf(shown, typed, modelOf(shown), ""), { job } = screen;
    for (const line of lines) {
      const news = tryJson(line)?.updateDataModel;
      if (!news) { job.put.push(line); continue; }
      job.surface = news.surfaceId;
      if ((news.path ?? "/") !== "/" && news.path !== "") { renewOne(screen, typed, line, news); continue; }
      const values = isObject(news.value) ? news.value : {};
      for (const [block, value] of Object.entries(values)) screen.put(block, value);
      screen.dropAllBut(values);
    }
    const before = partsById(shown), components = [...before.values()].map((one) => (job.hidden.has(one.id) ? shownWithRow(one) : one));
    const changed = components.filter((one) => one !== before.get(one.id));
    if (changed.length) job.put.push(JSON.stringify({ version: "1.0", updateComponents: { surfaceId: job.surface, components: changed } }));
    const made = typed.rows.size && job.put.length ? createdIn(shown) : null;
    const merged = made && { ...made, surfaceId: job.surface || made.surfaceId, components, dataModel: screen.now };
    return { lines: job.put, merged: merged ? [JSON.stringify({ version: "1.0", createSurface: merged })] : null };
  }

  // A page built anew for the address on the screen: the messages that turn the open surface into it, so that JUI keeps place, focus,
  // caret and open parts by the names of the components. Null: an update cannot carry it, the surface has to be made again.
  function intoOpen(page, open) {
    const was = createdIn(open.lines), will = createdIn(page.lines);
    if (!was || !will || !Array.isArray(was.components) || !Array.isArray(will.components)) return null;
    const settings = ({ surfaceId, components, dataModel, ...rest }) => JSON.stringify(rest);
    if (settings(was) !== settings(will)) return null;
    const before = new Map(was.components.map((one) => [one.id, JSON.stringify(one)])), now = new Set(will.components.map((one) => one.id));
    const leftBefore = new Set(open.left ?? []), left = [...new Set([...leftBefore, ...before.keys()])].filter((id) => !now.has(id));
    const weight = withLeft(page.weight, left);
    if (left.length > LEFT_MOST || !roomFits(weight, [])) return null;
    const surface = open.surface, values = will.dataModel ?? {};
    const typed = { forms: new Set([...formBlocks(open.lines), ...formBlocks(page.lines)]), rows: rowFields(page.lines, rowFields(open.lines)) };
    const screen = screenOf(open.lines, typed, JSON.parse(JSON.stringify(values)), surface), { job } = screen;
    for (const [block, value] of Object.entries(values)) screen.put(block, value);
    const parts = will.components.map((one) => (job.hidden.has(one.id) ? shownWithRow(one) : one));
    const components = [
      ...parts.filter((one) => before.get(one.id) !== JSON.stringify(one)),
      ...left.filter((id) => !leftBefore.has(id)).map((id) => ({ id, component: "Text", text: "" })),
    ];
    if (components.length) job.put.push(JSON.stringify({ version: "1.0", updateComponents: { surfaceId: surface, components } }));
    screen.dropAllBut(values);
    const lines = typed.rows.size
      ? [JSON.stringify({ version: "1.0", createSurface: { ...will, surfaceId: surface, components: parts, dataModel: screen.now } })]
      : renameSurface(stripDeletes(page.lines), page.surface, surface);
    return { ...page, surface, lines, weight, left, put: job.put };
  }

  // The fields of the rows that were sent are as the server gave them again; a row that came meanwhile keeps what is typed in it.
  function clearSent(put, surface, base, rows, sent, spec) {
    if (!Array.isArray(rows) || !Array.isArray(sent)) return;
    const ids = new Set(sent.map(idOf).filter((id) => id !== null));
    rows.forEach((row, place) => {
      const id = idOf(row);
      if (id === null || !ids.has(id)) return;
      for (const name of spec.fields) put.push(valueLine(surface, `${base}/${place}/${escaped(name)}`, Object.hasOwn(row, name) ? row[name] : null));
      const same = sent.find((one) => idOf(one) === id);
      for (const [name, inner] of spec.inner ?? []) clearSent(put, surface, `${base}/${place}/${escaped(name)}`, row[name], same?.[name], inner);
    });
  }

  // The row in which the button of an inner list stands: by its id, else by the other values that the press names.
  function placeOfPress(rows, context, sent, listPath) {
    let hasId = false;
    for (const [name, value] of Object.entries(context)) {
      const path = value?.["@path"];
      if (typeof path !== "string" || !path || path[0] === "/" || path === listPath) continue;
      hasId ||= path === "id";
      const hits = rows.flatMap((row, place) => (isObject(row) && String(row[path] ?? "") === String(sent?.[name] ?? "") ? [place] : []));
      if (hits.length === 1) return hits[0];
    }
    return !hasId && rows.length === 1 ? 0 : -1;
  }

  // After a press that was done: the messages that empty what it sent.
  function clearRows(action, here, shown) {
    if (!action || !shown || shown.at !== here?.at || !Array.isArray(shown.lines)) return [];
    const surface = shown.surface, block = String(action.sourceComponentId).split("__")[0], put = [];
    const context = partsById(shown.lines).get(action.sourceComponentId)?.action?.event?.context;
    const form = valueLine(surface, `/${escaped(block)}/${TYPED}`, {});
    if (!isObject(context)) return [form];
    const model = modelOf(shown.lines), lists = [];
    for (const [name, sources] of rowFields(shown.lines)) for (const [source, spec] of sources) lists.push({ path: `/${escaped(name)}/${escaped(source)}/rows`, spec });
    let sendsForm = false, sendsRows = false;
    for (const [name, value] of Object.entries(context)) {
      const path = value?.["@path"], sent = action.context?.[name];
      if (typeof path !== "string" || !path) continue;
      if (path.startsWith(`/${block}/${TYPED}/`)) { sendsForm = true; continue; }
      const list = lists.find((one) => (path[0] === "/" ? one.path === path : one.spec.ids.has(action.sourceComponentId) && one.spec.inner.has(path)));
      const rows = list && valueAt(model, list.path);
      if (!list || (path[0] !== "/" && !Array.isArray(rows))) continue;
      sendsRows = true;
      if (path[0] === "/") { clearSent(put, surface, path, rows, sent, list.spec); continue; }
      const place = placeOfPress(rows, context, action.context, path);
      if (place >= 0) clearSent(put, surface, `${list.path}/${place}/${escaped(path)}`, rows[place]?.[path], sent, list.spec.inner.get(path));
    }
    return sendsForm || !sendsRows ? [form, ...put] : put;
  }

  return { stayBesideTyped, intoOpen, clearRows };
}
