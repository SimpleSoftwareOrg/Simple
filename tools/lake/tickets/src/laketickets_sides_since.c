#include <string.h>

#include "tools/lake/tickets/laketickets_sides.h"
#include "tools/lake/tickets/src/laketickets_internal.h"

static void put_clean(core_str_t text, core_buf_t *out) {
    laketickets_row row = {0};
    laketickets_clean_title(&row, text);
    core_buf_put(out, row.title, row.title_length);
}

static bool claim_wait(const laketickets_face *right, core_str_t target, bool used[FMTISSUE_NUMBERS]) {
    for (uint32_t index = 0; index < right->wait_count; index++) {
        if (used[index] || !core_str_eq(target, right->waits[index])) continue;
        used[index] = true;
        return true;
    }
    return false;
}

static bool same_order(const laketickets_face *left, const laketickets_face *right) {
    bool used[FMTISSUE_NUMBERS] = {0};
    if (left->wait_count != right->wait_count) return false;
    for (uint32_t index = 0; index < left->wait_count; index++) {
        if (!claim_wait(right, left->waits[index], used)) return false;
    }
    return true;
}

static bool same_field(const laketickets_face *left, const laketickets_face *right, laketickets_field field) {
    if (field == LAKETICKETS_FIELD_STATE) return left->is_closed == right->is_closed;
    if (field == LAKETICKETS_FIELD_TITLE) return core_str_eq(left->title, right->title);
    if (field == LAKETICKETS_FIELD_WORDS) return memcmp(left->digest, right->digest, LAKETICKETS_DIGEST_BYTES) == 0;
    if (field == LAKETICKETS_FIELD_PARENT) return core_str_eq(left->parent, right->parent);
    if (field == LAKETICKETS_FIELD_ORDER) return same_order(left, right);
    return left->boxes_open == right->boxes_open && left->boxes_ticked == right->boxes_ticked;
}

static void put_order(const laketickets_face *face, core_buf_t *out) {
    if (face->wait_count == 0) {
        core_buf_put_str(out, (core_str_t){"none", 4});
        return;
    }
    for (uint32_t index = 0; index < face->wait_count; index++) {
        if (index > 0) core_buf_put_str(out, (core_str_t){", ", 2});
        put_clean(face->waits[index], out);
    }
}

static void put_meta_field(const laketickets_item *item, laketickets_field field, core_buf_t *out) {
    const laketickets_face *face = &item->now;
    if (field == LAKETICKETS_FIELD_STATE) {
        core_buf_put_str(out, core_str_from_cstr(face->is_closed ? "  state: closed\n" : "  state: open\n"));
    } else if (field == LAKETICKETS_FIELD_TITLE) {
        core_buf_put_str(out, (core_str_t){"  title: ", 9});
        put_clean(face->title, out);
        core_buf_put_char(out, '\n');
    } else {
        core_buf_put_str(out, (core_str_t){"  words: copy them from item ", 29});
        core_buf_put_u64(out, item->item);
        core_buf_put_char(out, '\n');
    }
}

static void put_link_field(const laketickets_face *face, laketickets_field field, core_buf_t *out) {
    if (field == LAKETICKETS_FIELD_PARENT) {
        core_buf_put_str(out, (core_str_t){"  parent: ", 10});
        if (face->parent.len == 0) core_buf_put_str(out, (core_str_t){"none", 4});
        else put_clean(face->parent, out);
        core_buf_put_char(out, '\n');
    } else if (field == LAKETICKETS_FIELD_ORDER) {
        core_buf_put_str(out, (core_str_t){"  order: ", 9});
        put_order(face, out);
        core_buf_put_char(out, '\n');
    } else {
        core_buf_put_str(out, (core_str_t){"  boxes: ", 9});
        core_buf_put_u64(out, face->boxes_ticked);
        core_buf_put_str(out, (core_str_t){" of ", 4});
        core_buf_put_u64(out, (uint64_t)face->boxes_ticked + face->boxes_open);
        core_buf_put_str(out, (core_str_t){" ticked\n", 8});
    }
}

static void put_field_line(const laketickets_item *item, laketickets_field field, core_buf_t *out) {
    if (field <= LAKETICKETS_FIELD_WORDS) put_meta_field(item, field, out);
    else put_link_field(&item->now, field, out);
}

static void put_since_head(const laketickets_item *item, bool is_new, bool is_closed, core_buf_t *out) {
    const char *label = is_new && is_closed ? "new, closed" : is_new ? "new" : is_closed ? "closed" : "changed";
    core_buf_put_str(out, item->project);
    if (item->number == 0) {
        core_buf_put_str(out, (core_str_t){" item ", 6});
        core_buf_put_u64(out, item->item);
        core_buf_put_str(out, (core_str_t){": ", 2});
    } else {
        core_buf_put_char(out, '#');
        core_buf_put_u64(out, item->number);
        core_buf_put_str(out, (core_str_t){" (item ", 7});
        core_buf_put_u64(out, item->item);
        core_buf_put_str(out, (core_str_t){"): ", 3});
    }
    core_buf_put_str(out, core_str_from_cstr(label));
    core_buf_put_char(out, '\n');
}

static bool put_since_fields(const laketickets_item *item, core_buf_t *out) {
    bool any = false;
    for (laketickets_field field = LAKETICKETS_FIELD_STATE; field <= LAKETICKETS_FIELD_BOXES; field++) {
        if (item->number != 0 && same_field(&item->now, &item->was, field)) continue;
        put_field_line(item, field, out);
        any = true;
    }
    return any;
}

bool laketickets_put_since(const laketickets_item *item, uint64_t start, core_buf_t *out) {
    bool is_new;
    bool is_closed;
    if (item == NULL || out == NULL) return false;
    is_new = item->made >= start;
    is_closed = item->closed > 0 && item->closed >= start;
    if (!is_new && !is_closed && item->changed < start) return true;
    put_since_head(item, is_new, is_closed, out);
    if (!put_since_fields(item, out)) core_buf_put_str(out, (core_str_t){"  nothing differs from the last import\n", 39});
    return !core_buf_overflow(out);
}
