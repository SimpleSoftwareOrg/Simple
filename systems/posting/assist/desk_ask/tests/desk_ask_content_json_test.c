#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static posting_content_state desk_ask_cj_state;
static char desk_ask_cj_out[8192];
static char desk_ask_cj_out_two[8192];
static uint8_t desk_ask_cj_pub[16];
static uint8_t desk_ask_cj_post[16];
static uint8_t desk_ask_cj_event[16];

static void desk_ask_cj_seed_base(const char *text, const char lang[2], uint8_t with_event) {
    posting_content_post *post = &desk_ask_cj_state.posts[0];
    posting_content_pub *pub = &desk_ask_cj_state.pubs[0];
    size_t tlen = strlen(text);
    memset(&desk_ask_cj_state, 0, sizeof desk_ask_cj_state);
    desk_ask_bench_id(desk_ask_cj_post, 0x10u, 1u);
    desk_ask_bench_id(desk_ask_cj_event, 0x20u, 1u);
    desk_ask_bench_id(desk_ask_cj_pub, 0x30u, 1u);
    memcpy(post->post_id, desk_ask_cj_post, 16u);
    memcpy(post->event_id, desk_ask_cj_event, 16u);
    post->revision = 1u;
    post->text_bytes = (uint16_t)tlen;
    post->channel = 7u;
    post->lang[0] = lang[0];
    post->lang[1] = lang[1];
    post->state = EDITORIAL_POST_SCHEDULED_STATE;
    post->used = 1u;
    if (tlen > 0u) memcpy(post->text, text, tlen);
    memcpy(pub->pub_id, desk_ask_cj_pub, 16u);
    memcpy(pub->post_id, desk_ask_cj_post, 16u);
    pub->revision = 1u;
    pub->channel = 7u;
    pub->mode = EDITORIAL_MODE_DESK;
    pub->used = 1u;
    if (with_event != 0u) {
        posting_content_event *item = &desk_ask_cj_state.events[0];
        memcpy(item->event_id, desk_ask_cj_event, 16u);
        item->used = 1u;
    }
}

static void desk_ask_cj_set_str(char *dst, uint16_t *dst_len, const char *src) {
    size_t len = strlen(src);
    memcpy(dst, src, len);
    *dst_len = (uint16_t)len;
}

static void desk_ask_cj_set_zone_utc2_dst3(void) {
    desk_ask_cj_state.has_zone = 1u;
    desk_ask_cj_state.zone = (editorial_rule_zone_set){
        .std_offset_s = 7200, .dst_offset_s = 10800,
        .dst_start_month = 3u, .dst_start_hour_utc = 1u,
        .dst_end_month = 10u, .dst_end_hour_utc = 1u};
}

static void desk_ask_cj_seed_full_event(int64_t start_utc, int64_t end_utc) {
    posting_content_event *item = &desk_ask_cj_state.events[0];
    item->has_core = 1u;
    item->start_utc = start_utc;
    item->end_utc = end_utc;
    item->has_name = 1u;
    item->name_len = 11u;
    memcpy(item->name, "Winter Show", 11u);
    item->has_content = 1u;
    desk_ask_cj_set_str(item->short_description_en, &item->short_description_en_bytes, "Short EN");
    desk_ask_cj_set_str(item->short_description_bg, &item->short_description_bg_bytes, "Short BG");
    desk_ask_cj_set_str(item->djs, &item->djs_bytes, "DJ One\nDJ Two");
    desk_ask_cj_set_str(item->dress_code, &item->dress_code_bytes, "Smart casual");
    desk_ask_cj_set_str(item->dress_code_bg, &item->dress_code_bg_bytes, "Dress BG");
    item->has_tickets = 1u;
    item->tickets_count = 3u;
    item->tickets[0] = (posting_event_ticket){.price = 0, .en_len = 5u, .bg_len = 4u};
    memcpy(item->tickets[0].name_en, "Guest", 5u);
    memcpy(item->tickets[0].name_bg, "Gost", 4u);
    item->tickets[1] = (posting_event_ticket){.price = 1505, .per_couple = 1u, .en_len = 4u, .bg_len = 4u};
    memcpy(item->tickets[1].name_en, "Pass", 4u);
    memcpy(item->tickets[1].name_bg, "Karta", 4u);
    item->tickets[2] = (posting_event_ticket){.price = 2000};
}

static void t_desk_ask_cj_all_fields_and_local_offsets(ctest_t *test) {
    static const char expected[] =
        "{\"title\":\"Winter Show\",\"short_text\":\"Short EN\",\"body_text\":\"Full post\","
        "\"event_date\":\"2027-01-16\",\"event_time\":\"21:30-03:30\","
        "\"lineup\":\"DJ One\\nDJ Two\",\"dress_code\":\"Smart casual\","
        "\"ticket_note\":\"Guest: free\\nPass: 15.05 EUR (per couple)\\nticket: 20.00 EUR\"}";
    desk_ask_content_result res;
    desk_ask_cj_seed_base("Full post", "en", 1u);
    desk_ask_cj_seed_full_event(1800127800, 1800149400);
    desk_ask_cj_set_zone_utc2_dst3();
    res = desk_ask_build_content_json(&desk_ask_cj_state, desk_ask_cj_pub, desk_ask_cj_out, sizeof desk_ask_cj_out);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.field_count, 8u);
    CHECK_EQ_U64(test, res.bytes, sizeof expected - 1u);
    CHECK_EQ_MEM(test, desk_ask_cj_out, res.bytes, expected, sizeof expected - 1u);
    desk_ask_cj_seed_full_event(1815766200, 1815787800);
    res = desk_ask_build_content_json(&desk_ask_cj_state, desk_ask_cj_pub, desk_ask_cj_out, sizeof desk_ask_cj_out);
    CHECK_EQ_U64(test, res.status, 0u);
    desk_ask_cj_out[res.bytes] = '\0';
    CHECK(test, strstr(desk_ask_cj_out, "\"event_date\":\"2027-07-16\"") != NULL);
    CHECK(test, strstr(desk_ask_cj_out, "\"event_time\":\"22:30-04:30\"") != NULL);
}

static void t_desk_ask_cj_bg_language_selects_bg_sources(ctest_t *test) {
    desk_ask_content_result res;
    desk_ask_cj_seed_base("Body BG", "bg", 1u);
    desk_ask_cj_seed_full_event(1800127800, 1800149400);
    desk_ask_cj_state.events[0].tickets[1].bg_len = 5u;
    memcpy(desk_ask_cj_state.events[0].tickets[1].name_bg, "Karta", 5u);
    res = desk_ask_build_content_json(&desk_ask_cj_state, desk_ask_cj_pub, desk_ask_cj_out, sizeof desk_ask_cj_out);
    CHECK_EQ_U64(test, res.status, 0u);
    desk_ask_cj_out[res.bytes] = '\0';
    CHECK(test, strstr(desk_ask_cj_out, "\"short_text\":\"Short BG\"") != NULL);
    CHECK(test, strstr(desk_ask_cj_out, "\"dress_code\":\"Dress BG\"") != NULL);
    CHECK(test, strstr(desk_ask_cj_out, "Gost: free\\nKarta: 15.05 EUR (per couple)") != NULL);
    CHECK(test, strstr(desk_ask_cj_out, "event_url") == NULL);
}

static void t_desk_ask_cj_absent_sources_and_end_time(ctest_t *test) {
    desk_ask_content_result res;
    uint8_t missing_pub[16];
    desk_ask_bench_id(missing_pub, 0x39u, 9u);
    desk_ask_cj_seed_base("Only body", "en", 0u);
    res = desk_ask_build_content_json(&desk_ask_cj_state, desk_ask_cj_pub, desk_ask_cj_out, sizeof desk_ask_cj_out);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.field_count, 1u);
    CHECK_EQ_MEM(test, desk_ask_cj_out, res.bytes, "{\"body_text\":\"Only body\"}", 25u);
    desk_ask_cj_seed_base("", "en", 0u);
    res = desk_ask_build_content_json(&desk_ask_cj_state, desk_ask_cj_pub, desk_ask_cj_out, sizeof desk_ask_cj_out);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.field_count, 0u);
    CHECK_EQ_MEM(test, desk_ask_cj_out, res.bytes, "{}", 2u);
    desk_ask_cj_seed_base("Start only", "en", 1u);
    desk_ask_cj_state.events[0].has_core = 1u;
    desk_ask_cj_state.events[0].start_utc = 1800127800;
    desk_ask_cj_state.events[0].end_utc = 1800127800;
    res = desk_ask_build_content_json(&desk_ask_cj_state, desk_ask_cj_pub, desk_ask_cj_out, sizeof desk_ask_cj_out);
    CHECK_EQ_U64(test, res.status, 0u);
    desk_ask_cj_out[res.bytes] = '\0';
    CHECK(test, strstr(desk_ask_cj_out, "\"event_time\":\"19:30\"") != NULL);
    CHECK_EQ_U64(test, desk_ask_build_content_json(&desk_ask_cj_state, missing_pub, desk_ask_cj_out, 8192u).status, 1u);
    CHECK_EQ_U64(test, desk_ask_build_content_json(NULL, desk_ask_cj_pub, desk_ask_cj_out, 8192u).status, 4u);
}

static void t_desk_ask_cj_escapes_quote_backslash_newline_tab(ctest_t *test) {
    static const char body[] = "Line \"1\"\nPath\\to\tEnd";
    static const char expected[] = "{\"body_text\":\"Line \\\"1\\\"\\nPath\\\\to\\tEnd\"}";
    desk_ask_content_result res;
    desk_ask_cj_seed_base(body, "en", 0u);
    res = desk_ask_build_content_json(&desk_ask_cj_state, desk_ask_cj_pub, desk_ask_cj_out, sizeof desk_ask_cj_out);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.bytes, sizeof expected - 1u);
    CHECK_EQ_MEM(test, desk_ask_cj_out, res.bytes, expected, sizeof expected - 1u);
}

static void t_desk_ask_cj_exact_8192_bound_and_8193_refused(ctest_t *test) {
    desk_ask_content_result res;
    posting_content_post *post = &desk_ask_cj_state.posts[0];
    desk_ask_cj_seed_base("a", "en", 0u);
    memset(post->text, 'a', 8176u);
    post->text_bytes = 8176u;
    res = desk_ask_build_content_json(&desk_ask_cj_state, desk_ask_cj_pub, desk_ask_cj_out, sizeof desk_ask_cj_out);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.bytes, 8192u);
    post->text[8176] = 'b';
    post->text_bytes = 8177u;
    res = desk_ask_build_content_json(&desk_ask_cj_state, desk_ask_cj_pub, desk_ask_cj_out, sizeof desk_ask_cj_out);
    CHECK_EQ_U64(test, res.status, 3u);
    CHECK_EQ_U64(test, res.bytes, 0u);
    memset(post->text, '"', 4090u);
    post->text_bytes = 4090u;
    res = desk_ask_build_content_json(&desk_ask_cj_state, desk_ask_cj_pub, desk_ask_cj_out, sizeof desk_ask_cj_out);
    CHECK_EQ_U64(test, res.status, 3u);
    res = desk_ask_build_content_json(&desk_ask_cj_state, desk_ask_cj_pub, desk_ask_cj_out, 10u);
    CHECK_EQ_U64(test, res.status, 3u);
}

static void desk_ask_cj_seed_bad_fields(void) {
    static const unsigned char body_bytes[] = {
        'a', '\r', 0x7Fu, 0xE2u, 0x80u, 0xAEu,
        0xC2u, 0x85u, 0xE2u, 0x81u, 0xA9u, 0xC0u, 0x80u};
    posting_content_post *post = &desk_ask_cj_state.posts[0];
    posting_content_event *item = &desk_ask_cj_state.events[0];
    desk_ask_cj_seed_base("x", "en", 1u);
    memcpy(post->text, body_bytes, sizeof body_bytes);
    post->text_bytes = (uint16_t)sizeof body_bytes;
    item->has_name = 1u;
    item->name[0] = 'T';
    item->name[1] = (char)0xC2u;
    item->name[2] = (char)0x9Fu;
    item->name_len = 3u;
    item->has_content = 1u;
    item->djs[0] = (char)0x01u;
    item->djs_bytes = 1u;
    item->dress_code[0] = (char)0xEDu;
    item->dress_code[1] = (char)0xA0u;
    item->dress_code[2] = (char)0x80u;
    item->dress_code_bytes = 3u;
}

static void t_desk_ask_cj_counts_untypeable_across_fields(ctest_t *test) {
    posting_content_post *post = &desk_ask_cj_state.posts[0];
    posting_content_event *item = &desk_ask_cj_state.events[0];
    desk_ask_content_result res;
    desk_ask_cj_seed_bad_fields();
    res = desk_ask_build_content_json(&desk_ask_cj_state, desk_ask_cj_pub, desk_ask_cj_out, sizeof desk_ask_cj_out);
    CHECK_EQ_U64(test, res.status, 2u);
    CHECK_EQ_U64(test, res.untypeable_count, 12u);
    memset(post->text, 'z', 8190u);
    post->text[8190] = '\r';
    post->text[8191] = 0x7Fu;
    post->text_bytes = 8192u;
    item->has_name = 0u;
    item->has_content = 0u;
    res = desk_ask_build_content_json(&desk_ask_cj_state, desk_ask_cj_pub, desk_ask_cj_out, sizeof desk_ask_cj_out);
    CHECK_EQ_U64(test, res.status, 2u);
    CHECK_EQ_U64(test, res.untypeable_count, 2u);
}

static void t_desk_ask_cj_deterministic_and_corrupt_lengths(ctest_t *test) {
    desk_ask_content_result first_res;
    desk_ask_content_result second_res;
    uint8_t hash_one[32];
    uint8_t hash_two[32];
    desk_ask_cj_seed_base("Same copy", "en", 1u);
    desk_ask_cj_seed_full_event(1800127800, 1800149400);
    desk_ask_cj_set_zone_utc2_dst3();
    first_res = desk_ask_build_content_json(&desk_ask_cj_state, desk_ask_cj_pub,
                                            desk_ask_cj_out, sizeof desk_ask_cj_out);
    second_res = desk_ask_build_content_json(&desk_ask_cj_state, desk_ask_cj_pub,
                                             desk_ask_cj_out_two, sizeof desk_ask_cj_out_two);
    CHECK_EQ_U64(test, first_res.status, 0u);
    CHECK_EQ_U64(test, second_res.status, 0u);
    CHECK_EQ_MEM(test, desk_ask_cj_out, first_res.bytes, desk_ask_cj_out_two, second_res.bytes);
    CHECK(test, sha256_of(desk_ask_cj_out, first_res.bytes, hash_one));
    CHECK(test, sha256_of(desk_ask_cj_out_two, second_res.bytes, hash_two));
    CHECK_EQ_MEM(test, hash_one, 32u, hash_two, 32u);
    desk_ask_cj_state.events[0].name_len = 90u;
    desk_ask_cj_state.events[0].djs_bytes = 2000u;
    desk_ask_cj_state.events[0].tickets_count = 30u;
    first_res = desk_ask_build_content_json(&desk_ask_cj_state, desk_ask_cj_pub,
                                            desk_ask_cj_out, sizeof desk_ask_cj_out);
    CHECK_EQ_U64(test, first_res.status, 0u);
    CHECK_EQ_U64(test, first_res.field_count, 5u);
}

CTEST_SUITE("desk_ask_content_json",
            {"all_fields_and_local_offsets", t_desk_ask_cj_all_fields_and_local_offsets},
            {"bg_language_selects_bg_sources", t_desk_ask_cj_bg_language_selects_bg_sources},
            {"absent_sources_and_end_time", t_desk_ask_cj_absent_sources_and_end_time},
            {"escapes_quote_backslash_newline_tab", t_desk_ask_cj_escapes_quote_backslash_newline_tab},
            {"exact_8192_bound_and_8193_refused", t_desk_ask_cj_exact_8192_bound_and_8193_refused},
            {"counts_untypeable_across_fields", t_desk_ask_cj_counts_untypeable_across_fields},
            {"deterministic_and_corrupt_lengths", t_desk_ask_cj_deterministic_and_corrupt_lengths})
