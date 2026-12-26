#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/money/pos/view_products/src/view_products_glue.h"

enum {
    VIEW_PRODUCTS_GROUP_WORD_BYTES = POS_NAME_BYTES + 24
};

typedef struct view_products_asked_out {
    core_buf_t *buffer;
    size_t limit;
    bool first;
    bool cut;
    uint8_t reserved[6];
} view_products_asked_out;

static size_t view_products_utf8_lead_len(unsigned char lead) {
    if (lead < 0x80u) return 1u;
    if (lead >= 0xC2u && lead <= 0xDFu) return 2u;
    if (lead >= 0xE0u && lead <= 0xEFu) return 3u;
    if (lead >= 0xF0u && lead <= 0xF4u) return 4u;
    return 1u;
}

static bool view_products_utf8_seq_ok(const unsigned char *bytes, size_t len, size_t step) {
    if (step > len) return false;
    for (size_t index = 1u; index < step; index++) {
        if ((bytes[index] & 0xC0u) != 0x80u) return false;
    }
    return true;
}

static size_t view_products_utf8_fit(const unsigned char *bytes, size_t len, size_t room) {
    size_t position = 0u;
    while (position < len && position < room) {
        size_t step = view_products_utf8_lead_len(bytes[position]);
        if (step > 1u && !view_products_utf8_seq_ok(bytes + position, len - position, step)) step = 1u;
        if (position + step > room) break;
        position += step;
    }
    return position;
}

static void view_products_asked_put(view_products_asked_out *target, core_str_t text) {
    size_t used;
    size_t room;
    size_t take;
    if (target->cut || text.len == 0u || text.ptr == NULL) return;
    used = core_buf_len(target->buffer);
    room = used < target->limit ? target->limit - used : 0u;
    if (text.len <= room) {
        core_buf_put_str(target->buffer, text);
        return;
    }
    take = view_products_utf8_fit((const unsigned char *)text.ptr, text.len, room);
    core_buf_put(target->buffer, text.ptr, take);
    target->cut = true;
}

static void view_products_asked_sep(view_products_asked_out *target) {
    if (!target->first) view_products_asked_put(target, core_str_from_cstr(", "));
    target->first = false;
}

static void view_products_asked_name(view_products_asked_out *target, const items_change_info *change) {
    view_products_asked_sep(target);
    view_products_asked_put(target, core_str_from_cstr("name "));
    view_products_asked_put(target, change->name);
}

static void view_products_asked_group(view_products_asked_out *target, const items_menu *menu, uint32_t group) {
    char storage[VIEW_PRODUCTS_GROUP_WORD_BYTES];
    core_buf_t scratch;
    view_products_asked_sep(target);
    view_products_asked_put(target, core_str_from_cstr("category "));
    if (!core_buf_init(&scratch, storage, sizeof storage)) return;
    view_products_data_append_group(&scratch, menu, group);
    view_products_asked_put(target, core_buf_str(&scratch));
}

static void view_products_asked_price(view_products_asked_out *target, int32_t price_cents) {
    char digits[WORDS_CENTS_BYTES];
    size_t length = words_cents_text(price_cents, digits, sizeof digits);
    view_products_asked_sep(target);
    view_products_asked_put(target, core_str_from_cstr("price "));
    view_products_asked_put(target, (core_str_t){.ptr = digits, .len = length});
}

static void view_products_asked_sales(view_products_asked_out *target, uint8_t forbid) {
    view_products_asked_sep(target);
    view_products_asked_put(target, core_str_from_cstr(forbid != 0u ? "off sale" : "back on sale"));
}

static void view_products_asked_add(view_products_asked_out *target, const items_menu *menu, const items_change_info *change) {
    view_products_asked_name(target, change);
    view_products_asked_group(target, menu, change->group);
    view_products_asked_price(target, change->price_cents);
    if (change->forbid != 0u) view_products_asked_sales(target, change->forbid);
}

static void view_products_asked_update(view_products_asked_out *target, const items_menu *menu,
                                       const items_change_info *change) {
    if ((change->mask & POS_FIELD_NAME) != 0u) view_products_asked_name(target, change);
    if ((change->mask & POS_FIELD_GROUP) != 0u) view_products_asked_group(target, menu, change->group);
    if ((change->mask & POS_FIELD_PRICE) != 0u) view_products_asked_price(target, change->price_cents);
    if ((change->mask & POS_FIELD_SALES) != 0u) view_products_asked_sales(target, change->forbid);
}

size_t view_products_asked_words(const items_menu *menu, const items_change_info *change, core_buf_t *buffer) {
    view_products_asked_out target;
    if (menu == NULL || change == NULL || buffer == NULL) return 0u;
    if (buffer->data == NULL || buffer->cap == 0u || core_buf_overflow(buffer)) return 0u;
    core_buf_truncate(buffer, 0u);
    target = (view_products_asked_out){.buffer = buffer, .limit = buffer->cap - 1u, .first = true};
    if (change->kind == POS_CHANGE_ADD) {
        view_products_asked_add(&target, menu, change);
    } else {
        view_products_asked_update(&target, menu, change);
    }
    return core_buf_len(buffer);
}
