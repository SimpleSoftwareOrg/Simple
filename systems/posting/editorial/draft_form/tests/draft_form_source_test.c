#include <string.h>

#include "systems/posting/editorial/draft_form/tests/draft_form_check.h"

enum {
    SOURCE_ALL = 127,
    SOURCE_CUT_ALL = 511
};

static uint8_t source_before[EDITORIAL_HASH_BYTES];
static draft_text_input source_today;

static void source_remember(ctest_t *test) {
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_READY);
    memcpy(source_before, draft_form_kit_now.draft.source_hash, sizeof source_before);
}

static bool source_same(ctest_t *test) {
    uint8_t alone[EDITORIAL_HASH_BYTES];
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_READY);
    CHECK(test, draft_form_source_hash(&draft_form_kit_now.request, alone));
    CHECK(test, memcmp(alone, draft_form_kit_now.draft.source_hash, sizeof alone) == 0);
    return memcmp(source_before, alone, sizeof alone) == 0;
}

static void source_images(void) {
    draft_form_kit_image_add("story", 4u);
    draft_form_kit_image_add("square", 2u);
    draft_form_kit_image_add("portrait", 1u);
    draft_form_kit_image_add("wide", 3u);
    draft_form_kit_image_add("extra", 5u);
}

static void source_check_today(ctest_t *test, const char *lang, uint16_t cut_mask) {
    static char text[EDITORIAL_TEXT_MAX];
    static char suffix[DRAFT_TEXT_SUFFIX_MAX];
    char images[EDITORIAL_IMAGES_BYTES];
    uint8_t order[DRAFT_TEXT_IMAGES_MAX];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    draft_form_kit_two_languages(lang, "\0\0");
    source_today = draft_form_kit_now.event;
    source_today.cut_mask = cut_mask;
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_READY);
    CHECK_EQ_U64(test, draft_form_kit_now.draft.text_bytes, draft_text_assemble(&source_today, lang, text, suffix));
    CHECK(test, memcmp(text, draft_form_kit_now.room.text, draft_form_kit_now.draft.text_bytes) == 0);
    CHECK(test, draft_text_source_hash(&source_today, lang, hash));
    CHECK(test, memcmp(hash, draft_form_kit_now.draft.source_hash, sizeof hash) == 0);
    CHECK_EQ_U64(test, draft_form_kit_now.draft.image_count, draft_text_select_images(&source_today, images, order));
    CHECK(test, memcmp(images, draft_form_kit_now.draft.images, sizeof images) == 0);
}

static void test_no_form_and_a_removed_form_give_the_draft_of_today(ctest_t *test) {
    draft_form_kit_open(SOURCE_ALL);
    source_images();
    draft_form_kit_now.event.cut_mask = SOURCE_CUT_ALL;
    draft_form_kit_now.request.zone = NULL;
    draft_form_kit_now.request.form = NULL;
    source_check_today(test, "en", 427u);
    CHECK_EQ_U64(test, draft_form_kit_now.draft.used_fields, 427u);
    source_check_today(test, "bg", 469u);
    CHECK_EQ_U64(test, draft_form_kit_now.draft.used_fields, 469u);
    draft_form_kit_now.form = (editorial_route_form_set){.route_id = 1u, .channel = 1u};
    draft_form_kit_now.request.form = &draft_form_kit_now.form;
    source_check_today(test, "en", 427u);
}

static void test_the_hash_follows_the_form(ctest_t *test) {
    draft_form_kit_open(SOURCE_ALL);
    source_remember(test);
    CHECK(test, source_same(test));
    draft_form_kit_now.form.route_id = 2u;
    CHECK(test, source_same(test));
    draft_form_kit_now.form.parts = 63u;
    CHECK(test, !source_same(test));
    draft_form_kit_now.form.parts = SOURCE_ALL;
    draft_form_kit_now.form.image_max = 2u;
    CHECK(test, !source_same(test));
    draft_form_kit_now.form.image_max = 1u;
    draft_form_kit_two_languages("en", "bg");
    CHECK(test, !source_same(test));
    draft_form_kit_two_languages("en", "\0\0");
    CHECK(test, source_same(test));
}

static void test_the_hash_follows_what_the_text_is_made_of(ctest_t *test) {
    draft_form_kit_open(SOURCE_ALL);
    draft_form_kit_channel(1u, 4096u, 1024u);
    draft_form_kit_two_languages("en", "bg");
    source_remember(test);
    draft_form_kit_now.request.link = core_str_from_cstr("https://a.example/x");
    CHECK(test, !source_same(test));
    draft_form_kit_now.request.link.len = 0;
    draft_form_kit_now.zone.std_offset_s = 3600;
    CHECK(test, !source_same(test));
    draft_form_kit_now.zone.std_offset_s = 7200;
    draft_form_kit_now.zone.dst_offset_s = 7200;
    CHECK(test, source_same(test));
    draft_form_kit_now.channel.caption_max_chars = 1000u;
    CHECK(test, !source_same(test));
    draft_form_kit_now.channel.caption_max_chars = 1024u;
    draft_form_kit_now.channel.rate_per_day = 5u;
    CHECK(test, source_same(test));
    draft_form_kit_now.event.description_bg = draft_form_kit_slice("Друго.", CALENDAR_DESCRIPTION_BG_MAX);
    CHECK(test, !source_same(test));
}

static void test_only_used_parts_can_block_an_approval(ctest_t *test) {
    draft_form_kit_open(7u);
    draft_form_kit_text_is(test, "8.11 | 18:00\nLantern Night\n\nA quiet evening.");
    CHECK_EQ_U64(test, draft_form_kit_now.draft.used_fields, 8u);
    draft_form_kit_two_languages("en", "bg");
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_READY);
    CHECK_EQ_U64(test, draft_form_kit_now.draft.used_fields, 24u);
    draft_form_kit_image_add("portrait", 1u);
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_READY);
    CHECK_EQ_U64(test, draft_form_kit_now.draft.used_fields, 280u);
    draft_form_kit_open(12u);
    draft_form_kit_now.form.text_max_chars = 20u;
    draft_form_kit_text_is(test, "A quiet evening.");
    CHECK_EQ_U64(test, draft_form_kit_now.draft.used_fields, 8u);
}

static void source_images_are(ctest_t *test, uint8_t count, const char *first, const char *second) {
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_READY);
    CHECK_EQ_U64(test, draft_form_kit_now.draft.image_count, count);
    CHECK_EQ_STR(test, draft_form_kit_now.draft.images, first);
    CHECK_EQ_STR(test, draft_form_kit_now.draft.images + EDITORIAL_IMAGE_NAME_BYTES, second);
}

static void test_pictures_follow_the_form(ctest_t *test) {
    draft_form_kit_open(1u);
    source_images();
    source_images_are(test, 1u, "portrait", "");
    draft_form_kit_now.form.image_max = 2u;
    source_images_are(test, 2u, "portrait", "square");
    draft_form_kit_variant_add("missing");
    draft_form_kit_variant_add("wide");
    draft_form_kit_variant_add("wide");
    draft_form_kit_variant_add("square");
    source_images_are(test, 2u, "wide", "square");
    draft_form_kit_channel(1u, 0u, 0u);
    source_images_are(test, 1u, "wide", "");
    draft_form_kit_now.form.image_max = 0;
    source_images_are(test, 0u, "", "");
}

static void test_a_bad_request_gives_nothing(ctest_t *test) {
    draft_form_kit_open(SOURCE_ALL);
    CHECK_EQ_I64(test, draft_form_build(NULL, &draft_form_kit_now.room, &draft_form_kit_now.draft), DRAFT_FORM_BAD_REQUEST);
    CHECK_EQ_I64(test, draft_form_build(&draft_form_kit_now.request, NULL, &draft_form_kit_now.draft), DRAFT_FORM_BAD_REQUEST);
    CHECK_EQ_I64(test, draft_form_build(&draft_form_kit_now.request, &draft_form_kit_now.room, NULL), DRAFT_FORM_BAD_REQUEST);
    CHECK(test, !draft_form_source_hash(NULL, source_before));
    draft_form_kit_now.form.image_max = 5u;
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_BAD_REQUEST);
    CHECK(test, !draft_form_source_hash(&draft_form_kit_now.request, source_before));
    draft_form_kit_now.form.image_max = 1u;
    draft_form_kit_two_languages("E1", "\0\0");
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_BAD_REQUEST);
}

static void test_a_blank_field_counts_as_used_without_a_form(ctest_t *test) {
    draft_form_kit_open(EDITORIAL_FORM_PARTS_ALL);
    draft_form_kit_now.event.dress_code = draft_form_kit_slice("  ", CALENDAR_DRESS_CODE_MAX);
    CHECK_EQ_U64(test, draft_form_used_fields(&draft_form_kit_now.request, 0) & 32u, 0u);
    draft_form_kit_now.request.form = NULL;
    CHECK_EQ_U64(test, draft_form_used_fields(&draft_form_kit_now.request, 0) & 32u, 32u);
}

static void source_moves(ctest_t *test) {
    CHECK(test, !source_same(test));
    source_remember(test);
}

static void test_the_hash_follows_what_a_desk_plan_carries_without_the_form(ctest_t *test) {
    draft_form_kit_open(0u);
    source_remember(test);
    draft_text_input *event = &draft_form_kit_now.event;
    event->name = draft_form_kit_slice("Other Night", CALENDAR_TEXT_MAX);
    source_moves(test);
    event->short_description_en = draft_form_kit_slice("Other words.", CALENDAR_SHORT_DESCRIPTION_EN_MAX);
    source_moves(test);
    event->djs = draft_form_kit_slice("DJ Other", CALENDAR_DJS_MAX);
    source_moves(test);
    event->dress_code = draft_form_kit_slice("Other dress", CALENDAR_DRESS_CODE_MAX);
    source_moves(test);
    const draft_form_kit_ticket ticket = {.name_en = "Entry", .name_bg = "Вход", .price = 2000};
    draft_form_kit_ticket_add(&ticket);
    source_moves(test);
    event->start_utc += 3600;
    CHECK(test, !source_same(test));
}

CTEST_SUITE("draft_form_source",
            {"no_form_and_a_removed_form_give_the_draft_of_today", test_no_form_and_a_removed_form_give_the_draft_of_today},
            {"the_hash_follows_the_form", test_the_hash_follows_the_form},
            {"the_hash_follows_what_the_text_is_made_of", test_the_hash_follows_what_the_text_is_made_of},
            {"only_used_parts_can_block_an_approval", test_only_used_parts_can_block_an_approval},
            {"pictures_follow_the_form", test_pictures_follow_the_form},
            {"a_bad_request_gives_nothing", test_a_bad_request_gives_nothing},
            {"a_blank_field_counts_as_used_without_a_form", test_a_blank_field_counts_as_used_without_a_form},
            {"the_hash_follows_what_a_desk_plan_carries_without_the_form",
             test_the_hash_follows_what_a_desk_plan_carries_without_the_form})
