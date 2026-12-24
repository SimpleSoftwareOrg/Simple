#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_route/posting_route.h"

enum { APPLIED_CHANNEL = 4, APPLIED_WHEN_US = 1800000000 };

typedef struct applied_fact {
    const char *what;
    void (*set)(uint8_t second);
    uint8_t marks;
    uint8_t route_lost;
    uint8_t reserved[6];
} applied_fact;

static posting_route_table applied_table;
static posting_route_subject applied_post;

static void applied_ids(posting_route_ids *ids, const char *value) {
    posting_route_ids_input input = {.bytes = (const unsigned char *)value, .count = 1, .kinds = {1}};
    size_t len = strlen(value);
    memcpy(&input.len, &len, sizeof input.len);
    memcpy(&input.lens[0], &len, 1);
    (void)posting_route_read_ids(&input, ids);
}

static void applied_open(void) {
    memset(&applied_table, 0, sizeof applied_table);
    applied_table.routes[2] = (posting_route_row){.used = 1, .enabled = 1, .channel = APPLIED_CHANNEL, .brand = 2, .kind_mask = 1, .lang = "en"};
    applied_table.routes[5] = (posting_route_row){.used = 1, .enabled = 1, .channel = APPLIED_CHANNEL, .brand = 6, .kind_mask = 3, .lang = "en",
                                                  .flags = POSTING_ROUTE_EXTRA_BRANDS};
    applied_ids(&applied_table.channel_route_ids[APPLIED_CHANNEL - 1], "main");
    applied_ids(&applied_table.route_slot_ids[2], "second");
    applied_ids(&applied_table.route_slot_ids[5], "sixth");
    applied_post = (posting_route_subject){.channel = APPLIED_CHANNEL, .brand = 2, .is_named = 1, .lang = "en", .needs_route = 1};
}

static void set_channel_place(uint8_t second) {
    memset(&applied_table.route_slot_ids[2], 0, sizeof applied_table.route_slot_ids[2]);
    applied_ids(&applied_table.channel_route_ids[APPLIED_CHANNEL - 1], second != 0 ? "other" : "main");
}

static void set_route_place(uint8_t second) {
    applied_ids(&applied_table.route_slot_ids[2], second != 0 ? "other" : "second");
}

static void set_route_kind_of_id(uint8_t second) {
    applied_table.route_slot_ids[2].items[0].kind = second != 0 ? 2 : 1;
}

static void set_route_enabled(uint8_t second) {
    applied_table.routes[2].enabled = second != 0 ? 0 : 1;
}

static void set_route_brand(uint8_t second) {
    applied_table.routes[2].brand = second != 0 ? 3 : 2;
}

static void set_route_kinds(uint8_t second) {
    applied_table.routes[2].kind_mask = second != 0 ? 2 : 1;
}

static void set_route_lang(uint8_t second) {
    memcpy(applied_table.routes[2].lang, second != 0 ? "bg" : "en", 2);
}

static void set_route_name(uint8_t second) {
    applied_post.is_named = 0;
    applied_table.routes[2].flags = second != 0 ? POSTING_ROUTE_NEEDS_NAME : 0;
}

static void set_earlier_route(uint8_t second) {
    applied_table.routes[0] = applied_table.routes[2];
    applied_table.routes[0].enabled = second;
    applied_ids(&applied_table.route_slot_ids[0], "first");
}

static void set_event_brand(uint8_t second) {
    applied_post.brand = second != 0 ? 6 : 2;
}

static void set_event_extra_brand(uint8_t second) {
    applied_table.routes[2].enabled = 0;
    applied_post.extra_brands = second != 0 ? 0 : 32;
}

static void set_event_kind(uint8_t second) {
    applied_post.brand = 6;
    applied_post.kind = second != 0 ? 2 : 1;
}

static void set_channel_story(uint8_t second) {
    applied_table.channel_story[APPLIED_CHANNEL - 1] = second != 0 ? 2 : 1;
}

static void set_route_story(uint8_t second) {
    applied_table.route_story[2] = second != 0 ? 2 : 1;
}

static void set_account(uint8_t second) {
    (void)posting_route_take_account(&applied_table, APPLIED_CHANNEL, second != 0 ? POSTING_ROUTE_ACCOUNT_TEST : POSTING_ROUTE_ACCOUNT_LIVE);
}

static const applied_fact APPLIED_FACTS[] = {
    {.what = "the channel's account", .set = set_account, .marks = POSTING_ROUTE_PLACE_CHANGED},
    {.what = "the channel's own place", .set = set_channel_place, .marks = POSTING_ROUTE_PLACE_CHANGED},
    {.what = "the rule's place", .set = set_route_place, .marks = POSTING_ROUTE_PLACE_CHANGED},
    {.what = "the kind of the rule's place", .set = set_route_kind_of_id, .marks = POSTING_ROUTE_PLACE_CHANGED},
    {.what = "rule on or off", .set = set_route_enabled, .marks = POSTING_ROUTE_PLACE_CHANGED, .route_lost = 1},
    {.what = "the rule's brand", .set = set_route_brand, .marks = POSTING_ROUTE_PLACE_CHANGED, .route_lost = 1},
    {.what = "the rule's kinds", .set = set_route_kinds, .marks = POSTING_ROUTE_PLACE_CHANGED, .route_lost = 1},
    {.what = "the rule's language", .set = set_route_lang, .marks = POSTING_ROUTE_PLACE_CHANGED, .route_lost = 1},
    {.what = "the rule asks for a name", .set = set_route_name, .marks = POSTING_ROUTE_PLACE_CHANGED, .route_lost = 1},
    {.what = "an earlier rule with a place", .set = set_earlier_route, .marks = POSTING_ROUTE_PLACE_CHANGED},
    {.what = "the event's brand", .set = set_event_brand, .marks = POSTING_ROUTE_PLACE_CHANGED},
    {.what = "the event's extra brand", .set = set_event_extra_brand, .marks = POSTING_ROUTE_PLACE_CHANGED, .route_lost = 1},
    {.what = "the event's kind", .set = set_event_kind, .marks = POSTING_ROUTE_PLACE_CHANGED, .route_lost = 1},
    {.what = "story or feed post of the channel", .set = set_channel_story, .marks = POSTING_ROUTE_FORM_CHANGED},
    {.what = "story or feed post of the rule", .set = set_route_story, .marks = POSTING_ROUTE_FORM_CHANGED}
};

static uint8_t applied_note(posting_route_setup *setup, posting_route_applied *now) {
    if (!posting_route_apply(&applied_table, &applied_post, now)) return 255;
    posting_route_note(setup, now, APPLIED_WHEN_US);
    return setup->marks;
}

static void t_every_fact_marks_once_and_the_same_value_never(ctest_t *test) {
    for (size_t index = 0; index < sizeof APPLIED_FACTS / sizeof APPLIED_FACTS[0]; index++) {
        const applied_fact *fact = &APPLIED_FACTS[index];
        posting_route_setup setup = {0};
        posting_route_applied now;
        applied_open();
        fact->set(0);
        CHECK(test, posting_route_apply(&applied_table, &applied_post, &setup.route));
        CHECK_EQ_U64(test, setup.route.has_route, 1);
        fact->set(0);
        CHECK_EQ_U64(test, applied_note(&setup, &now), 0);
        fact->set(1);
        CHECK_EQ_STR(test, applied_note(&setup, &now) == fact->marks ? fact->what : "another mark", fact->what);
        CHECK_EQ_U64(test, now.has_route, fact->route_lost != 0 ? 0u : 1u);
        fact->set(0);
        CHECK_EQ_U64(test, applied_note(&setup, &now), fact->marks);
    }
}

static void t_what_does_not_concern_the_post_marks_nothing(ctest_t *test) {
    posting_route_setup setup = {0};
    posting_route_applied now;
    applied_open();
    CHECK(test, posting_route_apply(&applied_table, &applied_post, &setup.route));
    applied_ids(&applied_table.route_slot_ids[5], "other");
    applied_ids(&applied_table.channel_route_ids[APPLIED_CHANNEL - 1], "other");
    applied_ids(&applied_table.channel_route_ids[7], "other");
    applied_table.route_slot_ids[2].count = 2;
    applied_table.route_slot_ids[2].items[1] = (posting_route_id){.kind = 8, .len = 4, .value = "base"};
    applied_table.routes[2].lead_s = 60;
    applied_table.routes[5].enabled = 0;
    CHECK_EQ_U64(test, applied_note(&setup, &now), 0);
}

static bool applied_is(const posting_route_applied *expected) {
    posting_route_applied now;
    return posting_route_apply(&applied_table, &applied_post, &now) && memcmp(&now, expected, sizeof now) == 0;
}

static void t_only_the_test_account_changes_the_place(ctest_t *test) {
    posting_route_applied before;
    applied_open();
    CHECK_EQ_U64(test, posting_route_account_of(&applied_table, APPLIED_CHANNEL), POSTING_ROUTE_ACCOUNT_LIVE);
    CHECK(test, posting_route_apply(&applied_table, &applied_post, &before));
    CHECK(test, posting_route_take_account(&applied_table, APPLIED_CHANNEL, POSTING_ROUTE_ACCOUNT_LIVE));
    CHECK(test, applied_is(&before));
    CHECK(test, posting_route_take_account(&applied_table, APPLIED_CHANNEL + 1, POSTING_ROUTE_ACCOUNT_TEST));
    CHECK(test, applied_is(&before));
    CHECK_EQ_U64(test, posting_route_account_of(&applied_table, APPLIED_CHANNEL + 1), POSTING_ROUTE_ACCOUNT_TEST);
}

static void t_the_test_bot_is_known_before_there_is_a_route(ctest_t *test) {
    posting_route_applied now;
    applied_open();
    memset(applied_table.routes, 0, sizeof applied_table.routes);
    applied_post.needs_route = 1;
    CHECK(test, posting_route_take_account(&applied_table, APPLIED_CHANNEL, POSTING_ROUTE_ACCOUNT_TEST));
    CHECK(test, posting_route_apply(&applied_table, &applied_post, &now));
    CHECK_EQ_U64(test, now.has_route, 0);
    CHECK_EQ_U64(test, now.has_place, 0);
    CHECK_EQ_U64(test, now.is_test, 1);
}

static void t_an_account_out_of_range_is_not_taken(ctest_t *test) {
    applied_open();
    CHECK(test, !posting_route_take_account(&applied_table, APPLIED_CHANNEL, 0));
    CHECK(test, !posting_route_take_account(&applied_table, APPLIED_CHANNEL, 3));
    CHECK(test, !posting_route_take_account(&applied_table, 0, POSTING_ROUTE_ACCOUNT_TEST));
    CHECK(test, !posting_route_take_account(&applied_table, POSTING_ROUTE_CHANNELS + 1, POSTING_ROUTE_ACCOUNT_TEST));
    CHECK_EQ_U64(test, posting_route_account_of(&applied_table, 0), 0);
    CHECK_EQ_U64(test, posting_route_account_of(&applied_table, POSTING_ROUTE_CHANNELS + 1), 0);
}

static void t_the_first_change_of_a_place_gives_the_date(ctest_t *test) {
    posting_route_setup setup = {0};
    posting_route_applied now;
    applied_open();
    CHECK(test, posting_route_apply(&applied_table, &applied_post, &setup.route));
    set_route_place(1);
    CHECK(test, posting_route_apply(&applied_table, &applied_post, &now));
    posting_route_note(&setup, &now, 5000000);
    posting_route_note(&setup, &now, 9000000);
    CHECK_EQ_I64(test, setup.place_changed_us, 5000000);
}

static void t_a_post_says_where_it_goes(ctest_t *test) {
    posting_route_applied now;
    applied_open();
    CHECK(test, posting_route_apply(&applied_table, &applied_post, &now));
    CHECK_EQ_U64(test, now.has_own, 1);
    CHECK_EQ_U64(test, now.brand_has_place, 1);
    CHECK_EQ_U64(test, now.other_brands, 0);
    applied_post = (posting_route_subject){.channel = APPLIED_CHANNEL, .brand = 4, .is_named = 1, .lang = "en"};
    CHECK(test, posting_route_apply(&applied_table, &applied_post, &now));
    CHECK_EQ_U64(test, now.has_route, 0);
    CHECK_EQ_U64(test, now.has_own, 0);
    CHECK_EQ_U64(test, now.has_place, 1);
    CHECK_EQ_U64(test, now.other_brands, 34);
    applied_table.routes[7] = (posting_route_row){.used = 1, .enabled = 1, .channel = APPLIED_CHANNEL, .kind_mask = 1, .lang = "bg"};
    applied_ids(&applied_table.route_slot_ids[7], "all");
    CHECK(test, posting_route_apply(&applied_table, &applied_post, &now));
    CHECK_EQ_U64(test, now.other_brands, 0);
    CHECK_EQ_U64(test, now.brand_has_place, 1);
    CHECK_EQ_U64(test, now.lang_has_place, 0);
    memset(&applied_table, 0, sizeof applied_table);
    CHECK(test, posting_route_apply(&applied_table, &applied_post, &now));
    CHECK_EQ_U64(test, now.has_place, 0);
}

static void t_base_and_prefix_concern_posts_with_pictures(ctest_t *test) {
    posting_route_setup setup = {.counts = {.base = 3, .zone = 5, .prefix = 7}};
    posting_route_counts now = setup.counts;
    CHECK_EQ_U64(test, posting_route_marks(&setup, &now, POSTING_ROUTE_PICTURES_CALENDAR), 0);
    now.base = 4;
    CHECK_EQ_U64(test, posting_route_marks(&setup, &now, POSTING_ROUTE_PICTURES_CALENDAR), POSTING_ROUTE_BASE_CHANGED);
    CHECK_EQ_U64(test, posting_route_marks(&setup, &now, POSTING_ROUTE_PICTURES_OWN), POSTING_ROUTE_BASE_CHANGED);
    CHECK_EQ_U64(test, posting_route_marks(&setup, &now, POSTING_ROUTE_PICTURES_NONE), 0);
    now = (posting_route_counts){.base = 3, .zone = 5, .prefix = 8};
    CHECK_EQ_U64(test, posting_route_marks(&setup, &now, POSTING_ROUTE_PICTURES_CALENDAR), POSTING_ROUTE_PREFIX_CHANGED);
    CHECK_EQ_U64(test, posting_route_marks(&setup, &now, POSTING_ROUTE_PICTURES_OWN), 0);
    CHECK_EQ_U64(test, posting_route_marks(&setup, &now, POSTING_ROUTE_PICTURES_NONE), 0);
    now = (posting_route_counts){.base = 3, .zone = 6, .prefix = 7};
    CHECK_EQ_U64(test, posting_route_marks(&setup, &now, POSTING_ROUTE_PICTURES_NONE), POSTING_ROUTE_ZONE_CHANGED);
    setup.marks = POSTING_ROUTE_PLACE_CHANGED;
    CHECK_EQ_U64(test, posting_route_marks(&setup, &now, POSTING_ROUTE_PICTURES_NONE), 9);
}

static void t_the_same_place_is_told_by_its_ids(ctest_t *test) {
    static const posting_route_ids first = {.present = 1, .count = 2, .items = {{.kind = 3, .len = 2, .value = "10"}, {.kind = 4, .len = 2, .value = "20"}}};
    static const posting_route_ids turned = {.present = 1, .count = 3,
                                             .items = {{.kind = 4, .len = 2, .value = "20"}, {.kind = 3, .len = 2, .value = "10"},
                                                       {.kind = 8, .len = 1, .value = "x"}}};
    static posting_route_ids other;
    other = first;
    CHECK(test, posting_route_same_place(&first, &turned));
    other.items[1].value[1] = '1';
    CHECK(test, !posting_route_same_place(&first, &other));
    other.count = 1;
    CHECK(test, !posting_route_same_place(&first, &other));
    CHECK(test, !posting_route_same_place(&other, &first));
    CHECK(test, !posting_route_same_place(NULL, &first));
    CHECK(test, !posting_route_same_place(&first, NULL));
}

static void t_the_same_place_looks_at_every_kind(ctest_t *test) {
    static const posting_route_ids none = {.present = 1};
    static posting_route_ids one;
    memset(&one, 0, sizeof one);
    one.present = 1;
    one.count = 1;
    one.items[0].len = 1;
    for (uint8_t kind = 1; kind <= POSTING_ROUTE_PLACE_KINDS; kind++) {
        one.items[0].kind = kind;
        CHECK(test, !posting_route_same_place(&one, &none));
    }
    CHECK(test, posting_route_same_place(&none, &none));
}

static posting_route_applied applied_now(ctest_t *test) {
    posting_route_applied now;
    CHECK(test, posting_route_apply(&applied_table, &applied_post, &now));
    return now;
}

static posting_route_setup applied_without_place(ctest_t *test) {
    applied_open();
    memset(&applied_table.route_slot_ids[2], 0, sizeof applied_table.route_slot_ids[2]);
    memset(&applied_table.channel_route_ids[APPLIED_CHANNEL - 1], 0, sizeof applied_table.channel_route_ids[0]);
    return (posting_route_setup){.route = applied_now(test)};
}

static void t_the_first_place_is_no_change_the_next_one_is(ctest_t *test) {
    posting_route_setup setup = applied_without_place(test);
    posting_route_applied now;
    CHECK_EQ_U64(test, setup.route.has_place, 0u);
    set_channel_place(0);
    now = applied_now(test);
    posting_route_note(&setup, &now, APPLIED_WHEN_US);
    CHECK_EQ_U64(test, setup.marks, 0u);
    CHECK_EQ_U64(test, setup.route.has_place, 1u);
    set_channel_place(1);
    now = applied_now(test);
    posting_route_note(&setup, &now, APPLIED_WHEN_US);
    CHECK_EQ_U64(test, setup.marks, POSTING_ROUTE_PLACE_CHANGED);
}

static void t_the_first_place_of_another_bot_or_form_is_a_change(ctest_t *test) {
    posting_route_setup setup = applied_without_place(test);
    posting_route_setup other = setup;
    posting_route_applied now;
    set_channel_place(0);
    now = applied_now(test);
    now.is_story = 1;
    posting_route_note(&setup, &now, APPLIED_WHEN_US);
    CHECK_EQ_U64(test, setup.marks, POSTING_ROUTE_FORM_CHANGED);
    CHECK(test, posting_route_take_account(&applied_table, APPLIED_CHANNEL, POSTING_ROUTE_ACCOUNT_TEST));
    now = applied_now(test);
    posting_route_note(&other, &now, APPLIED_WHEN_US);
    CHECK_EQ_U64(test, other.marks, POSTING_ROUTE_PLACE_CHANGED);
}

CTEST_SUITE("posting_route_applied",
            {"the_first_place_is_no_change_the_next_one_is", t_the_first_place_is_no_change_the_next_one_is},
            {"the_first_place_of_another_bot_or_form_is_a_change", t_the_first_place_of_another_bot_or_form_is_a_change},
            {"the_same_place_is_told_by_its_ids", t_the_same_place_is_told_by_its_ids},
            {"the_same_place_looks_at_every_kind", t_the_same_place_looks_at_every_kind},
            {"every_fact_marks_once_and_the_same_value_never", t_every_fact_marks_once_and_the_same_value_never},
            {"what_does_not_concern_the_post_marks_nothing", t_what_does_not_concern_the_post_marks_nothing},
            {"only_the_test_account_changes_the_place", t_only_the_test_account_changes_the_place},
            {"the_test_bot_is_known_before_there_is_a_route", t_the_test_bot_is_known_before_there_is_a_route},
            {"an_account_out_of_range_is_not_taken", t_an_account_out_of_range_is_not_taken},
            {"the_first_change_of_a_place_gives_the_date", t_the_first_change_of_a_place_gives_the_date},
            {"a_post_says_where_it_goes", t_a_post_says_where_it_goes},
            {"base_and_prefix_concern_posts_with_pictures", t_base_and_prefix_concern_posts_with_pictures})
