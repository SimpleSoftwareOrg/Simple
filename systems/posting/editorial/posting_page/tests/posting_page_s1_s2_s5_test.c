#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_page/posting_page.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static posting_content_state s12_content;
static posting_page_room s12_room;
static posting_page_show_room s12_show_room;
static posting_page_show_work s12_work;
static posting_parts s12_parts;
static posting_route_address s12_pic;
static posting_columns_show s12_built;
static posting_columns_waiting s12_wait_built;
static posting_page_ticket s12_tickets[17];
static posting_page_show_place s12_places[16];
static char s12_row_text[POSTING_PAGE_ROW_TEXT_BYTES];
static char s12_channel[POSTING_COLUMNS_CHANNEL_BYTES];
static char s12_beginning[POSTING_COLUMNS_BEGINNING_BYTES];
static char s12_moment[POSTING_PAGE_MOMENT_BYTES];
static char s12_lang[POSTING_PAGE_LANG_BYTES];
static char s12_prices[POSTING_PAGE_PRICES_MAX];
static char s12_ticket[POSTING_PAGE_TICKET_BYTES];
static char s12_pic_addr[4][256];
static char s12_place_chan[16][32];
static char s12_names[17][132];
static char s12_text[8192];
static char s12_url[512];
static char s12_kept[8000];
static char s12_sheet_buf[24576];
static char s12_hash[65];
static uint8_t s12_post_id[EDITORIAL_ID_BYTES];
static uint8_t s12_event_id[EDITORIAL_ID_BYTES];
static unsigned char s12_tail[65488];
static char s12_digits[ROWS_DIGITS_BYTES];

static void s12_reset(void) {
    memset(&s12_content, 0, sizeof s12_content);
    memset(&s12_parts, 0, sizeof s12_parts);
    memset(&s12_tickets, 0, sizeof s12_tickets);
    memset(s12_post_id, 0x11, EDITORIAL_ID_BYTES);
    memset(s12_event_id, 0x22, EDITORIAL_ID_BYTES);
    memcpy(s12_hash, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef", 65u);
    s12_room = (posting_page_room){
        .row_text = s12_row_text, .row_text_cap = sizeof s12_row_text,
        .channel = s12_channel, .channel_cap = sizeof s12_channel,
        .beginning = s12_beginning, .beginning_cap = sizeof s12_beginning,
        .moment = s12_moment, .moment_cap = sizeof s12_moment,
        .lang = s12_lang, .picture = &s12_pic, .parts = &s12_parts};
    s12_show_room = (posting_page_show_room){
        .wait = s12_room,
        .prices = s12_prices, .prices_cap = sizeof s12_prices,
        .ticket = s12_ticket, .ticket_cap = sizeof s12_ticket,
        .pic_addr = s12_pic_addr[0], .pic_addr_cap = sizeof s12_pic_addr[0],
        .place_chan = s12_place_chan[0], .place_chan_cap = sizeof s12_place_chan[0],
        .work = &s12_work};
}

static void s12_base_input(posting_page_show_input *input) {
    *input = (posting_page_show_input){
        .base = {.content = &s12_content, .event_id = s12_event_id, .has_post_id = 1u,
                 .channel = 1u, .group = 1u, .event_start_utc = 1800864000,
                 .title = core_str_from_cstr("Event"), .text = core_str_from_cstr("Hello"),
                 .can_approve = 1u},
        .has_event = 1u, .has_day = 1u, .day = 20843, .event_end_utc = 1800871200};
    memcpy(input->base.item_id, s12_post_id, EDITORIAL_ID_BYTES);
    memcpy(input->base.post_id, s12_post_id, EDITORIAL_ID_BYTES);
}

static void s12_build_show(const posting_page_show_input *input, const char *hash_text,
                           const char *step_text, uint8_t against_mark) {
    posting_view_buf sheet = {.data = s12_sheet_buf, .cap = sizeof s12_sheet_buf, .parts = &s12_parts};
    s12_parts = (posting_parts){0};
    if (hash_text != NULL) {
        posting_view_buf_part_cstr(&sheet, POSTING_PART_HASH, "content_hash: ", hash_text);
        posting_lines_put_row_end(&sheet);
    }
    if (step_text != NULL) {
        posting_view_buf_part_cstr(&sheet, POSTING_PART_DO, "do: ", step_text);
        posting_lines_put_row_end(&sheet);
        s12_parts.against_yes = against_mark;
    }
    posting_view_buf_cstr(&sheet, "text: none\n");
    posting_page_build_show(input, &sheet, &s12_show_room, &s12_built);
}

static void s12_fill_cyrillic_tickets(uint32_t count, unsigned char tail_byte) {
    for (uint32_t idx = 0u; idx < count; idx++) {
        for (size_t pos = 0u; pos < 128u; pos += 2u) {
            s12_names[idx][pos] = (char)0xD0;
            s12_names[idx][pos + 1u] = (char)tail_byte;
        }
        s12_tickets[idx] = (posting_page_ticket){
            .name_bg = {s12_names[idx], 128u}, .price = 1500, .per_couple = 1u};
    }
}

static void s12_check_cap_256(ctest_t *test, size_t name_len, size_t want_len, uint32_t want_unread) {
    posting_page_show_input input;
    s12_reset();
    s12_base_input(&input);
    s12_show_room.prices_cap = 256u;
    s12_show_room.ticket_cap = 300u;
    s12_show_room.ticket = s12_url;
    memset(s12_names[0], 'T', name_len);
    s12_tickets[0] = (posting_page_ticket){.name_en = {s12_names[0], name_len}, .price = 1000};
    input.tickets = s12_tickets;
    input.ticket_count = 1u;
    s12_build_show(&input, s12_hash, NULL, 0u);
    CHECK_EQ_U64(test, s12_built.prices.len, want_len);
    CHECK_EQ_U64(test, s12_built.unread & 32u, want_unread);
}

static void t_s1_six_and_sixteen_tickets(ctest_t *test) {
    static const size_t lens[6] = {28u, 32u, 36u, 40u, 44u, 46u};
    posting_page_show_input input;
    s12_reset();
    s12_base_input(&input);
    for (uint32_t idx = 0u; idx < 6u; idx++) {
        memset(s12_names[idx], 'A', lens[idx]);
        s12_tickets[idx] = (posting_page_ticket){
            .name_en = {s12_names[idx], lens[idx]}, .price = 1500};
    }
    input.tickets = s12_tickets;
    input.ticket_count = 6u;
    s12_build_show(&input, s12_hash, NULL, 0u);
    CHECK_EQ_U64(test, s12_built.unread, 0u);
    CHECK_EQ_U64(test, s12_built.item.can_approve, 1u);
    s12_fill_cyrillic_tickets(17u, 0x90u);
    input.ticket_count = 16u;
    s12_build_show(&input, s12_hash, NULL, 0u);
    CHECK_EQ_U64(test, s12_built.unread, 0u);
    CHECK_EQ_U64(test, s12_built.prices.len, 16u * 147u + 15u);
    input.ticket_count = 17u;
    s12_build_show(&input, s12_hash, NULL, 0u);
    CHECK_EQ_U64(test, s12_built.unread & 32u, 32u);
    s12_check_cap_256(test, 244u, 255u, 0u);
    s12_check_cap_256(test, 245u, 10u, 32u);
}

static void t_s1_ticket_name_breaks_cleaned(ctest_t *test) {
    static const char dirty[] = "First\nline\r\ttwo\x01ok";
    static const char want[] =
        "First line  two ok 10.00\xc2\xa0\xe2\x82\xac\n"
        "Second 20.00\xc2\xa0\xe2\x82\xac";
    posting_page_show_input input;
    s12_reset();
    s12_base_input(&input);
    s12_tickets[0] = (posting_page_ticket){.name_en = core_str_from_cstr(dirty), .price = 1000};
    s12_tickets[1] = (posting_page_ticket){.name_en = core_str_from_cstr("Second"), .price = 2000};
    input.tickets = s12_tickets;
    input.ticket_count = 2u;
    s12_build_show(&input, s12_hash, NULL, 0u);
    CHECK_EQ_U64(test, s12_built.unread, 0u);
    CHECK_EQ_MEM(test, s12_built.prices.ptr, s12_built.prices.len, want, sizeof want - 1u);
}

static void s12_seed_heavy_show(posting_page_show_input *input) {
    memset(s12_text, 't', 8192u);
    memset(s12_url, 'u', 512u);
    memset(s12_kept, 'k', 8000u);
    memcpy(s12_kept, "new_text:\n| ", 12u);
    input->base.text = (core_str_t){s12_text, 8192u};
    s12_fill_cyrillic_tickets(16u, 0x91u);
    for (uint32_t idx = 0u; idx < 16u; idx++) {
        s12_places[idx] = (posting_page_show_place){
            .address = {s12_url, 512u}, .since = 1800000000,
            .version = idx + 1u, .channel = 1u, .pub_state = 3u};
        memset(s12_places[idx].pub_id, (int)(idx + 1u), EDITORIAL_ID_BYTES);
    }
    input->tickets = s12_tickets;
    input->ticket_count = 16u;
    input->places = s12_places;
    input->place_count = 16u;
    input->place_total = 16u;
}

static void t_s1_full_cyrillic_prices_with_text_kept_places(ctest_t *test) {
    static posting_page_show_input input;
    posting_view_buf sheet = {.data = s12_sheet_buf, .cap = sizeof s12_sheet_buf, .parts = &s12_parts};
    posting_page_show_source src = {.input = &input, .sheet = &sheet, .room = &s12_show_room};
    rows_reply reply = {.fill_data = posting_page_fill_show, .subject = &src,
                        .table = &posting_columns_show_table};
    call_reply fixed = {0};
    rows_data data;
    core_str_t unread;
    s12_reset();
    s12_base_input(&input);
    s12_seed_heavy_show(&input);
    posting_view_buf_part_cstr(&sheet, POSTING_PART_HASH, "content_hash: ", s12_hash);
    posting_lines_put_row_end(&sheet);
    posting_view_buf_raw(&sheet, s12_kept, 8000u);
    posting_view_buf_cstr(&sheet, "\ntext:\n");
    CHECK(test, rows_prepare(&reply, 13835058055282163719u, &fixed) > 0u);
    rows_fill_asked(&reply, &fixed, s12_tail);
    CHECK(test, rows_data_open(&data, s12_tail, fixed.bytes, &posting_columns_show_table));
    unread = rows_data_text(&data, (rows_place){0u, data.bytes}, core_str_from_cstr("unread"), s12_digits);
    CHECK_EQ_U64(test, s12_work.show.prices.len, 2367u);
    CHECK_EQ_U64(test, s12_work.show.unread, 0u);
    CHECK(test, core_str_eq(unread, core_str_from_cstr("0")));
}

static void t_s2_hash_unread_and_can_approve(ctest_t *test) {
    posting_page_show_input input;
    s12_reset();
    s12_base_input(&input);
    input.base.can_approve = 0u;
    s12_build_show(&input, NULL, NULL, 0u);
    CHECK_EQ_U64(test, s12_built.unread & 1024u, 0u);
    s12_build_show(&input, "none", NULL, 0u);
    CHECK_EQ_U64(test, s12_built.unread & 1024u, 0u);
    CHECK_EQ_U64(test, s12_built.hash.len, 0u);
    s12_build_show(&input, "bad", NULL, 0u);
    CHECK_EQ_U64(test, s12_built.hash.len, 3u);
    input.base.can_approve = 1u;
    s12_build_show(&input, NULL, NULL, 0u);
    CHECK_EQ_U64(test, s12_built.unread & 1024u, 1024u);
    s12_build_show(&input, "none", NULL, 0u);
    CHECK_EQ_U64(test, s12_built.unread & 1024u, 1024u);
    s12_build_show(&input, s12_hash, NULL, 0u);
    CHECK_EQ_U64(test, s12_built.unread & 1024u, 0u);
    CHECK_EQ_U64(test, s12_built.item.can_approve, 1u);
}

static void t_a1_mark_decided_and_waiting(ctest_t *test) {
    posting_page_show_input input;
    posting_view_buf buf = {.data = s12_row_text, .cap = sizeof s12_row_text, .parts = &s12_parts};
    s12_reset();
    s12_base_input(&input);
    s12_build_show(&input, s12_hash, "reject it", 0u);
    CHECK_EQ_U64(test, s12_built.item.can_approve, 0u);
    CHECK_EQ_U64(test, s12_built.unread, 2048u);
    s12_build_show(&input, s12_hash, "reject it", 2u);
    CHECK_EQ_U64(test, s12_built.item.can_approve, 0u);
    CHECK_EQ_U64(test, s12_built.unread, 0u);
    s12_build_show(&input, s12_hash, "approve it", 1u);
    CHECK_EQ_U64(test, s12_built.item.can_approve, 1u);
    s12_parts = (posting_parts){0};
    s12_content.events[0].used = 1u;
    memcpy(s12_content.events[0].event_id, s12_event_id, EDITORIAL_ID_BYTES);
    posting_view_buf_part_cstr(&buf, POSTING_PART_DO, " do=", "reject it");
    posting_view_buf_mark_step(&buf, "reject");
    posting_lines_put_row_end(&buf);
    posting_page_build_wait(&input.base, &buf, &s12_room, &s12_wait_built);
    CHECK_EQ_U64(test, s12_wait_built.item.can_approve, 0u);
}

CTEST_SUITE("posting_page_s1_s2_s5",
            {"s1_six_and_sixteen_tickets", t_s1_six_and_sixteen_tickets},
            {"s1_ticket_name_breaks_cleaned", t_s1_ticket_name_breaks_cleaned},
            {"s1_full_cyrillic_prices_with_text_kept_places", t_s1_full_cyrillic_prices_with_text_kept_places},
            {"s2_hash_unread_and_can_approve", t_s2_hash_unread_and_can_approve},
            {"a1_mark_decided_and_waiting", t_a1_mark_decided_and_waiting})
