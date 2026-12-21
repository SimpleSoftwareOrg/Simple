#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/draft_text/draft_text.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

static const uint8_t DRAFT_TEXT_TEST_EVENT_ID[16] = {0xE1u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
                                                     0x08u, 0x09u, 0x0Au, 0x0Bu, 0x0Cu, 0x0Du, 0x0Eu, 0x0Fu};

typedef struct draft_text_test_fixture {
    calendar_ticket_row tickets[2];
    calendar_image_row images[5];
    draft_text_input input;
} draft_text_test_fixture;

typedef struct draft_text_test_ticket_spec {
    int64_t price;
    uint8_t couple;
    const char *name_en;
    const char *name_bg;
} draft_text_test_ticket_spec;

typedef struct draft_text_test_image_spec {
    uint16_t order;
    const char *variant;
    const char *url;
} draft_text_test_image_spec;

static draft_text_slice draft_text_test_slice(const char *text, size_t cap) {
    return (draft_text_slice){text, strlen(text), cap};
}

static void draft_text_test_set_ticket(calendar_ticket_row *row,
                                       const draft_text_test_ticket_spec *spec) {
    size_t name_en_len = strlen(spec->name_en);
    size_t name_bg_len = strlen(spec->name_bg);
    memset(row, 0, sizeof *row);
    row->price = spec->price;
    row->per_couple = spec->couple;
    row->en_len = (uint8_t)name_en_len;
    row->bg_len = (uint8_t)name_bg_len;
    memcpy(row->name_en, spec->name_en, name_en_len);
    memcpy(row->name_bg, spec->name_bg, name_bg_len);
}

static void draft_text_test_set_image(calendar_image_row *row, const draft_text_test_image_spec *spec) {
    size_t var_len = strlen(spec->variant);
    size_t url_len = strlen(spec->url);
    memset(row, 0, sizeof *row);
    row->order = spec->order;
    row->var_len = (uint8_t)var_len;
    row->url_len = (uint16_t)url_len;
    memcpy(row->variant, spec->variant, var_len);
    memcpy(row->url, spec->url, url_len);
}

static void draft_text_test_ticket_of(const void *context, uint8_t index, draft_text_ticket *out) {
    const draft_text_test_fixture *fixture = NULL;
    const calendar_ticket_row *row;
    memcpy(&fixture, &context, sizeof fixture);
    row = &fixture->tickets[index];
    out->name_en = (draft_text_slice){row->name_en, row->en_len, CALENDAR_TICKET_NAME_EN_MAX};
    out->name_bg = (draft_text_slice){row->name_bg, row->bg_len, CALENDAR_TICKET_NAME_BG_MAX};
    out->row = row;
    out->price = row->price;
    out->per_couple = row->per_couple;
}

static void draft_text_test_image_of(const void *context, uint8_t index, draft_text_image *out) {
    const draft_text_test_fixture *fixture = NULL;
    const calendar_image_row *row;
    memcpy(&fixture, &context, sizeof fixture);
    row = &fixture->images[index];
    out->variant = (draft_text_slice){row->variant, row->var_len, CALENDAR_IMAGE_VARIANT_MAX};
    out->row = row;
    out->order = row->order;
}

static void draft_text_test_fill_tickets(draft_text_test_fixture *fixture) {
    fixture->input.has_tickets = 1u;
    fixture->input.ticket_count = 2u;
    fixture->input.ticket_cut = 0u;
    fixture->input.ticket_row_bytes = sizeof(calendar_ticket_row);
    draft_text_test_set_ticket(&fixture->tickets[0],
                               &(draft_text_test_ticket_spec){0, 0, "Guest", "Gost"});
    draft_text_test_set_ticket(&fixture->tickets[1],
                               &(draft_text_test_ticket_spec){1550, 1, "Table", "Masa"});
}

static void draft_text_test_fill_images(draft_text_test_fixture *fixture) {
    fixture->input.has_images = 1u;
    fixture->input.image_count = 5u;
    fixture->input.images_cut = 0u;
    fixture->input.image_row_bytes = sizeof(calendar_image_row);
    draft_text_test_set_image(&fixture->images[0],
                              &(draft_text_test_image_spec){30, "third", "https://media.club.example/e/3.jpg"});
    draft_text_test_set_image(&fixture->images[1],
                              &(draft_text_test_image_spec){10, "portrait", "https://media.club.example/e/1.jpg"});
    draft_text_test_set_image(&fixture->images[2],
                              &(draft_text_test_image_spec){50, "fifth", "https://media.club.example/e/5.jpg"});
    draft_text_test_set_image(&fixture->images[3],
                              &(draft_text_test_image_spec){20, "square", "https://media.club.example/e/2.jpg"});
    draft_text_test_set_image(&fixture->images[4],
                              &(draft_text_test_image_spec){40, "fourth", "https://media.club.example/e/4.jpg"});
}

static void draft_text_test_init(draft_text_test_fixture *fixture) {
    memset(fixture, 0, sizeof *fixture);
    memcpy(fixture->input.event_id, DRAFT_TEXT_TEST_EVENT_ID, sizeof DRAFT_TEXT_TEST_EVENT_ID);
    fixture->input.has_core = 1u;
    fixture->input.start_utc = 1800000000;
    fixture->input.end_utc = 1800003600;
    fixture->input.brand = 3u;
    fixture->input.extra_brands = 5u;
    fixture->input.status = 1u;
    fixture->input.kind = 2u;
    fixture->input.flags = 1u;
    fixture->input.name = draft_text_test_slice("Lantern Night", CALENDAR_TEXT_MAX);
    fixture->input.slug = draft_text_test_slice("lantern-night", CALENDAR_TEXT_MAX);
    fixture->input.has_content = 1u;
    fixture->input.djs = draft_text_test_slice("DJ North\nDJ South", CALENDAR_DJS_MAX);
    fixture->input.description_en = draft_text_test_slice("Full EN", CALENDAR_DESCRIPTION_EN_MAX);
    fixture->input.description_bg = draft_text_test_slice("Full BG", CALENDAR_DESCRIPTION_BG_MAX);
    fixture->input.short_description_en = draft_text_test_slice("Short EN", CALENDAR_SHORT_DESCRIPTION_EN_MAX);
    fixture->input.short_description_bg = draft_text_test_slice("Short BG", CALENDAR_SHORT_DESCRIPTION_BG_MAX);
    fixture->input.dress_code = draft_text_test_slice("Dark", CALENDAR_DRESS_CODE_MAX);
    fixture->input.dress_code_bg = draft_text_test_slice("Cherno", CALENDAR_DRESS_CODE_BG_MAX);
    fixture->input.dj_name_cap = CALENDAR_DJ_NAME_MAX;
    draft_text_test_fill_tickets(fixture);
    draft_text_test_fill_images(fixture);
    fixture->input.context = fixture;
    fixture->input.ticket_of = draft_text_test_ticket_of;
    fixture->input.image_of = draft_text_test_image_of;
}

static void draft_text_t_constants_pinned_by_value(ctest_t *test) {
    CHECK_EQ_U64(test, DRAFT_TEXT_SUFFIX_MAX, 256);
    CHECK_EQ_U64(test, DRAFT_TEXT_TICKETS_MAX, 16);
    CHECK_EQ_U64(test, DRAFT_TEXT_IMAGES_MAX, 16);
    CHECK_EQ_U64(test, EDITORIAL_TEXT_MAX, 8192);
    CHECK_EQ_U64(test, EDITORIAL_IMAGES_BYTES, 128);
}

static void draft_text_t_assemble_bg_matches_pinned_text(ctest_t *test) {
    static draft_text_test_fixture fixture;
    static const char expected[] =
        "Lantern Night\n\nShort BG\n\nFull BG\n\nLineup: DJ North, DJ South\n\n"
        "Dress code: Cherno\n\nTickets:\n- Gost: free\n- Masa: 15.50 EUR (per couple)\n\n"
        "Cut: djs, description_bg";
    static char text[EDITORIAL_TEXT_MAX];
    static char suffix[DRAFT_TEXT_SUFFIX_MAX];
    uint16_t length;
    draft_text_test_init(&fixture);
    fixture.input.cut_mask = 5u;
    length = draft_text_assemble(&fixture.input, "bg", text, suffix);
    CHECK_EQ_U64(test, length, 160);
    CHECK_EQ_STR(test, text, expected);
    CHECK_EQ_STR(test, suffix, "Cut: djs, description_bg");
}

static void draft_text_t_assemble_en_uses_english_fields(ctest_t *test) {
    static draft_text_test_fixture fixture;
    static char text[EDITORIAL_TEXT_MAX];
    static char suffix[DRAFT_TEXT_SUFFIX_MAX];
    draft_text_test_init(&fixture);
    fixture.input.cut_mask = 1u;
    CHECK_EQ_U64(test, draft_text_assemble(&fixture.input, "en", text, suffix), 144);
    CHECK(test, strstr(text, "Short EN") != NULL && strstr(text, "Full EN") != NULL);
    CHECK(test, strstr(text, "Dress code: Dark") != NULL && strstr(text, "Full BG") == NULL);
    CHECK_EQ_STR(test, suffix, "Cut: djs");
}

static void draft_text_t_assemble_clamps_text_and_keeps_cut_suffix(ctest_t *test) {
    static draft_text_test_fixture fixture;
    static char body[CALENDAR_DESCRIPTION_BG_MAX];
    static char text[EDITORIAL_TEXT_MAX];
    static char suffix[DRAFT_TEXT_SUFFIX_MAX];
    uint16_t length;
    memset(&fixture, 0, sizeof fixture);
    memset(body, 'a', sizeof body);
    fixture.input.context = &fixture;
    fixture.input.ticket_of = draft_text_test_ticket_of;
    fixture.input.image_of = draft_text_test_image_of;
    fixture.input.has_content = 1u;
    fixture.input.cut_mask = 261u;
    fixture.input.description_bg =
        (draft_text_slice){body, CALENDAR_DESCRIPTION_BG_MAX, CALENDAR_DESCRIPTION_BG_MAX};
    length = draft_text_assemble(&fixture.input, "bg", text, suffix);
    CHECK_EQ_U64(test, length, 8192);
    CHECK_EQ_STR(test, suffix, "Cut: djs, description_bg, images");
    CHECK(test, strstr(text, "Cut: djs, description_bg, images") != NULL);
}

static void draft_text_t_assemble_omits_empty_sections_and_formats_ticket_fallback(ctest_t *test) {
    static draft_text_test_fixture fixture;
    static char text[EDITORIAL_TEXT_MAX];
    static char suffix[DRAFT_TEXT_SUFFIX_MAX];
    memset(&fixture, 0, sizeof fixture);
    fixture.input.context = &fixture;
    fixture.input.ticket_of = draft_text_test_ticket_of;
    fixture.input.image_of = draft_text_test_image_of;
    fixture.input.has_content = 1u;
    fixture.input.has_tickets = 1u;
    fixture.input.ticket_count = 1u;
    fixture.input.ticket_row_bytes = sizeof(calendar_ticket_row);
    draft_text_test_set_ticket(&fixture.tickets[0], &(draft_text_test_ticket_spec){0, 1, "", ""});
    CHECK_EQ_U64(test, draft_text_assemble(&fixture.input, "en", text, suffix), 36);
    CHECK_EQ_STR(test, text, "Tickets:\n- ticket: free (per couple)");
    CHECK_EQ_STR(test, suffix, "");
}

static void draft_text_t_assemble_refuses_null_arguments(ctest_t *test) {
    static draft_text_test_fixture fixture;
    static char text[EDITORIAL_TEXT_MAX];
    static char suffix[DRAFT_TEXT_SUFFIX_MAX];
    draft_text_test_init(&fixture);
    CHECK_EQ_U64(test, draft_text_assemble(NULL, "en", text, suffix), 0);
    CHECK_EQ_U64(test, draft_text_assemble(&fixture.input, NULL, text, suffix), 0);
    CHECK_EQ_U64(test, draft_text_assemble(&fixture.input, "en", NULL, suffix), 0);
    CHECK_EQ_U64(test, draft_text_assemble(&fixture.input, "en", text, NULL), 0);
}

static void draft_text_t_source_hash_bg_matches_pinned_vector(ctest_t *test) {
    static draft_text_test_fixture fixture;
    static const uint8_t expected[32] = {
        0x4eu, 0xf4u, 0xd1u, 0x72u, 0xb4u, 0x60u, 0x0du, 0x90u,
        0xd9u, 0x10u, 0xb9u, 0x40u, 0x45u, 0x01u, 0xcbu, 0xdbu,
        0x76u, 0xa1u, 0xafu, 0x79u, 0xb4u, 0x8cu, 0x90u, 0xb5u,
        0x29u, 0x6au, 0xd8u, 0x9du, 0x7du, 0x26u, 0xa5u, 0x95u
    };
    uint8_t actual[32] = {0};
    draft_text_test_init(&fixture);
    fixture.input.cut_mask = 5u;
    CHECK(test, draft_text_source_hash(&fixture.input, "bg", actual));
    CHECK_EQ_MEM(test, actual, 32u, expected, 32u);
}

static void draft_text_t_source_hash_en_matches_pinned_vector(ctest_t *test) {
    static draft_text_test_fixture fixture;
    static const uint8_t expected[32] = {
        0xefu, 0x2cu, 0x14u, 0x21u, 0xa0u, 0xa8u, 0xcbu, 0x32u,
        0x16u, 0xc3u, 0x61u, 0x36u, 0x1fu, 0xaeu, 0xfeu, 0x83u,
        0x34u, 0xedu, 0xdau, 0x72u, 0x87u, 0xa3u, 0x9bu, 0xe4u,
        0x5du, 0x32u, 0xc9u, 0xb5u, 0x6au, 0xf6u, 0x84u, 0x82u
    };
    uint8_t actual[32] = {0};
    draft_text_test_init(&fixture);
    fixture.input.cut_mask = 1u;
    CHECK(test, draft_text_source_hash(&fixture.input, "en", actual));
    CHECK_EQ_MEM(test, actual, 32u, expected, 32u);
}

static void draft_text_t_source_hash_changes_on_image_url_change(ctest_t *test) {
    static draft_text_test_fixture fixture;
    uint8_t first[32];
    uint8_t second[32];
    draft_text_test_init(&fixture);
    fixture.input.cut_mask = 1u;
    CHECK(test, draft_text_source_hash(&fixture.input, "en", first));
    draft_text_test_set_image(&fixture.images[0],
                              &(draft_text_test_image_spec){30, "third", "https://media.club.example/e/9.jpg"});
    CHECK(test, draft_text_source_hash(&fixture.input, "en", second));
    CHECK(test, memcmp(first, second, 32u) != 0);
}

static void draft_text_t_source_hash_refuses_bad_arguments(ctest_t *test) {
    static draft_text_test_fixture fixture;
    uint8_t actual[32];
    memset(actual, 0xAA, sizeof actual);
    draft_text_test_init(&fixture);
    CHECK(test, !draft_text_source_hash(NULL, "en", actual));
    CHECK(test, !draft_text_source_hash(&fixture.input, NULL, actual));
    CHECK(test, !draft_text_source_hash(&fixture.input, "en", NULL));
    CHECK(test, !draft_text_source_hash(&fixture.input, "EN", actual));
    CHECK_EQ_U64(test, actual[0], 0xAAu);
}

static void draft_text_t_source_hash_handles_empty_input(ctest_t *test) {
    draft_text_input input = {0};
    uint8_t first[32];
    uint8_t second[32];
    input.ticket_of = draft_text_test_ticket_of;
    input.image_of = draft_text_test_image_of;
    CHECK(test, draft_text_source_hash(&input, "en", first));
    CHECK(test, draft_text_source_hash(&input, "en", second));
    CHECK_EQ_MEM(test, first, 32u, second, 32u);
}

static void draft_text_t_select_images_orders_and_pads_variants(ctest_t *test) {
    static draft_text_test_fixture fixture;
    char out[EDITORIAL_IMAGES_BYTES] = {0};
    uint8_t ordered[DRAFT_TEXT_IMAGES_MAX] = {0};
    draft_text_test_init(&fixture);
    CHECK_EQ_U64(test, draft_text_select_images(&fixture.input, out, ordered), 4);
    CHECK_EQ_U64(test, ordered[0], 1);
    CHECK_EQ_U64(test, ordered[1], 3);
    CHECK_EQ_U64(test, ordered[2], 0);
    CHECK_EQ_U64(test, ordered[3], 4);
    CHECK_EQ_STR(test, out, "portrait");
    CHECK_EQ_STR(test, out + 32, "square");
    CHECK_EQ_STR(test, out + 64, "third");
    CHECK_EQ_STR(test, out + 96, "fourth");
    CHECK_EQ_U64(test, out[127], 0);
}

static void draft_text_t_select_images_skips_invalid_variants(ctest_t *test) {
    static draft_text_test_fixture fixture;
    char out[EDITORIAL_IMAGES_BYTES] = {0};
    uint8_t ordered[DRAFT_TEXT_IMAGES_MAX] = {0};
    draft_text_test_init(&fixture);
    draft_text_test_set_image(&fixture.images[3],
                              &(draft_text_test_image_spec){20, "Square", "https://media.club.example/e/2.jpg"});
    CHECK_EQ_U64(test, draft_text_select_images(&fixture.input, out, ordered), 4);
    CHECK_EQ_STR(test, out + 32, "third");
    CHECK_EQ_STR(test, out + 64, "fourth");
    CHECK_EQ_STR(test, out + 96, "fifth");
}

static void draft_text_t_select_images_refuses_null_view_and_zeroes_output(ctest_t *test) {
    static draft_text_test_fixture fixture;
    char out[EDITORIAL_IMAGES_BYTES];
    uint8_t ordered[DRAFT_TEXT_IMAGES_MAX] = {0};
    memset(out, 0xAA, sizeof out);
    draft_text_test_init(&fixture);
    CHECK_EQ_U64(test, draft_text_select_images(NULL, out, ordered), 0);
    CHECK_EQ_U64(test, out[0], 0);
    CHECK_EQ_U64(test, out[127], 0);
    CHECK_EQ_U64(test, draft_text_select_images(&fixture.input, NULL, ordered), 0);
    CHECK_EQ_U64(test, draft_text_select_images(&fixture.input, out, NULL), 0);
}

static void draft_text_t_value_narrowing_clamps_and_truncates(ctest_t *test) {
    CHECK_EQ_U64(test, drafting_u8_of(0x1ABu), 0xABu);
    CHECK_EQ_U64(test, drafting_u16_of(0x12345u), 0x2345u);
    CHECK_EQ_U64(test, drafting_u32_from_size(0x123456789ULL), UINT32_MAX);
    CHECK_EQ_U64(test, drafting_u32_from_size(77u), 77u);
    CHECK_EQ_U64(test, drafting_time_us_to_utc(0), 0);
    CHECK_EQ_U64(test, drafting_time_us_to_utc(1500000), 1);
    CHECK_EQ_U64(test, drafting_time_us_to_utc(-1), -1);
    CHECK_EQ_U64(test, drafting_time_us_to_utc(-1000001), -2);
}

static void draft_text_t_zero_check_scans_all_bytes(ctest_t *test) {
    static const uint8_t zeros[4] = {0, 0, 0, 0};
    static const uint8_t tail[4] = {0, 0, 1, 0};
    CHECK(test, drafting_is_zero(zeros, sizeof zeros));
    CHECK(test, !drafting_is_zero(tail, sizeof tail));
    CHECK(test, drafting_is_zero(NULL, 0));
}

static void draft_text_t_language_checks_accept_lowercase_pair_and_bg(ctest_t *test) {
    CHECK(test, drafting_valid_lang("en"));
    CHECK(test, drafting_valid_lang("bg"));
    CHECK(test, !drafting_valid_lang("EN"));
    CHECK(test, !drafting_valid_lang("e1"));
    CHECK(test, drafting_is_bg("bg"));
    CHECK(test, !drafting_is_bg("en"));
    CHECK(test, !drafting_is_bg(NULL));
}

static void draft_text_t_variant_accepts_lowercase_digits_dash_up_to_32(ctest_t *test) {
    static const char longest[32] = "abcdefghijklmnopqrstuvwxyz012345";
    static const char too_long[33] = "abcdefghijklmnopqrstuvwxyz0123456";
    CHECK(test, drafting_valid_variant("portrait", 8));
    CHECK(test, drafting_valid_variant("a-1", 3));
    CHECK(test, drafting_valid_variant(longest, 32));
    CHECK(test, !drafting_valid_variant(too_long, 33));
    CHECK(test, !drafting_valid_variant("Square", 6));
    CHECK(test, !drafting_valid_variant("", 0));
    CHECK(test, !drafting_valid_variant(NULL, 1));
}

static void draft_text_t_tail_check_matches_length_and_nonnull(ctest_t *test) {
    static const uint8_t bytes[4] = {1, 2, 3, 4};
    CHECK(test, drafting_valid_tail(0, (ev_bytes){NULL, 0, 0}));
    CHECK(test, drafting_valid_tail(4, (ev_bytes){bytes, 4, 0}));
    CHECK(test, !drafting_valid_tail(4, (ev_bytes){bytes, 3, 0}));
    CHECK(test, !drafting_valid_tail(4, (ev_bytes){NULL, 4, 0}));
}

CTEST_SUITE("draft_text",
            {"constants_pinned_by_value", draft_text_t_constants_pinned_by_value},
            {"assemble_bg_matches_pinned_text", draft_text_t_assemble_bg_matches_pinned_text},
            {"assemble_en_uses_english_fields", draft_text_t_assemble_en_uses_english_fields},
            {"assemble_clamps_text_and_keeps_cut_suffix",
             draft_text_t_assemble_clamps_text_and_keeps_cut_suffix},
            {"assemble_omits_empty_sections_and_formats_ticket_fallback",
             draft_text_t_assemble_omits_empty_sections_and_formats_ticket_fallback},
            {"assemble_refuses_null_arguments", draft_text_t_assemble_refuses_null_arguments},
            {"source_hash_bg_matches_pinned_vector", draft_text_t_source_hash_bg_matches_pinned_vector},
            {"source_hash_en_matches_pinned_vector", draft_text_t_source_hash_en_matches_pinned_vector},
            {"source_hash_changes_on_image_url_change",
             draft_text_t_source_hash_changes_on_image_url_change},
            {"source_hash_refuses_bad_arguments", draft_text_t_source_hash_refuses_bad_arguments},
            {"source_hash_handles_empty_input", draft_text_t_source_hash_handles_empty_input},
            {"select_images_orders_and_pads_variants", draft_text_t_select_images_orders_and_pads_variants},
            {"select_images_skips_invalid_variants", draft_text_t_select_images_skips_invalid_variants},
            {"select_images_refuses_null_view_and_zeroes_output",
             draft_text_t_select_images_refuses_null_view_and_zeroes_output},
            {"value_narrowing_clamps_and_truncates", draft_text_t_value_narrowing_clamps_and_truncates},
            {"zero_check_scans_all_bytes", draft_text_t_zero_check_scans_all_bytes},
            {"language_checks_accept_lowercase_pair_and_bg",
             draft_text_t_language_checks_accept_lowercase_pair_and_bg},
            {"variant_accepts_lowercase_digits_dash_up_to_32",
             draft_text_t_variant_accepts_lowercase_digits_dash_up_to_32},
            {"tail_check_matches_length_and_nonnull", draft_text_t_tail_check_matches_length_and_nonnull})
