#include "lib/view/drawnsigns/drawnsigns.h"

enum {
    DRAWNSIGNS_DECIMAL = 10,
    DRAWNSIGNS_HEX = 16,
    DRAWNSIGNS_HEX_MIN = 4,
    DRAWNSIGNS_DIGIT_BUF = 16,
    DRAWNSIGNS_KEYCAP_LEN = 8,
    DRAWNSIGNS_CODE_PREFIX_LEN = 2,
    DRAWNSIGNS_HIDDEN_PREFIX_LEN = 12,
    DRAWNSIGNS_NO_ROOM_LEN = 14,
    DRAWNSIGNS_ITEM_HEAD_LEN = 9,
    DRAWNSIGNS_ITEM_COLON_LEN = 2,
    DRAWNSIGNS_MORE_HEAD_LEN = 6,
    DRAWNSIGNS_MORE_TAIL_LEN = 5
};

static const char drawnsigns_prefix[] = "\n(This page cannot show ";
static const char drawnsigns_suffix[] = ".)";
static const char drawnsigns_sep[] = "; ";
static const char drawnsigns_hex_digits[] = "0123456789ABCDEF";
static const char drawnsigns_dec_digits[] = "0123456789";

_Static_assert(sizeof drawnsigns_prefix - 1 == DRAWNSIGNS_PREFIX_BYTES, "prefix length");
_Static_assert(sizeof drawnsigns_suffix - 1 == DRAWNSIGNS_SUFFIX_BYTES, "suffix length");
_Static_assert(sizeof drawnsigns_sep - 1 == DRAWNSIGNS_SEP_BYTES, "separator length");

static size_t drawnsigns_dec_len(uint32_t value) {
    size_t digits = 1;
    while (value >= DRAWNSIGNS_DECIMAL) {
        value /= DRAWNSIGNS_DECIMAL;
        digits++;
    }
    return digits;
}

static size_t drawnsigns_hex_len(uint32_t point) {
    size_t digits = 0;
    while (point > 0) {
        point /= DRAWNSIGNS_HEX;
        digits++;
    }
    return digits < DRAWNSIGNS_HEX_MIN ? DRAWNSIGNS_HEX_MIN : digits;
}

static void drawnsigns_put_dec(core_buf_t *out, uint32_t value) {
    char digits[DRAWNSIGNS_DIGIT_BUF];
    size_t count = 0;
    do {
        uint32_t digit = value % DRAWNSIGNS_DECIMAL;
        digits[count] = drawnsigns_dec_digits[digit];
        value /= DRAWNSIGNS_DECIMAL;
        count++;
    } while (value > 0);
    while (count > 0) {
        count--;
        core_buf_put_char(out, digits[count]);
    }
}

static void drawnsigns_put_hex(core_buf_t *out, uint32_t point) {
    char digits[DRAWNSIGNS_DIGIT_BUF];
    size_t count = 0;
    do {
        digits[count] = drawnsigns_hex_digits[point % DRAWNSIGNS_HEX];
        point /= DRAWNSIGNS_HEX;
        count++;
    } while (point > 0 || count < DRAWNSIGNS_HEX_MIN);
    core_buf_put_str(out, core_str_from_cstr("U+"));
    while (count > 0) {
        count--;
        core_buf_put_char(out, digits[count]);
    }
}

static size_t drawnsigns_item_len(const drawnsigns_miss *item) {
    size_t len = DRAWNSIGNS_ITEM_HEAD_LEN + drawnsigns_dec_len(item->number) + DRAWNSIGNS_ITEM_COLON_LEN;
    if (item->keycap) return len + DRAWNSIGNS_KEYCAP_LEN;
    if (item->hidden) return len + DRAWNSIGNS_HIDDEN_PREFIX_LEN + DRAWNSIGNS_CODE_PREFIX_LEN + drawnsigns_hex_len(item->point);
    len += DRAWNSIGNS_CODE_PREFIX_LEN + drawnsigns_hex_len(item->point);
    return item->no_room ? len + DRAWNSIGNS_NO_ROOM_LEN : len;
}

static char drawnsigns_keycap_char(uint32_t point) {
    if (point == '#') return '#';
    if (point == '*') return '*';
    if (point >= '0' && point <= '9') return drawnsigns_dec_digits[point - '0'];
    return '?';
}

static void drawnsigns_put_item(core_buf_t *out, const drawnsigns_miss *item) {
    core_buf_put_str(out, core_str_from_cstr("sign no. "));
    drawnsigns_put_dec(out, item->number);
    core_buf_put_str(out, core_str_from_cstr(": "));
    if (item->keycap) {
        core_buf_put_str(out, core_str_from_cstr("keycap "));
        core_buf_put_char(out, drawnsigns_keycap_char(item->point));
        return;
    }
    if (item->hidden) core_buf_put_str(out, core_str_from_cstr("hidden sign "));
    drawnsigns_put_hex(out, item->point);
    if (item->no_room) core_buf_put_str(out, core_str_from_cstr(", no room left"));
}

void drawnsigns_report_add(drawnsigns_report *report, const drawnsigns_sign *sign, bool no_room) {
    if (report == NULL || sign == NULL) return;
    if (report->total < UINT32_MAX) report->total++;
    if (report->shown >= DRAWNSIGNS_SHOW_MAX) return;
    report->items[report->shown] = (drawnsigns_miss){
        .number = sign->number,
        .point = sign->first,
        .keycap = sign->keycap,
        .hidden = sign->hidden,
        .no_room = no_room,
    };
    report->shown++;
}

size_t drawnsigns_sentence_len(const drawnsigns_report *report) {
    if (report == NULL || report->total == 0) return 0;
    size_t len = DRAWNSIGNS_PREFIX_BYTES + DRAWNSIGNS_SUFFIX_BYTES;
    uint32_t shown = report->shown < DRAWNSIGNS_SHOW_MAX ? report->shown : DRAWNSIGNS_SHOW_MAX;
    for (uint32_t index = 0; index < shown; index++) {
        if (index > 0) len += DRAWNSIGNS_SEP_BYTES;
        len += drawnsigns_item_len(&report->items[index]);
    }
    if (report->total > shown) {
        len += DRAWNSIGNS_MORE_HEAD_LEN + drawnsigns_dec_len(report->total - shown) + DRAWNSIGNS_MORE_TAIL_LEN;
    }
    return len;
}

bool drawnsigns_sentence_write(const drawnsigns_report *report, core_buf_t *out) {
    if (report == NULL || out == NULL) return false;
    if (report->total == 0) return true;
    uint32_t shown = report->shown < DRAWNSIGNS_SHOW_MAX ? report->shown : DRAWNSIGNS_SHOW_MAX;
    core_buf_put(out, drawnsigns_prefix, DRAWNSIGNS_PREFIX_BYTES);
    for (uint32_t index = 0; index < shown; index++) {
        if (index > 0) core_buf_put(out, drawnsigns_sep, DRAWNSIGNS_SEP_BYTES);
        drawnsigns_put_item(out, &report->items[index]);
    }
    if (report->total > shown) {
        core_buf_put_str(out, core_str_from_cstr("; and "));
        drawnsigns_put_dec(out, report->total - shown);
        core_buf_put_str(out, core_str_from_cstr(" more"));
    }
    core_buf_put(out, drawnsigns_suffix, DRAWNSIGNS_SUFFIX_BYTES);
    return !core_buf_overflow(out);
}
