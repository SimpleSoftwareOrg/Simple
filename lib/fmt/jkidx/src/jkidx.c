#include "lib/fmt/jkidx/jkidx.h"

#include <string.h>

static int key_cmp(core_str_t a, core_str_t b) {
    if (a.len < b.len) {
        return -1;
    }
    if (a.len > b.len) {
        return 1;
    }
    return a.len == 0 ? 0 : memcmp(a.ptr, b.ptr, a.len);
}

static bool is_red(const jkidx_node_t *m) { return m != NULL && m->red; }

static jkidx_node_t *rot1(jkidx_node_t *r, int dir) {
    jkidx_node_t *s = r->kid[!dir];
    r->kid[!dir] = s->kid[dir];
    s->kid[dir] = r;
    r->red = true;
    s->red = false;
    return s;
}

static jkidx_node_t *rot2(jkidx_node_t *r, int dir) {
    r->kid[!dir] = rot1(r->kid[!dir], !dir);
    return rot1(r, dir);
}

typedef struct descend_cursor_t {
    jkidx_node_t *t;
    jkidx_node_t *g;
    jkidx_node_t *p;
    jkidx_node_t *q;
    int32_t dir;
    int32_t last;
} descend_cursor_t;

static void fix_red(descend_cursor_t *cur) {
    if (is_red(cur->q) && is_red(cur->p)) {
        int32_t d2 = cur->t->kid[1] == cur->g;
        cur->t->kid[d2] = cur->q == cur->p->kid[cur->last] ? rot1(cur->g, !cur->last) : rot2(cur->g, !cur->last);
    }
}

static void attach_or_split(descend_cursor_t *cur, jkidx_node_t *nn) {
    if (cur->q == NULL) {
        cur->q = nn;
        cur->p->kid[cur->dir] = nn;
    } else if (is_red(cur->q->kid[0]) && is_red(cur->q->kid[1])) {
        cur->q->red = true;
        cur->q->kid[0]->red = false;
        cur->q->kid[1]->red = false;
    }
}

static void advance_cursor(descend_cursor_t *cur, int32_t cmp) {
    cur->last = cur->dir;
    cur->dir = cmp < 0 ? 1 : 0;
    cur->t = cur->g != NULL ? cur->g : cur->t;
    cur->g = cur->p;
    cur->p = cur->q;
    cur->q = cur->q->kid[cur->dir];
}

static bool descend(jkidx_node_t *head, jkidx_node_t *nn) {
    descend_cursor_t cur = {.t = NULL, .g = NULL, .p = head, .q = head->kid[1], .dir = 1, .last = 1};
    for (;;) {
        attach_or_split(&cur, nn);
        fix_red(&cur);
        if (cur.q == nn) {
            return true;
        }
        int32_t cmp = key_cmp(cur.q->key, nn->key);
        if (cmp == 0) {
            return false;
        }
        advance_cursor(&cur, cmp);
    }
}

bool jkidx_insert(jkidx_node_t **root, jkidx_node_t *nn) {
    jkidx_node_t head = {.kid = {NULL, *root}};
    bool ok;
    nn->red = true;
    ok = descend(&head, nn);
    *root = head.kid[1];
    (*root)->red = false;
    return ok;
}
