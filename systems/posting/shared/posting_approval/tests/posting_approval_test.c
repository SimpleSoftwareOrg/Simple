#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static uint8_t approval_content[POSTING_APPROVAL_CONTENT_BYTES];
static uint8_t approval_first[POSTING_APPROVAL_HASH_BYTES];
static uint8_t approval_second[POSTING_APPROVAL_HASH_BYTES];

static posting_approval_facts approval_facts_kit(void) {
    memset(approval_content, 0x11, sizeof approval_content);
    return (posting_approval_facts){.content = approval_content,
                                    .button = core_str_from_cstr("https://www.example.test/events/show-1/"),
                                    .title = core_str_from_cstr("Winter Show"),
                                    .start_utc = 1800007200,
                                    .end_utc = 1800014400,
                                    .button_status = 1,
                                    .has_event = 1,
                                    .sends_event = 1};
}

static void approval_hex(const uint8_t hash[POSTING_APPROVAL_HASH_BYTES], char out[65]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < POSTING_APPROVAL_HASH_BYTES; index++) {
        out[index * 2u] = digits[hash[index] >> 4];
        out[index * 2u + 1u] = digits[hash[index] & 0x0Fu];
    }
    out[64] = '\0';
}

static bool approval_same(const posting_approval_facts *left, const posting_approval_facts *right) {
    if (!posting_approval_hash(left, approval_first) || !posting_approval_hash(right, approval_second)) return false;
    return memcmp(approval_first, approval_second, sizeof approval_first) == 0;
}

static void t_the_hash_of_a_whole_post_is_pinned(ctest_t *test) {
    posting_approval_facts facts = approval_facts_kit();
    char hex[65];
    CHECK(test, posting_approval_hash(&facts, approval_first));
    approval_hex(approval_first, hex);
    CHECK_EQ_STR(test, hex, "bf5b2a8fc013ae32349b1392f8c205f89b8efe49407b12493129a04644f41ee4");
}

static void t_the_hash_of_a_bare_post_is_pinned(ctest_t *test) {
    posting_approval_facts facts = approval_facts_kit();
    char hex[65];
    facts = (posting_approval_facts){.content = approval_content};
    CHECK(test, posting_approval_hash(&facts, approval_first));
    approval_hex(approval_first, hex);
    CHECK_EQ_STR(test, hex, "bf5b2a8fc013ae32349b1392f8c205f84f6f25f4ce7c5526619cdb4fea044ace");
}

static void t_every_covered_fact_changes_the_hash(ctest_t *test) {
    posting_approval_facts base = approval_facts_kit();
    posting_approval_facts other = base;
    CHECK(test, approval_same(&base, &other));
    other.button = core_str_from_cstr("https://www.example.test/events/show-2/");
    CHECK(test, !approval_same(&base, &other));
    other = base;
    other.button_status = 3;
    CHECK(test, !approval_same(&base, &other));
    other = base;
    other.start_utc += 1;
    CHECK(test, !approval_same(&base, &other));
    other = base;
    other.end_utc += 1;
    CHECK(test, !approval_same(&base, &other));
    other = base;
    other.title = core_str_from_cstr("Winter Shows");
    CHECK(test, !approval_same(&base, &other));
    other = base;
    other.has_event = 0;
    CHECK(test, !approval_same(&base, &other));
}

static void t_title_and_end_count_only_where_the_channel_sends_them(ctest_t *test) {
    posting_approval_facts base = approval_facts_kit();
    posting_approval_facts other;
    base.sends_event = 0;
    other = base;
    other.title = core_str_from_cstr("Winter Shows");
    other.end_utc += 1;
    CHECK(test, approval_same(&base, &other));
    other.start_utc += 1;
    CHECK(test, !approval_same(&base, &other));
}

static void t_what_is_around_the_text_counts_on_every_channel(ctest_t *test) {
    uint8_t first[POSTING_APPROVAL_HALF_BYTES];
    uint8_t second[POSTING_APPROVAL_HALF_BYTES];
    for (uint32_t index = 0; index < 5u; index++) {
        posting_approval_facts facts = approval_facts_kit();
        facts.sends_event = 0;
        CHECK(test, posting_approval_around(&facts, first));
        if (index == 1u) facts.title = core_str_from_cstr("Winter Shows");
        if (index == 2u) facts.end_utc += 1;
        if (index == 3u) facts.start_utc += 1;
        if (index == 4u) facts.sends_event = 1u;
        CHECK(test, posting_approval_around(&facts, second));
        CHECK(test, (memcmp(first, second, sizeof first) == 0) == (index == 0 || index == 4u));
    }
}

static void t_the_first_half_covers_the_content_alone(ctest_t *test) {
    posting_approval_facts facts = approval_facts_kit();
    CHECK(test, posting_approval_hash(&facts, approval_first));
    CHECK(test, posting_approval_covers_content(approval_first, approval_content));
    facts.start_utc += 1;
    CHECK(test, posting_approval_hash(&facts, approval_second));
    CHECK(test, posting_approval_covers_content(approval_second, approval_content));
    approval_content[31] ^= 1u;
    CHECK(test, !posting_approval_covers_content(approval_first, approval_content));
}

static void t_the_content_hash_itself_is_no_approval(ctest_t *test) {
    (void)approval_facts_kit();
    CHECK(test, !posting_approval_covers_content(approval_content, approval_content));
}

static void t_only_a_marked_id_has_no_event(ctest_t *test) {
    uint8_t event_id[POSTING_APPROVAL_ID_BYTES];
    memset(event_id, 0xAB, sizeof event_id);
    CHECK(test, !posting_approval_has_no_event(event_id));
    posting_approval_mark_no_event(event_id);
    CHECK(test, posting_approval_has_no_event(event_id));
    CHECK_EQ_U64(test, event_id[6] >> 4, 0u);
    CHECK_EQ_U64(test, event_id[8], 0xABu);
    event_id[7] = 1;
    CHECK(test, !posting_approval_has_no_event(event_id));
    CHECK(test, !posting_approval_has_no_event(NULL));
}

static void t_facts_over_their_bounds_have_no_hash(ctest_t *test) {
    static const char room[128] = "";
    posting_approval_facts facts = approval_facts_kit();
    facts.button = (core_str_t){room, 122};
    CHECK(test, !posting_approval_hash(&facts, approval_first) && !posting_approval_around(&facts, approval_first));
    facts = approval_facts_kit();
    facts.title = (core_str_t){room, 57};
    CHECK(test, !posting_approval_hash(&facts, approval_first) && !posting_approval_around(&facts, approval_first));
    facts = approval_facts_kit();
    facts.content = NULL;
    CHECK(test, !posting_approval_hash(&facts, approval_first) && !posting_approval_around(&facts, approval_first));
    CHECK(test, !posting_approval_hash(NULL, approval_first) && !posting_approval_around(NULL, approval_first));
}

static uint8_t approval_most(uint8_t service, uint8_t is_story, uint8_t set_max) {
    posting_approval_pictures pictures = {.service = service, .is_story = is_story, .set_max = set_max};
    return posting_approval_pictures_max(&pictures);
}

static uint8_t approval_pictures_why(uint8_t named, uint8_t ready, uint8_t service) {
    posting_approval_pictures pictures = {.named = named, .ready = ready, .service = service};
    return posting_approval_pictures_why(&pictures);
}

static void t_each_service_has_its_own_most_pictures(ctest_t *test) {
    static const uint8_t expected[7] = {255, 1, 1, 1, 1, 10, 255};
    for (uint8_t service = 0; service < 7; service++) CHECK_EQ_U64(test, approval_most(service, 0, 0), expected[service]);
    CHECK_EQ_U64(test, approval_most(5, 1, 0), 1);
    CHECK_EQ_U64(test, approval_most(0, 1, 0), 255);
}

static void t_the_owner_can_lower_the_most_but_not_raise_it(ctest_t *test) {
    CHECK_EQ_U64(test, approval_most(5, 0, 4), 4);
    CHECK_EQ_U64(test, approval_most(5, 0, 11), 10);
    CHECK_EQ_U64(test, approval_most(1, 0, 4), 1);
    CHECK_EQ_U64(test, approval_most(0, 0, 4), 4);
    CHECK_EQ_U64(test, approval_most(5, 1, 4), 1);
}

static void t_too_many_pictures_come_before_a_missing_address(ctest_t *test) {
    CHECK_EQ_U64(test, approval_pictures_why(0, 0, 1), 0);
    CHECK_EQ_U64(test, approval_pictures_why(1, 1, 1), 0);
    CHECK_EQ_U64(test, approval_pictures_why(1, 0, 1), 12);
    CHECK_EQ_U64(test, approval_pictures_why(2, 2, 1), 13);
    CHECK_EQ_U64(test, approval_pictures_why(2, 0, 1), 13);
    CHECK_EQ_U64(test, approval_pictures_why(4, 3, 5), 12);
    CHECK_EQ_U64(test, approval_pictures_why(4, 4, 5), 0);
}

CTEST_SUITE("posting_approval",
            {"the_hash_of_a_whole_post_is_pinned", t_the_hash_of_a_whole_post_is_pinned},
            {"the_hash_of_a_bare_post_is_pinned", t_the_hash_of_a_bare_post_is_pinned},
            {"every_covered_fact_changes_the_hash", t_every_covered_fact_changes_the_hash},
            {"title_and_end_count_only_where_the_channel_sends_them",
             t_title_and_end_count_only_where_the_channel_sends_them},
            {"what_is_around_the_text_counts_on_every_channel", t_what_is_around_the_text_counts_on_every_channel},
            {"the_first_half_covers_the_content_alone", t_the_first_half_covers_the_content_alone},
            {"the_content_hash_itself_is_no_approval", t_the_content_hash_itself_is_no_approval},
            {"only_a_marked_id_has_no_event", t_only_a_marked_id_has_no_event},
            {"each_service_has_its_own_most_pictures", t_each_service_has_its_own_most_pictures},
            {"the_owner_can_lower_the_most_but_not_raise_it", t_the_owner_can_lower_the_most_but_not_raise_it},
            {"too_many_pictures_come_before_a_missing_address", t_too_many_pictures_come_before_a_missing_address},
            {"facts_over_their_bounds_have_no_hash", t_facts_over_their_bounds_have_no_hash})
