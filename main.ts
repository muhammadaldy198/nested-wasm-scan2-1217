// Pure-source JSON flattener: one linear scan, no JSON.parse for
// the row graph, no WASM. Dotted paths are interned by
// (parent path, key) so each leaf reuses its column id; cells are
// rendered once and stamped into sorted-column rows.
const fs = require('fs');
const inDir = process.env.MAKEFUN_INPUT_DIR || '/input';
const outDir = process.env.MAKEFUN_OUTPUT_DIR || '/output';
const file = fs.readdirSync(inDir)[0];
const s = fs.readFileSync(inDir + '/' + file, 'utf8');
const n = s.length;
let i = 0;

const pathId = new Map();     // "parentId\0key" -> path id
const pathName = [];          // path id -> dotted name
const colOf = new Map();      // path id -> column id (leaves only)
const colName = [];           // column id -> dotted name
const rows = [];              // per row: Map colId -> cell text
let row = null;

function intern(parent, key) {
  const k = parent + '\0' + key;
  let id = pathId.get(k);
  if (id === undefined) {
    id = pathName.length;
    pathId.set(k, id);
    const pn = parent < 0 ? '' : pathName[parent];
    pathName.push(pn ? pn + '.' + key : key);
  }
  return id;
}
function column(path) {
  // keyed by dotted name: "a.b" leaf and a->b leaf share a column
  const name = pathName[path];
  let id = colOf.get(name);
  if (id === undefined) {
    id = colName.length;
    colOf.set(name, id);
    colName.push(name);
  }
  return id;
}
function ws() {
  while (i < n) {
    const c = s.charCodeAt(i);
    if (c === 32 || c === 10 || c === 13 || c === 9) i++;
    else break;
  }
}
// scan a JSON string starting at s[i]=='"'; return decoded text
function scanString() {
  const start = i;
  const end = s.indexOf('"', i + 1);
  const body = s.slice(i + 1, end);
  if (body.indexOf('\\') < 0) { i = end + 1; return body; }
  i++;
  while (i < n) {
    const c = s[i];
    if (c === '\\') { i += 2; continue; }
    if (c === '"') { i++; break; }
    i++;
  }
  return JSON.parse(s.slice(start, i));
}
// capture a balanced [...] slice (array cell), compact via stringify
function scanArray() {
  const start = i;
  let depth = 0;
  while (i < n) {
    const c = s[i];
    if (c === '"') { scanString(); continue; }
    if (c === '[' || c === '{') depth++;
    else if (c === ']' || c === '}') { depth--; i++; if (depth === 0) break; continue; }
    i++;
  }
  return JSON.stringify(JSON.parse(s.slice(start, i)));
}
function value(parent) {
  ws();
  const c = s[i];
  if (c === '{') {
    i++;
    ws();
    if (s[i] === '}') { i++; return; }
    for (;;) {
      ws();
      const key = scanString();
      ws();
      i++; // ':'
      value(intern(parent, key));
      ws();
      if (s[i] === ',') { i++; continue; }
      i++; // '}'
      return;
    }
  }
  let cell;
  if (c === '"') cell = scanString();
  else if (c === '[') cell = scanArray();
  else if (c === 't') { i += 4; cell = 'true'; }
  else if (c === 'f') { i += 5; cell = 'false'; }
  else if (c === 'n') { i += 4; cell = ''; }
  else {
    const start = i;
    while (i < n) {
      const d = s.charCodeAt(i);
      if ((d >= 48 && d <= 57) || d === 45 || d === 43 || d === 46 || d === 101 || d === 69) i++;
      else break;
    }
    const raw = s.slice(start, i);
    cell = /[.eE]/.test(raw) || raw === '-0' ? String(Number(raw)) : raw;
  }
  if (parent >= 0) row.set(column(parent), cell);
}

ws();
if (s[i] === '[') {
  i++;
  ws();
  if (s[i] !== ']') {
    for (;;) {
      row = new Map();
      rows.push(row);
      value(-1);
      ws();
      if (s[i] === ',') { i++; continue; }
      break;
    }
  }
}

const order = colName.map((_, id) => id)
  .sort((a, b) => (colName[a] < colName[b] ? -1 : colName[a] > colName[b] ? 1 : 0));
const pos = new Int32Array(colName.length);
order.forEach((id, p) => { pos[id] = p; });
function esc(t) {
  // CSV quote only when a separator, quote, LF or CR is present
  return t.indexOf(',') < 0 && t.indexOf('"') < 0 &&
    t.indexOf('\n') < 0 && t.indexOf('\r') < 0
    ? t : '"' + t.replace(/"/g, '""') + '"';
}
const out = [order.map(id => esc(colName[id])).join(',')];
for (const r of rows) {
  const cells = new Array(colName.length).fill('');
  for (const [id, text] of r) cells[pos[id]] = esc(text);
  out.push(cells.join(','));
}
fs.mkdirSync(outDir, { recursive: true });
fs.writeFileSync(outDir + '/' + file.replace(/\.[^.]*$/, '') + '.out',
  out.join('\n') + '\n');
