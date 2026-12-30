#include <string.h>

#include "lib/fmt/jdom/src/internal.h"
#include "lib/fmt/jkidx/jkidx.h"
#include "lib/fmt/jnum/jnum.h"
#include "lib/fmt/jstr/jstr.h"
#include "lib/fmt/jtok/jtok.h"

typedef struct json_member member_t;

static const char g_empty[1] = {0};

enum {
    DEFAULT_MAX_STRING = 1 << 20,
    DEFAULT_MAX_ELEMENTS = 1048576,
    QUOTES_LENGTH = sizeof "\"\"" - 1,
    TRUE_REST_LENGTH = sizeof "rue" - 1,
    FALSE_REST_LENGTH = sizeof "alse" - 1,
    NULL_REST_LENGTH = sizeof "ull" - 1
};

json_limits_t json_limits_default(void) {
    json_limits_t l = {JSON_MAX_DEPTH, JSON_MAX_INPUT, DEFAULT_MAX_STRING, DEFAULT_MAX_ELEMENTS};
    return l;
}

static json_err_t fail(json_parser_t *p, json_err_t e, size_t off) {
    p->err = off;
    return e;
}

static json_err_t nomem(json_parser_t *p) { return fail(p, JSON_E_NOMEM, p->i); }

static void skip_ws(json_parser_t *p) { p->i = jtok_skip_ws(p->s, p->n, p->i); }

/* The jstr error codes in order, as json_err_t. */
static const json_err_t g_str_err[] = {JSON_OK, JSON_E_SYNTAX, JSON_E_UTF8, JSON_E_LIMIT};

/* p->i at the opening quote. On success p->i is past the closing quote and *out_len is the decoded length; with
 * dst != NULL the decoded bytes are written. On failure p->err is the error offset. */
static json_err_t decode_str(json_parser_t *p, char *dst, size_t *out_len) {
    jstr_span_t in = {p->s, p->n};
    jstr_result_t res = {.end = p->i, .err = p->err};
    jstr_err_t e = jstr_decode(in, p->i, p->lim.max_string, (jstr_output_t){dst, &res});
    p->i = res.end;
    p->err = res.err;
    *out_len = res.out_len;
    return g_str_err[e];
}

/* Writes the string whose quote is at start, which decode_str has just accepted with this length, into buf. Every
 * escape is longer than what it decodes to, so a string of the same length has none and is copied as it stands. A
 * second pass re-reads what the first accepted: same bytes, same limits, so it cannot fail and ends where the first
 * did. */
static json_err_t write_str(json_parser_t *p, size_t start, char *buf, size_t len) {
    if (p->i - start == len + QUOTES_LENGTH) {
        memcpy(buf, p->s + start + 1, len);
        return JSON_OK;
    }
    p->i = start;
    return decode_str(p, buf, &len);
}

/* Decodes the string at p->i into the arena: a counting pass first, so errors win over NOMEM and the
 * allocation is exact. */
static json_err_t read_str(json_parser_t *p, core_str_t *out) {
    size_t start = p->i, len;
    char *buf = NULL;
    json_err_t e = decode_str(p, NULL, &len);
    if (e != JSON_OK) {
        return e;
    }
    *out = (core_str_t){g_empty, 0};
    if (len == 0) {
        return JSON_OK;
    }
    buf = core_arena_alloc(p->a, len, 1);
    if (buf == NULL) {
        return nomem(p);
    }
    *out = (core_str_t){buf, len};
    return write_str(p, start, buf, len);
}

/* Matches the rest of a literal: its first letter, at p->i, already selected it in start_type. */
static json_err_t literal(json_parser_t *p, const char *rest, size_t len) {
    jtok_rest_t r = {rest, len};
    jtok_lit_result_t res = {p->i, p->err};
    bool ok = jtok_literal((jtok_span_t){p->s, p->n}, p->i + 1, r, &res);
    p->i = res.end;
    p->err = res.err;
    return ok ? JSON_OK : JSON_E_SYNTAX;
}

static json_err_t read_number(json_parser_t *p, core_str_t *out) {
    size_t start = p->i;
    jnum_out_t res = {p->i, p->err};
    char *buf;
    if (!jnum_scan((jnum_span_t){p->s, p->n}, start, &res)) {
        p->err = res.err;
        return JSON_E_NUMBER;
    }
    p->i = res.end;
    buf = core_arena_alloc(p->a, p->i - start, 1);
    if (buf == NULL) {
        return nomem(p);
    }
    memcpy(buf, p->s + start, p->i - start);
    out->ptr = buf;
    out->len = p->i - start;
    return JSON_OK;
}

static json_err_t scalar(json_parser_t *p, json_value_t *v) {
    switch (v->type) {
    case JSON_STRING: return read_str(p, &v->u.s);
    case JSON_NUMBER: return read_number(p, &v->u.s);
    case JSON_NULL: return literal(p, "ull", NULL_REST_LENGTH);
    default:
        v->b = p->s[p->i] == 't';
        return v->b ? literal(p, "rue", TRUE_REST_LENGTH) : literal(p, "alse", FALSE_REST_LENGTH);
    }
}

/* jtok kinds in order, as DOM types. */
static const json_type_t g_kind_type[] = {JSON_NONE, JSON_NULL, JSON_BOOL, JSON_NUMBER, JSON_STRING, JSON_ARRAY, JSON_OBJECT};

static json_type_t start_type(unsigned char c) { return g_kind_type[jtok_kind(c)]; }

/* Links v as the next child of the current container p->cur (never NULL here). */
static void link_node(json_parser_t *p, json_value_t *v) {
    v->parent = p->cur;
    if (p->cur->u.c.first == NULL) {
        p->cur->u.c.first = v;
        p->cur->u.c.last = v;
        p->cur->u.c.n = 1;
    } else {
        p->cur->u.c.last->next = v;
        p->cur->u.c.last = v;
        p->cur->u.c.n++;
    }
}

/* Allocates a zeroed node of type ty, unlinked. NULL: out of memory. */
static json_value_t *alloc_node(json_parser_t *p, json_type_t ty) {
    json_value_t *v = core_arena_alloc(p->a, sizeof *v, _Alignof(json_value_t));
    if (v == NULL) {
        return NULL;
    }
    memset(v, 0, sizeof *v);
    v->type = ty;
    return v;
}

/* Checks that a value may start at the cursor and yields its type. */
static json_err_t value_check(json_parser_t *p, json_type_t *out) {
    json_type_t ty;
    skip_ws(p);
    if (p->i >= p->n) {
        return fail(p, JSON_E_SYNTAX, p->n);
    }
    ty = start_type(p->s[p->i]);
    if (ty == JSON_NONE) {
        return fail(p, JSON_E_SYNTAX, p->i);
    }
    if ((ty == JSON_ARRAY || ty == JSON_OBJECT) && p->depth >= p->lim.max_depth) {
        return fail(p, JSON_E_DEPTH, p->i);
    }
    if (p->elems >= p->lim.max_elements) {
        return fail(p, JSON_E_LIMIT, p->i);
    }
    *out = ty;
    return JSON_OK;
}

/* Reads the scalar, or opens the container, for the linked node v. */
static json_err_t value_finish(json_parser_t *p, json_value_t *v, json_type_t ty) {
    bool box = ty == JSON_ARRAY || ty == JSON_OBJECT;
    v->type = ty;
    p->elems++;
    p->just_opened = box;
    if (!box) {
        return scalar(p, v);
    }
    p->cur = v;
    p->depth++;
    p->i++;
    return JSON_OK;
}

/* Starts the document's root value: the only node without a container. */
static json_err_t root_start(json_parser_t *p) {
    json_type_t ty;
    json_value_t *v;
    json_err_t e = value_check(p, &ty);
    if (e != JSON_OK) {
        return e;
    }
    v = alloc_node(p, ty);
    if (v == NULL) {
        return nomem(p);
    }
    p->root = v;
    return value_finish(p, v, ty);
}

/* `pre` is the already linked member node of an object, or NULL (an array element). */
static json_err_t value_start(json_parser_t *p, json_value_t *pre) {
    json_type_t ty;
    json_value_t *v = pre;
    json_err_t e = value_check(p, &ty);
    if (e != JSON_OK) {
        return e;
    }
    if (v == NULL) {
        v = alloc_node(p, ty);
        if (v == NULL) {
            return nomem(p);
        }
        link_node(p, v);
    }
    return value_finish(p, v, ty);
}

/* Allocates the member node for `key` under the current object and links it. NULL: out of memory. */
static member_t *new_member(json_parser_t *p, core_str_t key) {
    member_t *m = core_arena_alloc(p->a, sizeof *m, _Alignof(member_t));
    if (m == NULL) {
        return NULL;
    }
    memset(m, 0, sizeof *m);
    m->v.key = key;
    m->idx.key = key;
    link_node(p, &m->v);
    return m;
}

static json_err_t read_member_key(json_parser_t *p, core_str_t *key, size_t *start) {
    skip_ws(p);
    if (!jtok_byte_is(p->s, p->n, p->i, '"')) {
        return fail(p, JSON_E_SYNTAX, p->i);
    }
    *start = p->i;
    return read_str(p, key);
}

static json_err_t insert_member(json_parser_t *p, core_str_t key, size_t start, member_t **out) {
    member_t *m = new_member(p, key);
    if (m == NULL) {
        return nomem(p);
    }
    if (!jkidx_insert(&p->cur->u.c.tree, &m->idx)) {
        return fail(p, JSON_E_SYNTAX, start);
    }
    *out = m;
    return JSON_OK;
}

static json_err_t member(json_parser_t *p) {
    core_str_t key;
    size_t start;
    member_t *m;
    json_err_t e = read_member_key(p, &key, &start);
    if (e != JSON_OK) {
        return e;
    }
    e = insert_member(p, key, start, &m);
    if (e != JSON_OK) {
        return e;
    }
    skip_ws(p);
    if (!jtok_byte_is(p->s, p->n, p->i, ':')) {
        return fail(p, JSON_E_SYNTAX, p->i);
    }
    p->i++;
    return value_start(p, &m->v);
}

static json_err_t collect_items(json_parser_t *p, json_value_t *c) {
    json_value_t *const *items = NULL;
    if (c->u.c.n > 0) {
        json_value_t **w = core_arena_alloc(p->a, c->u.c.n * sizeof *w, _Alignof(json_value_t *));
        if (w == NULL) {
            return nomem(p);
        }
        items = w;
        for (json_value_t *ch = c->u.c.first; ch != NULL; ch = ch->next) {
            *w = ch;
            w++;
        }
    }
    c->u.c.items = items;
    return JSON_OK;
}

static json_err_t close_container(json_parser_t *p) {
    json_value_t *c = p->cur;
    json_err_t e = collect_items(p, c);
    if (e != JSON_OK) {
        return e;
    }
    p->cur = c->parent;
    p->depth--;
    p->i++;
    p->just_opened = false;
    return JSON_OK;
}

static json_err_t next_step(json_parser_t *p) {
    unsigned char closer = p->cur->type == JSON_ARRAY ? ']' : '}';
    bool first = p->just_opened;
    skip_ws(p);
    if (p->i >= p->n) {
        return fail(p, JSON_E_SYNTAX, p->n);
    }
    p->just_opened = false;
    if (p->s[p->i] == closer) {
        return close_container(p);
    }
    if (!first) {
        if (p->s[p->i] != ',') {
            return fail(p, JSON_E_SYNTAX, p->i);
        }
        p->i++;
    }
    return p->cur->type == JSON_ARRAY ? value_start(p, NULL) : member(p);
}

static json_err_t run(core_arena_t *a, core_str_t in, const json_limits_t *lim, json_output_t output) {
    json_parser_t p;
    json_err_t e;
    memset(&p, 0, sizeof p);
    p.s = (const unsigned char *)in.ptr;
    p.n = in.len;
    p.a = a;
    p.lim = *lim;
    e = root_start(&p);
    while (e == JSON_OK && p.cur != NULL) {
        e = next_step(&p);
    }
    if (e == JSON_OK) {
        skip_ws(&p);
        e = p.i < p.n ? fail(&p, JSON_E_SYNTAX, p.i) : JSON_OK;
    }
    *output.err_offset = e == JSON_OK ? 0 : p.err;
    *output.root = e == JSON_OK ? p.root : NULL;
    return e;
}

static json_err_t check_parse_args(core_arena_t *a, core_str_t in, const json_limits_t *l, size_t *off) {
    if (a == NULL || (in.ptr == NULL && in.len > 0)) {
        return JSON_E_ARG;
    }
    if (l->max_depth > JSON_MAX_DEPTH || l->max_input > JSON_MAX_INPUT) {
        return JSON_E_LIMIT;
    }
    if (in.len > l->max_input) {
        *off = l->max_input;
        return JSON_E_LIMIT;
    }
    return JSON_OK;
}

json_err_t json_parse(core_arena_t *a, core_str_t in, const json_limits_t *lim, json_output_t output) {
    json_limits_t l = lim != NULL ? *lim : json_limits_default();
    size_t off = 0, mark;
    json_err_t e;
    if (output.root == NULL) {
        if (output.err_offset != NULL) *output.err_offset = 0;
        return JSON_E_ARG;
    }
    *output.root = NULL;
    e = check_parse_args(a, in, &l, &off);
    if (e == JSON_OK) {
        mark = core_arena_mark(a);
        e = run(a, in, &l, (json_output_t){output.root, &off});
        if (e != JSON_OK && !core_arena_reset_to(a, mark)) {
            e = JSON_E_ARG;
        }
    }
    if (output.err_offset != NULL) *output.err_offset = off;
    return e;
}
