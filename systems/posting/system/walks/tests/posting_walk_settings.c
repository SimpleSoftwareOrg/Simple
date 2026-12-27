#include <string.h>

#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/walks/tests/posting_walk_kit.h"

enum { WALK_SHORT_TEXT = 5, WALK_PAUSE_S = 500 };

static const char WALK_TERM_DANCE[] = "dance";
static const char WALK_TERM_NUMBER[] = "number";
static const char WALK_PAUSE_BODY[] = "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":500}}";

static int64_t walk_plan_day_utc(void) {
    const walk_world *world = walk_now();
    if (world->planned_utc != 0) return world->planned_utc;
    if (walk_is_in_a_week()) return APPROVAL_KIT_START;
    return POSTING_BENCH_START_UTC;
}

static int32_t walk_plan_local_day(void) {
    return rules_local_day(&posting_bench_rules(approval_kit_bench())->zone, walk_plan_day_utc());
}

bool walk_rule_word_is_set(const char *word) {
    const rules_state *rules = posting_bench_rules(approval_kit_bench());
    const size_t length = strlen(word);
    for (uint32_t index = 0; index < RULES_TERMS_MAX; index++) {
        const rules_term_entry *entry = &rules->terms[index];
        if (entry->used == 0 || entry->length != length) continue;
        if (memcmp(entry->bytes, word, length) == 0) return true;
    }
    return false;
}

bool walk_rule_forbid_prices_is_set(void) {
    const rules_state *rules = posting_bench_rules(approval_kit_bench());
    const uint8_t channel = walk_now()->channel;
    if (channel == 0 || channel > RULES_CHANNELS_MAX) return false;
    return rules->channels[channel - 1u].forbid_prices == 1u;
}

static bool walk_quiet_date_is_set(int32_t local_day) {
    const rules_state *rules = posting_bench_rules(approval_kit_bench());
    for (uint32_t index = 0; index < rules->quiet_count && index < RULES_QUIET_DATES_MAX; index++) {
        if (rules->quiet_dates[index] == local_day) return true;
    }
    return false;
}

bool walk_is_paused_now(void) {
    const walk_world *world = walk_now();
    const chan_sync_book *book = posting_bench_sync(approval_kit_bench());
    const chan_sync_channel *chan;
    if (world->channel == 0 || world->channel > CHANNELS_CHANNELS_MAX) return false;
    chan = &book->channels[world->channel - 1u];
    if (chan->wait_s == 0 || chan->last_fail_set == 0) return false;
    return chan->last_fail_utc + (int64_t)chan->wait_s > walk_clock();
}

void walk_channel_desc_set(ctest_t *test, uint16_t flags, uint8_t mode) {
    static const char plain[] = "chan";
    static _Alignas(8) unsigned char room[sizeof(editorial_channel_desc) + sizeof plain - 1u];
    const walk_world *world = walk_now();
    const uint32_t limit = world->text_max != 0 ? world->text_max : 2200u;
    const uint32_t caption = world->text_max != 0 ? world->text_max : 1024u;
    editorial_channel_desc desc = {
        .text_max_chars = limit, .caption_max_chars = caption, .image_max_bytes = 5242880u,
        .sched_min_s = 0u, .sched_max_s = 86400u, .flags = flags,
        .media_formats = EDITORIAL_MEDIA_JPEG, .image_max = 4u, .image_min = 0u,
        .channel = world->channel, .mode = mode, .outcome_class = 2u, .service = world->channel,
        .enabled = 1u, .image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS, .lang_count = 1u,
        .langs = {'e', 'n'}, .name_bytes = sizeof plain - 1u};
    memcpy(room, &desc, sizeof desc);
    memcpy(room + sizeof desc, plain, sizeof plain - 1u);
    posting_kit_i64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_DESC, room, sizeof room), EVSTEP_DONE, __LINE__);
}

bool walk_switch_publishing(ctest_t *test) {
    walk_world *world = walk_now();
    world->is_off ^= 1u;
    posting_kit_i64(test, e2e_set_switch(approval_kit_bench(), world->channel, world->is_off == 0 ? 1u : 0u), EVSTEP_DONE, __LINE__);
    return true;
}

bool walk_shorter_text_limit(ctest_t *test) {
    walk_world *world = walk_now();
    const uint8_t mode = world->is_by_hand != 0 ? EDITORIAL_MODE_MANUAL : EDITORIAL_MODE_API;
    if (world->channel != WALK_TELEGRAM || world->text_max == WALK_SHORT_TEXT) return false;
    world->text_max = WALK_SHORT_TEXT;
    walk_channel_desc_set(test, world->flags, mode);
    return true;
}

bool walk_quiet_day_added(ctest_t *test) {
    walk_world *world = walk_now();
    editorial_rule_quiet_date quiet;
    if (world->is_quiet_day != 0) return false;
    quiet.local_day = walk_plan_local_day();
    world->is_quiet_day = 1u;
    posting_kit_i64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_QUIET_DATE_SET, &quiet, sizeof quiet), EVSTEP_DONE, __LINE__);
    return true;
}

static void walk_clear_deletion_mark(uint32_t number) {
    walk_world *world = walk_now();
    for (uint32_t index = 0; index < world->message_count; index++) {
        if (world->messages[index].number == number) world->messages[index].is_asked_to_go = 0;
    }
}

bool walk_service_pause(ctest_t *test) {
    walk_world *world = walk_now();
    const e2e_answer_spec busy = {.status = 429, .exchanged = 1, .body = WALK_PAUSE_BODY};
    uint64_t go_seq;
    if (world->call.is_open == 0) walk_run();
    if (world->call.is_open == 0) return false;
    go_seq = world->call.go_seq;
    walk_clear_deletion_mark(world->call.number);
    world->call.is_open = 0;
    world->pause_until_utc = walk_clock() + WALK_PAUSE_S;
    posting_kit_i64(test, walk_answer_to(go_seq, &busy), EVSTEP_DONE, __LINE__);
    walk_read_log();
    e2e_drain_editorial(approval_kit_bench(), 3);
    walk_read_log();
    return true;
}

static bool walk_remove_word(ctest_t *test, const char *word) {
    static _Alignas(8) unsigned char room[sizeof(editorial_rule_term) + 16u];
    const size_t length = strlen(word);
    editorial_rule_term removed = {.term_bytes = posting_kit_u8(length)};
    memcpy(room, &removed, sizeof removed);
    memcpy(room + sizeof removed, word, length);
    posting_kit_i64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_TERM_REMOVED, room,
                                          posting_kit_u32(sizeof removed + length)), EVSTEP_DONE, __LINE__);
    return !walk_rule_word_is_set(word);
}

bool walk_unban_draft_word(ctest_t *test) {
    const char *first = walk_now()->draft_text == 0u ? WALK_TERM_DANCE : WALK_TERM_NUMBER;
    const char *other = walk_now()->draft_text == 0u ? WALK_TERM_NUMBER : WALK_TERM_DANCE;
    if (walk_rule_word_is_set(first)) return walk_remove_word(test, first);
    if (walk_rule_word_is_set(other)) return walk_remove_word(test, other);
    return false;
}

static bool walk_switch_has_arrived(void) {
    const walk_world *world = walk_now();
    const chan_sync_book *book = posting_bench_sync(approval_kit_bench());
    if (world->channel == 0 || world->channel > CHANNELS_CHANNELS_MAX) return false;
    return (book->channels[world->channel - 1u].switch_on == 0) == (world->is_off != 0);
}

static bool walk_desc_has_arrived(void) {
    const walk_world *world = walk_now();
    posting_content_channel channel;
    if (world->text_max == 0) return true;
    if (!posting_content_channel_of(posting_bench_content(approval_kit_bench()), world->channel, &channel)) return false;
    return channel.desc.text_max_chars == world->text_max;
}

bool walk_settings_have_arrived(char letter) {
    if (letter == 's') return walk_switch_has_arrived();
    if (letter == '<') return walk_desc_has_arrived();
    if (letter == '~') return walk_quiet_date_is_set(walk_plan_local_day());
    if (letter == '^') return walk_is_paused_now();
    if (letter == 'F') return walk_rule_forbid_prices_is_set();
    if (letter == 'q') return walk_rule_word_is_set(walk_now()->draft_text == 0u ? WALK_TERM_DANCE : WALK_TERM_NUMBER);
    if (letter == '-') return true;
    return walk_switch_has_arrived() && walk_desc_has_arrived();
}

static bool walk_has_waiting_step(const char *reply) {
    return strstr(reply, "action=approve") != NULL || strstr(reply, "action=edit") != NULL ||
           strstr(reply, "action=route_ids_set") != NULL || strstr(reply, "`approve` refuses this post now") != NULL;
}

static bool walk_needs_state_row(const walk_world *world) {
    return world->call.is_open == 0 && ((walk_is_wanted() && walk_online() == 0) || walk_is_to_go());
}

static void walk_judge_off_waiting(const walk_world *world, const char *reply) {
    if (world->is_off == 0 || !walk_needs_state_row(world)) return;
    if (strstr(reply, "switched off") != NULL || strstr(reply, "disabled") != NULL) return;
    if (walk_has_waiting_step(reply) || strstr(reply, "quiet") != NULL) return;
    walk_note(WALK_RULE_LOST_POST, "the channel is switched off and waiting does not say so", "");
}

static void walk_judge_pause_waiting(const walk_world *world, const char *reply) {
    if (!walk_is_paused_now() || world->is_off != 0 || !walk_needs_state_row(world)) return;
    if (strstr(reply, "pause") != NULL) return;
    walk_note(WALK_RULE_LOST_POST, "the channel asked for a pause and waiting does not say so", "");
}

static bool walk_waiting_needs_quiet_row(const walk_world *world) {
    if (world->is_quiet_day == 0 || walk_online() > 0 || !walk_is_wanted()) return false;
    if (world->call.is_open != 0 || world->is_off != 0 || walk_is_paused_now()) return false;
    return world->planned_utc != 0;
}

void walk_judge_settings_waiting(const char *reply) {
    const walk_world *world = walk_now();
    walk_judge_off_waiting(world, reply);
    walk_judge_pause_waiting(world, reply);
    if (!walk_waiting_needs_quiet_row(world)) return;
    if (strstr(reply, "quiet") != NULL || walk_has_waiting_step(reply)) return;
    walk_note(WALK_RULE_LOST_POST, "the day of the plan is quiet and waiting does not say so", "");
}

void walk_judge_the_week(ctest_t *test) {
    const walk_world *world = walk_now();
    const walk_message *message = &world->messages[0];
    if (!walk_is_in_a_week() || world->message_count != 1u || message->is_online == 0 || message->may_go != 0) return;
    if ((world->flags & EDITORIAL_CHAN_CAN_EDIT) == 0) return;
    posting_kit_true(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"), __LINE__);
    if (!approval_kit_says("state=held")) return;
    walk_note(WALK_RULE_LOST_POST, "the post is live, and the week still holds back ",
              world->neighbour_state == WALK_NEIGHBOUR_APPROVED ? "its other post" : "the correction");
}
