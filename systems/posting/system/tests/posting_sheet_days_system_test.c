#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { DAYS_MOST = 96, DAYS_HEX = 2 * EDITORIAL_ID_BYTES, DAYS_HASH = 2 * EDITORIAL_HASH_BYTES, DAYS_ARGS = 12000,
       DAYS_REPLY = 16384, DAYS_LINE = 256, DAYS_SHEET = 4096, DAYS_FIRST_NUM = 60, DAYS_ZONE_S = 7200, DAYS_DAY_S = 86400,
       DAYS_HOUR_S = 3600, DAYS_RANDOM = 100, DAYS_RANDOM_FIRST = 10000, DAYS_SECOND_ROUTE = 7, DAYS_MANY = 64,
       DAYS_EARLY = 4, DAYS_LATE = 40, DAYS_WEEKS = 8, DAYS_MANY_WEEKS = 20 };

typedef struct days_week {
    uint32_t state;
    uint32_t count;
    uint32_t channels;
    uint32_t pref_hour;
    uint32_t max_per_day[2];
    uint32_t listed;
    uint32_t order[DAYS_MOST];
    uint8_t channel[DAYS_MOST];
    bool asked[DAYS_MOST];
    char hash[DAYS_MOST][DAYS_HASH + 1];
    char sheet[DAYS_MOST][DAYS_SHEET];
    char reply[DAYS_REPLY];
} days_week;

typedef struct days_counts {
    uint32_t weeks;
    uint32_t planned;
    uint32_t refused;
    uint32_t held;
} days_counts;

static days_week week;
static days_counts counted;

static uint32_t days_random(uint32_t bound) {
    week.state = week.state * 1103515245u + 12345u;
    return (week.state >> 16) % bound;
}

static void days_step(ctest_t *test, uint16_t kind, const void *payload, uint32_t bytes) {
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), kind, payload, bytes), EVSTEP_DONE);
}

static void days_identity(uint32_t num, uint8_t identity[EDITORIAL_ID_BYTES]) {
    posting_bench_id(identity, 0x10u, DAYS_FIRST_NUM + num);
}

static void days_id_hex(uint32_t num, char text[DAYS_HEX + 1]) {
    uint8_t identity[EDITORIAL_ID_BYTES];
    days_identity(num, identity);
    for (uint32_t place = 0; place < EDITORIAL_ID_BYTES; place++) (void)snprintf(text + 2u * place, 3u, "%02x", identity[place]);
}

static const posts_entry *days_post(uint32_t num) {
    uint8_t identity[EDITORIAL_ID_BYTES];
    days_identity(num, identity);
    return posts_find(posting_bench_posts(approval_kit_bench()), identity);
}

static void days_draft(ctest_t *test, uint32_t num, int64_t start_utc) {
    static _Alignas(8) unsigned char room[sizeof(editorial_draft_wanted) + 32];
    editorial_draft_wanted item = {.event_start_utc = start_utc, .revision = 1, .editor = APPROVAL_KIT_PERSON,
                                   .channel = week.channel[num], .brand = 1, .lang = {'e', 'n'},
                                   .origin = EDITORIAL_ORIGIN_PERSON, .actor = EDITORIAL_ORIGIN_PERSON};
    item.text_bytes = (uint16_t)snprintf((char *)room + sizeof item, sizeof room - sizeof item, "Post number %u", (unsigned)num);
    days_identity(num, item.post_id);
    posting_bench_id(item.event_id, 0x20u, DAYS_FIRST_NUM + num);
    posting_approval_mark_no_event(item.event_id);
    memcpy(room, &item, sizeof item);
    days_step(test, EDITORIAL_DRAFT_WANTED, room, (uint32_t)sizeof item + item.text_bytes);
}

static void days_second_channel(ctest_t *test) {
    static _Alignas(8) unsigned char room[sizeof(editorial_route_ids_set) + 16];
    const e2e_chan_spec spec = {.channel = 2, .mode = 1, .outcome_class = 2, .service = 2,
                                .flags = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE};
    editorial_route_ids_set ids = {.channel = 2, .id_count = 1, .len_0 = 13, .kinds = {EDITORIAL_ROUTE_ID_MEMBER}};
    CHECK_EQ_I64(test, e2e_set_channel(approval_kit_bench(), &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route(approval_kit_bench(), DAYS_SECOND_ROUTE, 2, "en"), EVSTEP_DONE);
    memcpy(room, &ids, sizeof ids);
    memcpy(room + sizeof ids, "member-000001", ids.len_0);
    days_step(test, EDITORIAL_ROUTE_IDS_SET, room, (uint32_t)sizeof ids + ids.len_0);
}

static void days_channel_rules(ctest_t *test, uint8_t channel, uint32_t lead_s, uint32_t gap_s) {
    editorial_rule_cadence_set cadence = {.max_per_day = (uint16_t)week.max_per_day[channel - 1u], .channel = channel,
                                          .lead_s = lead_s, .min_gap_s = gap_s};
    const editorial_rule_week_batch batch = {.channel = channel, .enabled = 1};
    cadence.pref_hour = (uint8_t)week.pref_hour;
    days_step(test, EDITORIAL_RULE_CADENCE_SET, &cadence, sizeof cadence);
    days_step(test, EDITORIAL_RULE_WEEK_BATCH_SET, &batch, sizeof batch);
}

static void days_open(ctest_t *test) {
    approval_kit_open(test, 1, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    if (week.channels > 1u) days_second_channel(test);
    for (uint8_t channel = 1; channel <= week.channels; channel++) {
        week.pref_hour = 10u + days_random(8u);
        const uint32_t lead_s = 1800u + DAYS_HOUR_S * 24u * days_random(4u);
        const uint32_t gap_s = days_random(3u) == 0 ? 12u * DAYS_HOUR_S : 0u;
        days_channel_rules(test, channel, lead_s, gap_s);
    }
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 100), EVSTEP_DONE);
}

static void days_read_sheet(ctest_t *test, uint32_t num) {
    char hex[DAYS_HEX + 1];
    static char args[DAYS_LINE];
    days_id_hex(num, hex);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", hex);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_SHOW, args));
    (void)snprintf(week.sheet[num], sizeof week.sheet[num], "%s", approval_kit_reply());
    const char *found = strstr(week.sheet[num], "content_hash: ");
    CHECK(test, found != NULL);
    (void)snprintf(week.hash[num], sizeof week.hash[num], "%.64s", found != NULL ? found + 14 : "");
}

static void days_take_blob(void) {
    const posting_bench *bench = approval_kit_bench();
    rawfile_record record;
    io_blob_part part;
    uint32_t offset = 0;
    if (strstr(week.reply, "list_blob") == NULL) return;
    while (offset < bench->area.used && rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &record)) {
        if (record.head.kind == EDITORIAL_IO_BLOB_PART && record.head.len >= sizeof part) {
            memcpy(&part, record.payload, sizeof part);
            (void)snprintf(week.reply, sizeof week.reply, "%.*s", (int)part.bytes, (const char *)record.payload + sizeof part);
        }
        offset += record.size;
    }
}

static void days_approve(ctest_t *test) {
    static char args[DAYS_ARGS];
    char hex[DAYS_HEX + 1];
    size_t used = (size_t)snprintf(args, sizeof args, "{\"from_utc\":1,\"to_utc\":4102444800,\"items\":[");
    uint32_t listed = 0;
    for (uint32_t place = 0; place < week.count; place++) {
        const uint32_t num = week.order[place];
        if (!week.asked[num]) continue;
        days_id_hex(num, hex);
        used += (size_t)snprintf(args + used, sizeof args - used, "%s{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                                 listed++ > 0 ? "," : "", hex, week.hash[num]);
    }
    (void)snprintf(args + used, sizeof args - used, "]}");
    (void)approval_kit_tool(test, POSTING_TOOL_APPROVE_PERIOD, args);
    (void)snprintf(week.reply, sizeof week.reply, "%s", approval_kit_reply());
    days_take_blob();
    e2e_drain_editorial(approval_kit_bench(), 6);
}

static int32_t days_sheet_day(const char *hash) {
    uint8_t bytes[EDITORIAL_HASH_BYTES];
    for (uint32_t place = 0; place < EDITORIAL_HASH_BYTES; place++) {
        unsigned value = 0;
        (void)sscanf(hash + 2u * place, "%2x", &value);
        bytes[place] = (uint8_t)value;
    }
    return approval_words_sheet_day(bytes);
}

static void days_answer_line(uint32_t num, char line[DAYS_LINE]) {
    char hex[DAYS_HEX + 1];
    days_id_hex(num, hex);
    const char *found = strstr(week.reply, hex);
    (void)snprintf(line, DAYS_LINE, "%.*s", found != NULL ? (int)strcspn(found, "\n") : 0, found != NULL ? found : "");
}

static void days_moment(int64_t due_utc, char words[DAYS_LINE]) {
    const time_t local = (time_t)(due_utc + DAYS_ZONE_S);
    const struct tm *parts = gmtime(&local);
    static char weekday[16];
    static char month[16];
    (void)strftime(weekday, sizeof weekday, "%A", parts);
    (void)strftime(month, sizeof month, "%B", parts);
    (void)snprintf(words, DAYS_LINE, "%s, %d %s %d at %02d:%02d", weekday, parts->tm_mday, month, parts->tm_year + 1900,
                   parts->tm_hour, parts->tm_min);
}

static int64_t days_of(int64_t utc) {
    return (utc + DAYS_ZONE_S) / DAYS_DAY_S;
}

static uint32_t days_same_day(uint8_t channel, int64_t day) {
    uint32_t found = 0;
    for (uint32_t num = 0; num < week.count; num++) {
        const posts_entry *entry = days_post(num);
        found += week.channel[num] == channel && entry != NULL && entry->due_utc != 0 && days_of(entry->due_utc) == day ? 1u : 0u;
    }
    return found;
}

static bool days_stored_alike(uint32_t num) {
    const posts_entry *entry = days_post(num);
    uint8_t identity[EDITORIAL_ID_BYTES];
    days_identity(num, identity);
    const schedule_entry *planned = schedule_find(posting_bench_schedule(approval_kit_bench()), identity);
    if (entry == NULL || entry->state != EDITORIAL_POST_SCHEDULED_STATE) return planned == NULL || planned->due_utc == 0;
    return planned != NULL && planned->due_utc == entry->due_utc;
}

static bool days_planned_agrees(uint32_t num, const char *line, int64_t due) {
    static char moment[DAYS_LINE];
    static char words[DAYS_LINE + 16];
    days_moment(due, moment);
    (void)snprintf(words, sizeof words, "planned for %s", moment);
    if (days_same_day(week.channel[num], days_of(due)) > week.max_per_day[week.channel[num] - 1u]) return false;
    if (!week.asked[num]) return true;
    if (strstr(line, words) == NULL) return false;
    if (strstr(line, "its sheet said") != NULL) return true;
    return days_of(due) == days_sheet_day(week.hash[num]) && strstr(week.sheet[num], moment) != NULL;
}

static bool days_post_agrees(uint32_t num) {
    static char line[DAYS_LINE];
    const posts_entry *entry = days_post(num);
    const int64_t due = entry != NULL ? entry->due_utc : 0;
    days_answer_line(num, line);
    if (!days_stored_alike(num)) {
        (void)fprintf(stderr, "stored unlike: %u state %u due %lld: %s\n", (unsigned)num, (unsigned)entry->state, (long long)due, line);
        return false;
    }
    if (week.asked[num] && strstr(line, "refused") != NULL) {
        counted.refused += 1u;
        return due == 0;
    }
    if (due == 0) {
        counted.held += week.asked[num] ? 1u : 0u;
        return strstr(line, "planned for ") == NULL;
    }
    counted.planned += week.asked[num] ? 1u : 0u;
    return days_planned_agrees(num, line, due);
}

static bool days_call(ctest_t *test) {
    bool agrees = true;
    for (uint32_t num = 0; num < week.count; num++) {
        if (week.asked[num]) days_read_sheet(test, num);
    }
    days_approve(test);
    for (uint32_t num = 0; num < week.count; num++) agrees = days_post_agrees(num) && agrees;
    if (!agrees) (void)fprintf(stderr, "answer:\n%s\n", week.reply);
    return agrees;
}

static void days_shuffle(void) {
    for (uint32_t num = 0; num < week.count; num++) week.order[num] = num;
    for (uint32_t place = week.count - 1u; place > 0; place--) {
        const uint32_t other = days_random(place + 1u);
        const uint32_t kept = week.order[place];
        week.order[place] = week.order[other];
        week.order[other] = kept;
    }
}

static void days_drafts(ctest_t *test, uint32_t first, uint32_t past, uint32_t spread) {
    for (uint32_t num = first; num < past; num++) {
        const int64_t day = 3 + (int64_t)days_random(spread);
        const int64_t hour = (int64_t)days_random(12u);
        week.channel[num] = (uint8_t)(week.channels > 1u ? 1u + days_random(week.channels) : 1u);
        week.asked[num] = true;
        days_draft(test, num, POSTING_BENCH_START_UTC + DAYS_DAY_S * day + DAYS_HOUR_S * hour);
    }
}

static void days_begin(ctest_t *test, uint32_t seed, uint32_t channels) {
    memset(&week, 0, sizeof week);
    week.state = seed * 7919u + 13u;
    week.channels = channels;
    week.count = 2u + days_random(4u);
    week.max_per_day[0] = 1u + (days_random(4u) == 0 ? 1u : 0u);
    week.max_per_day[1] = week.max_per_day[0] == 1u ? 2u : 1u;
    days_open(test);
}

static bool days_one_call(ctest_t *test, uint32_t seed) {
    days_begin(test, seed, 1u);
    days_drafts(test, 0, week.count, 9u);
    days_shuffle();
    counted.weeks += 1u;
    return days_call(test);
}

static bool days_two_calls(ctest_t *test, uint32_t seed) {
    days_begin(test, seed, 1u + (seed % 2u));
    const uint32_t early = week.count;
    days_drafts(test, 0, early, 9u);
    days_shuffle();
    for (uint32_t num = 0; num < early; num++) week.asked[num] = days_random(3u) != 0u;
    bool agrees = days_call(test);
    for (uint32_t num = 0; num < early; num++) week.asked[num] = !week.asked[num];
    week.count = early + 1u + days_random(3u);
    days_drafts(test, early, week.count, 9u);
    days_shuffle();
    counted.weeks += 1u;
    return days_call(test) && agrees;
}

static void days_report(ctest_t *test, const char *name, uint32_t wrong, uint32_t least_percent) {
    (void)fprintf(stderr, "%s: judged %u weeks, %u planned, %u refused, %u held, %u do not agree\n", name,
                  (unsigned)counted.weeks, (unsigned)counted.planned, (unsigned)counted.refused, (unsigned)counted.held,
                  (unsigned)wrong);
    CHECK_EQ_U64(test, wrong, 0);
    CHECK(test, counted.planned * 100u >= (counted.planned + counted.refused) * least_percent && counted.planned > 0);
}

static void t_known_weeks_say_one_day_and_time_everywhere(ctest_t *test) {
    static const uint32_t seeds[] = {267, 1169, 4271, 10016};
    uint32_t wrong = 0;
    counted = (days_counts){0};
    for (uint32_t place = 0; place < sizeof seeds / sizeof seeds[0]; place++) wrong += days_one_call(test, seeds[place]) ? 0u : 1u;
    days_report(test, "known", wrong, 50u);
}

static void t_random_weeks_say_one_day_and_time_everywhere(ctest_t *test) {
    uint32_t wrong = 0;
    counted = (days_counts){0};
    for (uint32_t seed = DAYS_RANDOM_FIRST; seed < DAYS_RANDOM_FIRST + DAYS_RANDOM; seed++) {
        if (days_one_call(test, seed)) continue;
        (void)fprintf(stderr, "one call, seed %u\n", (unsigned)seed);
        wrong += 1u;
    }
    CHECK_EQ_U64(test, counted.weeks, DAYS_RANDOM);
    days_report(test, "one call", wrong, 90u);
}

static void t_two_calls_on_parts_of_the_weeks_agree(ctest_t *test) {
    uint32_t wrong = 0;
    counted = (days_counts){0};
    for (uint32_t seed = 1; seed <= DAYS_RANDOM; seed++) {
        if (days_two_calls(test, seed)) continue;
        (void)fprintf(stderr, "two calls, seed %u\n", (unsigned)seed);
        wrong += 1u;
    }
    CHECK_EQ_U64(test, counted.weeks, DAYS_RANDOM);
    days_report(test, "two calls", wrong, 90u);
}

static void days_many(ctest_t *test, uint32_t first_call) {
    memset(&week, 0, sizeof week);
    week.state = 99u;
    week.channels = 1u;
    week.max_per_day[0] = 2u;
    week.pref_hour = 12u;
    week.count = first_call;
    approval_kit_open(test, 1, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    days_channel_rules(test, 1, 1800u, 0u);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 100), EVSTEP_DONE);
    for (uint32_t num = 0; num < first_call; num++) {
        const int64_t day = 10 + 7 * (int64_t)(num % DAYS_WEEKS) + (int64_t)(num / DAYS_WEEKS % 4u);
        week.channel[num] = 1;
        week.asked[num] = true;
        days_draft(test, num, POSTING_BENCH_START_UTC + DAYS_DAY_S * day);
    }
}

static void days_timed_call(ctest_t *test, const char *name, uint32_t least_planned) {
    for (uint32_t num = 0; num < week.count; num++) week.order[num] = num;
    for (uint32_t num = 0; num < week.count; num++) {
        if (week.asked[num]) days_read_sheet(test, num);
    }
    const clock_t before = clock();
    days_approve(test);
    (void)fprintf(stderr, "%s: the call took %ld ms\n", name, (long)((clock() - before) * 1000 / CLOCKS_PER_SEC));
    counted = (days_counts){0};
    for (uint32_t num = 0; num < week.count; num++) CHECK(test, days_post_agrees(num));
    (void)fprintf(stderr, "%s: %u planned, %u refused, %u held\n", name, (unsigned)counted.planned,
                  (unsigned)counted.refused, (unsigned)counted.held);
    CHECK(test, counted.planned >= least_planned);
}

static void t_sixty_four_posts_over_eight_weeks_in_one_call(ctest_t *test) {
    days_many(test, DAYS_MANY);
    days_timed_call(test, "64 in one call", DAYS_MANY);
}

static void t_forty_late_posts_in_one_call_are_all_planned(ctest_t *test) {
    days_many(test, DAYS_WEEKS * DAYS_EARLY);
    days_timed_call(test, "32 first", DAYS_WEEKS * DAYS_EARLY);
    week.count = DAYS_WEEKS * DAYS_EARLY + DAYS_LATE;
    for (uint32_t num = 0; num < week.count; num++) week.asked[num] = num >= DAYS_WEEKS * DAYS_EARLY;
    week.max_per_day[0] = 8u;
    days_channel_rules(test, 1, 1800u, 0u);
    for (uint32_t num = DAYS_WEEKS * DAYS_EARLY; num < week.count; num++) {
        const int64_t day = 10 + 7 * (int64_t)(num % DAYS_WEEKS) + 4;
        week.channel[num] = 1;
        days_draft(test, num, POSTING_BENCH_START_UTC + DAYS_DAY_S * day);
    }
    days_timed_call(test, "40 late", DAYS_LATE);
}

static void t_twenty_weeks_in_one_call_are_all_planned(ctest_t *test) {
    days_many(test, 0);
    week.count = DAYS_MANY_WEEKS;
    for (uint32_t num = 0; num < week.count; num++) {
        week.channel[num] = 1;
        week.asked[num] = true;
        days_draft(test, num, POSTING_BENCH_START_UTC + DAYS_DAY_S * (10 + 7 * (int64_t)num));
    }
    days_timed_call(test, "20 weeks", DAYS_MANY_WEEKS);
}

CTEST_SUITE("posting_sheet_days_system",
            {"known_weeks_say_one_day_and_time_everywhere", t_known_weeks_say_one_day_and_time_everywhere},
            {"random_weeks_say_one_day_and_time_everywhere", t_random_weeks_say_one_day_and_time_everywhere},
            {"two_calls_on_parts_of_the_weeks_agree", t_two_calls_on_parts_of_the_weeks_agree},
            {"sixty_four_posts_over_eight_weeks_in_one_call", t_sixty_four_posts_over_eight_weeks_in_one_call},
            {"forty_late_posts_in_one_call_are_all_planned", t_forty_late_posts_in_one_call_are_all_planned},
            {"twenty_weeks_in_one_call_are_all_planned", t_twenty_weeks_in_one_call_are_all_planned})
