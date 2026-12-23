#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

static posting_view_bench kept_bench;
static char kept_long_text[8193];

static void kept_open(ctest_t *test, const char *text) {
    posting_view_bench_post_spec spec = {.num = 1, .channel = 2, .state = EDITORIAL_POST_STALE_STATE, .text = text,
                                         .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    posts_entry *entry;
    drafting_event *event;
    CHECK(test, posting_view_bench_open(&kept_bench));
    posting_view_bench_seed_post(&spec);
    entry = &posting_view_bench_posts()->entries[0];
    entry->origin = EDITORIAL_ORIGIN_PERSON;
    entry->reason = EDITORIAL_STALE_RULE_CHANGED;
    memcpy(entry->lang, "en", sizeof entry->lang);
    posting_view_bench_seed_cut(entry->event_id, 0);
    event = &posting_view_bench_drafting()->events[0];
    event->has_core = 1u;
    event->core.status = DRAFTING_STATUS_PUBLISHED;
    event->core.start_utc = 1800093600;
    memcpy(event->name, "Harbour Night", 13u);
    event->name_len = 13u;
}

static const char *kept_show(ctest_t *test) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = POSTING_TOOL_SHOW, .outcome = POSTING_OUTCOME_OK, .has_blob = 1};
    posting_view_bench_id(ans.post_id, 0x10u, 1u);
    CHECK_EQ_I64(test, posting_view_bench_render(&kept_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, kept_bench.is_error, 0);
    return kept_bench.rendered;
}

static void t_kept_shows_the_new_text_before_the_edited_one(ctest_t *test) {
    const char *shown;
    const char *fresh;
    kept_open(test, "Words of a person");
    shown = kept_show(test);
    fresh = strstr(shown, "\n| Harbour Night");
    CHECK(test, strstr(shown, "kept: a person edited this text. Since then the form of the channel") != NULL);
    CHECK(test, fresh != NULL && fresh < strstr(shown, "\ntext:\nWords of a person"));
}

static void t_kept_is_silent_for_other_posts(ctest_t *test) {
    kept_open(test, "Words");
    posting_view_bench_posts()->entries[0].origin = EDITORIAL_ORIGIN_SYSTEM;
    CHECK(test, strstr(kept_show(test), "kept: ") == NULL);
    kept_open(test, "Words");
    posting_view_bench_posts()->entries[0].state = EDITORIAL_POST_DRAFT;
    CHECK(test, strstr(kept_show(test), "kept: ") == NULL);
    kept_open(test, "Words");
    posting_view_bench_posts()->entries[0].reason = EDITORIAL_STALE_CHANNEL_DISABLED;
    CHECK(test, strstr(kept_show(test), "kept: ") == NULL);
    kept_open(test, "Words");
    posting_view_bench_drafting()->events[0].used = 0;
    CHECK(test, strstr(kept_show(test), "kept: ") == NULL);
}

static void t_kept_never_cuts_the_edited_text(ctest_t *test) {
    const char *shown;
    const char *text;
    drafting_event *event;
    memset(kept_long_text, 't', sizeof kept_long_text - 1u);
    kept_open(test, kept_long_text);
    event = &posting_view_bench_drafting()->events[0];
    memset(event->description_en, '\n', sizeof event->description_en);
    memset(event->description_en, 'a', 1u);
    event->description_en[sizeof event->description_en - 1u] = 'b';
    event->description_en_bytes = sizeof event->description_en;
    shown = kept_show(test);
    text = strstr(shown, "\ntext:\n");
    CHECK(test, text != NULL && strcmp(text + 7, kept_long_text) == 0);
}

static void t_kept_says_why_there_is_no_new_text(ctest_t *test) {
    kept_open(test, "Words");
    posting_view_bench_content()->places.routes[0] = (posting_route_row){.route_id = 1u, .channel = 2u, .brand = 1u,
                                                                         .kind_mask = 1u, .enabled = 1u, .used = 1u,
                                                                         .lang = {'e', 'n'}};
    posting_view_bench_content()->places.forms[0] = (posting_route_form){.route_id = 1u, .channel = 2u, .enabled = 1u,
                                                                         .parts = EDITORIAL_FORM_PART_DATE};
    posting_view_bench_drafting()->events[0].core.brand = 1u;
    CHECK(test, strstr(kept_show(test), "\nnew_text: none, the venue's time zone is not set\n") != NULL);
}

static void t_waiting_all_counts_the_later_drafts(ctest_t *test) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = POSTING_TOOL_WAITING_ALL, .outcome = POSTING_OUTCOME_OK};
    drafting_state *drafting;
    kept_open(test, "Words");
    drafting = posting_view_bench_drafting();
    drafting->events[0].core.brand = 1u;
    drafting->channels[2] = (drafting_channel){.channel = 3u, .mode = 1u, .enabled = 1u, .used = 1u};
    drafting->routes[0] = (drafting_route){.route_id = 1u, .channel = 3u, .brand = 1u, .kind_mask = 1u, .enabled = 1u,
                                           .used = 1u, .lang = {'e', 'n'}};
    drafting->has_now = 1u;
    drafting->last_now_utc = drafting->events[0].core.start_utc - (int64_t)40 * DRAFTING_SECONDS_PER_DAY;
    CHECK_EQ_I64(test, posting_view_bench_render(&kept_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(kept_bench.rendered, "\ndrafts_later count=1 action=none") != NULL);
    drafting->last_now_utc = drafting->events[0].core.start_utc - DRAFTING_SECONDS_PER_DAY;
    CHECK_EQ_I64(test, posting_view_bench_render(&kept_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(kept_bench.rendered, "drafts_later") == NULL);
}

CTEST_SUITE("posting_view_kept",
            {"shows_the_new_text_before_the_edited_one", t_kept_shows_the_new_text_before_the_edited_one},
            {"is_silent_for_other_posts", t_kept_is_silent_for_other_posts},
            {"never_cuts_the_edited_text", t_kept_never_cuts_the_edited_text},
            {"says_why_there_is_no_new_text", t_kept_says_why_there_is_no_new_text},
            {"waiting_all_counts_the_later_drafts", t_waiting_all_counts_the_later_drafts})
