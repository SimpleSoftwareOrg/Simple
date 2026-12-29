#include <stdio.h>
#include <string.h>

#include "systems/posting/editorial/posting_sheets/tests/posting_sheets_kit.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { YES_SHEETS_NOW = 1800000000, YES_SHEETS_PERSON = 44 };

static const int64_t YES_SHEETS_MOMENT = 1800000000123456LL;

typedef struct yes_sheets_case {
    int64_t yes_us;
    const char *person;
    const char *moment;
    const char *why;
    const char *yes;
    uint32_t yes_person;
    uint8_t state;
    uint8_t reason;
    uint8_t approve_again;
    uint8_t reserved;
} yes_sheets_case;

static posting_view_bench yes_sheets_bench;
static posting_sheets_kit_pair yes_sheets_pair;
static posting_view_scratch yes_sheets_scratch;
static text_look_out yes_sheets_look;
static const posting_sheets_viewer *yes_sheets_custom_viewer;

static posting_view_facts yes_sheets_facts(void) {
    return (posting_view_facts){.posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
                                .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
                                .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
                                .week_batch = posting_view_bench_week_batch(), .schedule = posting_view_bench_schedule(),
                                .messages = posting_view_bench_state(), .now_utc = YES_SHEETS_NOW};
}

static void yes_sheets_fill_custom(rows *builder, const void *subject) {
    posting_sheets_fill_post(builder, subject, yes_sheets_custom_viewer, &yes_sheets_look);
}

static void yes_sheets_visit_custom(const posting_page_show_source *source, const void *user) {
    posting_sheets_kit_pair *const *pair = user;
    posting_sheets_kit_write(*pair, source, yes_sheets_fill_custom, yes_sheets_fill_custom);
}

static bool yes_sheets_post_viewer(posting_sheets_kit_pair *pair, uint32_t number, const posting_sheets_viewer *viewer) {
    const posting_view_facts facts = yes_sheets_facts();
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posting_view_show_ask ask = {.post_id = post_id, .visit = yes_sheets_visit_custom, .user = &pair};
    memset(pair, 0, sizeof *pair);
    posting_view_bench_id(post_id, 0x10u, number);
    yes_sheets_custom_viewer = viewer;
    return posting_view_visit_show(&facts, &yes_sheets_scratch, &ask);
}

static void yes_sheets_check_cell(ctest_t *test, const char *name, const char *wanted) {
    static char seen[160];
    const core_str_t cell = posting_sheets_kit_cell(&yes_sheets_pair, POSTING_SHEETS_SHAPE_APPROVAL, 0u, name);
    if (cell.ptr == NULL) {
        CHECK_EQ_STR(test, NULL, wanted);
        return;
    }
    seen[0] = '\0';
    (void)snprintf(seen, sizeof seen, "%.*s", (int)cell.len, cell.ptr);
    CHECK_EQ_STR(test, seen, wanted);
}

static void yes_sheets_seed(ctest_t *test, const yes_sheets_case *item) {
    const bool is_active = item->state == EDITORIAL_POST_APPROVED_STATE || item->state == EDITORIAL_POST_SCHEDULED_STATE;
    posts_entry *entry;
    posting_content_post *held;
    CHECK(test, posting_view_show_kit_open(&yes_sheets_bench));
    posting_view_show_kit_seed(is_active ? SHOW_KIT_APPROVED_PLANNED : SHOW_KIT_DRAFT_READY);
    entry = &posting_view_bench_posts()->entries[0];
    entry->state = item->state;
    entry->reason = item->reason;
    entry->yes_person = item->yes_person;
    entry->yes_us = item->yes_us;
    if (item->approve_again == 0u) return;
    held = &posting_view_bench_content()->posts[0];
    held->state = EDITORIAL_POST_STALE_STATE;
    held->lost_why = POSTING_APPROVAL_SETUP_CHANGED;
}

static void yes_sheets_check_case(ctest_t *test, const yes_sheets_case *item) {
    yes_sheets_seed(test, item);
    CHECK(test, posting_sheets_kit_post(&yes_sheets_pair, POSTING_VIEW_SHOW_KIT_POST));
    CHECK_EQ_U64(test, posting_sheets_kit_count(&yes_sheets_pair, &posting_sheets_post_table, POSTING_SHEETS_SHAPE_APPROVAL), 1u);
    yes_sheets_check_cell(test, "id", "approval");
    yes_sheets_check_cell(test, "yes", item->yes);
    yes_sheets_check_cell(test, "person", item->person);
    yes_sheets_check_cell(test, "at", item->moment);
    yes_sheets_check_cell(test, "why", item->why);
}

static void yes_sheets_test_every_state(ctest_t *test) {
    static const yes_sheets_case cases[] = {
        {.yes_us = YES_SHEETS_MOMENT, .yes_person = 0u, .state = EDITORIAL_POST_DRAFT, .yes = "none"},
        {.yes_us = YES_SHEETS_MOMENT, .yes_person = YES_SHEETS_PERSON, .state = EDITORIAL_POST_DRAFT, .yes = "none"},
        {.yes_us = YES_SHEETS_MOMENT, .person = "44", .moment = "1800000000123456", .why = "the event changed after it",
         .yes = "ended", .yes_person = YES_SHEETS_PERSON, .state = EDITORIAL_POST_STALE_STATE, .reason = EDITORIAL_STALE_EVENT_CHANGED},
        {.yes_us = YES_SHEETS_MOMENT, .person = "44", .moment = "1800000000123456", .why = "the post was rejected after it",
         .yes = "ended", .yes_person = YES_SHEETS_PERSON, .state = EDITORIAL_POST_REJECTED_STATE},
        {.yes_us = YES_SHEETS_MOMENT, .person = "44", .moment = "1800000000123456", .why = "the post was taken back after it",
         .yes = "ended", .yes_person = YES_SHEETS_PERSON, .state = EDITORIAL_POST_WITHDRAWN_STATE},
        {.yes_us = YES_SHEETS_MOMENT, .person = "44", .moment = "1800000000123456", .yes = "counts",
         .yes_person = YES_SHEETS_PERSON, .state = EDITORIAL_POST_APPROVED_STATE},
        {.yes_us = YES_SHEETS_MOMENT, .person = "44", .moment = "1800000000123456", .yes = "counts",
         .yes_person = YES_SHEETS_PERSON, .state = EDITORIAL_POST_SCHEDULED_STATE},
        {.yes_us = YES_SHEETS_MOMENT, .person = "44", .moment = "1800000000123456",
         .why = "a setting of the post or its week changed after it", .yes = "ended", .yes_person = YES_SHEETS_PERSON,
         .state = EDITORIAL_POST_SCHEDULED_STATE, .approve_again = 1u}
    };
    uint32_t index;
    for (index = 0u; index < sizeof cases / sizeof cases[0]; index++) yes_sheets_check_case(test, &cases[index]);
}

static void yes_sheets_test_no_entry_no_row(ctest_t *test) {
    static posts_state empty_posts;
    posting_sheets_viewer viewer = posting_sheets_kit_viewer;
    CHECK(test, posting_view_show_kit_open(&yes_sheets_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    viewer.posts = NULL;
    CHECK(test, yes_sheets_post_viewer(&yes_sheets_pair, POSTING_VIEW_SHOW_KIT_POST, &viewer));
    CHECK_EQ_U64(test, posting_sheets_kit_count(&yes_sheets_pair, &posting_sheets_post_table, POSTING_SHEETS_SHAPE_APPROVAL), 0u);
    viewer = posting_sheets_kit_viewer;
    viewer.posts = &empty_posts;
    CHECK(test, yes_sheets_post_viewer(&yes_sheets_pair, POSTING_VIEW_SHOW_KIT_POST, &viewer));
    CHECK_EQ_U64(test, posting_sheets_kit_count(&yes_sheets_pair, &posting_sheets_post_table, POSTING_SHEETS_SHAPE_APPROVAL), 0u);
}

static void yes_sheets_test_who_only_looks_gets_no_person(ctest_t *test) {
    static const yes_sheets_case approved = {.yes_us = YES_SHEETS_MOMENT, .yes_person = YES_SHEETS_PERSON, .state = EDITORIAL_POST_APPROVED_STATE};
    posting_sheets_viewer viewer = posting_sheets_kit_viewer;
    yes_sheets_seed(test, &approved);
    viewer.posts = posting_view_bench_posts();
    viewer.goes.content = posting_view_bench_content();
    CHECK(test, yes_sheets_post_viewer(&yes_sheets_pair, POSTING_VIEW_SHOW_KIT_POST, &viewer));
    yes_sheets_check_cell(test, "person", "44");
    viewer.only_looks = true;
    CHECK(test, yes_sheets_post_viewer(&yes_sheets_pair, POSTING_VIEW_SHOW_KIT_POST, &viewer));
    yes_sheets_check_cell(test, "yes", "counts");
    yes_sheets_check_cell(test, "person", NULL);
    yes_sheets_check_cell(test, "at", "1800000000123456");
}

CTEST_SUITE("posting_sheets_yes",
            {"every_state", yes_sheets_test_every_state},
            {"who_only_looks_gets_no_person", yes_sheets_test_who_only_looks_gets_no_person},
            {"no_entry_no_row", yes_sheets_test_no_entry_no_row})
