#include <stddef.h>
#include <string.h>

#include "systems/posting/shared/posting_utf8/posting_utf8.h"
#include "systems/posting/shared/switch_list/src/switch_list_internal.h"

static const char switch_list_digits[10] = "0123456789";
static const char switch_list_hex_digits[16] = "0123456789abcdef";
static const char switch_list_plain_head[] = "Not switched on yet. This is what then goes out by itself on channel ";
static const char switch_list_wrong_head[] =
    "Not switched on: the code is not the one of this list, because the list changed or the code is another one. "
    "This is what then goes out by itself on channel ";
static const char switch_list_kind_post[] = "a new post";
static const char switch_list_kind_text[] = "a new text for the post that is online";
static const char switch_list_kind_delete[] = "the deletion of the post that is online";
static const char switch_list_wait_key[] = "; waits for the key";
static const char switch_list_wait_enabled[] = "; waits until the channel is enabled";
static const char switch_list_wait_switch[] = "; waits for the switch";
static const char switch_list_wait_place[] = "; waits for its place";
static const char switch_list_wait_quiet[] = "; waits, because its day is a quiet day";
static const char switch_list_wait_long[] = "; waits, because the text is too long";
static const char switch_list_wait_word[] = "; waits, because a word or a price in it is not allowed";
static const char switch_list_week_changed[] = "; an event of its week changed after the yes: read it with show";
static const char switch_list_week_unwatched[] = "; its week is not watched: read it with show";
static const char switch_list_under_way[] = "; under way, may go out";
static const char switch_list_more_head[] = "More follow: call ";
static const char switch_list_more_from[] = " again with from=";
static const char switch_list_more_tail[] = ". The code stands on the last page.\n";
static const char switch_list_last_head[] = "Show this list to the person who asked and wait for their yes. Only then call ";
static const char switch_list_last_leaves[] = " again with leaves=\"";
static const char switch_list_last_end[] = "\".\n";

typedef struct switch_list_out {
    char *data;
    size_t cap;
    size_t used;
    bool is_dry;
    uint8_t reserved[7];
} switch_list_out;

static bool switch_list_emit(switch_list_out *out, const char *bytes, size_t length) {
    if (out->is_dry) {
        if (length > SIZE_MAX - out->used) return false;
        out->used += length;
        return true;
    }
    if (out->used > out->cap || length > out->cap - out->used) return false;
    memcpy(out->data + out->used, bytes, length);
    out->used += length;
    return true;
}

static bool switch_list_emit_u64(switch_list_out *out, uint64_t value) {
    char buffer[20];
    size_t used = 0;
    do {
        uint64_t remainder = value % 10u;
        value /= 10u;
        used++;
        buffer[sizeof buffer - used] = switch_list_digits[remainder];
    } while (value != 0);
    return switch_list_emit(out, buffer + sizeof buffer - used, used);
}

static bool switch_list_emit_i64(switch_list_out *out, int64_t value) {
    uint64_t magnitude = 0;
    memcpy(&magnitude, &value, sizeof magnitude);
    if (value < 0) {
        if (!switch_list_emit(out, "-", 1)) return false;
        magnitude = 0u - magnitude;
    }
    return switch_list_emit_u64(out, magnitude);
}

static bool switch_list_emit_pad(switch_list_out *out, uint32_t value, size_t width) {
    uint32_t scale = 1;
    for (size_t step = 1; step < width; step++) scale *= 10u;
    while (scale > 1u && value < scale) {
        if (!switch_list_emit(out, "0", 1)) return false;
        scale /= 10u;
    }
    return switch_list_emit_u64(out, value);
}

static bool switch_list_emit_hex_id(switch_list_out *out, const uint8_t *bytes) {
    char pair[2];
    for (size_t index = 0; index < SWITCH_LIST_ID_BYTES; index++) {
        uint32_t wide = bytes[index];
        pair[0] = switch_list_hex_digits[wide >> 4];
        pair[1] = switch_list_hex_digits[wide & 15u];
        if (!switch_list_emit(out, pair, 2u)) return false;
    }
    return true;
}

static size_t switch_list_words_copy(core_str_t text, char *out) {
    size_t shown = posting_utf8_prefix(text.ptr, text.len, SWITCH_LIST_FIRST_WORDS);
    for (size_t index = 0; index < shown; index++) {
        uint8_t byte = 0;
        uint8_t put = SWITCH_LIST_ASCII_SPACE;
        memcpy(&byte, text.ptr + index, 1u);
        if (byte >= SWITCH_LIST_ASCII_SPACE && byte != SWITCH_LIST_ASCII_QUOTE) put = byte;
        memcpy(&out[index], &put, 1u);
    }
    return shown;
}

static bool switch_list_emit_text(switch_list_out *out, core_str_t text) {
    char transformed[SWITCH_LIST_FIRST_WORDS];
    size_t shown = 0;
    if (text.ptr == NULL || text.len == 0) return true;
    shown = switch_list_words_copy(text, transformed);
    if (!switch_list_emit(out, ": \"", 3)) return false;
    if (!switch_list_emit(out, transformed, shown)) return false;
    if (shown < text.len) {
        if (!switch_list_emit(out, " ...", 4)) return false;
    }
    return switch_list_emit(out, "\"", 1);
}

static bool switch_list_emit_kind(switch_list_out *out, uint8_t kind) {
    switch (kind) {
    case SWITCH_LIST_NEW_POST: return switch_list_emit(out, switch_list_kind_post, sizeof switch_list_kind_post - 1u);
    case SWITCH_LIST_NEW_TEXT: return switch_list_emit(out, switch_list_kind_text, sizeof switch_list_kind_text - 1u);
    case SWITCH_LIST_DELETION: return switch_list_emit(out, switch_list_kind_delete, sizeof switch_list_kind_delete - 1u);
    default: return true;
    }
}

static bool switch_list_emit_waits(switch_list_out *out, uint8_t waits) {
    switch (waits) {
    case SWITCH_LIST_WAITS_NOTHING: return true;
    case SWITCH_LIST_WAITS_KEY: return switch_list_emit(out, switch_list_wait_key, sizeof switch_list_wait_key - 1u);
    case SWITCH_LIST_WAITS_ENABLED: return switch_list_emit(out, switch_list_wait_enabled, sizeof switch_list_wait_enabled - 1u);
    case SWITCH_LIST_WAITS_SWITCH: return switch_list_emit(out, switch_list_wait_switch, sizeof switch_list_wait_switch - 1u);
    case SWITCH_LIST_WAITS_PLACE: return switch_list_emit(out, switch_list_wait_place, sizeof switch_list_wait_place - 1u);
    case SWITCH_LIST_WAITS_QUIET_DAY: return switch_list_emit(out, switch_list_wait_quiet, sizeof switch_list_wait_quiet - 1u);
    case SWITCH_LIST_WAITS_TOO_LONG: return switch_list_emit(out, switch_list_wait_long, sizeof switch_list_wait_long - 1u);
    case SWITCH_LIST_WAITS_WORD: return switch_list_emit(out, switch_list_wait_word, sizeof switch_list_wait_word - 1u);
    default: return true;
    }
}

static bool switch_list_emit_week(switch_list_out *out, uint8_t week) {
    switch (week) {
    case SWITCH_LIST_WEEK_CHANGED: return switch_list_emit(out, switch_list_week_changed, sizeof switch_list_week_changed - 1u);
    case SWITCH_LIST_WEEK_UNWATCHED: return switch_list_emit(out, switch_list_week_unwatched, sizeof switch_list_week_unwatched - 1u);
    default: return true;
    }
}

static bool switch_list_emit_flags(switch_list_out *out, const switch_list_item *item) {
    if (item->is_under_way != 0) {
        if (!switch_list_emit(out, switch_list_under_way, sizeof switch_list_under_way - 1u)) return false;
    }
    if (!switch_list_emit_waits(out, item->waits)) return false;
    return switch_list_emit_week(out, item->week);
}

static bool switch_list_emit_date(switch_list_out *out, const post_local_date *local) {
    if (!switch_list_emit_pad(out, local->year, 4u)) return false;
    if (!switch_list_emit(out, "-", 1)) return false;
    if (!switch_list_emit_pad(out, local->month, 2u)) return false;
    if (!switch_list_emit(out, "-", 1)) return false;
    return switch_list_emit_pad(out, local->day, 2u);
}

static bool switch_list_emit_time(switch_list_out *out, const post_local_date *local) {
    if (!switch_list_emit_pad(out, local->hour, 2u)) return false;
    if (!switch_list_emit(out, ":", 1)) return false;
    return switch_list_emit_pad(out, local->minute, 2u);
}

static bool switch_list_emit_when_local(switch_list_out *out, const posting_zone_setting *zone, int64_t due_utc) {
    post_local_date local;
    if (!posting_zone_local_date(zone, due_utc, &local)) return false;
    if (!switch_list_emit_date(out, &local)) return false;
    if (!switch_list_emit(out, " ", 1)) return false;
    return switch_list_emit_time(out, &local);
}

static bool switch_list_emit_when_utc(switch_list_out *out, int64_t due_utc) {
    if (!switch_list_emit(out, "at ", 3)) return false;
    if (!switch_list_emit_i64(out, due_utc)) return false;
    return switch_list_emit(out, " seconds UTC", 12);
}

static bool switch_list_emit_when(switch_list_out *out, int64_t due_utc, const switch_list_ask *ask) {
    const posting_zone_setting *zone = ask->zone;
    if (due_utc <= ask->now_utc) return switch_list_emit(out, "at once", 7);
    if (zone != NULL && posting_zone_valid(zone)) {
        if (switch_list_emit_when_local(out, zone, due_utc)) return true;
    }
    return switch_list_emit_when_utc(out, due_utc);
}

static bool switch_list_emit_item_start(switch_list_out *out, const switch_list_item *item, uint32_t ordinal) {
    if (!switch_list_emit_u64(out, ordinal)) return false;
    if (!switch_list_emit(out, ". post ", 7)) return false;
    if (!switch_list_emit_hex_id(out, item->post_id)) return false;
    if (!switch_list_emit(out, " revision ", 10)) return false;
    if (!switch_list_emit_u64(out, item->revision)) return false;
    return switch_list_emit(out, ", ", 2);
}

static bool switch_list_emit_item_body(switch_list_out *out, const switch_list_item *item, const switch_list_ask *ask) {
    if (!switch_list_emit_kind(out, item->kind)) return false;
    if (!switch_list_emit(out, ", ", 2)) return false;
    if (!switch_list_emit_when(out, item->due_utc, ask)) return false;
    if (item->kind != SWITCH_LIST_DELETION) return switch_list_emit_text(out, item->text);
    return true;
}

static bool switch_list_emit_item_end(switch_list_out *out, const switch_list_item *item) {
    if (!switch_list_emit_flags(out, item)) return false;
    return switch_list_emit(out, "\n", 1);
}

static bool switch_list_emit_item(switch_list_out *out, const switch_list_item *item, const switch_list_ask *ask,
                                  uint32_t ordinal) {
    if (!switch_list_emit_item_start(out, item, ordinal)) return false;
    if (!switch_list_emit_item_body(out, item, ask)) return false;
    return switch_list_emit_item_end(out, item);
}

static bool switch_list_emit_tool(switch_list_out *out, const switch_list_ask *ask) {
    const char *tool = "";
    size_t length;
    if (ask->tool != NULL) tool = ask->tool;
    length = strlen(tool);
    return switch_list_emit(out, tool, length);
}

static bool switch_list_emit_head_choice(switch_list_out *out, const switch_list_ask *ask) {
    if (ask->is_code_wrong != 0) {
        return switch_list_emit(out, switch_list_wrong_head, sizeof switch_list_wrong_head - 1u);
    }
    return switch_list_emit(out, switch_list_plain_head, sizeof switch_list_plain_head - 1u);
}

static bool switch_list_emit_head_range(switch_list_out *out, const switch_list_sum *sum,
                                        const switch_list_page_view *view) {
    if (!switch_list_emit_u64(out, view->start + 1u)) return false;
    if (!switch_list_emit(out, " to ", 4)) return false;
    if (!switch_list_emit_u64(out, view->start + view->count)) return false;
    if (!switch_list_emit(out, " of ", 4)) return false;
    if (!switch_list_emit_u64(out, sum->count)) return false;
    return switch_list_emit(out, ":\n", 2);
}

static bool switch_list_emit_head(switch_list_out *out, const switch_list_ask *ask, const switch_list_sum *sum,
                                  const switch_list_page_view *view) {
    if (!switch_list_emit_head_choice(out, ask)) return false;
    if (!switch_list_emit_u64(out, ask->channel)) return false;
    if (!switch_list_emit(out, ", ", 2)) return false;
    return switch_list_emit_head_range(out, sum, view);
}

static bool switch_list_emit_more(switch_list_out *out, const switch_list_ask *ask, const switch_list_page_view *view) {
    if (!switch_list_emit(out, switch_list_more_head, sizeof switch_list_more_head - 1u)) return false;
    if (!switch_list_emit_tool(out, ask)) return false;
    if (!switch_list_emit(out, switch_list_more_from, sizeof switch_list_more_from - 1u)) return false;
    if (!switch_list_emit_u64(out, view->start + SWITCH_LIST_PAGE + 1u)) return false;
    return switch_list_emit(out, switch_list_more_tail, sizeof switch_list_more_tail - 1u);
}

static bool switch_list_emit_last(switch_list_out *out, const switch_list_ask *ask, const switch_list_sum *sum) {
    if (!switch_list_emit(out, switch_list_last_head, sizeof switch_list_last_head - 1u)) return false;
    if (!switch_list_emit_tool(out, ask)) return false;
    if (!switch_list_emit(out, switch_list_last_leaves, sizeof switch_list_last_leaves - 1u)) return false;
    if (!switch_list_emit(out, sum->code, SWITCH_LIST_CODE_CHARS)) return false;
    return switch_list_emit(out, switch_list_last_end, sizeof switch_list_last_end - 1u);
}

static bool switch_list_emit_tail(switch_list_out *out, const switch_list_ask *ask, const switch_list_sum *sum,
                                  const switch_list_page_view *view) {
    if (view->start < sum->count && sum->count - view->start > SWITCH_LIST_PAGE) {
        return switch_list_emit_more(out, ask, view);
    }
    return switch_list_emit_last(out, ask, sum);
}

static bool switch_list_body(switch_list_out *out, const switch_list_ask *ask, const switch_list_sum *sum,
                             const switch_list_page_view *view) {
    if (!switch_list_emit_head(out, ask, sum, view)) return false;
    for (uint32_t offset = 0; offset < view->count; offset++) {
        switch_list_item item;
        if (!switch_list_read_place(ask, view->places[offset], &item)) return false;
        if (!switch_list_emit_item(out, &item, ask, view->start + offset + 1u)) return false;
    }
    return switch_list_emit_tail(out, ask, sum, view);
}

static bool switch_list_text_valid(const switch_list_text *text) {
    if (text == NULL) return false;
    if (text->used > text->cap) return false;
    if (text->cap > text->used && text->data == NULL) return false;
    return true;
}

static bool switch_list_emit_all(switch_list_text *text, const switch_list_ask *ask, const switch_list_sum *sum,
                                 const switch_list_page_view *view) {
    switch_list_out dry = {0};
    switch_list_out real = {0};
    dry.is_dry = true;
    if (!switch_list_body(&dry, ask, sum, view)) return false;
    if (dry.used > text->cap - text->used) return false;
    real.data = text->data;
    real.cap = text->cap;
    real.used = text->used;
    if (!switch_list_body(&real, ask, sum, view)) return false;
    text->used = real.used;
    return true;
}

void switch_list_write(switch_list_text *text, const switch_list_ask *ask, const switch_list_sum *sum) {
    switch_list_page_view view;
    if (!switch_list_text_valid(text)) {
        if (text != NULL) text->is_full = true;
        return;
    }
    if (ask == NULL || sum == NULL) return;
    if (sum->count == 0) return;
    if (!switch_list_page_select(ask, sum, &view)) {
        text->is_full = true;
        return;
    }
    if (!switch_list_emit_all(text, ask, sum, &view)) text->is_full = true;
}
