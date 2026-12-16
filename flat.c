// Byte scanner flattener v17: JSON bytes -> dotted CSV bytes in
// one linear pass. Columns interned by full dotted name (hash is
// maintained incrementally as the path grows, never rehashed);
// plain-ASCII keys and strings take a copy fast path; cells are
// rendered once into an arena with CSV-quote need tracked during
// the render (no rescan); output is comma-prefilled to its exact
// size and cells are stamped with memcpy. No object graph.
typedef unsigned char u8;
typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned long usize;
void *memcpy(void *, const void *, usize);
void *memset(void *, int, usize);

static u8 *inp;
static int inlen, pos;
static u8 *arena;
static int arena_len;
static u16 *units;
static int units_len;

#define MAXCOL 131072
#define MAXCELL 524288
#define HSIZE 262144
static int col_off[MAXCOL], col_len[MAXCOL];
static int col_uoff[MAXCOL], col_ulen[MAXCOL];
static int ncol;
static int htab[HSIZE];
static int hused[MAXCOL];
static int cell_col[MAXCELL], cell_off[MAXCELL], cell_len[MAXCELL];
static int cell_row_start[262144];
static int ncell, nrow;
static long cell_total;
static int remap[MAXCOL], order[MAXCOL];
static u8 path[8192]; static int path_len;
static u16 upath[8192]; static int upath_len;
static u32 path_hash;

static int hexv(u8 c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return c - 'A' + 10;
}
// Slow-path string decode (escapes / non-ASCII). pos after quote.
static int decode_str(u8 *dst, u16 *udst, int *ulen, int *need, int *quotes) {
  int o = 0, u = 0;
  for (;;) {
    u8 c = inp[pos++];
    if (c == '"') break;
    u32 cp;
    if (c == '\\') {
      u8 e = inp[pos++];
      if (e == 'u') {
        cp = (hexv(inp[pos]) << 12) | (hexv(inp[pos+1]) << 8) |
             (hexv(inp[pos+2]) << 4) | hexv(inp[pos+3]);
        pos += 4;
        if (cp >= 0xD800 && cp < 0xDC00 && inp[pos] == '\\' && inp[pos+1] == 'u') {
          int lo = (hexv(inp[pos+2]) << 12) | (hexv(inp[pos+3]) << 8) |
                   (hexv(inp[pos+4]) << 4) | hexv(inp[pos+5]);
          if (lo >= 0xDC00 && lo < 0xE000) {
            pos += 6;
            if (udst) { udst[u++] = (u16)cp; udst[u++] = (u16)lo; }
            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
            goto emit;
          }
        }
      } else if (e == 'n') cp = 10;
      else if (e == 'r') cp = 13;
      else if (e == 't') cp = 9;
      else if (e == 'b') cp = 8;
      else if (e == 'f') cp = 12;
      else cp = e;
    } else if (c < 0x80) {
      cp = c;
    } else {
      int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
      cp = c & (0x7F >> (n + 1));
      if (dst) dst[o] = c;
      o++;
      for (int i = 0; i < n; i++) {
        u8 b = inp[pos++];
        cp = (cp << 6) | (b & 63);
        if (dst) dst[o] = b;
        o++;
      }
      if (udst) {
        if (cp >= 0x10000) {
          cp -= 0x10000;
          udst[u++] = (u16)(0xD800 + (cp >> 10));
          udst[u++] = (u16)(0xDC00 + (cp & 1023));
        } else udst[u++] = (u16)cp;
      } else if (cp >= 0x10000) u += 2; else u += 1;
      continue;
    }
    if (udst) {
      if (cp >= 0x10000) {
        u32 v = cp - 0x10000;
        udst[u++] = (u16)(0xD800 + (v >> 10));
        udst[u++] = (u16)(0xDC00 + (v & 1023));
      } else udst[u++] = (u16)cp;
    } else if (cp >= 0x10000) u += 2; else u += 1;
  emit:
    if (need && (cp == ',' || cp == '"' || cp == '\n' || cp == '\r')) *need = 1;
    if (quotes && cp == '"') (*quotes)++;
    if (dst) {
      if (cp < 0x80) dst[o++] = (u8)cp;
      else if (cp < 0x800) {
        dst[o++] = (u8)(0xC0 | (cp >> 6));
        dst[o++] = (u8)(0x80 | (cp & 63));
      } else if (cp < 0x10000) {
        dst[o++] = (u8)(0xE0 | (cp >> 12));
        dst[o++] = (u8)(0x80 | ((cp >> 6) & 63));
        dst[o++] = (u8)(0x80 | (cp & 63));
      } else {
        dst[o++] = (u8)(0xF0 | (cp >> 18));
        dst[o++] = (u8)(0x80 | ((cp >> 12) & 63));
        dst[o++] = (u8)(0x80 | ((cp >> 6) & 63));
        dst[o++] = (u8)(0x80 | (cp & 63));
      }
    } else {
      o += cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
    }
  }
  if (ulen) *ulen = u;
  return o;
}
// Scan a string body; if plain ASCII (no escape, no >=0x80),
// copy fast. Returns 1 if fast-copied (n bytes, ulen=n, need and
// quotes tracked), else 0 with pos rewound for decode_str.
static int scan_plain(u8 *dst, u16 *udst, int *out_n, int *need, int *quotes) {
  int start = pos, o = 0;
  for (;;) {
    u8 c = inp[pos];
    if (c == '"') { pos++; break; }
    if (c == '\\' || c >= 0x80) { pos = start; return 0; }
    if (need && (c == ',' || c == '\n' || c == '\r')) *need = 1;
    dst[o] = c;
    if (udst) udst[o] = c;
    o++; pos++;
  }
  *out_n = o;
  return 1;
}
static void skip_ws(void) {
  while (pos < inlen && inp[pos] <= ' ') pos++;
}
static int intern_col(void) {
  int m = HSIZE - 1, i = (int)(path_hash & (u32)m);
  for (;;) {
    int v = htab[i];
    if (!v) {
      int c = ncol++;
      col_off[c] = arena_len; col_len[c] = path_len;
      memcpy(arena + arena_len, path, path_len); arena_len += path_len;
      col_uoff[c] = units_len; col_ulen[c] = upath_len;
      memcpy(units + units_len, upath, upath_len * 2); units_len += upath_len;
      htab[i] = c + 1; hused[c] = i;
      return c;
    }
    int c = v - 1;
    if (col_len[c] == path_len) {
      int j = 0;
      while (j < path_len && arena[col_off[c] + j] == path[j]) j++;
      if (j == path_len) return c;
    }
    i = (i + 1) & m;
  }
}
static int finish_quoted(int start, int n, int need, int extra) {
  if (!need) {
    for (int i = 0; i < n; i++) arena[start + i] = arena[start + 1 + i];
    arena_len = start + n;
    return n;
  }
  int w = start + 1 + n + extra;
  arena[w] = '"';
  for (int i = n - 1; i >= 0; i--) {
    u8 b = arena[start + 1 + i];
    arena[--w] = b;
    if (b == '"') arena[--w] = '"';
  }
  arena[start] = '"';
  arena_len = start + n + extra + 2;
  return n + extra + 2;
}
static int render_leaf(void) {
  u8 c = inp[pos];
  int start = arena_len;
  if (c == '"') {
    pos++;
    int need = 0, quotes = 0, n, ul;
    if (!scan_plain(arena + start + 1, 0, &n, &need, &quotes))
      n = decode_str(arena + start + 1, 0, &ul, &need, &quotes);
    return finish_quoted(start, n, need, quotes);
  }
  if (c == '[') {
    int depth = 0, need = 0, extra = 0;
    int o = start + 1;
    for (;;) {
      u8 b = inp[pos++];
      if (b == '"') {
        arena[o++] = b; extra++; need = 1;
        for (;;) {
          u8 s = inp[pos++];
          arena[o++] = s;
          if (s == '\\') { u8 t = inp[pos++]; arena[o++] = t; if (t == '"') extra++; }
          else if (s == '"') { extra++; break; }
        }
        continue;
      }
      if (b <= ' ') continue;
      arena[o++] = b;
      if (b == '[' || b == '{') depth++;
      else if (b == ']' || b == '}') { if (--depth == 0) break; }
      else if (b == ',') need = 1;
    }
    return finish_quoted(start, o - (start + 1), need, extra);
  }
  if (c == 'n') { pos += 4; return -1; }
  int o = start;
  while (pos < inlen) {
    u8 b = inp[pos];
    if (b == ',' || b == '}' || b == ']' || b <= ' ') break;
    arena[o++] = b; pos++;
  }
  arena_len = o;
  return o - start;
}
static void walk_obj(void) {
  pos++;
  skip_ws();
  if (inp[pos] == '}') { pos++; return; }
  for (;;) {
    skip_ws();
    pos++;
    int save_path = path_len, save_upath = upath_len;
    u32 save_hash = path_hash;
    if (path_len) {
      path[path_len++] = '.'; upath[upath_len++] = '.';
      path_hash = (path_hash ^ '.') * 16777619u;
    }
    int n, ul, need = 0, quotes = 0;
    if (scan_plain(path + path_len, upath + upath_len, &n, 0, 0)) {
      ul = n;
    } else {
      n = decode_str(path + path_len, upath + upath_len, &ul, &need, &quotes);
    }
    for (int i = 0; i < n; i++)
      path_hash = (path_hash ^ path[path_len + i]) * 16777619u;
    path_len += n; upath_len += ul;
    skip_ws(); pos++;
    skip_ws();
    if (inp[pos] == '{') {
      walk_obj();
    } else {
      int col = intern_col();
      int off = arena_len;
      int len = render_leaf();
      if (len >= 0) {
        cell_col[ncell] = col; cell_off[ncell] = off;
        cell_len[ncell] = len; ncell++; cell_total += len;
      }
    }
    path_len = save_path; upath_len = save_upath; path_hash = save_hash;
    skip_ws();
    if (inp[pos] == ',') { pos++; continue; }
    pos++;
    return;
  }
}
static int col_cmp(int a, int b) {
  int la = col_ulen[a], lb = col_ulen[b];
  int n = la < lb ? la : lb;
  u16 *x = units + col_uoff[a], *y = units + col_uoff[b];
  for (int i = 0; i < n; i++)
    if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
  return la == lb ? 0 : la < lb ? -1 : 1;
}
static void sort_cols(int lo, int hi) {
  while (hi - lo > 1) {
    int mid = (lo + hi) >> 1;
    int piv = order[mid];
    int j = hi - 1;
    order[mid] = order[j]; order[j] = piv;
    int store = lo;
    for (int i = lo; i < j; i++)
      if (col_cmp(order[i], piv) < 0) {
        int t = order[i]; order[i] = order[store]; order[store++] = t;
      }
    order[j] = order[store]; order[store] = piv;
    if (store - lo < hi - store - 1) { sort_cols(lo, store); lo = store + 1; }
    else { sort_cols(store + 1, hi); hi = store; }
  }
}
__attribute__((export_name("run")))
int run(u8 *in_ptr, int n, u8 *arena_ptr, u16 *units_ptr, u8 *out) {
  inp = in_ptr; inlen = n; pos = 0;
  arena = arena_ptr; arena_len = 0;
  units = units_ptr; units_len = 0;
  ncol = 0; ncell = 0; nrow = 0; path_len = 0; upath_len = 0;
  path_hash = 2166136261u; cell_total = 0;
  // htab slots cleared at end of run (only ncol of them).
  skip_ws(); pos++;
  skip_ws();
  if (inp[pos] != ']') {
    for (;;) {
      skip_ws();
      cell_row_start[nrow++] = ncell;
      walk_obj();
      skip_ws();
      if (inp[pos] == ',') { pos++; continue; }
      break;
    }
  }
  cell_row_start[nrow] = ncell;
  for (int i = 0; i < ncol; i++) order[i] = i;
  sort_cols(0, ncol);
  for (int i = 0; i < ncol; i++) remap[order[i]] = i;
  long header = 0;
  for (int i = 0; i < ncol; i++) header += col_len[i] + 8;
  long total = header + cell_total + (long)(nrow + 1) * (ncol + 1) + 64;
  memset(out, ',', (usize)total);
  int o = 0;
  for (int i = 0; i < ncol; i++) {
    int c = order[i];
    int need = 0;
    for (int j = 0; j < col_len[c]; j++) {
      u8 b = arena[col_off[c] + j];
      if (b == ',' || b == '"' || b == '\n' || b == '\r') { need = 1; break; }
    }
    if (!need) {
      memcpy(out + o, arena + col_off[c], col_len[c]);
      o += col_len[c];
    } else {
      out[o++] = '"';
      for (int j = 0; j < col_len[c]; j++) {
        u8 b = arena[col_off[c] + j];
        out[o++] = b;
        if (b == '"') out[o++] = '"';
      }
      out[o++] = '"';
    }
    o++;
  }
  if (ncol) out[--o] = '\n', o++; else out[o++] = '\n';
  for (int r = 0; r < nrow; r++) {
    int a = cell_row_start[r], b = cell_row_start[r + 1];
    for (int i = a + 1; i < b; i++) {
      int cc = cell_col[i], co = cell_off[i], cl = cell_len[i];
      int j = i - 1;
      while (j >= a && remap[cell_col[j]] > remap[cc]) {
        cell_col[j+1] = cell_col[j]; cell_off[j+1] = cell_off[j];
        cell_len[j+1] = cell_len[j]; j--;
      }
      cell_col[j+1] = cc; cell_off[j+1] = co; cell_len[j+1] = cl;
    }
    int cur = 0;
    for (int i = a; i < b; i++) {
      int rc = remap[cell_col[i]];
      o += rc - cur; cur = rc + 1;
      memcpy(out + o, arena + cell_off[i], cell_len[i]);
      o += cell_len[i] + 1;
    }
    if (ncol) o += (ncol - cur) - 1;
    out[o++] = '\n';
  }
  for (int i = 0; i < ncol; i++) htab[hused[i]] = 0;
  return o;
}
