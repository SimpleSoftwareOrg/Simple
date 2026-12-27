#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum {
    RULE_HOLD_CHANNEL_ONE = 1,
    RULE_HOLD_CHANNEL_TWO = 2,
    RULE_HOLD_DUE_OFFSET_S = 3600,
    RULE_HOLD_MANY = 200
};

static const char RULE_HOLD_WORD[] = "free drinks";
static const char RULE_HOLD_PRICE_TEXT[] = "Party tonight, entry 20 EUR at the door.";
static const char RULE_HOLD_TERM_TEXT[] = "Come early for free drinks and music.";
static const char RULE_HOLD_CLEAN_TEXT[] = "Come early for good music all night.";

static int64_t rule_hold_due(void) {
    return POSTING_BENCH_START_UTC + RULE_HOLD_DUE_OFFSET_S;
}

static void rule_hold_step(ctest_t *test, uint16_t kind, const void *payload, uint32_t len) {
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), kind, payload, len), EVSTEP_DONE);
}

static void rule_hold_term(ctest_t *test, bool adding, const char *word) {
    static _Alignas(8) unsigned char room[sizeof(editorial_rule_term) + RULES_TERM_BYTES_MAX];
    size_t len = strlen(word);
    editorial_rule_term item = {.term_bytes = (uint8_t)len};
    memcpy(room, &item, sizeof item);
    memcpy(room + sizeof item, word, len);
    rule_hold_step(test, adding ? EDITORIAL_RULE_TERM_ADDED : EDITORIAL_RULE_TERM_REMOVED,
                   room, (uint32_t)(sizeof item + len));
}

static void rule_hold_prices(ctest_t *test, uint8_t channel, uint8_t forbid) {
    editorial_rule_cadence_set cadence = {.channel = channel, .max_per_day = 250u,
                                          .pref_hour = 12u, .forbid_prices = forbid, .order_rank = channel};
    rule_hold_step(test, EDITORIAL_RULE_CADENCE_SET, &cadence, sizeof cadence);
}

static void rule_hold_pass_ticks(int64_t when) {
    while (walk_clock() < when) {
        int64_t left = when - walk_clock();
        walk_pass(left > 60 ? 60u : (uint32_t)left);
    }
}

static const posts_entry *rule_hold_post_of(uint32_t num) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_bench_id(post_id, 0x10u, num);
    return posts_find(posting_bench_posts(approval_kit_bench()), post_id);
}

static const posts_entry *rule_hold_walk_post(void) {
    char post_hex[WALK_HEX];
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0};
    unsigned int byte_val = 0u;
    walk_name_post(post_hex);
    for (size_t idx = 0u; idx < EDITORIAL_ID_BYTES; idx++) {
        (void)sscanf(post_hex + idx * 2u, "%2x", &byte_val);
        post_id[idx] = (uint8_t)byte_val;
    }
    return posts_find(posting_bench_posts(approval_kit_bench()), post_id);
}

static void rule_hold_open(ctest_t *test) {
    approval_kit_open(test, RULE_HOLD_CHANNEL_ONE, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    approval_kit_slug(test, "rule-hold-night");
    approval_kit_event(test, APPROVAL_KIT_START, 1u);
}

static void rule_hold_direct_draft(ctest_t *test, uint32_t num, uint8_t channel, const char *text) {
    static _Alignas(8) unsigned char room[sizeof(editorial_draft_wanted) + 256u];
    editorial_draft_wanted draft = {0};
    size_t text_len = strlen(text);
    posting_bench_id(draft.post_id, 0x10u, num);
    posting_bench_id(draft.event_id, 0x20u, APPROVAL_KIT_EVENT);
    draft.event_start_utc = APPROVAL_KIT_START;
    draft.revision = 1u;
    draft.channel = channel;
    draft.brand = 1u;
    draft.kind = 1u;
    memcpy(draft.lang, "en", 2u);
    draft.origin = EDITORIAL_ORIGIN_SYSTEM;
    draft.actor = EDITORIAL_ORIGIN_SYSTEM;
    draft.text_bytes = (uint16_t)text_len;
    memcpy(room, &draft, sizeof draft);
    memcpy(room + sizeof draft, text, text_len);
    rule_hold_step(test, EDITORIAL_DRAFT_WANTED, room, (uint32_t)(sizeof draft + text_len));
}

typedef struct rule_hold_post_spec {
    uint32_t num;
    uint8_t channel;
    uint8_t reserved[3];
    const char *text;
    int64_t due_utc;
} rule_hold_post_spec;

static posting_content_approval rule_hold_found;

static void rule_hold_direct_post(ctest_t *test, const rule_hold_post_spec *spec) {
    editorial_approve_wanted approve = {0};
    editorial_schedule_wanted sched = {0};
    const posts_entry *entry;
    rule_hold_direct_draft(test, spec->num, spec->channel, spec->text);
    entry = rule_hold_post_of(spec->num);
    CHECK(test, entry != NULL);
    if (entry == NULL) return;
    CHECK(test, posting_content_approval_of(posting_bench_content(approval_kit_bench()), entry->post_id, &rule_hold_found));
    memcpy(approve.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    approve.revision = 1u;
    approve.person = APPROVAL_KIT_PERSON;
    approve.actor = EDITORIAL_ORIGIN_PERSON;
    memcpy(approve.content_hash, rule_hold_found.hash, EDITORIAL_HASH_BYTES);
    rule_hold_step(test, EDITORIAL_APPROVE_WANTED, &approve, sizeof approve);
    memcpy(sched.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    sched.due_utc = spec->due_utc;
    sched.revision = 1u;
    sched.channel = spec->channel;
    sched.actor = EDITORIAL_ORIGIN_PERSON;
    rule_hold_step(test, EDITORIAL_SCHEDULE_WANTED, &sched, sizeof sched);
}

static void rule_hold_setup_channel_two(ctest_t *test) {
    static _Alignas(8) unsigned char room[sizeof(editorial_channel_desc) + 4u];
    editorial_channel_set chan = {.channel = RULE_HOLD_CHANNEL_TWO, .mode = EDITORIAL_MODE_API,
                                  .enabled = 1u, .lang_count = 1u, .name_bytes = 4u};
    editorial_channel_desc desc = {.channel = RULE_HOLD_CHANNEL_TWO, .mode = EDITORIAL_MODE_API,
                                   .outcome_class = EDITORIAL_CLASS_RECORD_ONLY, .service = 1u, .enabled = 1u,
                                   .flags = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE,
                                   .lang_count = 1u, .langs = {'e', 'n'}, .name_bytes = 4u};
    editorial_route_set route = {.route_id = 2u, .channel = RULE_HOLD_CHANNEL_TWO, .brand = 1u,
                                 .kind_mask = 1u, .enabled = 1u, .lang = {'e', 'n'}};
    editorial_route_ids_set ids = {.channel = RULE_HOLD_CHANNEL_TWO, .id_count = 1u,
                                   .kinds = {EDITORIAL_ROUTE_ID_CHAT}, .len_0 = 14u};
    memcpy(room, &chan, sizeof chan);
    memcpy(room + sizeof chan, "two!", 4u);
    rule_hold_step(test, EDITORIAL_CHANNEL_SET, room, (uint32_t)(sizeof chan + 4u));
    memcpy(room, &desc, sizeof desc);
    memcpy(room + sizeof desc, "two!", 4u);
    rule_hold_step(test, EDITORIAL_CHANNEL_DESC, room, (uint32_t)(sizeof desc + 4u));
    rule_hold_step(test, EDITORIAL_ROUTE_SET, &route, sizeof route);
    memcpy(room, &ids, sizeof ids);
    memcpy(room + sizeof ids, "-1009998887777", 14u);
    rule_hold_step(test, EDITORIAL_ROUTE_IDS_SET, room, (uint32_t)(sizeof ids + 14u));
}

static bool rule_hold_tool_post(ctest_t *test, uint32_t num, uint16_t tool, const char *more) {
    static char args[256];
    char hex[WALK_HEX];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_bench_id(post_id, 0x10u, num);
    walk_hex(post_id, hex);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"%s}", hex, more);
    return approval_kit_tool(test, tool, args);
}

static void t_rule_hold_word_added_after_approval(ctest_t *test) {
    rule_hold_open(test);
    rule_hold_direct_post(test, &(rule_hold_post_spec){.num = 101u, .channel = RULE_HOLD_CHANNEL_ONE,
                                                         .text = RULE_HOLD_TERM_TEXT, .due_utc = rule_hold_due()});
    rule_hold_term(test, true, RULE_HOLD_WORD);
    walk_pass(5u);
    CHECK(test, rule_hold_post_of(101u) != NULL);
    CHECK_EQ_U64(test, rule_hold_post_of(101u)->state, EDITORIAL_POST_STALE_STATE);
    CHECK_EQ_U64(test, rule_hold_post_of(101u)->reason, EDITORIAL_STALE_RULE_CHANGED);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("the text contains \"free drinks\""));
    CHECK(test, approval_kit_says("posting_rule_set with kind term_remove"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("the text contains \"free drinks\""));
    CHECK(test, rule_hold_tool_post(test, 101u, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("the text contains \"free drinks\""));
    rule_hold_pass_ticks(rule_hold_due() + 120);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_STALE_WANTED), 1u);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 0u);
}

static void t_rule_hold_price_added_after_approval(ctest_t *test) {
    rule_hold_open(test);
    rule_hold_direct_post(test, &(rule_hold_post_spec){.num = 102u, .channel = RULE_HOLD_CHANNEL_ONE,
                                                         .text = RULE_HOLD_PRICE_TEXT, .due_utc = rule_hold_due()});
    rule_hold_prices(test, RULE_HOLD_CHANNEL_ONE, 1u);
    walk_pass(5u);
    CHECK_EQ_U64(test, rule_hold_post_of(102u)->state, EDITORIAL_POST_STALE_STATE);
    CHECK_EQ_U64(test, rule_hold_post_of(102u)->reason, EDITORIAL_STALE_RULE_CHANGED);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("the text contains \"20 EUR\", and this channel takes no prices since then"));
    CHECK(test, approval_kit_says("forbid_prices off with posting_rule_set with kind cadence"));
    rule_hold_pass_ticks(rule_hold_due() + 120);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_STALE_WANTED), 1u);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 0u);
}

static void t_rule_hold_two_channels_only_one_forbids_prices(ctest_t *test) {
    const posts_entry *one;
    const posts_entry *two;
    rule_hold_open(test);
    rule_hold_setup_channel_two(test);
    rule_hold_direct_post(test, &(rule_hold_post_spec){.num = 501u, .channel = RULE_HOLD_CHANNEL_ONE,
                                                         .text = RULE_HOLD_PRICE_TEXT, .due_utc = rule_hold_due()});
    rule_hold_direct_post(test, &(rule_hold_post_spec){.num = 502u, .channel = RULE_HOLD_CHANNEL_TWO,
                                                         .text = RULE_HOLD_PRICE_TEXT, .due_utc = rule_hold_due()});
    rule_hold_prices(test, RULE_HOLD_CHANNEL_ONE, 1u);
    walk_pass(5u);
    one = rule_hold_post_of(501u);
    two = rule_hold_post_of(502u);
    CHECK(test, one != NULL && two != NULL);
    if (one == NULL || two == NULL) return;
    CHECK_EQ_U64(test, one->state, EDITORIAL_POST_STALE_STATE);
    CHECK_EQ_U64(test, two->state, EDITORIAL_POST_SCHEDULED_STATE);
    rule_hold_pass_ticks(rule_hold_due() + 60);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 1u);
}

static void t_rule_hold_word_removed_still_waits_without_quote(ctest_t *test) {
    rule_hold_open(test);
    rule_hold_direct_post(test, &(rule_hold_post_spec){.num = 103u, .channel = RULE_HOLD_CHANNEL_ONE,
                                                         .text = RULE_HOLD_TERM_TEXT, .due_utc = rule_hold_due()});
    rule_hold_term(test, true, RULE_HOLD_WORD);
    walk_pass(5u);
    CHECK_EQ_U64(test, rule_hold_post_of(103u)->state, EDITORIAL_POST_STALE_STATE);
    rule_hold_term(test, false, RULE_HOLD_WORD);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("a rule of the plan changed after the approval."));
    CHECK(test, !approval_kit_says("\"free drinks\""));
    rule_hold_pass_ticks(rule_hold_due() + 120);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_STALE_WANTED), 1u);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 0u);
}

static void t_rule_hold_word_added_and_restarted(ctest_t *test) {
    rule_hold_open(test);
    rule_hold_direct_post(test, &(rule_hold_post_spec){.num = 104u, .channel = RULE_HOLD_CHANNEL_ONE,
                                                         .text = RULE_HOLD_TERM_TEXT, .due_utc = rule_hold_due()});
    rule_hold_term(test, true, RULE_HOLD_WORD);
    approval_kit_restart(test);
    walk_pass(5u);
    CHECK_EQ_U64(test, rule_hold_post_of(104u)->state, EDITORIAL_POST_STALE_STATE);
    CHECK_EQ_U64(test, rule_hold_post_of(104u)->reason, EDITORIAL_STALE_RULE_CHANGED);
    rule_hold_pass_ticks(rule_hold_due() + 120);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_STALE_WANTED), 1u);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 0u);
}

static void t_rule_hold_word_added_same_second_as_due(ctest_t *test) {
    rule_hold_open(test);
    rule_hold_direct_post(test, &(rule_hold_post_spec){.num = 105u, .channel = RULE_HOLD_CHANNEL_ONE,
                                                         .text = RULE_HOLD_TERM_TEXT, .due_utc = rule_hold_due()});
    rule_hold_pass_ticks(rule_hold_due() - 1);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 0u);
    rule_hold_term(test, true, RULE_HOLD_WORD);
    walk_pass(1u);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 0u);
}

static void t_rule_hold_correction_of_live_message(ctest_t *test) {
    char args[128];
    const posts_entry *post;
    CHECK(test, walk_play(test, "l"));
    (void)snprintf(args, sizeof args, ",\"text\":\"%s\"", RULE_HOLD_TERM_TEXT);
    CHECK(test, walk_post_tool(test, POSTING_TOOL_EDIT, args));
    CHECK(test, walk_act(test, 'a'));
    post = rule_hold_walk_post();
    CHECK(test, post != NULL);
    if (post == NULL) return;
    CHECK_EQ_U64(test, post->state, EDITORIAL_POST_APPROVED_STATE);
    rule_hold_term(test, true, RULE_HOLD_WORD);
    walk_pass(5u);
    CHECK_EQ_U64(test, rule_hold_walk_post()->state, EDITORIAL_POST_STALE_STATE);
    CHECK_EQ_U64(test, rule_hold_walk_post()->reason, EDITORIAL_STALE_RULE_CHANGED);
    CHECK_EQ_U64(test, walk_online(), 1u);
    CHECK_EQ_U64(test, walk_now()->deletions, 0u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, !approval_kit_says("event changed"));
}

static void t_rule_hold_deletion_and_withdrawal_go_through(ctest_t *test) {
    CHECK(test, walk_play(test, "l"));
    rule_hold_term(test, true, "dance");
    CHECK(test, walk_act(test, 'w'));
    walk_run();
    CHECK_EQ_U64(test, walk_now()->call.method, WALK_DELETE);
    CHECK(test, walk_act(test, 'l'));
    CHECK_EQ_U64(test, walk_online(), 0u);
}

static void rule_hold_approve_and_schedule(ctest_t *test, uint32_t num, uint8_t channel, int64_t due_utc) {
    editorial_approve_wanted approve = {0};
    editorial_schedule_wanted sched = {0};
    const posts_entry *entry = rule_hold_post_of(num);
    CHECK(test, entry != NULL);
    if (entry == NULL) return;
    CHECK(test, posting_content_approval_of(posting_bench_content(approval_kit_bench()), entry->post_id, &rule_hold_found));
    memcpy(approve.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    approve.revision = entry->revision;
    approve.person = APPROVAL_KIT_PERSON;
    approve.actor = EDITORIAL_ORIGIN_PERSON;
    memcpy(approve.content_hash, rule_hold_found.hash, EDITORIAL_HASH_BYTES);
    rule_hold_step(test, EDITORIAL_APPROVE_WANTED, &approve, sizeof approve);
    memcpy(sched.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    sched.due_utc = due_utc;
    sched.revision = entry->revision;
    sched.channel = channel;
    sched.actor = EDITORIAL_ORIGIN_PERSON;
    rule_hold_step(test, EDITORIAL_SCHEDULE_WANTED, &sched, sizeof sched);
}

static void t_rule_hold_goes_out_after_approved_new_text(ctest_t *test) {
    char args[128];
    rule_hold_open(test);
    rule_hold_direct_post(test, &(rule_hold_post_spec){.num = 106u, .channel = RULE_HOLD_CHANNEL_ONE,
                                                         .text = RULE_HOLD_TERM_TEXT, .due_utc = rule_hold_due()});
    rule_hold_term(test, true, RULE_HOLD_WORD);
    walk_pass(5u);
    CHECK_EQ_U64(test, rule_hold_post_of(106u)->state, EDITORIAL_POST_STALE_STATE);
    (void)snprintf(args, sizeof args, ",\"text\":\"%s\"", RULE_HOLD_CLEAN_TEXT);
    CHECK(test, rule_hold_tool_post(test, 106u, POSTING_TOOL_EDIT, args));
    rule_hold_approve_and_schedule(test, 106u, RULE_HOLD_CHANNEL_ONE, rule_hold_due());
    rule_hold_pass_ticks(rule_hold_due() + 60);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 1u);
}

static bool rule_hold_approve_as_shown(ctest_t *test, uint32_t num) {
    static const char label[] = "content_hash: ";
    char args[128];
    const char *hash;
    CHECK(test, rule_hold_tool_post(test, num, POSTING_TOOL_SHOW, ""));
    hash = strstr(approval_kit_reply(), label);
    if (hash == NULL) return false;
    (void)snprintf(args, sizeof args, ",\"content_hash\":\"%.64s\"", hash + strlen(label));
    return rule_hold_tool_post(test, num, POSTING_TOOL_APPROVE, args);
}

static void rule_hold_follow_the_removal(ctest_t *test, uint32_t num, const char *text) {
    static const char steps[] = ", then call edit, approve it and schedule it again; or withdraw it";
    char args[128];
    CHECK_EQ_U64(test, rule_hold_post_of(num)->state, EDITORIAL_POST_STALE_STATE);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says(steps));
    if (strcmp(text, RULE_HOLD_TERM_TEXT) == 0) rule_hold_term(test, false, RULE_HOLD_WORD);
    else rule_hold_prices(test, RULE_HOLD_CHANNEL_ONE, 0u);
    (void)snprintf(args, sizeof args, ",\"text\":\"%s\"", text);
    CHECK(test, rule_hold_tool_post(test, num, POSTING_TOOL_EDIT, args));
    CHECK(test, rule_hold_approve_as_shown(test, num));
    (void)snprintf(args, sizeof args, ",\"due_utc\":%lld", (long long)rule_hold_due());
    CHECK(test, rule_hold_tool_post(test, num, POSTING_TOOL_SCHEDULE, args));
    rule_hold_pass_ticks(rule_hold_due() + 60);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 1u);
}

static void t_rule_hold_the_named_way_after_the_removal_sends(ctest_t *test) {
    rule_hold_open(test);
    rule_hold_direct_post(test, &(rule_hold_post_spec){.num = 108u, .channel = RULE_HOLD_CHANNEL_ONE,
                                                         .text = RULE_HOLD_TERM_TEXT, .due_utc = rule_hold_due()});
    rule_hold_term(test, true, RULE_HOLD_WORD);
    walk_pass(5u);
    rule_hold_follow_the_removal(test, 108u, RULE_HOLD_TERM_TEXT);
    rule_hold_open(test);
    rule_hold_direct_post(test, &(rule_hold_post_spec){.num = 109u, .channel = RULE_HOLD_CHANNEL_ONE,
                                                         .text = RULE_HOLD_PRICE_TEXT, .due_utc = rule_hold_due()});
    rule_hold_prices(test, RULE_HOLD_CHANNEL_ONE, 1u);
    walk_pass(5u);
    rule_hold_follow_the_removal(test, 109u, RULE_HOLD_PRICE_TEXT);
}

static void t_rule_hold_event_name_holds_word(ctest_t *test) {
    rule_hold_open(test);
    approval_kit_name(test, "Night of free drinks");
    rule_hold_direct_post(test, &(rule_hold_post_spec){.num = 107u, .channel = RULE_HOLD_CHANNEL_ONE,
                                                         .text = "Night of free drinks at the hall", .due_utc = rule_hold_due()});
    rule_hold_term(test, true, RULE_HOLD_WORD);
    walk_pass(5u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("change the event name in the calendar"));
}

static void t_rule_hold_two_hundred_planned_posts(ctest_t *test) {
    int64_t due_utc = rule_hold_due();
    rule_hold_open(test);
    for (uint32_t idx = 1u; idx <= RULE_HOLD_MANY; idx++) {
        rule_hold_direct_post(test, &(rule_hold_post_spec){.num = 1000u + idx, .channel = RULE_HOLD_CHANNEL_ONE,
                                                             .text = RULE_HOLD_TERM_TEXT, .due_utc = due_utc});
    }
    rule_hold_term(test, true, RULE_HOLD_WORD);
    rule_hold_pass_ticks(due_utc + 60);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_STALE_WANTED), RULE_HOLD_MANY);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 0u);
}

static void t_rule_hold_walk_property(ctest_t *test) {
    CHECK(test, walk_play(test, "Zq"));
    rule_hold_pass_ticks(rule_hold_due() + 60);
    CHECK_EQ_U64(test, walk_now()->finding_count, 0u);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_DUE), 0u);
    CHECK(test, walk_play(test, "lJaF"));
    rule_hold_pass_ticks(rule_hold_due() + 60);
    CHECK_EQ_U64(test, walk_now()->finding_count, 0u);
}

CTEST_SUITE("posting_rule_hold_system",
            {"word_added_after_approval", t_rule_hold_word_added_after_approval},
            {"price_added_after_approval", t_rule_hold_price_added_after_approval},
            {"two_channels_only_one_forbids_prices", t_rule_hold_two_channels_only_one_forbids_prices},
            {"word_removed_still_waits_without_quote", t_rule_hold_word_removed_still_waits_without_quote},
            {"word_added_and_restarted", t_rule_hold_word_added_and_restarted},
            {"word_added_same_second_as_due", t_rule_hold_word_added_same_second_as_due},
            {"correction_of_live_message", t_rule_hold_correction_of_live_message},
            {"deletion_and_withdrawal_go_through", t_rule_hold_deletion_and_withdrawal_go_through},
            {"goes_out_after_approved_new_text", t_rule_hold_goes_out_after_approved_new_text},
            {"the_named_way_after_the_removal_sends", t_rule_hold_the_named_way_after_the_removal_sends},
            {"event_name_holds_word", t_rule_hold_event_name_holds_word},
            {"two_hundred_planned_posts", t_rule_hold_two_hundred_planned_posts},
            {"walk_property", t_rule_hold_walk_property})
