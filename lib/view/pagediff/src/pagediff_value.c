#include <limits.h>
#include <string.h>

#include "lib/view/pagediff/src/pagediff_internal.h"

enum { DECIMAL_BASE = 10, INDEX_DIGITS_MOST = 9 };

typedef struct parse_slot {
    uint32_t value;
    uint32_t last;
} parse_slot;

typedef struct parse_run {
    pagediff_side *side;
    parse_slot *open;
    core_str_t key;
    uint32_t depth;
    uint32_t root;
} parse_run;

core_str_t pagediff_text_of(const char *words) {
    return core_str_from_cstr(words);
}

bool pagediff_is(core_str_t text, const char *other) {
    return core_str_eq(text, core_str_from_cstr(other));
}

void pagediff_mark(pagediff_side *side, pagediff_state state) {
    if (side->state == PAGEDIFF_READ) side->state = state;
}

bool pagediff_fail(pagediff_side *side, pagediff_state state) {
    pagediff_mark(side, state);
    return false;
}

int32_t pagediff_order(core_str_t left, core_str_t right) {
    size_t shorter = left.len < right.len ? left.len : right.len;
    int32_t compared = shorter > 0 ? (int32_t)memcmp(left.ptr, right.ptr, shorter) : 0;
    if (compared != 0) return compared;
    if (left.len < right.len) return -1;
    return left.len > right.len ? 1 : 0;
}

core_str_t pagediff_keep(pagediff_side *side, core_str_t text) {
    char *target;
    if (text.len == 0) return (core_str_t){NULL, 0};
    if (text.len > PAGEDIFF_PAGE_BYTES - side->pool_used) {
        pagediff_mark(side, PAGEDIFF_TOO_MANY);
        return (core_str_t){NULL, 0};
    }
    target = side->pool + side->pool_used;
    memcpy(target, text.ptr, text.len);
    side->pool_used += text.len;
    return (core_str_t){target, text.len};
}

uint32_t pagediff_add(pagediff_side *side, jpull_kind_t kind, core_str_t text) {
    core_str_t kept = {NULL, 0};
    uint32_t index;
    if (side->value_count >= PAGEDIFF_VALUES_MOST) {
        pagediff_mark(side, PAGEDIFF_TOO_MANY);
        return 0;
    }
    if (text.len > 0) {
        kept = pagediff_keep(side, text);
        if (side->state != PAGEDIFF_READ) return 0;
    }
    index = side->value_count;
    side->value_count++;
    side->values[index] = (pagediff_value){.kind = kind, .text = kept};
    return index;
}

static uint32_t *value_link(pagediff_side *side, uint32_t object, core_str_t key) {
    uint32_t *link = &side->values[object].first;
    while (*link != 0 && pagediff_order(side->values[*link].key, key) < 0) link = &side->values[*link].next;
    return link;
}

void pagediff_put(pagediff_side *side, uint32_t object, uint32_t value) {
    uint32_t *link = value_link(side, object, side->values[value].key);
    bool replaces = *link != 0 && core_str_eq(side->values[*link].key, side->values[value].key);
    side->values[value].next = replaces ? side->values[*link].next : *link;
    if (!replaces) side->values[object].count++;
    *link = value;
}

void pagediff_drop(pagediff_side *side, uint32_t object, uint32_t value) {
    *value_link(side, object, side->values[value].key) = side->values[value].next;
    side->values[object].count--;
}

static bool is_decimal_digit(unsigned char byte) {
    return byte >= '0' && byte <= '9';
}

bool pagediff_index_of(core_str_t text, uint32_t *out) {
    uint32_t value = 0;
    unsigned char first;
    if (text.len == 0 || text.len > INDEX_DIGITS_MOST) return false;
    if (text.len == 1 && text.ptr[0] == '0') {
        *out = 0;
        return true;
    }
    first = (unsigned char)text.ptr[0];
    if (first < '1' || first > '9') return false;
    for (size_t pos = 0; pos < text.len; pos++) {
        unsigned char byte = (unsigned char)text.ptr[pos];
        if (!is_decimal_digit(byte)) return false;
        value = value * DECIMAL_BASE + (uint32_t)byte - (uint32_t)'0';
    }
    *out = value;
    return true;
}

static uint32_t child_object(pagediff_side *side, uint32_t place, core_str_t name) {
    uint32_t node = side->values[place].first;
    while (node != 0) {
        side->work++;
        if (core_str_eq(side->values[node].key, name)) return node;
        node = side->values[node].next;
    }
    return 0;
}

static uint32_t child_array(pagediff_side *side, uint32_t place, core_str_t name) {
    uint32_t target = 0;
    uint32_t node = side->values[place].first;
    if (!pagediff_index_of(name, &target) || target >= side->values[place].count) return 0;
    for (uint32_t step = 0; step < target && node != 0; step++) {
        side->work++;
        node = side->values[node].next;
    }
    side->work++;
    return node;
}

uint32_t pagediff_child(pagediff_side *side, uint32_t place, core_str_t name) {
    if (place == 0) return 0;
    if (side->values[place].kind == JP_BEGIN_OBJ) return child_object(side, place, name);
    if (side->values[place].kind == JP_BEGIN_ARR) return child_array(side, place, name);
    return 0;
}

static bool parse_attach_object(parse_run *run, uint32_t parent, uint32_t value) {
    pagediff_side *side = run->side;
    uint32_t *link = value_link(side, parent, run->key);
    if (*link != 0 && core_str_eq(side->values[*link].key, run->key)) {
        return pagediff_fail(side, PAGEDIFF_NOT_JSON);
    }
    if (side->values[parent].count >= PAGEDIFF_MEMBERS_MOST) {
        return pagediff_fail(side, PAGEDIFF_TOO_MANY);
    }
    side->values[value].key = run->key;
    pagediff_put(side, parent, value);
    return true;
}

static bool parse_attach(parse_run *run, uint32_t value) {
    parse_slot *slot;
    pagediff_value *parent;
    if (run->depth == 0) {
        run->root = value;
        return true;
    }
    slot = &run->open[run->depth - 1];
    parent = &run->side->values[slot->value];
    if (parent->kind == JP_BEGIN_OBJ) return parse_attach_object(run, slot->value, value);
    if (slot->last == 0) {
        parent->first = value;
    } else {
        run->side->values[slot->last].next = value;
    }
    slot->last = value;
    parent->count++;
    return true;
}

static bool parse_value(parse_run *run, const jpull_tok_t *token) {
    uint32_t value = pagediff_add(run->side, token->kind, token->text);
    bool is_open = token->kind == JP_BEGIN_OBJ || token->kind == JP_BEGIN_ARR;
    if (value == 0 || !parse_attach(run, value)) return false;
    if (!is_open) return true;
    if (run->depth >= PAGEDIFF_DEPTH_MOST) return pagediff_fail(run->side, PAGEDIFF_NOT_JSON);
    run->open[run->depth] = (parse_slot){.value = value, .last = 0};
    run->depth++;
    return true;
}

static bool parse_step(parse_run *run, const jpull_tok_t *token) {
    if (token->kind == JP_KEY) {
        run->key = pagediff_keep(run->side, token->text);
        return run->side->state == PAGEDIFF_READ;
    }
    if (token->kind == JP_END_OBJ || token->kind == JP_END_ARR) {
        if (run->depth == 0) return pagediff_fail(run->side, PAGEDIFF_NOT_JSON);
        run->depth--;
        return true;
    }
    if (token->kind == JP_ERROR || token->kind == JP_NEED_MORE) {
        return pagediff_fail(run->side, PAGEDIFF_NOT_JSON);
    }
    return parse_value(run, token);
}

uint32_t pagediff_parse(pagediff_room *room, pagediff_side *side, core_str_t line) {
    parse_slot open[PAGEDIFF_DEPTH_MOST];
    jpull_limits_t limits = {PAGEDIFF_DEPTH_MOST, SIZE_MAX, false};
    parse_run run = {.side = side, .open = open};
    jpull_kind_t kind;
    if (!jpull_init(&room->pull, room->scratch, sizeof room->scratch, &limits) || !jpull_feed(&room->pull, line, true)) {
        pagediff_mark(side, PAGEDIFF_NOT_JSON);
        return 0;
    }
    for (;;) {
        kind = jpull_next(&room->pull, &room->token);
        if (kind == JP_END) return run.root;
        if (!parse_step(&run, &room->token)) return 0;
    }
}
