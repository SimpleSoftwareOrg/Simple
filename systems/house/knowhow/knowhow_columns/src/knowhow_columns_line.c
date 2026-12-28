#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/house/knowhow/knowhow_columns/src/knowhow_columns_internal.h"

enum {
    KNOWHOW_COLUMNS_LINE_SEP_BYTES = 4,
    KNOWHOW_COLUMNS_LINE_DAY_ROOM = 16,
    KNOWHOW_COLUMNS_DATE_LEN = 10,
    KNOWHOW_COLUMNS_YEAR_LEN = 4,
    KNOWHOW_COLUMNS_MONTH_AT = 5,
    KNOWHOW_COLUMNS_DAY_AT = 8,
    KNOWHOW_COLUMNS_DECIMAL = 10,
    KNOWHOW_COLUMNS_MONTHS = 12,
    KNOWHOW_COLUMNS_DAY_MAX = 31
};

static const char knowhow_columns_line_sep[] = " \xC2\xB7 ";
static const char knowhow_columns_line_owners[] = "Owners only";
static const char *const knowhow_columns_line_months[KNOWHOW_COLUMNS_MONTHS] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

static unsigned knowhow_columns_line_pair(const char *digits) {
    unsigned tens = (unsigned)(unsigned char)digits[0] - (unsigned)'0';
    unsigned ones = (unsigned)(unsigned char)digits[1] - (unsigned)'0';
    return tens * KNOWHOW_COLUMNS_DECIMAL + ones;
}

static core_str_t knowhow_columns_line_trim(core_str_t text) {
    size_t start = 0;
    size_t finish = text.len;
    while (start < finish && text.ptr[start] == ' ') start++;
    while (finish > start && text.ptr[finish - 1u] == ' ') finish--;
    return (core_str_t){.ptr = text.ptr + start, .len = finish - start};
}

static void knowhow_columns_line_day(int32_t changed_day, int32_t today_day, core_buf_t *buffer) {
    char date_buf[KNOWHOW_COLUMNS_LINE_DAY_ROOM];
    if (changed_day <= 0 || eutime_day_to_text(changed_day, date_buf, sizeof date_buf) != KNOWHOW_COLUMNS_DATE_LEN) return;
    unsigned month = knowhow_columns_line_pair(date_buf + KNOWHOW_COLUMNS_MONTH_AT);
    unsigned day_num = knowhow_columns_line_pair(date_buf + KNOWHOW_COLUMNS_DAY_AT);
    if (month < 1u || month > KNOWHOW_COLUMNS_MONTHS || day_num < 1u || day_num > KNOWHOW_COLUMNS_DAY_MAX) return;
    core_buf_put_u64(buffer, day_num);
    core_buf_put_char(buffer, ' ');
    core_buf_put_str(buffer, core_str_from_cstr(knowhow_columns_line_months[month - 1u]));
    char year[KNOWHOW_COLUMNS_YEAR_LEN];
    memcpy(year, date_buf, KNOWHOW_COLUMNS_YEAR_LEN);
    if (today_day <= 0 || eutime_day_to_text(today_day, date_buf, sizeof date_buf) != KNOWHOW_COLUMNS_DATE_LEN) return;
    if (memcmp(year, date_buf, KNOWHOW_COLUMNS_YEAR_LEN) == 0) return;
    core_buf_put_char(buffer, ' ');
    core_buf_put_str(buffer, (core_str_t){.ptr = year, .len = KNOWHOW_COLUMNS_YEAR_LEN});
}

static void knowhow_columns_line_whom(const knowhow_columns_article *article, core_buf_t *out, core_buf_t *scratch) {
    if (article->asked == 0u || article->read != 0u) return;
    core_buf_truncate(scratch, 0);
    knowhow_columns_name_whom(scratch, article);
    if (core_buf_len(scratch) == 0u) return;
    core_buf_put_str(out, core_str_from_cstr("Required for "));
    core_buf_put_str(out, core_buf_str(scratch));
}

static void knowhow_columns_line_join(core_buf_t *buffer, core_str_t part) {
    if (part.len == 0u) return;
    if (core_buf_len(buffer) > 0u) core_buf_put_str(buffer, (core_str_t){knowhow_columns_line_sep, KNOWHOW_COLUMNS_LINE_SEP_BYTES});
    core_buf_put_str(buffer, part);
}

static size_t knowhow_columns_line_cost(size_t used, size_t part) {
    if (part == 0u) return used;
    return used + (used > 0u ? KNOWHOW_COLUMNS_LINE_SEP_BYTES : 0u) + part;
}

static size_t knowhow_columns_line_tag_room(size_t fixed) {
    if (fixed == 0u) return KNOWHOW_COLUMNS_LINE_WORDS_BYTES;
    if (fixed + KNOWHOW_COLUMNS_LINE_SEP_BYTES >= KNOWHOW_COLUMNS_LINE_WORDS_BYTES) return 0u;
    return KNOWHOW_COLUMNS_LINE_WORDS_BYTES - fixed - KNOWHOW_COLUMNS_LINE_SEP_BYTES;
}

static bool knowhow_columns_line_push_tag(core_buf_t *buffer, core_str_t tag, size_t budget) {
    size_t gap = core_buf_len(buffer) > 0u ? 2u : 0u;
    if (tag.len == 0u) return true;
    if (tag.len > budget || core_buf_len(buffer) + gap > budget - tag.len) return false;
    if (gap > 0u) core_buf_put_str(buffer, core_str_from_cstr(", "));
    core_buf_put_str(buffer, tag);
    return true;
}

static void knowhow_columns_line_tags(core_str_t tags, size_t budget, core_buf_t *buffer) {
    size_t start = 0;
    core_buf_truncate(buffer, 0);
    if (tags.ptr == NULL || tags.len == 0u || budget == 0u) return;
    for (size_t place = 0; place <= tags.len; place++) {
        if (place < tags.len && tags.ptr[place] != ',') continue;
        core_str_t tag = knowhow_columns_line_trim((core_str_t){tags.ptr + start, place - start});
        if (!knowhow_columns_line_push_tag(buffer, tag, budget)) return;
        start = place + 1u;
    }
}

static void knowhow_columns_line_append_body(core_buf_t *out, const knowhow_columns_article *article, core_buf_t *scratch, core_buf_t *day) {
    size_t owners_len = article->owners_only != 0u ? sizeof knowhow_columns_line_owners - 1u : 0u;
    size_t fixed = knowhow_columns_line_cost(knowhow_columns_line_cost(core_buf_len(out), owners_len), core_buf_len(day));
    if (article->has_text != 0u) {
        knowhow_columns_line_tags(article->tags, knowhow_columns_line_tag_room(fixed), scratch);
        knowhow_columns_line_join(out, core_buf_str(scratch));
    }
    if (owners_len > 0u) knowhow_columns_line_join(out, (core_str_t){knowhow_columns_line_owners, owners_len});
    knowhow_columns_line_join(out, core_buf_str(day));
}

void knowhow_columns_put_line_words(rows *builder, const knowhow_columns_article *article, bool to_read) {
    char out_buf[KNOWHOW_COLUMNS_LINE_WORDS_BYTES];
    char tag_buf[KNOWHOW_COLUMNS_LINE_WORDS_BYTES];
    char day_buf[KNOWHOW_COLUMNS_LINE_DAY_ROOM];
    core_buf_t out;
    core_buf_t scratch;
    core_buf_t day;
    if (builder == NULL || article == NULL) return;
    if (!core_buf_init(&out, out_buf, sizeof out_buf) || !core_buf_init(&scratch, tag_buf, sizeof tag_buf)) return;
    if (!core_buf_init(&day, day_buf, sizeof day_buf)) return;
    if (!to_read) knowhow_columns_line_whom(article, &out, &scratch);
    knowhow_columns_line_day(article->changed_day, article->today_day, &day);
    knowhow_columns_line_append_body(&out, article, &scratch, &day);
    if (core_buf_len(&out) > 0u) rows_text_masked(builder, KNOWHOW_COLUMNS_KEY_LINE_WORDS, core_buf_str(&out), ROWS_MASK_SPACE);
}
