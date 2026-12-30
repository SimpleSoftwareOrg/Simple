#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

enum {
    RECIPES_ASK_MILLI = 1000,
    RECIPES_ASK_DECIMAL_BASE = 10,
    RECIPES_ASK_SUMMARY_SUFFIX = 4,
    RECIPES_ASK_SUMMARY_FIT = RECIPES_ASK_SUMMARY_MAX - RECIPES_ASK_SUMMARY_SUFFIX,
    RECIPES_ASK_PART_TEXT_BYTES = 128
};

static const char recipes_ask_data_digits[] = "0123456789";

static void recipes_ask_data_decimals(core_buf_t *buffer, int64_t part) {
    if (part == 0) return;
    core_buf_put_char(buffer, '.');
    for (int64_t scale = RECIPES_ASK_MILLI / RECIPES_ASK_DECIMAL_BASE; scale > 0 && part > 0; scale /= RECIPES_ASK_DECIMAL_BASE) {
        core_buf_put_char(buffer, recipes_ask_data_digits[part / scale]);
        part %= scale;
    }
}

void recipes_ask_data_put_amount(core_buf_t *buffer, int64_t milli) {
    int64_t whole = milli / RECIPES_ASK_MILLI;
    int64_t part = milli % RECIPES_ASK_MILLI;
    if (milli < 0) {
        core_buf_put_char(buffer, '-');
        whole = -whole;
        part = -part;
    }
    core_buf_put_u64(buffer, (uint64_t)whole);
    recipes_ask_data_decimals(buffer, part);
}

void recipes_ask_data_put_unit(core_buf_t *buffer, uint8_t unit, int64_t milli) {
    if (unit == RECIPES_UNIT_ML) {
        core_buf_put_str(buffer, core_str_from_cstr(" ml"));
    } else if (unit == RECIPES_UNIT_PIECE) {
        core_buf_put_str(buffer, core_str_from_cstr(milli == RECIPES_ASK_MILLI ? " piece" : " pieces"));
    }
}

void recipes_ask_data_put_size(core_buf_t *buffer, const trade_drain_size *size) {
    if (size == NULL || size->size_milli <= 0) {
        core_buf_put_str(buffer, core_str_from_cstr("no size"));
        return;
    }
    core_buf_put_str(buffer, core_str_from_cstr(size->unit == RECIPES_UNIT_ML ? "bottle " : "pack "));
    recipes_ask_data_put_amount(buffer, size->size_milli);
    core_buf_put_str(buffer, core_str_from_cstr(recipes_ask_unit_word(size->unit, size->size_milli)));
}

static void recipes_ask_data_put_article(core_buf_t *buffer, const recipes_link *link) {
    core_str_t name = recipes_ask_article_name(link);
    core_buf_put_str(buffer, name.len == 0u ? core_str_from_cstr("supplier article ") : name);
    if (name.len > 0u) core_buf_put_str(buffer, core_str_from_cstr(" ("));
    core_buf_put_str(buffer, recipes_ask_article_code(link));
    if (name.len > 0u) core_buf_put_char(buffer, ')');
}

void recipes_ask_data_put_part_name(core_buf_t *buffer, const recipes_book *book, uint32_t stock) {
    const recipes_item *item = recipes_book_item(book, stock);
    const recipes_link *link = item == NULL ? recipes_book_link(book, stock) : NULL;
    size_t bytes = 0;
    if (link != NULL) {
        recipes_ask_data_put_article(buffer, link);
        return;
    }
    bytes = item == NULL ? 0u : recipes_ask_name_bytes(item->name);
    if (bytes == 0u) {
        core_buf_put_str(buffer, core_str_from_cstr("(no name)"));
        return;
    }
    core_buf_put_str(buffer, (core_str_t){item->name, bytes});
}

void recipes_ask_data_put_part(core_buf_t *buffer, const recipes_book *book, const trade_drain_part *part) {
    trade_drain_size pack = recipes_book_pack(book, part->stock);
    recipes_ask_data_put_amount(buffer, part->amount_milli);
    recipes_ask_data_put_unit(buffer, pack.unit, part->amount_milli);
    core_buf_put_char(buffer, ' ');
    recipes_ask_data_put_part_name(buffer, book, part->stock);
}

size_t recipes_ask_data_utf8_cut(core_str_t text, size_t limit) {
    size_t cut = text.len < limit ? text.len : limit;
    if (cut == text.len || text.ptr == NULL) return cut;
    while (cut > 0u && json_utf8_continues((unsigned char)text.ptr[cut])) {
        cut--;
    }
    return cut;
}

void recipes_ask_data_summary_start(recipes_ask_summary_buf *summary, char *place, size_t capacity) {
    summary->place = place;
    summary->fit_len = 0;
    summary->first_len = 0;
    summary->stopped = !core_buf_init(&summary->buffer, place, capacity);
}

static void recipes_ask_data_summary_cut(recipes_ask_summary_buf *summary, core_str_t part, bool first) {
    size_t cut = 0;
    if (summary->fit_len > 0u) {
        core_buf_truncate(&summary->buffer, summary->fit_len);
    } else if (first) {
        cut = recipes_ask_data_utf8_cut(part, RECIPES_ASK_SUMMARY_FIT);
        core_buf_truncate(&summary->buffer, 0u);
        core_buf_put(&summary->buffer, part.ptr, cut);
    } else {
        cut = recipes_ask_data_utf8_cut((core_str_t){summary->place, summary->first_len}, RECIPES_ASK_SUMMARY_FIT);
        core_buf_truncate(&summary->buffer, cut);
    }
    core_buf_put_str(&summary->buffer, core_str_from_cstr(" ..."));
    summary->stopped = true;
}

void recipes_ask_data_summary_add(recipes_ask_summary_buf *summary, core_str_t part, bool first) {
    size_t used = core_buf_len(&summary->buffer);
    size_t sep = first ? 0u : sizeof ", " - 1u;
    if (summary->stopped) return;
    if (part.len > RECIPES_ASK_SUMMARY_MAX || sep > RECIPES_ASK_SUMMARY_MAX - part.len ||
        used > RECIPES_ASK_SUMMARY_MAX - sep - part.len) {
        recipes_ask_data_summary_cut(summary, part, first);
        return;
    }
    if (!first) core_buf_put_str(&summary->buffer, core_str_from_cstr(", "));
    core_buf_put_str(&summary->buffer, part);
    used = core_buf_len(&summary->buffer);
    if (first) summary->first_len = used;
    if (used <= RECIPES_ASK_SUMMARY_FIT) summary->fit_len = used;
}

core_str_t recipes_ask_data_summary_finish(const recipes_ask_summary_buf *summary) {
    return core_buf_str(&summary->buffer);
}

core_str_t recipes_ask_data_summary(const recipes_book *book, const trade_drain_recipe *recipe, char *place, size_t capacity) {
    recipes_ask_summary_buf summary;
    char part_text[RECIPES_ASK_PART_TEXT_BYTES];
    core_buf_t part_buf;
    uint32_t count = recipe->count < RECIPES_PARTS_MAX ? recipe->count : RECIPES_PARTS_MAX;
    recipes_ask_data_summary_start(&summary, place, capacity);
    for (uint32_t index = 0; index < count && !summary.stopped; index++) {
        if (!core_buf_init(&part_buf, part_text, sizeof part_text)) return (core_str_t){NULL, 0};
        recipes_ask_data_put_part(&part_buf, book, &recipe->parts[index]);
        recipes_ask_data_summary_add(&summary, core_buf_str(&part_buf), index == 0u);
    }
    return recipes_ask_data_summary_finish(&summary);
}
