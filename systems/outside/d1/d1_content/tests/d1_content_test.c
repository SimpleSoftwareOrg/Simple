#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_content/d1_content.h"

static d1_content content;
static d1_content_base bench_base;
static d1_content_base extra_base;
static d1_content_ticket_row ticket_first;
static d1_content_ticket_row ticket_second;
static d1_content_image_row image_row;
static char text_tail[D1_CONTENT_TAIL_MAX];
static char ticket_tail[D1_CONTENT_TICKETS_TAIL_MAX];
static char image_tail[D1_CONTENT_IMAGES_TAIL_MAX];
static char scratch[8192];

static void set_base(d1_content_base *base, const char *url) {
    d1_image_base_set fixed;
    ev_bytes tail = {0};
    memset(&fixed, 0, sizeof fixed);
    fixed.url_len = (uint16_t)strlen(url);
    tail.bytes = (const unsigned char *)url;
    tail.len = fixed.url_len;
    d1_content_base_from(&fixed, tail, base);
}

static void feed_str(const d1_content_base *base, uint8_t column, const char *value) {
    jpull_tok_t tok = {.kind = JP_STRING, .text = core_str_from_cstr(value)};
    d1_content_value(&content, base, column, &tok);
}

static void feed_null(const d1_content_base *base, uint8_t column) {
    jpull_tok_t tok = {.kind = JP_NULL};
    d1_content_value(&content, base, column, &tok);
}

static void feed_num(const d1_content_base *base, uint8_t column, const char *value) {
    jpull_tok_t tok = {.kind = JP_NUMBER, .text = core_str_from_cstr(value)};
    d1_content_value(&content, base, column, &tok);
}

static void t_base_accepts_only_valid_https_urls(ctest_t *test) {
    set_base(&bench_base, "https://media.club.example/events/");
    CHECK_EQ_U64(test, bench_base.url_len, 34);
    set_base(&bench_base, "http://media.club.example/events/");
    CHECK_EQ_U64(test, bench_base.url_len, 0);
    set_base(&bench_base, "");
    CHECK_EQ_U64(test, bench_base.url_len, 0);
    set_base(&bench_base, "https://");
    CHECK_EQ_U64(test, bench_base.url_len, 0);
    CHECK(test, !d1_content_base_ok("https://bad host/a", 18));
    CHECK(test, !d1_content_base_ok("https://a.example/x", 257));
}

static void t_djs_trim_drop_empty_strip_breaks_and_cap(ctest_t *test) {
    d1_content_texts_put put;
    uint32_t used;
    set_base(&bench_base, "https://media.club.example/");
    d1_content_start(&content, &bench_base);
    (void)d1_content_key(&content, core_str_from_cstr("id"));
    feed_str(&bench_base, D1_CONTENT_COL_ID, "11111111-2222-4333-8444-000000000001");
    feed_str(&bench_base, D1_CONTENT_COL_DJS, "  DJ One , , DJ Two , ");
    used = d1_content_pack_texts(&content, &put, text_tail);
    CHECK_EQ_U64(test, used, 13);
    CHECK_EQ_U64(test, put.cut_fields, 0);
    CHECK_EQ_MEM(test, text_tail, used, "DJ One\nDJ Two", 13);
    d1_content_start(&content, &bench_base);
    (void)d1_content_key(&content, core_str_from_cstr("id"));
    feed_str(&bench_base, D1_CONTENT_COL_ID, "11111111-2222-4333-8444-000000000001");
    feed_str(&bench_base, D1_CONTENT_COL_DJS, "DJ\nOne, DJ Two");
    used = d1_content_pack_texts(&content, &put, text_tail);
    CHECK_EQ_U64(test, put.cut_fields, 1);
    CHECK_EQ_MEM(test, text_tail, used, "DJOne\nDJ Two", 12);
}

static void t_djs_caps_at_sixteen_names_and_sixty_four_bytes(ctest_t *test) {
    d1_content_texts_put put;
    size_t pos = 0;
    set_base(&bench_base, "https://media.club.example/");
    for (uint32_t index = 0; index < 17u; index++) {
        if (index > 0u) scratch[pos++] = ',';
        scratch[pos++] = 'A';
    }
    scratch[pos] = '\0';
    d1_content_start(&content, &bench_base);
    (void)d1_content_key(&content, core_str_from_cstr("id"));
    feed_str(&bench_base, D1_CONTENT_COL_ID, "11111111-2222-4333-8444-000000000001");
    feed_str(&bench_base, D1_CONTENT_COL_DJS, scratch);
    CHECK_EQ_U64(test, d1_content_pack_texts(&content, &put, text_tail), 31);
    CHECK_EQ_U64(test, put.cut_fields, 1);
    memset(scratch, 'z', 65);
    scratch[65] = '\0';
    d1_content_start(&content, &bench_base);
    (void)d1_content_key(&content, core_str_from_cstr("id"));
    feed_str(&bench_base, D1_CONTENT_COL_ID, "11111111-2222-4333-8444-000000000001");
    feed_str(&bench_base, D1_CONTENT_COL_DJS, scratch);
    CHECK_EQ_U64(test, d1_content_pack_texts(&content, &put, text_tail), 64);
    CHECK_EQ_U64(test, put.cut_fields, 1);
}

static void t_text_cuts_on_utf8_boundary_and_flags_malformed(ctest_t *test) {
    d1_content_texts_put put;
    set_base(&bench_base, "https://media.club.example/");
    for (size_t index = 0; index < 129u; index++) {
        scratch[index * 2u] = (char)0xD0;
        scratch[index * 2u + 1u] = (char)0x90;
    }
    scratch[258] = '\0';
    d1_content_start(&content, &bench_base);
    (void)d1_content_key(&content, core_str_from_cstr("id"));
    feed_str(&bench_base, D1_CONTENT_COL_ID, "11111111-2222-4333-8444-000000000001");
    feed_str(&bench_base, D1_CONTENT_COL_DRESS, scratch);
    feed_num(&bench_base, D1_CONTENT_COL_DESC_EN, "123");
    feed_null(&bench_base, D1_CONTENT_COL_DESC_BG);
    CHECK_EQ_U64(test, d1_content_pack_texts(&content, &put, text_tail), 256);
    CHECK_EQ_U64(test, put.dress_code_bytes, 256);
    CHECK_EQ_U64(test, put.description_en_bytes, 0);
    CHECK_EQ_U64(test, put.cut_fields, 34);
    scratch[255] = (char)0xD0;
    scratch[256] = (char)0x90;
    scratch[257] = '\0';
    memset(scratch, 'a', 255);
    d1_content_start(&content, &bench_base);
    feed_str(&bench_base, D1_CONTENT_COL_DRESS, scratch);
    CHECK_EQ_U64(test, d1_content_pack_texts(&content, &put, text_tail), 255);
    CHECK_EQ_U64(test, put.cut_fields, 32);
}

static void t_tickets_invert_per_person_sort_and_fallback_name(ctest_t *test) {
    d1_content_tickets_put put;
    const char *json =
        "[{\"name\":\"Couple\",\"name_en\":null,\"name_bg\":\"Двойка\",\"price\":5000,\"sort_order\":2,\"per_person\":null},"
        "{\"name\":\"Single\",\"name_en\":\"Single EN\",\"name_bg\":null,\"price\":2500,\"sort_order\":1,\"per_person\":1}]";
    set_base(&bench_base, "https://media.club.example/");
    d1_content_start(&content, &bench_base);
    (void)d1_content_key(&content, core_str_from_cstr("id"));
    feed_str(&bench_base, D1_CONTENT_COL_ID, "11111111-2222-4333-8444-000000000001");
    feed_str(&bench_base, D1_CONTENT_COL_TICKETS, json);
    d1_content_finish(&content);
    CHECK_EQ_U64(test, d1_content_pack_tickets(&content, &put, ticket_tail), 416);
    CHECK_EQ_U64(test, put.count, 2);
    CHECK_EQ_U64(test, put.cut, 0);
    memcpy(&ticket_first, ticket_tail, sizeof ticket_first);
    memcpy(&ticket_second, ticket_tail + sizeof ticket_first, sizeof ticket_second);
    CHECK_EQ_I64(test, ticket_first.price, 2500);
    CHECK_EQ_U64(test, ticket_first.per_couple, 0);
    CHECK_EQ_MEM(test, ticket_first.name_en, ticket_first.en_len, "Single EN", 9);
    CHECK_EQ_I64(test, ticket_second.price, 5000);
    CHECK_EQ_U64(test, ticket_second.per_couple, 1);
    CHECK_EQ_MEM(test, ticket_second.name_en, ticket_second.en_len, "Couple", 6);
}

static void t_images_join_base_drop_bad_and_skip_without_base(ctest_t *test) {
    d1_content_images_put put;
    const char *json =
        "[{\"variant\":\"BAD VAR\",\"storage_path\":\"skip.webp\",\"sort_order\":0},"
        "{\"variant\":\"portrait\",\"storage_path\":\"night.webp\",\"sort_order\":null}]";
    set_base(&bench_base, "https://media.club.example/events/");
    set_base(&extra_base, "");
    d1_content_start(&content, &bench_base);
    (void)d1_content_key(&content, core_str_from_cstr("id"));
    feed_str(&bench_base, D1_CONTENT_COL_ID, "11111111-2222-4333-8444-000000000001");
    feed_str(&bench_base, D1_CONTENT_COL_IMAGES, json);
    d1_content_finish(&content);
    CHECK_EQ_U64(test, d1_content_pack_images(&content, &put, image_tail), 296);
    CHECK_EQ_U64(test, put.count, 1);
    CHECK_EQ_U64(test, put.cut, 1);
    memcpy(&image_row, image_tail, sizeof image_row);
    CHECK_EQ_U64(test, image_row.order, 1);
    CHECK_EQ_MEM(test, image_row.variant, image_row.var_len, "portrait", 8);
    CHECK_EQ_MEM(test, image_row.url, image_row.url_len, "https://media.club.example/events/night.webp", 44);
    d1_content_start(&content, &extra_base);
    feed_str(&extra_base, D1_CONTENT_COL_IMAGES, json);
    CHECK_EQ_U64(test, d1_content_pack_images(&content, &put, image_tail), 0);
    CHECK_EQ_U64(test, put.count, 0);
    CHECK_EQ_U64(test, put.cut, 0);
}

static void t_seventeen_tickets_stop_at_sixteen_and_mark_cut(ctest_t *test) {
    d1_content_tickets_put tick_put;
    size_t pos = 0;
    set_base(&bench_base, "https://media.club.example/");
    scratch[pos++] = '[';
    for (uint32_t index = 0; index < 17u; index++) {
        const char *item = index == 0u ? "{\"price\":100}" : ",{\"price\":100}";
        size_t len = strlen(item);
        memcpy(scratch + pos, item, len);
        pos += len;
    }
    scratch[pos++] = ']';
    scratch[pos] = '\0';
    d1_content_start(&content, &bench_base);
    feed_str(&bench_base, D1_CONTENT_COL_TICKETS, scratch);
    CHECK_EQ_U64(test, d1_content_pack_tickets(&content, &tick_put, ticket_tail), 3328);
    CHECK_EQ_U64(test, tick_put.count, 16);
    CHECK_EQ_U64(test, tick_put.cut, 1);
}

static void t_seventeen_images_stop_at_sixteen_and_mark_cut(ctest_t *test) {
    d1_content_images_put img_put;
    size_t pos = 0;
    set_base(&bench_base, "https://media.club.example/");
    scratch[pos++] = '[';
    for (uint32_t index = 0; index < 17u; index++) {
        const char *item = index == 0u ? "{\"variant\":\"square\",\"storage_path\":\"a.webp\"}"
                                       : ",{\"variant\":\"square\",\"storage_path\":\"a.webp\"}";
        size_t len = strlen(item);
        memcpy(scratch + pos, item, len);
        pos += len;
    }
    scratch[pos++] = ']';
    scratch[pos] = '\0';
    d1_content_start(&content, &bench_base);
    feed_str(&bench_base, D1_CONTENT_COL_IMAGES, scratch);
    CHECK_EQ_U64(test, d1_content_pack_images(&content, &img_put, image_tail), 4736);
    CHECK_EQ_U64(test, img_put.count, 16);
    CHECK_EQ_U64(test, img_put.cut, 1);
}

CTEST_SUITE("d1_content",
            {"base_accepts_only_valid_https_urls", t_base_accepts_only_valid_https_urls},
            {"djs_trim_drop_empty_strip_breaks_and_cap", t_djs_trim_drop_empty_strip_breaks_and_cap},
            {"djs_caps_at_sixteen_names_and_sixty_four_bytes", t_djs_caps_at_sixteen_names_and_sixty_four_bytes},
            {"text_cuts_on_utf8_boundary_and_flags_malformed", t_text_cuts_on_utf8_boundary_and_flags_malformed},
            {"tickets_invert_per_person_sort_and_fallback_name", t_tickets_invert_per_person_sort_and_fallback_name},
            {"images_join_base_drop_bad_and_skip_without_base", t_images_join_base_drop_bad_and_skip_without_base},
            {"seventeen_tickets_stop_at_sixteen_and_mark_cut", t_seventeen_tickets_stop_at_sixteen_and_mark_cut},
            {"seventeen_images_stop_at_sixteen_and_mark_cut", t_seventeen_images_stop_at_sixteen_and_mark_cut})
