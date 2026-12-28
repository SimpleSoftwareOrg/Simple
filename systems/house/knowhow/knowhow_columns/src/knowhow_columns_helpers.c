#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/textfind/textfind.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/house/knowhow/knowhow_columns/src/knowhow_columns_internal.h"

enum {
    KNOWHOW_COLUMNS_MICROS = 1000000,
    KNOWHOW_COLUMNS_DAY_SECONDS = 86400,
    KNOWHOW_COLUMNS_HOUR_SECONDS = 3600,
    KNOWHOW_COLUMNS_MINUTE_SECONDS = 60,
    KNOWHOW_COLUMNS_TENS = 10,
    KNOWHOW_COLUMNS_CLOCK_BYTES = 6,
    KNOWHOW_COLUMNS_DAY_ROOM = 16,
    KNOWHOW_COLUMNS_DIGITS_ROOM = 16,
    KNOWHOW_COLUMNS_LINK_ROOM = 48,
    KNOWHOW_COLUMNS_PERSON_ROOM = 24
};

int32_t knowhow_columns_day(int64_t now_utc) {
    return eutime_local_day(now_utc, KNOWHOW_COLUMNS_UTC_OFFSET_S);
}

int32_t knowhow_columns_today(int64_t time_us) {
    return knowhow_columns_day(time_us / KNOWHOW_COLUMNS_MICROS);
}

bool knowhow_columns_stale(int32_t checked_day, int64_t created_us, int32_t today) {
    int32_t since = checked_day;
    if (since == 0) since = knowhow_columns_today(created_us);
    return (int64_t)today - since >= KNOWHOW_COLUMNS_STALE_DAYS;
}

uint32_t knowhow_columns_boundary(core_str_t text, uint32_t place) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    uint32_t place_now = place;
    if (place_now >= text.len) return text.len & UINT32_MAX;
    while (place_now > 0u && (bytes[place_now] & 0xC0u) == 0x80u) place_now--;
    return place_now;
}

static bool knowhow_columns_span_ready(core_str_t slice, core_str_t needle, uint32_t *start, uint32_t *finish) {
    if (start != NULL) *start = 0;
    if (finish != NULL) *finish = 0;
    if (start == NULL || finish == NULL || slice.ptr == NULL || slice.len > UINT32_MAX) return false;
    return needle.ptr != NULL && needle.len > 0u;
}

bool knowhow_columns_span(core_str_t slice, core_str_t needle, uint32_t *start, uint32_t *finish) {
    uint32_t hit = 0;
    uint32_t begin = 0;
    uint32_t end = 0;
    if (!knowhow_columns_span_ready(slice, needle, start, finish)) return false;
    if (textfind_all(slice, needle, &hit, 1) != 1u) return false;
    begin = knowhow_columns_boundary(slice, hit > KNOWHOW_COLUMNS_SNIPPET_BEFORE ? hit - KNOWHOW_COLUMNS_SNIPPET_BEFORE : 0u);
    end = slice.len & UINT32_MAX;
    if (end - begin > KNOWHOW_COLUMNS_SNIPPET_BYTES) end = knowhow_columns_boundary(slice, begin + KNOWHOW_COLUMNS_SNIPPET_BYTES);
    *start = begin;
    *finish = end;
    return true;
}

void knowhow_columns_put_id_value(rows *builder, uint32_t number) {
    char digits[KNOWHOW_COLUMNS_DIGITS_ROOM];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, digits, sizeof digits)) return;
    core_buf_put_u64(&buffer, number);
    rows_text(builder, KNOWHOW_COLUMNS_KEY_ID, core_buf_str(&buffer));
}

void knowhow_columns_put_at(rows *builder, uint32_t article, uint32_t line, uint32_t begun) {
    static const char thing[] = "article:";
    char link[KNOWHOW_COLUMNS_LINK_ROOM];
    core_buf_t buffer;
    core_str_t written;
    if (!core_buf_init(&buffer, link, sizeof link)) return;
    core_buf_put_str(&buffer, core_str_from_cstr(thing));
    core_buf_put_u64(&buffer, article);
    if (line > 0u) {
        core_buf_put_str(&buffer, core_str_from_cstr("."));
        core_buf_put_u64(&buffer, line);
    }
    if (line > 0u && begun > 0u) {
        core_buf_put_str(&buffer, core_str_from_cstr("."));
        core_buf_put_u64(&buffer, begun);
    }
    written = core_buf_str(&buffer);
    rows_text(builder, KNOWHOW_COLUMNS_KEY_ID, (core_str_t){written.ptr + sizeof thing - 1u, written.len - sizeof thing + 1u});
    rows_text(builder, KNOWHOW_COLUMNS_KEY_OPEN, written);
}

void knowhow_columns_put_head(rows *builder, uint32_t article, bool has_text, core_str_t title) {
    knowhow_columns_put_at(builder, article, 0, 0);
    if (!has_text || title.len == 0u) {
        rows_text(builder, KNOWHOW_COLUMNS_KEY_TITLE, core_str_from_cstr("(text not available)"));
        return;
    }
    rows_text_masked(builder, KNOWHOW_COLUMNS_KEY_TITLE, title, ROWS_MASK_SPACE);
}

void knowhow_columns_put_named_key(rows *builder, uint8_t key, core_str_t name, uint32_t person) {
    char fallback[KNOWHOW_COLUMNS_PERSON_ROOM];
    core_buf_t buffer;
    if (name.len > 0u) {
        rows_text_masked(builder, key, name, ROWS_MASK_SPACE);
        return;
    }
    if (!core_buf_init(&buffer, fallback, sizeof fallback)) return;
    core_buf_put_str(&buffer, core_str_from_cstr("person "));
    core_buf_put_u64(&buffer, person);
    rows_text(builder, key, core_buf_str(&buffer));
}

typedef struct knowhow_columns_state_pair {
    const char *state_key;
    const char *state_words;
} knowhow_columns_state_pair;

static const knowhow_columns_state_pair knowhow_columns_states[KNOWHOW_COLUMNS_STATE_COUNT] = {
    {"staff", "Staff"},
    {"owners_only", "Owners only"},
    {"checked", "Checked"},
    {"not_checked", "Not checked for 180 days"},
    {"read", "Read"},
    {"must_read", "Must read"},
    {"archived", "Archived"},
};

void knowhow_columns_put_state(rows *builder, uint8_t state_key, uint8_t words_key, uint32_t state) {
    if (builder == NULL || state >= KNOWHOW_COLUMNS_STATE_COUNT) return;
    rows_text(builder, state_key, core_str_from_cstr(knowhow_columns_states[state].state_key));
    rows_text(builder, words_key, core_str_from_cstr(knowhow_columns_states[state].state_words));
}

void knowhow_columns_put_by(rows *builder, core_str_t editor_name, uint32_t person) {
    knowhow_columns_put_named_key(builder, KNOWHOW_COLUMNS_KEY_BY, editor_name, person);
}

void knowhow_columns_put_day(rows *builder, uint8_t key, int32_t day) {
    char text[KNOWHOW_COLUMNS_DAY_ROOM] = {0};
    size_t bytes = eutime_day_to_text(day, text, sizeof text);
    if (builder == NULL) return;
    rows_text(builder, key, (core_str_t){text, bytes});
}

static void knowhow_columns_two_digits(char *out, uint32_t value) {
    static const char digits[] = "0123456789";
    out[0] = digits[(value / KNOWHOW_COLUMNS_TENS) % KNOWHOW_COLUMNS_TENS];
    out[1] = digits[value % KNOWHOW_COLUMNS_TENS];
}

void knowhow_columns_put_time(rows *builder, uint8_t key, int64_t time_us) {
    int64_t utc = time_us / KNOWHOW_COLUMNS_MICROS;
    int64_t local = utc + eutime_offset_s(utc, KNOWHOW_COLUMNS_UTC_OFFSET_S);
    int64_t within = ((local % KNOWHOW_COLUMNS_DAY_SECONDS) + KNOWHOW_COLUMNS_DAY_SECONDS) % KNOWHOW_COLUMNS_DAY_SECONDS;
    uint32_t second = within & UINT32_MAX;
    char day[KNOWHOW_COLUMNS_DAY_ROOM] = {0};
    char clock[KNOWHOW_COLUMNS_CLOCK_BYTES] = {0};
    size_t day_bytes = eutime_day_to_text(eutime_local_day(utc, KNOWHOW_COLUMNS_UTC_OFFSET_S), day, sizeof day);
    if (builder == NULL) return;
    knowhow_columns_two_digits(clock, second / KNOWHOW_COLUMNS_HOUR_SECONDS);
    clock[2] = ':';
    knowhow_columns_two_digits(clock + 3, (second % KNOWHOW_COLUMNS_HOUR_SECONDS) / KNOWHOW_COLUMNS_MINUTE_SECONDS);
    rows_text(builder, key, (core_str_t){day, day_bytes});
    rows_literal(builder, " ");
    rows_text(builder, key, (core_str_t){clock, KNOWHOW_COLUMNS_CLOCK_BYTES - 1u});
}
