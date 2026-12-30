#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_a1_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

static posting_view_bench lstep_bench;
static posting_view_scratch lstep_scratch;
static posting_view_order lstep_order;
static posting_view_ctx lstep_ctx;
static uint32_t lstep_counts[POSTING_VIEW_GROUPS];
static char lstep_act[64];

static posting_view_facts lstep_facts(int64_t now_utc) {
    return (posting_view_facts){
        .posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
        .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
        .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
        .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
        .week_batch = posting_view_bench_week_batch(), .schedule = posting_view_bench_schedule(),
        .order = &lstep_order, .approve_ask = &lstep_scratch.approve_ask, .now_utc = now_utc};
}

static bool lstep_extract_action(const char *line, char out[64]) {
    const char *eol = strchr(line, '\n');
    const char *act = strstr(line, " action=");
    size_t len = 0u;
    out[0] = '\0';
    if (act == NULL || (eol != NULL && act >= eol)) return false;
    act += 8u;
    while (act[len] != '\0' && act[len] != ' ' && act[len] != '\n' && len + 1u < 64u) {
        out[len] = act[len];
        len += 1u;
    }
    out[len] = '\0';
    return len > 0u;
}

static const char *lstep_find_post_line(const char *rendered, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                        uint8_t group) {
    static const char hex[] = "0123456789abcdef";
    char needle[40];
    const size_t prefix = 5u;
    memcpy(needle, group == POSTING_VIEW_GROUP_HELD ? "post=" : "post ", prefix);
    for (size_t idx = 0u; idx < EDITORIAL_ID_BYTES; idx++) {
        needle[prefix + idx * 2u] = hex[(post_id[idx] >> 4) & 0x0Fu];
        needle[prefix + idx * 2u + 1u] = hex[post_id[idx] & 0x0Fu];
    }
    needle[prefix + 32u] = ' ';
    needle[prefix + 33u] = '\0';
    return strstr(rendered, needle);
}

static void lstep_check_no_action_group(ctest_t *test, uint8_t group, const lost_words_step *step,
                                        const posts_entry *entry) {
    if (group == POSTING_VIEW_GROUP_NOWHERE) {
        CHECK(test, step->action != NULL);
        if (entry->state != EDITORIAL_POST_STALE_STATE) CHECK_EQ_STR(test, step->action, "route_ids_set");
        return;
    }
    CHECK_EQ_U64(test, group, POSTING_VIEW_GROUP_HELD_BACK);
    CHECK(test, step->action != NULL);
}

static void lstep_check_post(ctest_t *test, const posting_view_facts *facts, uint32_t slot,
                             const char *rendered) {
    const posts_entry *entry = &facts->posts->entries[slot];
    uint8_t group = facts->order->post_waits[slot];
    lost_words_step step;
    const char *line;
    if (group == POSTING_VIEW_GROUP_NONE) return;
    lstep_counts[group] += 1u;
    step = posting_facts_list_step(facts, entry);
    line = lstep_find_post_line(rendered, entry->post_id, group);
    CHECK(test, line != NULL);
    if (line == NULL) return;
    if (group == POSTING_VIEW_GROUP_HELD) {
        CHECK_EQ_STR(test, step.action, "none");
        return;
    }
    if (!lstep_extract_action(line, lstep_act)) {
        lstep_check_no_action_group(test, group, &step, entry);
        return;
    }
    CHECK(test, step.action != NULL);
    if (step.action != NULL) CHECK_EQ_STR(test, step.action, lstep_act);
}

static void lstep_check_rendered(ctest_t *test, int64_t now_utc, uint8_t action_tool) {
    editorial_posting_answered wait_ans = {
        .call = {.ticket = {.conn = 7u, .person = 1u, .caller = 1u},
                 .address = {.system = 1u, .slot = 1u}},
        .action = action_tool, .outcome = 1u, .count = 16u};
    posting_view_facts facts = lstep_facts(now_utc);
    lstep_ctx = (posting_view_ctx){.facts = facts, .scratch = &lstep_scratch, .now_us = now_utc * 1000000};
    posting_approve_reset(&lstep_scratch.approve_ask);
    posting_view_note_waiting(&facts);
    CHECK_EQ_I64(test, posting_view_bench_render(&lstep_bench, &wait_ans, NULL, 0u), EVTEST_OK);
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts.posts->entries[slot];
        if (facts.order->post_waits[slot] != POSTING_VIEW_GROUP_NONE && entry->state != 0u) {
            CHECK(test, posting_facts_may_approve(&lstep_ctx.facts, entry) != POSTING_APPROVE_NOT_ASKED);
        }
        lstep_check_post(test, &facts, slot, lstep_bench.rendered);
    }
}

static void lstep_check_slice(ctest_t *test, uint32_t start, uint32_t end) {
    CHECK(test, a1_kit_open(&lstep_bench));
    for (uint32_t kind = start; kind < end && kind < A1_KIND_COUNT; kind++) {
        if (kind == SHOW_KIT_UNKNOWN_ID) continue;
        for (uint32_t change = 0u; change <= VIEW_SAID_CHANGE_COUNT; change++) {
            posting_view_show_kit_again(&lstep_bench);
            a1_kit_seed_kind(&lstep_bench, kind);
            if (change < VIEW_SAID_CHANGE_COUNT) view_said_kit_apply(change);
            lstep_check_rendered(test, POSTING_VIEW_SHOW_KIT_NOW, POSTING_TOOL_WAITING);
        }
    }
}

static void t_list_step_generator_0(ctest_t *test) { lstep_check_slice(test, 0u, 2u); }
static void t_list_step_generator_1(ctest_t *test) { lstep_check_slice(test, 2u, 4u); }
static void t_list_step_generator_2(ctest_t *test) { lstep_check_slice(test, 4u, 6u); }
static void t_list_step_generator_3(ctest_t *test) { lstep_check_slice(test, 6u, 8u); }
static void t_list_step_generator_4(ctest_t *test) { lstep_check_slice(test, 8u, 10u); }
static void t_list_step_generator_5(ctest_t *test) { lstep_check_slice(test, 10u, 12u); }
static void t_list_step_generator_6(ctest_t *test) { lstep_check_slice(test, 12u, 14u); }
static void t_list_step_generator_7(ctest_t *test) { lstep_check_slice(test, 14u, 16u); }
static void t_list_step_generator_8(ctest_t *test) { lstep_check_slice(test, 16u, 18u); }
static void t_list_step_generator_9(ctest_t *test) { lstep_check_slice(test, 18u, 20u); }
static void t_list_step_generator_10(ctest_t *test) { lstep_check_slice(test, 20u, 22u); }
static void t_list_step_generator_11(ctest_t *test) { lstep_check_slice(test, 22u, 24u); }
static void t_list_step_generator_12(ctest_t *test) { lstep_check_slice(test, 24u, 26u); }
static void t_list_step_generator_13(ctest_t *test) { lstep_check_slice(test, 26u, A1_KIND_COUNT); }

static void lstep_seed_quiet_post(void) {
    editorial_post_approved approved = {.revision = 1u, .person = 1u};
    editorial_post_scheduled plan = {.revision = 1u, .channel = 1u, .due_utc = POSTING_VIEW_WAIT_KIT_NOW + 600};
    editorial_rule_quiet_date date = {.local_day = rules_local_day(&posting_view_bench_rules()->zone,
                                                                   POSTING_VIEW_WAIT_KIT_NOW)};
    ev_head app_head = {.len = sizeof approved, .kind = EDITORIAL_POST_APPROVED, .seq = 5u};
    ev_head plan_head = {.len = sizeof plan, .kind = EDITORIAL_POST_SCHEDULED, .seq = 10u};
    ev_head date_head = {.len = sizeof date, .kind = EDITORIAL_RULE_QUIET_DATE_SET, .seq = 500u};
    schedule_init(posting_view_bench_schedule());
    posting_view_bench_id(approved.post_id, 0x10u, 1u);
    posting_view_bench_id(plan.post_id, 0x10u, 1u);
    (void)schedule_fold(posting_view_bench_schedule(), &app_head, &approved);
    (void)schedule_fold(posting_view_bench_schedule(), &plan_head, &plan);
    (void)rules_fold(posting_view_bench_rules(), &date_head, &date);
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
}

static void lstep_seed_held_pair(ctest_t *test) {
    CHECK_EQ_U64(test, rules_apply_week_batch(posting_view_bench_rules(), 1u, 1u), RULES_OK);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_APPROVED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_bench_posts()->entries[1].event_start_utc = POSTING_VIEW_WAIT_KIT_NOW + POSTING_VIEW_WAIT_KIT_DAY;
    memcpy(posting_view_bench_posts()->entries[1].event_id,
           posting_view_bench_posts()->entries[0].event_id, EDITORIAL_ID_BYTES);
}

static void lstep_check_seeded(ctest_t *test, uint8_t want_group) {
    posting_view_facts facts = lstep_facts(POSTING_VIEW_WAIT_KIT_NOW);
    posting_view_note_waiting(&facts);
    CHECK_EQ_U64(test, facts.order->post_waits[0], want_group);
    lstep_check_rendered(test, POSTING_VIEW_WAIT_KIT_NOW, POSTING_TOOL_WAITING);
}

static void t_list_step_groups_first(ctest_t *test) {
    memset(lstep_counts, 0, sizeof lstep_counts);
    CHECK(test, posting_view_wait_kit_open(&lstep_bench));
    posting_view_wait_kit_text_row(1u, POSTING_VIEW_GROUP_PICTURES);
    lstep_check_seeded(test, POSTING_VIEW_GROUP_PICTURES);
    CHECK(test, posting_view_wait_kit_open(&lstep_bench));
    posting_view_wait_kit_text_row(1u, POSTING_VIEW_GROUP_DRAFTS);
    lstep_check_seeded(test, POSTING_VIEW_GROUP_DRAFTS);
    CHECK(test, posting_view_wait_kit_open(&lstep_bench));
    posting_view_wait_kit_text_row(1u, POSTING_VIEW_GROUP_STALE);
    lstep_check_seeded(test, POSTING_VIEW_GROUP_STALE);
    CHECK(test, posting_view_wait_kit_open(&lstep_bench));
    lstep_seed_held_pair(test);
    lstep_check_seeded(test, POSTING_VIEW_GROUP_HELD);
    CHECK(test, posting_view_wait_kit_open(&lstep_bench));
    posting_view_wait_kit_state_row(1u, POSTING_VIEW_GROUP_MISSED);
    lstep_check_seeded(test, POSTING_VIEW_GROUP_MISSED);
    CHECK(test, posting_view_wait_kit_open(&lstep_bench));
    posting_view_wait_kit_state_row(1u, POSTING_VIEW_GROUP_LOST);
    lstep_check_seeded(test, POSTING_VIEW_GROUP_LOST);
}

static void lstep_seed_not_sent(bool with_refused) {
    publications_book *pubs = posting_view_bench_pubs();
    publications_record *rec;
    uint32_t slot;
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(1u, 1u, EDITORIAL_PUB_FAILED_STATE, 0u);
    slot = pubs->count - 1u;
    rec = &pubs->records[slot];
    rec->actor = with_refused ? EDITORIAL_PUB_ACTOR_SYSTEM : EDITORIAL_PUB_ACTOR_PERSON;
    (void)publications_key(rec->post_id, rec->revision, rec->channel, rec->pub_id);
    (void)posting_pub_index_insert(pubs->index, rec->pub_id, slot);
    if (!with_refused) return;
    posting_view_bench_posts()->entries[0].due_utc = POSTING_VIEW_WAIT_KIT_NOW + 600;
    rec->due_utc = POSTING_VIEW_WAIT_KIT_NOW + 300;
    posting_view_wait_kit_alert(1u, POSTING_ALERT_PUB_ATTENTION, 1u, POSTING_ALERT_REASON_CHANGE_REFUSED);
    memcpy(posting_view_bench_alerts()->records[1].subject, rec->pub_id, EDITORIAL_ID_BYTES);
}

static void t_list_step_groups_more(ctest_t *test) {
    memset(lstep_counts, 0, sizeof lstep_counts);
    CHECK(test, posting_view_wait_kit_open(&lstep_bench));
    posting_view_wait_kit_state_row(1u, POSTING_VIEW_GROUP_NO_TIME);
    lstep_check_seeded(test, POSTING_VIEW_GROUP_NO_TIME);
    CHECK(test, posting_view_wait_kit_open(&lstep_bench));
    posting_view_wait_kit_text_row(1u, POSTING_VIEW_GROUP_BEGUN);
    lstep_check_seeded(test, POSTING_VIEW_GROUP_BEGUN);
    CHECK(test, posting_view_wait_kit_open(&lstep_bench));
    posting_view_wait_kit_text_row(1u, POSTING_VIEW_GROUP_KEPT);
    lstep_check_seeded(test, POSTING_VIEW_GROUP_KEPT);
    CHECK(test, posting_view_wait_kit_open(&lstep_bench));
    posting_view_wait_kit_seed_nowhere(1u, false);
    lstep_check_seeded(test, POSTING_VIEW_GROUP_NOWHERE);
    CHECK(test, posting_view_wait_kit_open(&lstep_bench));
    posting_view_wait_kit_seed_held_back(1u);
    lstep_check_seeded(test, POSTING_VIEW_GROUP_HELD_BACK);
    CHECK(test, posting_view_wait_kit_open(&lstep_bench));
    lstep_seed_quiet_post();
    lstep_check_seeded(test, POSTING_VIEW_GROUP_QUIET);
    CHECK(test, posting_view_wait_kit_open(&lstep_bench));
    lstep_seed_not_sent(false);
    lstep_check_seeded(test, POSTING_VIEW_GROUP_NOT_SENT);
    CHECK(test, posting_view_wait_kit_open(&lstep_bench));
    lstep_seed_not_sent(true);
    lstep_check_seeded(test, POSTING_VIEW_GROUP_NOT_SENT);
}

CTEST_SUITE("posting_view_list_step",
            {"list_step_generator_0", t_list_step_generator_0},
            {"list_step_generator_1", t_list_step_generator_1},
            {"list_step_generator_2", t_list_step_generator_2},
            {"list_step_generator_3", t_list_step_generator_3},
            {"list_step_generator_4", t_list_step_generator_4},
            {"list_step_generator_5", t_list_step_generator_5},
            {"list_step_generator_6", t_list_step_generator_6},
            {"list_step_generator_7", t_list_step_generator_7},
            {"list_step_generator_8", t_list_step_generator_8},
            {"list_step_generator_9", t_list_step_generator_9},
            {"list_step_generator_10", t_list_step_generator_10},
            {"list_step_generator_11", t_list_step_generator_11},
            {"list_step_generator_12", t_list_step_generator_12},
            {"list_step_generator_13", t_list_step_generator_13},
            {"list_step_groups_first", t_list_step_groups_first},
            {"list_step_groups_more", t_list_step_groups_more})
