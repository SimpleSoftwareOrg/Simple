#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench.h"

enum { ASK_FORM_CUT_BG = 4, ASK_FORM_REASON_CUT = 5, ASK_FORM_PERSON = 5 };

static posting_ask_bench ask_form_bench;
static char ask_form_args[256];

static void ask_form_open(ctest_t *test, uint8_t hash[32]) {
    const editorial_rule_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 7200};
    posting_ask_bench_post_spec spec = {.num = 1u, .channel = 1u, .start_utc = POSTING_ASK_BENCH_START_UTC + 100,
                                        .text = "Two languages"};
    posting_content_state *content = posting_ask_bench_content();
    CHECK(test, posting_ask_bench_open(&ask_form_bench));
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&ask_form_bench, ASK_FORM_PERSON, 2), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_set_approver(&ask_form_bench, ASK_FORM_PERSON, 1), EVTEST_OK);
    (void)posting_ask_bench_seed_post(&spec, hash);
    memcpy(&content->zone, &zone, sizeof content->zone);
    content->has_zone = 1u;
    content->places.routes[0] = (posting_route_row){.route_id = 1u, .channel = 1u, .brand = 1u, .kind_mask = 1u, .enabled = 1u,
                                                    .used = 1u, .lang = {'e', 'n'}};
    CHECK(test, posting_ask_bench_approval_hash(0u, hash));
}

static void ask_form_seed_cut_event(ctest_t *test) {
    static const char bulgarian[] = "Дълъг текст";
    drafting_event *event = &posting_ask_bench_drafting()->events[0];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    posting_ask_bench_id(event_id, 0x20u, 1u);
    CHECK(test, posting_ask_bench_seed_event_cut(event_id, ASK_FORM_CUT_BG));
    event->has_core = 1u;
    event->core.start_utc = POSTING_ASK_BENCH_START_UTC + 100;
    event->core.brand = 1u;
    event->core.status = 1u;
    event->description_bg_bytes = sizeof bulgarian - 1u;
    memcpy(event->description_bg, bulgarian, sizeof bulgarian - 1u);
}

static void ask_form_set(uint8_t parts, const char lang_two[2]) {
    posting_route_form *form = &posting_ask_bench_content()->places.forms[0];
    *form = (posting_route_form){.route_id = 1u, .channel = 1u, .enabled = 1u, .parts = parts};
    memcpy(form->lang_two, lang_two, sizeof form->lang_two);
}

static uint8_t ask_form_approve(ctest_t *test, const uint8_t hash[32]) {
    posting_ask_bench_call call = {.tool = 3u, .caller = 1u, .person = ASK_FORM_PERSON, .args = ask_form_args};
    editorial_posting_answered answer = {0};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    char post_hex[33];
    char hash_hex[65];
    posting_ask_bench_id(post_id, 0x10u, 1u);
    posting_ask_bench_hex(post_id, sizeof post_id, post_hex);
    posting_ask_bench_hex(hash, 32u, hash_hex);
    (void)snprintf(ask_form_args, sizeof ask_form_args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}", post_hex, hash_hex);
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_form_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_form_bench, &answer));
    return answer.reason;
}

static void t_a_cut_field_of_the_second_language_blocks_the_approval(ctest_t *test) {
    uint8_t hash[32];
    ask_form_open(test, hash);
    ask_form_seed_cut_event(test);
    CHECK_EQ_U64(test, ask_form_approve(test, hash), 0u);
    ask_form_set(EDITORIAL_FORM_PART_FULL, "bg");
    CHECK_EQ_U64(test, ask_form_approve(test, hash), ASK_FORM_REASON_CUT);
    ask_form_set(EDITORIAL_FORM_PART_FULL, "\0");
    CHECK_EQ_U64(test, ask_form_approve(test, hash), 0u);
}

static void t_a_cut_field_that_the_form_leaves_out_blocks_nothing(ctest_t *test) {
    uint8_t hash[32];
    ask_form_open(test, hash);
    ask_form_seed_cut_event(test);
    ask_form_set(EDITORIAL_FORM_PART_DATE, "bg");
    CHECK_EQ_U64(test, ask_form_approve(test, hash), 0u);
}

static void t_the_fields_noted_with_the_draft_decide(ctest_t *test) {
    uint8_t hash[32];
    posts_entry *entry = &posting_ask_bench_posts()->entries[0];
    ask_form_open(test, hash);
    ask_form_seed_cut_event(test);
    entry->has_used_fields = 1u;
    entry->used_fields = ASK_FORM_CUT_BG;
    CHECK_EQ_U64(test, ask_form_approve(test, hash), ASK_FORM_REASON_CUT);
    ask_form_set(EDITORIAL_FORM_PART_FULL, "bg");
    entry->used_fields = 0u;
    CHECK_EQ_U64(test, ask_form_approve(test, hash), 0u);
}

CTEST_SUITE("posting_ask_form",
            {"a_cut_field_of_the_second_language_blocks_the_approval",
             t_a_cut_field_of_the_second_language_blocks_the_approval},
            {"a_cut_field_that_the_form_leaves_out_blocks_nothing", t_a_cut_field_that_the_form_leaves_out_blocks_nothing},
            {"the_fields_noted_with_the_draft_decide", t_the_fields_noted_with_the_draft_decide})
