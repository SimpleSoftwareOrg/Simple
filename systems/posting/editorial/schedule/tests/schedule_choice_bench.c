#include "systems/posting/editorial/schedule/tests/schedule_choice_bench.h"

#include <string.h>

#include "rt/require.h"

static rules_state when_bench_rules;
static rules_state when_bench_room;
static posts_state when_bench_posts;
static publications_book when_bench_pubs;
static schedule_state when_bench_schedule;
static posts_entry when_bench_entry;
static int64_t when_bench_now_us;
static char when_bench_words[SCHEDULE_CHOICE_BENCH_WORDS];

int64_t schedule_choice_bench_utc(int32_t year, uint8_t month, uint8_t day, uint16_t clock) {
    int32_t local_day = 0;
    if (!rules_day_from_ymd(year, month, day, &local_day)) {
        return 0;
    }
    return (int64_t)local_day * 86400 + (int64_t)(clock / 100u) * 3600 + (int64_t)(clock % 100u) * 60;
}

void schedule_choice_bench_open(void) {
    static const rules_zone_set ZONE = {.std_offset_s = 7200, .dst_offset_s = 10800,
                                        .dst_start = {.month = 3, .hour_utc = 1},
                                        .dst_end = {.month = 10, .hour_utc = 1}};
    rules_state_init(&when_bench_rules);
    posts_init(&when_bench_posts);
    schedule_init(&when_bench_schedule);
    memset(&when_bench_pubs, 0, sizeof when_bench_pubs);
    memset(&when_bench_entry, 0, sizeof when_bench_entry);
    rigor_require(rules_apply_zone(&when_bench_rules, &ZONE) == RULES_OK);
    when_bench_entry.post_id[0] = 1u;
    when_bench_entry.event_id[0] = 1u;
    when_bench_entry.revision = 1u;
    when_bench_entry.channel = SCHEDULE_CHOICE_BENCH_CHANNEL;
    when_bench_entry.state = EDITORIAL_POST_APPROVED_STATE;
    when_bench_entry.event_start_utc = schedule_choice_bench_utc(2026, 6, 12, 1900u);
    schedule_choice_bench_set_now(schedule_choice_bench_utc(2026, 6, 10, 900u));
}

rules_state *schedule_choice_bench_rules(void) { return &when_bench_rules; }
schedule_state *schedule_choice_bench_schedule(void) { return &when_bench_schedule; }
publications_book *schedule_choice_bench_pubs(void) { return &when_bench_pubs; }
posts_entry *schedule_choice_bench_entry(void) { return &when_bench_entry; }

bool schedule_choice_bench_rhythm(const rules_cadence_set *rhythm) {
    return rules_apply_cadence(&when_bench_rules, rhythm) == RULES_OK;
}

bool schedule_choice_bench_quiet_date(int32_t year, uint8_t month, uint8_t day) {
    rules_quiet_date_set quiet = {0};
    return rules_day_from_ymd(year, month, day, &quiet.local_day) &&
           rules_apply_quiet_date_add(&when_bench_rules, &quiet) == RULES_OK;
}

bool schedule_choice_bench_add_post(const schedule_choice_bench_post *post) {
    posts_entry *entry = &when_bench_posts.entries[when_bench_posts.count];
    if (when_bench_posts.count >= POSTS_CAP) {
        return false;
    }
    memset(entry, 0, sizeof *entry);
    entry->post_id[0] = post->post_tag;
    memcpy(&entry->post_id[4], &post->serial, sizeof post->serial);
    entry->event_id[0] = post->event_tag;
    entry->revision = 1u;
    entry->channel = post->channel;
    entry->state = post->state;
    entry->due_utc = post->due_utc;
    when_bench_posts.count += 1u;
    return true;
}

bool schedule_choice_bench_add_sent(const schedule_choice_bench_post *post) {
    publications_record *record = &when_bench_pubs.records[when_bench_pubs.count];
    if (when_bench_pubs.count >= PUBLICATIONS_CAP) {
        return false;
    }
    memset(record, 0, sizeof *record);
    record->post_id[0] = post->post_tag;
    memcpy(&record->post_id[4], &post->serial, sizeof post->serial);
    record->revision = 1u;
    record->channel = post->channel;
    record->state = post->state;
    record->due_utc = post->due_utc;
    if (!publications_key(record->post_id, record->revision, record->channel, record->pub_id)) {
        return false;
    }
    when_bench_pubs.count += 1u;
    return true;
}

void schedule_choice_bench_set_now(int64_t now_utc) { when_bench_now_us = now_utc * 1000000; }
void schedule_choice_bench_forget_now(void) { when_bench_now_us = INT64_MIN; }

posting_when_answer schedule_choice_bench_choose_text(uint8_t form, core_str_t local) {
    schedule_choice_facts facts = {.rules = &when_bench_rules, .posts = &when_bench_posts, .pubs = &when_bench_pubs,
                                .schedule = &when_bench_schedule, .room = &when_bench_room};
    schedule_choice_wish ask = {.entry = &when_bench_entry, .now_us = when_bench_now_us, .local = local, .form = form};
    posting_when_answer answer;
    schedule_choice_make(&facts, &ask, &answer);
    return answer;
}

posting_when_answer schedule_choice_bench_choose(uint8_t form, const char *local) {
    return schedule_choice_bench_choose_text(form, core_str_from_cstr(local));
}

const char *schedule_choice_bench_say(const posting_when_answer *answer, uint8_t mode) {
    posting_view_buf buf = {.data = when_bench_words, .cap = sizeof when_bench_words - 1u};
    posting_when_place place = {.title = core_str_from_cstr("Jazz Night"),
                                .channel_name = core_str_from_cstr("Notice board"),
                                .channel = when_bench_entry.channel, .mode = mode};
    memset(when_bench_words, 0, sizeof when_bench_words);
    posting_when_say(&buf, &place, answer);
    return buf.overflow ? "" : when_bench_words;
}
