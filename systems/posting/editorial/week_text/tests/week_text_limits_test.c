#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_length/posting_length.h"
#include "systems/posting/editorial/week_text/week_text.h"

enum {
    LIMIT_ROOM_BYTES = 4096,
    LIMIT_SENTINEL = 0x3C,
    LIMIT_GEN_RUNS = 20000
};

static char limit_room[LIMIT_ROOM_BYTES + 16];
static char limit_ref[LIMIT_ROOM_BYTES];
static char limit_words[512];
static week_text_event limit_pair[2];
static week_text_event limit_perm_src[5];
static week_text_event limit_perm_buf[5];
static week_text_event limit_gen_events[20];
static char limit_gen_titles[20][32];

static uint64_t limit_rng_next(uint64_t *state) {
    uint64_t value = *state + UINT64_C(0x9E3779B97F4A7C15);
    *state = value;
    value = (value ^ (value >> 30u)) * UINT64_C(0xBF58476D1CE4E5B9);
    value = (value ^ (value >> 27u)) * UINT64_C(0x94D049BB133111EB);
    return value ^ (value >> 31u);
}

static week_text_out limit_run(const week_text_ask *ask, size_t cap) {
    week_text_out out = {.text = limit_room, .cap = cap};
    memset(limit_room, LIMIT_SENTINEL, sizeof limit_room);
    (void)week_text_build(ask, &out);
    return out;
}

static week_text_event limit_make_event(uint8_t marker, const char *title, post_local_date start, const char *link) {
    week_text_event event = {0};
    event.event_id[0] = marker;
    event.title = core_str_from_cstr(title);
    event.start = start;
    if (link != NULL) {
        event.link = core_str_from_cstr(link);
    }
    return event;
}

static void t_week_text_steps_telegram_emoji(ctest_t *test) {
    week_text_event items[2];
    week_text_ask ask;
    week_text_out out;
    items[0] = limit_make_event(1u, "Lantern \xF0\x9F\x8E\x89",
                                (post_local_date){.year = 2027, .month = 1, .day = 8, .hour = 22}, "https://a.ex");
    items[1] = limit_make_event(2u, "Winter Songs",
                                (post_local_date){.year = 2027, .month = 1, .day = 9, .hour = 21}, NULL);
    ask = (week_text_ask){.first_day = {.year = 2027, .month = 1, .day = 4},
                          .events = items, .event_count = 2u, .language = POST_LANG_EN,
                          .service = CHANNELS_SERVICE_BOT, .with_links = 1u, .text_max_units = 87u};
    out = limit_run(&ask, LIMIT_ROOM_BYTES);
    CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_OK);
    CHECK_EQ_I64(test, out.form, WEEK_TEXT_FORM_FULL);
    CHECK_EQ_U64(test, out.units, 87u);
    ask.text_max_units = 86u;
    out = limit_run(&ask, LIMIT_ROOM_BYTES);
    CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_OK);
    CHECK_EQ_I64(test, out.form, WEEK_TEXT_FORM_NO_LINKS);
    CHECK_EQ_U64(test, out.units, 74u);
    ask.text_max_units = 73u;
    out = limit_run(&ask, LIMIT_ROOM_BYTES);
    CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_OK);
    CHECK_EQ_I64(test, out.form, WEEK_TEXT_FORM_SHORT);
    CHECK_EQ_U64(test, out.units, 55u);
    ask.text_max_units = 54u;
    out = limit_run(&ask, LIMIT_ROOM_BYTES);
    CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_TOO_LONG);
    CHECK_EQ_U64(test, out.over_by, 1u);
}

static void t_week_text_steps_char_channel_and_picture(ctest_t *test) {
    week_text_ask ask;
    week_text_out out;
    limit_pair[0] = limit_make_event(1u, "Lantern \xF0\x9F\x8E\x89",
                                     (post_local_date){.year = 2027, .month = 1, .day = 8, .hour = 22},
                                     "https://a.ex");
    limit_pair[1] = limit_make_event(2u, "Winter Songs",
                                     (post_local_date){.year = 2027, .month = 1, .day = 9, .hour = 21}, NULL);
    ask = (week_text_ask){.first_day = {.year = 2027, .month = 1, .day = 4},
                          .events = limit_pair, .event_count = 2u, .language = POST_LANG_EN,
                          .service = CHANNELS_SERVICE_BROADCAST, .with_links = 1u, .with_picture = 1u,
                          .text_max_units = 200u, .caption_max_units = 86u};
    out = limit_run(&ask, LIMIT_ROOM_BYTES);
    CHECK_EQ_I64(test, out.form, WEEK_TEXT_FORM_FULL);
    CHECK_EQ_U64(test, out.units, 86u);
    ask.caption_max_units = 85u;
    CHECK_EQ_I64(test, limit_run(&ask, LIMIT_ROOM_BYTES).form, WEEK_TEXT_FORM_NO_LINKS);
    ask.caption_max_units = 72u;
    CHECK_EQ_I64(test, limit_run(&ask, LIMIT_ROOM_BYTES).form, WEEK_TEXT_FORM_SHORT);
    ask.caption_max_units = 53u;
    out = limit_run(&ask, LIMIT_ROOM_BYTES);
    CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_TOO_LONG);
    CHECK_EQ_U64(test, out.over_by, 1u);
    ask.with_picture = 0u;
    CHECK_EQ_I64(test, limit_run(&ask, LIMIT_ROOM_BYTES).form, WEEK_TEXT_FORM_FULL);
}

static void t_week_text_cyrillic_short_form(ctest_t *test) {
    week_text_event items[1];
    week_text_ask ask;
    week_text_out out;
    const char *expected = "\xD0\x9F\xD0\xB5\xD1\x82 8 \xD1\x8F\xD0\xBD\xD1\x83 22:00 \xD0\x97\xD0\xB8\xD0\xBC\xD0\xB0";
    items[0] = limit_make_event(1u, "\xD0\x97\xD0\xB8\xD0\xBC\xD0\xB0",
                                (post_local_date){.year = 2027, .month = 1, .day = 8, .hour = 22}, NULL);
    ask = (week_text_ask){.first_day = {.year = 2027, .month = 1, .day = 4},
                          .events = items, .event_count = 1u, .language = POST_LANG_BG,
                          .service = CHANNELS_SERVICE_BOT, .text_max_units = 20u};
    out = limit_run(&ask, LIMIT_ROOM_BYTES);
    CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_OK);
    CHECK_EQ_I64(test, out.form, WEEK_TEXT_FORM_SHORT);
    CHECK_EQ_U64(test, out.units, 20u);
    CHECK_EQ_MEM(test, out.text, out.used, expected, strlen(expected));
    ask.text_max_units = 19u;
    out = limit_run(&ask, LIMIT_ROOM_BYTES);
    CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_TOO_LONG);
    CHECK_EQ_U64(test, out.over_by, 1u);
}

static bool limit_next_perm(size_t perm[5]) {
    size_t pivot = 4u;
    size_t swap = 4u;
    size_t temp;
    size_t left;
    size_t right;
    while (pivot > 0u && perm[pivot - 1u] >= perm[pivot]) {
        pivot -= 1u;
    }
    if (pivot == 0u) {
        return false;
    }
    while (perm[swap] <= perm[pivot - 1u]) {
        swap -= 1u;
    }
    temp = perm[pivot - 1u];
    perm[pivot - 1u] = perm[swap];
    perm[swap] = temp;
    left = pivot;
    right = 4u;
    while (left < right) {
        temp = perm[left];
        perm[left] = perm[right];
        perm[right] = temp;
        left += 1u;
        right -= 1u;
    }
    return true;
}

static void t_week_text_all_five_permutations(ctest_t *test) {
    size_t perm[5] = {0u, 1u, 2u, 3u, 4u};
    week_text_ask ask;
    week_text_out out;
    size_t ref_len = 0u;
    size_t index;
    limit_perm_src[0] = limit_make_event(1u, "Alpha", (post_local_date){.year = 2027, .month = 1, .day = 8, .hour = 22}, NULL);
    limit_perm_src[1] = limit_make_event(2u, "Alpha", (post_local_date){.year = 2027, .month = 1, .day = 8, .hour = 22}, NULL);
    limit_perm_src[2] = limit_make_event(3u, "Beta", (post_local_date){.year = 2027, .month = 1, .day = 8, .hour = 22}, NULL);
    limit_perm_src[3] = limit_make_event(4u, "After", (post_local_date){.year = 2027, .month = 1, .day = 9, .hour = 1}, NULL);
    limit_perm_src[4] = limit_make_event(5u, "Late", (post_local_date){.year = 2027, .month = 1, .day = 9, .hour = 20}, NULL);
    ask = (week_text_ask){.first_day = {.year = 2027, .month = 1, .day = 4}, .events = limit_perm_buf, .event_count = 5u,
                          .language = POST_LANG_EN, .service = CHANNELS_SERVICE_BOT};
    do {
        for (index = 0u; index < 5u; index++) {
            limit_perm_buf[index] = limit_perm_src[perm[index]];
        }
        out = limit_run(&ask, LIMIT_ROOM_BYTES);
        CHECK_EQ_I64(test, out.outcome, WEEK_TEXT_OK);
        if (ref_len == 0u) {
            ref_len = out.used;
            memcpy(limit_ref, out.text, ref_len);
        }
        CHECK_EQ_MEM(test, out.text, out.used, limit_ref, ref_len);
    } while (limit_next_perm(perm));
}

static size_t limit_count_hits(const char *hay, size_t hay_len, core_str_t needle) {
    size_t hits = 0u;
    size_t pos = 0u;
    while (pos + needle.len <= hay_len) {
        if (memcmp(hay + pos, needle.ptr, needle.len) == 0) {
            hits += 1u;
        }
        pos += 1u;
    }
    return hits;
}

static void limit_make_gen_title(uint64_t *rng, size_t index, bool emoji) {
    static const char alpha[] = "abcdefghijklmnopqrstuvwxyz";
    char *dst = limit_gen_titles[index];
    dst[0] = 'T';
    dst[1] = (char)('0' + (index / 10u));
    dst[2] = (char)('0' + (index % 10u));
    dst[3] = alpha[limit_rng_next(rng) % 26u];
    if (emoji) {
        memcpy(dst + 4, "\xF0\x9F\x8E\x89", 4u);
        limit_gen_events[index].title = (core_str_t){dst, 8u};
        return;
    }
    limit_gen_events[index].title = (core_str_t){dst, 4u};
}

static bool limit_in_week(uint8_t day, uint8_t hour) {
    if (day > 4u && day < 11u) {
        return true;
    }
    if (day == 4u && hour >= 6u) {
        return true;
    }
    return day == 11u && hour < 6u;
}

static uint32_t limit_fill_gen_event(uint64_t *rng, size_t index) {
    uint8_t day = (uint8_t)(3u + limit_rng_next(rng) % 10u);
    uint8_t hour = (uint8_t)(limit_rng_next(rng) % 24u);
    limit_gen_events[index] = (week_text_event){
        .start = {.year = 2027, .month = 1, .day = day, .hour = hour, .minute = (uint8_t)(limit_rng_next(rng) % 60u)},
        .is_cancelled = (uint8_t)((limit_rng_next(rng) % 5u) == 0u),
        .link = (limit_rng_next(rng) & 1u) != 0u ? core_str_from_cstr("https://v.ex/e") : (core_str_t){0}
    };
    limit_gen_events[index].event_id[0] = (uint8_t)(index + 1u);
    limit_make_gen_title(rng, index, (limit_rng_next(rng) & 1u) != 0u);
    return limit_in_week(day, hour) && limit_gen_events[index].is_cancelled == 0u ? 1u : 0u;
}

static uint32_t limit_fill_gen(uint64_t *rng, week_text_ask *ask) {
    size_t total = (size_t)(limit_rng_next(rng) % 17u);
    uint32_t expected = 0u;
    size_t index;
    *ask = (week_text_ask){.first_day = {.year = 2027, .month = 1, .day = 4},
                           .events = limit_gen_events, .event_count = total,
                           .language = (limit_rng_next(rng) & 1u) != 0u ? POST_LANG_BG : POST_LANG_EN,
                           .service = (limit_rng_next(rng) & 1u) != 0u ? CHANNELS_SERVICE_BOT : CHANNELS_SERVICE_BROADCAST,
                           .with_picture = (uint8_t)(limit_rng_next(rng) & 1u),
                           .with_links = (uint8_t)(limit_rng_next(rng) & 1u),
                           .text_max_units = (uint32_t)((limit_rng_next(rng) & 1u) != 0u ? 0u : 50u + limit_rng_next(rng) % 400u),
                           .caption_max_units = (uint32_t)(limit_rng_next(rng) % 250u)};
    for (index = 0u; index < total; index++) {
        expected += limit_fill_gen_event(rng, index);
    }
    return expected;
}

static void limit_check_gen_ok(ctest_t *test, const week_text_ask *ask, const week_text_out *out, uint32_t expected) {
    uint64_t units = 0u;
    size_t index;
    CHECK_EQ_U64(test, out->event_count, expected);
    CHECK(test, posting_length_units(ask->service, (core_str_t){out->text, out->used}, &units));
    CHECK_EQ_U64(test, out->units, units);
    CHECK(test, out->limit == 0u || out->units <= out->limit);
    for (index = 0u; index < ask->event_count; index++) {
        const week_text_event *item = &ask->events[index];
        bool inside = limit_in_week(item->start.day, item->start.hour);
        size_t want = inside && item->is_cancelled == 0u ? 1u : 0u;
        CHECK_EQ_U64(test, limit_count_hits(out->text, out->used, item->title), want);
    }
}

static void t_week_text_generated_twenty_thousand(ctest_t *test) {
    uint64_t rng = UINT64_C(0x123456789ABCDEF0);
    uint32_t run;
    for (run = 0u; run < LIMIT_GEN_RUNS; run++) {
        week_text_ask ask;
        uint32_t expected = limit_fill_gen(&rng, &ask);
        size_t cap = (size_t)(100u + limit_rng_next(&rng) % 1000u);
        week_text_out out = limit_run(&ask, cap);
        CHECK_EQ_U64(test, (unsigned char)limit_room[cap], LIMIT_SENTINEL);
        if (out.outcome == WEEK_TEXT_OK) {
            limit_check_gen_ok(test, &ask, &out, expected);
        } else {
            posting_view_buf buf = {.data = limit_words, .cap = sizeof limit_words};
            week_text_say_refusal(&buf, &out);
            CHECK(test, !buf.overflow && buf.used > 0u);
        }
    }
}

CTEST_SUITE("week_text_limits",
            {"steps_telegram_emoji", t_week_text_steps_telegram_emoji},
            {"steps_char_channel_and_picture", t_week_text_steps_char_channel_and_picture},
            {"cyrillic_short_form", t_week_text_cyrillic_short_form},
            {"all_five_permutations", t_week_text_all_five_permutations},
            {"generated_twenty_thousand", t_week_text_generated_twenty_thousand})
