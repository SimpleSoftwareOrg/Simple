/* simfs_tab: the entry table of simfs (see simfs_tab.h). */
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/sim/simfs_tab/simfs_tab.h"

void simtab_init(simtab_t *t, void *storage, uint32_t nfiles) {
    t->nfiles = nfiles;
    t->count = 0;
    t->ents = storage;
    t->data = (unsigned char *)storage + (size_t)nfiles * sizeof(simtab_ent_t);
}

static bool name_ok(core_str_t s) {
    size_t i;
    if (s.len == 0 || s.len > PORTS_KFS_NAME_MAX || s.ptr[0] == '.') {
        return false;
    }
    for (i = 0; i < s.len; i++) {
        unsigned char c = (unsigned char)s.ptr[i];
        if (core_ascii_control(c) || c == '/') {
            return false;
        }
    }
    return true;
}

bool simtab_str_bad(core_str_t s) {
    return s.ptr == NULL && s.len > 0;
}

ports_kfs_err_t simtab_name_err(core_str_t s) {
    if (simtab_str_bad(s)) {
        return PORTS_KFS_E_ARG;
    }
    return name_ok(s) ? PORTS_KFS_OK : PORTS_KFS_E_NAME;
}

/* Sign of (entry name) - s, bytes unsigned, a prefix is smaller; the empty s is smaller than every name. */
static int cmp(const simtab_ent_t *e, core_str_t s) {
    int c;
    if (s.len == 0) {
        return 1;
    }
    if (s.len < e->len) {
        c = memcmp(e->name, s.ptr, s.len);
        return c != 0 ? c : 1;
    }
    c = memcmp(e->name, s.ptr, e->len);
    if (c != 0) {
        return c;
    }
    return e->len == s.len ? 0 : -1;
}

uint32_t simtab_first_ge(const simtab_t *t, core_str_t s) {
    uint32_t i = 0;
    while (i < t->count && cmp(&t->ents[i], s) < 0) {
        i++;
    }
    return i;
}

bool simtab_is_at(const simtab_t *t, uint32_t i, core_str_t s) {
    return i < t->count && cmp(&t->ents[i], s) == 0;
}

size_t simtab_off(const simtab_t *t, uint32_t idx) {
    size_t s = 0;
    uint32_t i;
    for (i = 0; i < idx; i++) {
        s += t->ents[i].size;
    }
    return s;
}

size_t simtab_used(const simtab_t *t) {
    return simtab_off(t, t->count);
}

void simtab_set_data(simtab_t *t, uint32_t i, simtab_edit_t edit) {
    simtab_ent_t *e = &t->ents[i];
    size_t off = simtab_off(t, i);
    size_t end = simtab_off(t, i + 1u);
    memmove(t->data + off + edit.keep + edit.size, t->data + end, simtab_used(t) - end);
    if (edit.data != NULL) {
        memcpy(t->data + off + edit.keep, edit.data, edit.size);
    }
    e->size = core_at_most_u32(edit.keep + edit.size, UINT32_MAX);
}

/* Entries src..count-1 move to start at dst (insert: dst = src + 1, erase: dst = src - 1). */
static void move_ents(simtab_t *t, uint32_t dst, uint32_t src) {
    memmove(&t->ents[dst], &t->ents[src], (size_t)(t->count - src) * sizeof(simtab_ent_t));
}

void simtab_insert(simtab_t *t, uint32_t i, core_str_t name) {
    simtab_ent_t *e = &t->ents[i];
    move_ents(t, i + 1u, i);
    memcpy(e->name, name.ptr, name.len);
    e->len = core_at_most_u8(name.len, PORTS_KFS_NAME_MAX);
    e->size = 0;
    t->count++;
}

void simtab_erase(simtab_t *t, uint32_t i) {
    simtab_set_data(t, i, (simtab_edit_t){0, NULL, 0});
    move_ents(t, i, i + 1u);
    t->count--;
}
