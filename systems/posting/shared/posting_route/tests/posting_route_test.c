#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_route/posting_route.h"

typedef struct route_case {
    posting_route_row row;
    posting_route_subject subject;
    uint8_t matches;
    uint8_t reserved[3];
} route_case;

static const route_case ROUTE_CASES[] = {
    {.row = {.used = 1, .enabled = 1, .channel = 4, .brand = 2, .kind_mask = 1, .lang = "en"},
     .subject = {.channel = 4, .brand = 2, .lang = "en"}, .matches = 1},
    {.row = {.used = 0, .enabled = 1, .channel = 4, .brand = 2, .kind_mask = 1, .lang = "en"},
     .subject = {.channel = 4, .brand = 2, .lang = "en"}},
    {.row = {.used = 1, .enabled = 0, .channel = 4, .brand = 2, .kind_mask = 1, .lang = "en"},
     .subject = {.channel = 4, .brand = 2, .lang = "en"}},
    {.row = {.used = 1, .enabled = 1, .channel = 5, .brand = 2, .kind_mask = 1, .lang = "en"},
     .subject = {.channel = 4, .brand = 2, .lang = "en"}},
    {.row = {.used = 1, .enabled = 1, .channel = 4, .brand = 2, .kind_mask = 1, .lang = "bg"},
     .subject = {.channel = 4, .brand = 2, .lang = "en"}},
    {.row = {.used = 1, .enabled = 1, .channel = 4, .brand = 2, .kind_mask = 1, .lang = "en"},
     .subject = {.channel = 4, .brand = 3, .lang = "en"}},
    {.row = {.used = 1, .enabled = 1, .channel = 4, .brand = 0, .kind_mask = 1, .lang = "en"},
     .subject = {.channel = 4, .brand = 3, .lang = "en"}, .matches = 1},
    {.row = {.used = 1, .enabled = 1, .channel = 4, .brand = 2, .kind_mask = 2, .lang = "en"},
     .subject = {.channel = 4, .brand = 2, .lang = "en"}},
    {.row = {.used = 1, .enabled = 1, .channel = 4, .brand = 2, .kind_mask = 8, .lang = "en"},
     .subject = {.channel = 4, .brand = 2, .kind = 3, .lang = "en"}, .matches = 1},
    {.row = {.used = 1, .enabled = 1, .channel = 4, .brand = 2, .kind_mask = 0, .lang = "en"},
     .subject = {.channel = 4, .brand = 2, .lang = "en"}},
    {.row = {.used = 1, .enabled = 1, .channel = 4, .brand = 2, .kind_mask = 255, .lang = "en"},
     .subject = {.channel = 4, .brand = 2, .kind = 4, .lang = "en"}},
    {.row = {.used = 1, .enabled = 1, .channel = 4, .brand = 3, .kind_mask = 1, .lang = "en", .flags = 0},
     .subject = {.channel = 4, .brand = 2, .extra_brands = 4, .is_named = 0, .lang = "en"}},
    {.row = {.used = 1, .enabled = 1, .channel = 4, .brand = 3, .kind_mask = 1, .lang = "en", .flags = 2},
     .subject = {.channel = 4, .brand = 2, .extra_brands = 4, .is_named = 0, .lang = "en"}, .matches = 1},
    {.row = {.used = 1, .enabled = 1, .channel = 4, .brand = 3, .kind_mask = 1, .lang = "en", .flags = 2},
     .subject = {.channel = 4, .brand = 2, .extra_brands = 8, .is_named = 0, .lang = "en"}},
    {.row = {.used = 1, .enabled = 1, .channel = 4, .brand = 8, .kind_mask = 1, .lang = "en", .flags = 2},
     .subject = {.channel = 4, .brand = 2, .extra_brands = 128, .is_named = 0, .lang = "en"}, .matches = 1},
    {.row = {.used = 1, .enabled = 1, .channel = 4, .brand = 9, .kind_mask = 1, .lang = "en", .flags = 2},
     .subject = {.channel = 4, .brand = 2, .extra_brands = 255, .is_named = 0, .lang = "en"}},
    {.row = {.used = 1, .enabled = 1, .channel = 4, .brand = 2, .kind_mask = 1, .lang = "en", .flags = 1},
     .subject = {.channel = 4, .brand = 2, .extra_brands = 0, .is_named = 0, .lang = "en"}},
    {.row = {.used = 1, .enabled = 1, .channel = 4, .brand = 2, .kind_mask = 1, .lang = "en", .flags = 1},
     .subject = {.channel = 4, .brand = 2, .extra_brands = 0, .is_named = 1, .lang = "en"}, .matches = 1}
};

static posting_route_table route_table;
static const posting_route_subject ROUTE_POST = {.channel = 4, .brand = 2, .lang = "en"};

static void route_open(void) {
    memset(&route_table, 0, sizeof route_table);
    for (uint8_t index = 0; index < 3; index++) {
        route_table.routes[index] = (posting_route_row){.used = 1, .enabled = 1, .channel = 4, .brand = 2, .kind_mask = 1,
                                                        .lang = "en"};
    }
}

static bool route_read(posting_route_ids *dest, uint8_t kind, const char *value) {
    posting_route_ids_input input = {.count = 1, .kinds = {kind}};
    size_t len = strlen(value);
    memcpy(&input.len, &len, sizeof input.len);
    memcpy(&input.lens[0], &len, 1);
    input.bytes = (const unsigned char *)value;
    return posting_route_read_ids(&input, dest);
}

static void t_a_rule_matches_only_what_it_names(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof ROUTE_CASES / sizeof ROUTE_CASES[0], 18);
    for (size_t index = 0; index < sizeof ROUTE_CASES / sizeof ROUTE_CASES[0]; index++) {
        const route_case *item = &ROUTE_CASES[index];
        CHECK_EQ_U64(test, posting_route_matches(&item->row, &item->subject) ? 1u : 0u, item->matches);
    }
}

static void t_the_first_route_with_ids_names_the_place(ctest_t *test) {
    route_open();
    CHECK(test, route_read(&route_table.channel_route_ids[3], 1, "main"));
    CHECK(test, posting_route_ids_for(&route_table, &ROUTE_POST) == &route_table.channel_route_ids[3]);
    CHECK(test, route_read(&route_table.route_slot_ids[2], 1, "third"));
    CHECK(test, posting_route_ids_for(&route_table, &ROUTE_POST) == &route_table.route_slot_ids[2]);
    CHECK(test, route_read(&route_table.route_slot_ids[1], 1, "second"));
    CHECK(test, posting_route_ids_for(&route_table, &ROUTE_POST) == &route_table.route_slot_ids[1]);
    route_table.routes[1].enabled = 0;
    CHECK(test, posting_route_ids_for(&route_table, &ROUTE_POST) == &route_table.route_slot_ids[2]);
    CHECK(test, posting_route_channel_ids(&route_table, 0) == NULL);
    CHECK(test, posting_route_channel_ids(&route_table, 17) == NULL);
}

static void t_a_route_says_story_or_post_before_its_channel(ctest_t *test) {
    route_open();
    CHECK_EQ_U64(test, posting_route_story_for(&route_table, &ROUTE_POST), 0);
    route_table.channel_story[3] = 2;
    CHECK_EQ_U64(test, posting_route_story_for(&route_table, &ROUTE_POST), 1);
    route_table.route_story[0] = 1;
    CHECK_EQ_U64(test, posting_route_story_for(&route_table, &ROUTE_POST), 0);
    CHECK_EQ_U64(test, posting_route_story_of(&route_table, 1, 4), 0);
    CHECK_EQ_U64(test, posting_route_story_of(&route_table, 2, 4), 1);
    CHECK_EQ_U64(test, posting_route_story_of(&route_table, 65, 4), 1);
    CHECK_EQ_U64(test, posting_route_story_of(&route_table, 1, 17), 0);
    route_table.route_story[2] = 2;
    CHECK_EQ_U64(test, posting_route_story_for(&route_table, &ROUTE_POST), 1);
}

static void t_ids_are_read_whole_or_not_at_all(ctest_t *test) {
    posting_route_ids ids;
    posting_route_ids_input input = {.bytes = (const unsigned char *)"abcde", .len = 5, .count = 2, .kinds = {1, 8},
                                     .lens = {2, 3}};
    CHECK(test, posting_route_read_ids(&input, &ids));
    CHECK_EQ_U64(test, ids.count, 2);
    CHECK_EQ_U64(test, posting_route_id_of(&ids, 8).len, 3);
    CHECK(test, memcmp(posting_route_id_of(&ids, 8).ptr, "cde", 3) == 0);
    CHECK_EQ_U64(test, posting_route_id_of(&ids, 2).len, 0);
    input.len = 4;
    CHECK(test, !posting_route_read_ids(&input, &ids));
    input = (posting_route_ids_input){.bytes = (const unsigned char *)"ab", .len = 2, .count = 0, .kinds = {1}, .lens = {2}};
    CHECK(test, !posting_route_read_ids(&input, &ids));
    CHECK(test, !route_read(&ids, 9, "ab"));
    CHECK(test, !route_read(&ids, 1, "a b"));
    CHECK(test, !route_read(&ids, 1, ""));
    CHECK(test, route_read(&ids, 1, "0123456789012345678901234567890123456789012345678901234567890123"));
    CHECK(test, !route_read(&ids, 1, "01234567890123456789012345678901234567890123456789012345678901234"));
}

static void t_ids_and_story_go_to_their_slot_or_nowhere(ctest_t *test) {
    static posting_route_table table;
    posting_route_ids ids = {.present = 1, .count = 1, .channel = 16, .route_id = 64};
    CHECK(test, posting_route_take_ids(&table, &ids));
    CHECK_EQ_U64(test, table.route_slot_ids[63].channel, 16);
    ids.route_id = 0;
    CHECK(test, posting_route_take_ids(&table, &ids));
    CHECK_EQ_U64(test, table.channel_route_ids[15].present, 1);
    ids.route_id = 65;
    CHECK(test, !posting_route_take_ids(&table, &ids));
    ids = (posting_route_ids){.channel = 17};
    CHECK(test, !posting_route_take_ids(&table, &ids));
    CHECK(test, posting_route_take_story(&table, 64, 1, 1));
    CHECK(test, posting_route_take_story(&table, 0, 16, 0));
    CHECK_EQ_U64(test, table.route_story[63], 2);
    CHECK_EQ_U64(test, table.channel_story[15], 1);
    CHECK(test, !posting_route_take_story(&table, 0, 0, 1));
    CHECK(test, !posting_route_take_story(&table, 1, 1, 2));
}

static posting_route_ids route_chat(uint16_t route_id, uint8_t number) {
    posting_route_ids ids = {.present = 1, .count = 1, .channel = 2, .route_id = route_id};
    ids.items[0] = (posting_route_id){.kind = 1, .len = number};
    memset(ids.items[0].value, '7', number);
    return ids;
}

static void t_the_place_before_the_last_change_is_kept(ctest_t *test) {
    static posting_route_table table;
    const posting_route_subject subject = {.channel = 2, .brand = 1, .lang = {'e', 'n'}, .needs_route = 1};
    table.routes[8] = (posting_route_row){.route_id = 9, .channel = 2, .enabled = 1, .kind_mask = 15, .lang = {'e', 'n'}, .used = 1};
    for (uint16_t route_id = 0; route_id < 10; route_id += 9) {
        posting_route_ids ids = route_chat(route_id, 3);
        CHECK(test, posting_route_take_ids(&table, &ids));
        CHECK_EQ_U64(test, posting_route_id_of(posting_route_ids_before(&table, &subject), 1).len, 0);
        ids = route_chat(route_id, 4);
        CHECK(test, posting_route_take_ids(&table, &ids));
        CHECK_EQ_U64(test, posting_route_id_of(posting_route_ids_before(&table, &subject), 1).len, 3);
        CHECK(test, posting_route_take_ids(&table, &ids));
        CHECK_EQ_U64(test, posting_route_id_of(posting_route_ids_before(&table, &subject), 1).len, 3);
        ids = route_chat(route_id, 5);
        CHECK(test, posting_route_take_ids(&table, &ids));
        CHECK_EQ_U64(test, posting_route_id_of(posting_route_ids_before(&table, &subject), 1).len, 4);
        CHECK_EQ_U64(test, posting_route_id_of(posting_route_ids_for(&table, &subject), 1).len, 5);
    }
    CHECK(test, posting_route_ids_before(&table, &(posting_route_subject){.channel = 17}) == NULL);
}

CTEST_SUITE("posting_route",
            {"the_place_before_the_last_change_is_kept", t_the_place_before_the_last_change_is_kept},
            {"a_rule_matches_only_what_it_names", t_a_rule_matches_only_what_it_names},
            {"the_first_route_with_ids_names_the_place", t_the_first_route_with_ids_names_the_place},
            {"a_route_says_story_or_post_before_its_channel", t_a_route_says_story_or_post_before_its_channel},
            {"ids_are_read_whole_or_not_at_all", t_ids_are_read_whole_or_not_at_all},
            {"ids_and_story_go_to_their_slot_or_nowhere", t_ids_and_story_go_to_their_slot_or_nowhere})
