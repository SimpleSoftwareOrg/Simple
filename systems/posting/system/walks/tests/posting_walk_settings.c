#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/walks/tests/posting_walk_kit.h"

enum { WALK_SHORT_TEXT = 5, WALK_PAUSE_S = 500 };

static const char WALK_TERM_DANCE[] = "dance";
static const char WALK_TERM_NUMBER[] = "number";
static const char WALK_PAUSE_BODY[] = "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":500}}";

typedef struct walk_by_hand {
    bool is_asked;
    bool has_row;
} walk_by_hand;

static walk_by_hand by_hand;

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

bool walk_is_held_now(void) {
    return walk_now()->is_off != 0 || walk_is_paused_now();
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

bool walk_schedule_another_day(ctest_t *test) {
    char more[48];
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)walk_clock() + WALK_DAY_S);
    return walk_post_tool(test, POSTING_TOOL_SCHEDULE, more);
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

static bool walk_went_off_by_hand(void) {
    return posting_bench_sync(approval_kit_bench())->channels[walk_now()->channel - 1u].switch_on == 0u;
}

static bool walk_desc_has_arrived(void) {
    const walk_world *world = walk_now();
    posting_content_channel channel;
    if (world->text_max == 0) return true;
    if (!posting_content_channel_of(posting_bench_content(approval_kit_bench()), world->channel, &channel)) return false;
    return channel.desc.text_max_chars == world->text_max;
}

static bool walk_channel_settings_have_arrived(char letter) {
    if (letter == 'I') return walk_went_off_by_hand() && walk_desc_has_arrived();
    return (walk_now()->is_by_hand != 0 || walk_switch_has_arrived()) && walk_desc_has_arrived();
}

bool walk_settings_have_arrived(char letter) {
    if (letter == 's') return walk_switch_has_arrived();
    if (letter == '<') return walk_desc_has_arrived();
    if (letter == '~') return walk_quiet_date_is_set(walk_plan_local_day());
    if (letter == '^') return walk_is_paused_now();
    if (letter == 'F') return walk_rule_forbid_prices_is_set();
    if (letter == 'q') return walk_rule_word_is_set(walk_now()->draft_text == 0u ? WALK_TERM_DANCE : WALK_TERM_NUMBER);
    return letter == '-' || walk_channel_settings_have_arrived(letter);
}

static publications_channel_view walk_pub_views[WALK_MESSAGES];

static bool walk_row_matches_own_id(const char *row, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                    const char *post_hex) {
    size_t total = publications_by_post(posting_bench_pubs(approval_kit_bench()), post_id, walk_pub_views, WALK_MESSAGES);
    char pub_hex[WALK_HEX];
    if (strstr(row, post_hex) != NULL) return true;
    for (size_t index = 0; index < total && index < WALK_MESSAGES; index++) {
        walk_hex(walk_pub_views[index].pub_id, pub_hex);
        if (strstr(row, pub_hex) != NULL) return true;
    }
    if (walk_now()->started[0] != '\0' && strstr(row, walk_now()->started) != NULL) return true;
    return false;
}

static bool walk_line_is_own_row(const char *row, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                 const char *post_hex) {
    if (strncmp(row, "alert ", 6) != 0 && strncmp(row, "post ", 5) != 0 && strncmp(row, "pub ", 4) != 0) return false;
    if (strstr(row, "kind=week_batch_incomplete") != NULL) return false;
    if (walk_is_the_neighbour(row) || walk_is_of_the_twin(row) || walk_is_of_another_post(row)) return false;
    return walk_row_matches_own_id(row, post_id, post_hex);
}

static unsigned int walk_hex_digit(char raw_digit) {
    const unsigned char digit = (unsigned char)raw_digit;
    if (digit >= (unsigned char)'0' && digit <= (unsigned char)'9') return (unsigned int)(digit - (unsigned char)'0');
    if (digit >= (unsigned char)'a' && digit <= (unsigned char)'f') return (unsigned int)(digit - (unsigned char)'a' + 10u);
    return digit >= (unsigned char)'A' && digit <= (unsigned char)'F' ? (unsigned int)(digit - (unsigned char)'A' + 10u) : 0u;
}

static void walk_parse_post_id(const char *post_hex, uint8_t post_id[EDITORIAL_ID_BYTES]) {
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        const char first = post_hex[index * 2u];
        const char second = post_hex[index * 2u + 1u];
        if (first == '\0' || second == '\0') break;
        post_id[index] = posting_kit_u8(walk_hex_digit(first) * 16u + walk_hex_digit(second));
    }
}

static bool walk_reply_has_own_row(const char *reply) {
    static char row[1024];
    char post_hex[WALK_HEX];
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0};
    walk_name_post(post_hex);
    walk_parse_post_id(post_hex, post_id);
    for (const char *line = reply; line != NULL && *line != '\0';) {
        size_t len = strcspn(line, "\n");
        size_t copy = len < sizeof row - 1u ? len : sizeof row - 1u;
        memcpy(row, line, copy);
        row[copy] = '\0';
        if (walk_line_is_own_row(row, post_id, post_hex)) return true;
        line += len + (line[len] == '\n' ? 1u : 0u);
    }
    return false;
}

static bool walk_needs_state_row(const walk_world *world) {
    if (world->agreed_version != world->week_version) return false;
    return world->call.is_open == 0 && ((walk_is_wanted() && walk_online() == 0) || walk_is_to_go());
}

static bool walk_is_due_now(void) {
    char post_hex[WALK_HEX];
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0};
    size_t total;
    walk_name_post(post_hex);
    walk_parse_post_id(post_hex, post_id);
    total = publications_by_post(posting_bench_pubs(approval_kit_bench()), post_id, walk_pub_views, WALK_MESSAGES);
    for (size_t index = 0; index < total && index < WALK_MESSAGES; index++) {
        const publications_record *rec = publications_by_id(posting_bench_pubs(approval_kit_bench()), walk_pub_views[index].pub_id);
        if (rec != NULL && rec->state == EDITORIAL_PUB_DUE_STATE && rec->due_utc <= walk_clock()) return true;
    }
    return false;
}

static bool walk_alerts_say_channel_off(const char *alerts_reply, uint8_t channel) {
    char head[48];
    const char *cursor = alerts_reply;
    (void)snprintf(head, sizeof head, "alert kind=planned_not_going channel=%u ", (unsigned)channel);
    while (cursor != NULL && *cursor != '\0') {
        size_t len = strcspn(cursor, "\n");
        if (len >= strlen(head) && strncmp(cursor, head, strlen(head)) == 0) {
            const char *hit = strstr(cursor, "publishing is switched off");
            if (hit != NULL && (size_t)(hit - cursor) < len) return true;
        }
        cursor += len + (cursor[len] == '\n' ? 1u : 0u);
    }
    return false;
}

static void walk_judge_off_waiting(const walk_world *world, const char *waiting_reply, const char *alerts_reply) {
    if (world->is_off == 0 || world->is_by_hand != 0 || !walk_needs_state_row(world)) return;
    if (walk_reply_has_own_row(waiting_reply) || walk_reply_has_own_row(alerts_reply)) return;
    if (walk_alerts_say_channel_off(alerts_reply, world->channel)) return;
    walk_note(WALK_RULE_LOST_POST, "the channel is switched off and waiting does not say so", "");
}

static void walk_judge_pause_waiting(const walk_world *world, const char *reply) {
    if (!walk_is_paused_now() || world->is_off != 0 || !walk_needs_state_row(world)) return;
    if (strstr(reply, "pause") != NULL) return;
    if (world->is_by_hand != 0 && strstr(reply, "the channel is switched off") != NULL) return;
    walk_note(WALK_RULE_LOST_POST, "the channel asked for a pause and waiting does not say so", "");
}

static bool walk_plan_turned_quiet(void) {
    char post_hex[WALK_HEX];
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0};
    const schedule_state *sched = posting_bench_schedule(approval_kit_bench());
    const rules_state *rules = posting_bench_rules(approval_kit_bench());
    const schedule_entry *plan;
    walk_name_post(post_hex);
    walk_parse_post_id(post_hex, post_id);
    plan = schedule_find(sched, post_id);
    if (plan == NULL) return true;
    return schedule_day_turned_quiet(sched, rules, plan, plan->due_utc) ||
           (plan->due_utc <= walk_clock() && schedule_day_turned_quiet(sched, rules, plan, walk_clock()));
}

static bool walk_waiting_needs_quiet_row(const walk_world *world) {
    if (world->is_quiet_day == 0 || walk_online() > 0 || !walk_is_wanted()) return false;
    if (world->call.is_open != 0 || world->is_off != 0 || walk_is_paused_now()) return false;
    return world->planned_utc != 0 && walk_quiet_date_is_set(walk_plan_local_day()) && walk_plan_turned_quiet();
}

void walk_set_descriptor(ctest_t *test, uint8_t is_by_hand) {
    const uint8_t mode = is_by_hand != 0 ? EDITORIAL_MODE_MANUAL : EDITORIAL_MODE_API;
    const uint8_t channel = walk_now()->channel;
    const uint16_t flags = walk_now()->flags;
    const e2e_chan_spec chan = {.channel = channel, .mode = mode, .service = channel, .flags = flags, .image_max = 4,
                                .outcome_class = channel == WALK_GOOGLE || channel == WALK_FACEBOOK ? 1 : 2};
    walk_now()->is_by_hand = is_by_hand;
    if (walk_now()->text_max != 0) walk_channel_desc_set(test, flags, mode);
    else posting_kit_i64(test, e2e_set_channel(approval_kit_bench(), &chan), EVSTEP_DONE, __LINE__);
}

bool walk_names_the_place(ctest_t *test, uint16_t tool) {
    posting_kit_true(test, approval_kit_tool(test, tool, "{}"), __LINE__);
    return approval_kit_says("action=route_ids_set");
}

bool walk_own_row_says(const char *words) {
    static char row[1024];
    char own[WALK_HEX];
    walk_name_post(own);
    for (const char *line = approval_kit_reply(); line != NULL; line = strchr(line, '\n')) {
        line += *line == '\n' ? 1 : 0;
        (void)snprintf(row, sizeof row, "%.*s", posting_kit_int(strcspn(line, "\n")), line);
        if (strstr(row, own) != NULL && strstr(row, words) != NULL) return true;
    }
    return false;
}

static bool walk_text_is_forbidden(void) {
    const uint32_t text = walk_now()->approved_text;
    return walk_rule_word_is_set(text == 0u ? WALK_TERM_DANCE : WALK_TERM_NUMBER);
}

void walk_hear_by_hand(bool is_alert) {
    if (is_alert) by_hand = (walk_by_hand){.is_asked = approval_kit_says("made by hand in the channel")};
    else by_hand.has_row = walk_own_row_says("this approved correction has to be made by hand in the channel");
}

const char *walk_wrong_by_hand(void) {
    if (!by_hand.is_asked) return NULL;
    if (!by_hand.has_row) return "an alert asks for a correction by hand, and waiting has no such row";
    if (walk_is_wanted() && !walk_text_is_forbidden()) return NULL;
    return "a text that must not go online any more is to be put there by hand";
}

bool walk_may_be_made_by_hand(const char *row) {
    return strstr(row, "made by hand in the channel action=waiting") != NULL && walk_wrong_by_hand() == NULL;
}

bool walk_names_its_quiet_day(const char *row) {
    return strstr(row, "schedule it for a day that is not quiet") != NULL && walk_quiet_date_is_set(walk_plan_local_day());
}

bool walk_approval_has_ended(ctest_t *test) {
    posting_kit_true(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"), __LINE__);
    if (!walk_own_row_says("the place this post goes to was changed")) return false;
    posting_kit_true(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"), __LINE__);
    return walk_own_row_says("action=approve");
}

void walk_check_reject_show(void) {
    if (walk_now()->check_reject_show == 0) return;
    walk_now()->check_reject_show = 0;
    if (strstr(approval_kit_reply(), "stays online") != NULL ||
        strstr(approval_kit_reply(), "stays as it is") != NULL) return;
    walk_note(WALK_RULE_LOST_POST, "show after reject did not say the old text stays online", "");
}

void walk_judge_settings_waiting(const char *waiting_reply, const char *alerts_reply) {
    const walk_world *world = walk_now();
    walk_judge_off_waiting(world, waiting_reply, alerts_reply);
    walk_judge_pause_waiting(world, waiting_reply);
    if (!walk_waiting_needs_quiet_row(world)) return;
    if (strstr(waiting_reply, "quiet") != NULL || strstr(alerts_reply, "quiet") != NULL) return;
    if (walk_is_due_now()) return;
    if (walk_reply_has_own_row(waiting_reply) || walk_reply_has_own_row(alerts_reply)) return;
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
