#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/editorial/posting_page/posting_page.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"
#include "systems/posting/shared/posting_pictures/tests/posting_pictures_kit.h"

enum {
    SHOW_PAGE_TAIL_ROOM = 65488
};

static posting_content_state show_page_content;
static posting_page_show_room show_page_room;
static posting_page_show_input show_page_input;
static posting_columns_show show_page_built;
static posting_page_show_work show_page_work;
static char show_page_prices_buf[POSTING_PAGE_PRICES_MAX];
static char show_page_ticket_buf[POSTING_PAGE_TICKET_BYTES];
static char show_page_pic_addr_buf[POSTING_PAGE_PICTURES_MAX][POSTING_ROUTE_ADDRESS_BYTES];
static char show_page_place_chan_buf[POSTING_PAGE_PLACES_MAX][POSTING_COLUMNS_CHANNEL_BYTES];
static rows_data show_page_data;
static char show_page_row_text[POSTING_PAGE_ROW_TEXT_BYTES];
static char show_page_channel[POSTING_COLUMNS_CHANNEL_BYTES];
static char show_page_beginning[POSTING_COLUMNS_BEGINNING_BYTES];
static char show_page_moment[POSTING_PAGE_MOMENT_BYTES];
static char show_page_lang[POSTING_PAGE_LANG_BYTES];
static posting_route_address show_page_picture;
static posting_parts show_page_parts;
static char show_page_hash[65];
static char show_page_text[8193];
static char show_page_long_part[2048];
static char show_page_pic_names[5][EDITORIAL_IMAGE_NAME_BYTES];
static posting_page_show_place show_page_places[17];
static char show_page_long_url[513];
static posting_page_ticket show_page_tickets[16];
static unsigned char show_page_tail_first[SHOW_PAGE_TAIL_ROOM];
static unsigned char show_page_tail_second[SHOW_PAGE_TAIL_ROOM];
static char show_page_prices_cstr[POSTING_PAGE_PRICES_MAX + 1u];
static uint8_t show_page_post_id[EDITORIAL_ID_BYTES];
static uint8_t show_page_event_id[EDITORIAL_ID_BYTES];

static void show_page_make_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t num) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = tag;
    out[15] = (uint8_t)(num & 0xFFu);
}

static void show_page_reset(void) {
    memset(&show_page_content, 0, sizeof show_page_content);
    memset(&show_page_parts, 0, sizeof show_page_parts);
    memset(show_page_hash, 'a', 64u);
    show_page_hash[64] = '\0';
    show_page_make_id(show_page_post_id, 0x10u, 1u);
    show_page_make_id(show_page_event_id, 0x20u, 1u);
    show_page_room = (posting_page_show_room){
        .wait = {.row_text = show_page_row_text, .row_text_cap = sizeof show_page_row_text,
                 .channel = show_page_channel, .channel_cap = sizeof show_page_channel,
                 .beginning = show_page_beginning, .beginning_cap = sizeof show_page_beginning,
                 .moment = show_page_moment, .moment_cap = sizeof show_page_moment,
                 .lang = show_page_lang, .picture = &show_page_picture, .parts = &show_page_parts},
        .prices = show_page_prices_buf, .prices_cap = sizeof show_page_prices_buf,
        .ticket = show_page_ticket_buf, .ticket_cap = sizeof show_page_ticket_buf,
        .pic_addr = show_page_pic_addr_buf[0], .pic_addr_cap = sizeof show_page_pic_addr_buf[0],
        .place_chan = show_page_place_chan_buf[0], .place_chan_cap = sizeof show_page_place_chan_buf[0],
        .work = &show_page_work};
    show_page_content.channels[0] = (posting_content_channel){
        .has_desc = 1u, .has_set = 1u, .enabled = 1u, .mode = EDITORIAL_MODE_API,
        .desc = {.channel = 1u, .enabled = 1u, .mode = EDITORIAL_MODE_API}};
}

static void show_page_base_input(posting_page_show_input *input) {
    *input = (posting_page_show_input){
        .base = {.content = &show_page_content, .event_id = show_page_event_id,
                 .title = core_str_from_cstr("Sample"), .channel_name = core_str_from_cstr("news"),
                 .text = core_str_from_cstr("Body text"), .event_start_utc = 1800864000,
                 .has_post_id = 1u, .channel = 1u},
        .revision = 1u, .post_state = EDITORIAL_POST_DRAFT, .has_event = 1u,
        .event_end_utc = 1800871200};
    memcpy(input->base.item_id, show_page_post_id, EDITORIAL_ID_BYTES);
    memcpy(input->base.post_id, show_page_post_id, EDITORIAL_ID_BYTES);
}

static void t_show_page_state_tables(ctest_t *test) {
    CHECK_EQ_U64(test, posting_page_state_of_pub(0u, 0u), 0u);
    CHECK_EQ_U64(test, posting_page_state_of_pub(1u, 0u), 4u);
    CHECK_EQ_U64(test, posting_page_state_of_pub(2u, 0u), 5u);
    CHECK_EQ_U64(test, posting_page_state_of_pub(3u, 0u), 6u);
    CHECK_EQ_U64(test, posting_page_state_of_pub(4u, 0u), 8u);
    CHECK_EQ_U64(test, posting_page_state_of_pub(5u, 0u), 7u);
    CHECK_EQ_U64(test, posting_page_state_of_pub(6u, 0u), POSTING_COLUMNS_STATE_NOT_SURE);
    CHECK_EQ_U64(test, posting_page_state_of_pub(6u, EDITORIAL_WAIT_MANUAL), POSTING_COLUMNS_STATE_BY_HAND);
    CHECK_EQ_U64(test, posting_page_state_of_pub(6u, EDITORIAL_WAIT_UNKNOWN), POSTING_COLUMNS_STATE_NOT_SURE);
    for (uint8_t reason = EDITORIAL_WAIT_CHALLENGE; reason <= EDITORIAL_WAIT_DESK_CONTENT; reason++) {
        CHECK_EQ_U64(test, posting_page_state_of_pub(6u, reason), POSTING_COLUMNS_STATE_NEEDS_HELP);
        CHECK_EQ_U64(test, posting_page_state_of_group(POSTING_VIEW_GROUP_WAITS, reason), POSTING_COLUMNS_STATE_NEEDS_HELP);
    }
    CHECK_EQ_U64(test, posting_page_state_of_group(POSTING_VIEW_GROUP_WAITS, EDITORIAL_WAIT_UNKNOWN), POSTING_COLUMNS_STATE_NOT_SURE);
    CHECK_EQ_U64(test, posting_page_state_of_group(POSTING_VIEW_GROUP_PACKS, EDITORIAL_WAIT_MANUAL), POSTING_COLUMNS_STATE_BY_HAND);
    CHECK_EQ_U64(test, posting_page_state_of_pub(7u, 0u), 0u);
    CHECK_EQ_U64(test, posting_page_state_of_post(0u, 5u), 0u);
    CHECK_EQ_U64(test, posting_page_state_of_post(1u, 5u), 1u);
    CHECK_EQ_U64(test, posting_page_state_of_post(1u, 0u), 18u);
    CHECK_EQ_U64(test, posting_page_state_of_post(2u, 5u), 2u);
    CHECK_EQ_U64(test, posting_page_state_of_post(3u, 5u), 15u);
    CHECK_EQ_U64(test, posting_page_state_of_post(4u, 5u), 4u);
    CHECK_EQ_U64(test, posting_page_state_of_post(5u, 5u), 11u);
    CHECK_EQ_U64(test, posting_page_state_of_post(6u, 5u), 11u);
    CHECK_EQ_U64(test, posting_page_state_of_post(7u, 5u), 0u);
}

typedef struct show_page_ticket_spec {
    const char *en_name;
    const char *bg_name;
    int64_t price;
    uint32_t slot;
    uint8_t per_couple;
    uint8_t reserved[3];
} show_page_ticket_spec;

static void show_page_set_ticket(const show_page_ticket_spec *spec) {
    posting_page_ticket *ticket = &show_page_tickets[spec->slot];
    *ticket = (posting_page_ticket){.price = spec->price, .per_couple = spec->per_couple};
    if (spec->en_name != NULL) ticket->name_en = core_str_from_cstr(spec->en_name);
    if (spec->bg_name != NULL) ticket->name_bg = core_str_from_cstr(spec->bg_name);
}

static void show_page_build_with_hash(const posting_page_show_input *input) {
    posting_view_buf sheet = {.data = show_page_row_text, .cap = sizeof show_page_row_text,
                              .parts = &show_page_parts};
    show_page_parts = (posting_parts){0};
    sheet.used = 0u;
    sheet.overflow = false;
    posting_view_buf_part_cstr(&sheet, POSTING_PART_HASH, "hash: ", show_page_hash);
    posting_view_buf_part_end(&sheet);
    posting_page_build_show(input, &sheet, &show_page_room, &show_page_built);
}

static void t_show_page_prices_format_and_cut(ctest_t *test) {
    static const char want[] =
        "Early 15.00\xc2\xa0\xe2\x82\xac\n"
        "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4 0.00\xc2\xa0\xe2\x82\xac for two\n"
        "Ticket 3 25.05\xc2\xa0\xe2\x82\xac";
    posting_page_show_input input;
    const show_page_ticket_spec first = {.slot = 0u, .en_name = "Early", .price = 1500};
    const show_page_ticket_spec second = {.slot = 1u, .bg_name = "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4",
                                          .price = -50, .per_couple = 1u};
    const show_page_ticket_spec third = {.slot = 2u, .price = 2505};
    show_page_reset();
    show_page_base_input(&input);
    show_page_set_ticket(&first);
    show_page_set_ticket(&second);
    show_page_set_ticket(&third);
    input.tickets = show_page_tickets;
    input.ticket_count = 3u;
    show_page_build_with_hash(&input);
    CHECK_EQ_MEM(test, show_page_built.prices.ptr, show_page_built.prices.len, want, sizeof want - 1u);
}

static void t_show_page_prices_exact_256_and_257(ctest_t *test) {
    posting_page_show_input input;
    char long_name[64];
    show_page_reset();
    show_page_base_input(&input);
    memset(long_name, 'A', 60u);
    long_name[60] = '\0';
    for (uint32_t idx = 0u; idx < 16u; idx++) {
        show_page_ticket_spec spec = {.slot = idx, .en_name = long_name, .price = 1000};
        show_page_set_ticket(&spec);
    }
    input.tickets = show_page_tickets;
    input.ticket_count = 16u;
    show_page_build_with_hash(&input);
    CHECK(test, show_page_built.prices.len > 0u && show_page_built.prices.len <= 3232u);
    memcpy(show_page_prices_cstr, show_page_built.prices.ptr, show_page_built.prices.len);
    show_page_prices_cstr[show_page_built.prices.len] = '\0';
    CHECK_EQ_U64(test, show_page_built.unread & 32u, 0u);
    CHECK(test, strstr(show_page_prices_cstr, "more") == NULL);
    input.ticket_count = 0u;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.prices.len, 0u);
}

static void t_show_page_unread_bits_individually(ctest_t *test) {
    posting_page_show_input input;
    posting_view_buf sheet = {.data = show_page_row_text, .cap = 16u, .parts = &show_page_parts};
    show_page_reset();
    show_page_base_input(&input);
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.unread, 0u);
    sheet.overflow = true;
    posting_page_build_show(&input, &sheet, &show_page_room, &show_page_built);
    CHECK_EQ_U64(test, show_page_built.unread, 1u | 2u | 64u | 512u | 1024u | 2048u);
    show_page_parts = (posting_parts){.twice = (1u << POSTING_PART_PLACE) | (1u << POSTING_PART_BUTTON)};
    sheet.overflow = false;
    posting_page_build_show(&input, &sheet, &show_page_room, &show_page_built);
    CHECK_EQ_U64(test, show_page_built.unread, 1u | 64u);
    input.has_event = 0u;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.unread, 4u | 8u | 16u | 32u);
}

static void t_show_page_unread_text_pics_hash(ctest_t *test) {
    posting_page_show_input input;
    show_page_reset();
    show_page_base_input(&input);
    memset(show_page_text, 'x', 8193u);
    input.base.text = (core_str_t){show_page_text, 8192u};
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.unread, 0u);
    input.base.text = (core_str_t){show_page_text, 8193u};
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.unread, 128u);
    input.base.text = core_str_from_cstr("ok");
    input.raw_image_count = 4u;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.unread, 0u);
    input.raw_image_count = 5u;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.unread, 256u);
    input.raw_image_count = 0u;
    input.base.can_approve = 1u;
    show_page_hash[63] = '\0';
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.unread, 1024u);
}

static void show_page_fill_twice_check(ctest_t *test, const posting_view_buf *sheet, uint32_t *out_bytes) {
    posting_page_show_source src = {.input = &show_page_input, .sheet = sheet, .room = &show_page_room};
    rows_reply reply = {.fill_data = posting_page_fill_show, .subject = &src,
                        .table = &posting_columns_show_table};
    call_reply first = {0};
    call_reply second = {0};
    uint32_t len_first = rows_prepare(&reply, 13835058055282163719u, &first);
    uint32_t len_second = rows_prepare(&reply, 13835058055282163719u, &second);
    CHECK_EQ_U64(test, len_first, len_second);
    CHECK(test, len_first > 0u && len_first <= 65488u);
    rows_fill_asked(&reply, &first, show_page_tail_first);
    rows_fill_asked(&reply, &second, show_page_tail_second);
    CHECK_EQ_MEM(test, show_page_tail_first, len_first, show_page_tail_second, len_second);
    *out_bytes = len_first;
}

static void show_page_seed_four_long_pics(void) {
    static const char prefix[] = "https://cdn.example.test/img/";
    char url[256];
    posting_pictures_image *img;
    show_page_content.has_image_base = 1u;
    show_page_content.image_base_bytes = (uint16_t)(sizeof prefix - 1u);
    memcpy(show_page_content.image_base, prefix, sizeof prefix - 1u);
    memcpy(url, prefix, sizeof prefix - 1u);
    memset(url + sizeof prefix - 1u, 'p', 256u - (sizeof prefix - 1u));
    show_page_content.events[0].used = 1u;
    show_page_content.events[0].has_images = 1u;
    show_page_content.events[0].images_count = 4u;
    memcpy(show_page_content.events[0].event_id, show_page_event_id, EDITORIAL_ID_BYTES);
    for (uint32_t idx = 0u; idx < 4u; idx++) {
        char label[5] = {'p', 'i', 'c', (char)('0' + idx), '\0'};
        memset(show_page_pic_names[idx], 0, EDITORIAL_IMAGE_NAME_BYTES);
        memcpy(show_page_pic_names[idx], label, 4u);
        img = &show_page_content.events[0].images[idx];
        img->order = (uint16_t)(idx + 1u);
        img->var_len = 4u;
        memcpy(img->variant, label, 4u);
        img->url_len = 256u;
        memcpy(img->url, url, 256u);
    }
}

static void show_page_seed_max_inputs(posting_page_show_input *input) {
    show_page_seed_four_long_pics();
    memset(show_page_long_url, 'u', 512u);
    show_page_long_url[512] = '\0';
    for (uint32_t idx = 0u; idx < 17u; idx++) {
        show_page_places[idx] = (posting_page_show_place){
            .channel_name = core_str_from_cstr("news"),
            .address = {show_page_long_url, 512u}, .since = 1800000000,
            .channel = 1u, .pub_state = 3u};
        show_page_make_id(show_page_places[idx].pub_id, 0x30u, idx + 1u);
    }
    for (size_t offset = 0u; offset < 8192u; offset += 2u) {
        show_page_text[offset] = (char)0xD0;
        show_page_text[offset + 1u] = (char)0xAF;
    }
    input->base.text = (core_str_t){show_page_text, 8192u};
    input->base.image_count = 4u;
    input->base.image_names = (core_str_t){show_page_pic_names[0], 4u * EDITORIAL_IMAGE_NAME_BYTES};
    input->places = show_page_places;
    input->place_count = 16u;
    input->place_total = 17u;
}

static void t_show_page_max_size_and_drop_places(ctest_t *test) {
    posting_view_buf sheet = {.data = show_page_long_part, .cap = sizeof show_page_long_part,
                              .parts = &show_page_parts};
    uint32_t used = 0u;
    show_page_reset();
    show_page_base_input(&show_page_input);
    show_page_seed_max_inputs(&show_page_input);
    posting_view_buf_part_cstr(&sheet, POSTING_PART_HASH, "h: ", show_page_hash);
    posting_view_buf_part_end(&sheet);
    posting_page_build_show(&show_page_input, &sheet, &show_page_room, &show_page_built);
    show_page_fill_twice_check(test, &sheet, &used);
    CHECK(test, used < 65488u);
    CHECK(test, rows_data_open(&show_page_data, show_page_tail_first, used, &posting_columns_show_table));
    CHECK_EQ_U64(test, rows_data_rest(&show_page_data, (rows_place){0u, used}, POSTING_COLUMNS_SHAPE_PLACE), 1u);
}

static void t_show_page_deeds(ctest_t *test) {
    posting_page_show_input input;
    show_page_reset();
    show_page_base_input(&input);
    input.deed_kind = APPROVAL_WORDS_GOES_OUT;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.deed, 1u);
    input.deed_kind = APPROVAL_WORDS_NEEDS_SCHEDULE;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.deed, 1u);
    input.deed_kind = APPROVAL_WORDS_CHANGES;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.deed, 2u);
    input.deed_kind = APPROVAL_WORDS_DOES_NOTHING;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.deed, 3u);
    input.deed_kind = APPROVAL_WORDS_CANNOT;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.deed, 0u);
}

static void t_show_page_channel_states(ctest_t *test) {
    posting_page_show_input input;
    show_page_reset();
    show_page_base_input(&input);
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.channel_state, 1u);
    input.switched_off = 1u;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.channel_state, 2u);
    input.pub_stopped = 1u;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.channel_state, 3u);
    show_page_content.channels[0].mode = EDITORIAL_MODE_MANUAL;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.channel_state, 4u);
    show_page_content.channels[0].enabled = 0u;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.channel_state, 5u);
    show_page_content.channels[0].has_desc = 0u;
    show_page_content.channels[0].has_set = 0u;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.channel_state, 0u);
}

static void t_show_page_channel_disabled_pub(ctest_t *test) {
    posting_page_show_input input;
    show_page_reset();
    show_page_base_input(&input);
    input.pub_disabled = 1u;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.channel_state, 5u);
    show_page_content.channels[0].mode = EDITORIAL_MODE_MANUAL;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.channel_state, 5u);
}

static void t_show_page_channel_pairs(ctest_t *test) {
    posting_page_show_input input;
    show_page_reset();
    show_page_base_input(&input);
    input.switched_off = 1u;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.channel_state, 2u);
    input.pub_stopped = 1u;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.channel_state, 3u);
    show_page_content.channels[0].mode = EDITORIAL_MODE_MANUAL;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.channel_state, 4u);
    show_page_content.channels[0].enabled = 0u;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.channel_state, 5u);
}

static char show_page_ticket_name_buf[260];

static void show_page_price_at_len(ctest_t *test, size_t name_len, size_t want_len, uint32_t want_unread) {
    posting_page_show_input input;
    show_page_reset();
    show_page_base_input(&input);
    show_page_room.ticket_cap = 300u;
    show_page_room.ticket = show_page_long_part;
    memset(show_page_ticket_name_buf, 'T', name_len);
    show_page_ticket_name_buf[name_len] = '\0';
    show_page_tickets[0] = (posting_page_ticket){
        .name_en = {show_page_ticket_name_buf, name_len}, .price = 1000};
    input.tickets = show_page_tickets;
    input.ticket_count = 1u;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.prices.len, want_len);
    CHECK_EQ_U64(test, show_page_built.unread & 32u, want_unread);
}

static void t_show_page_price_limits_255_256_257(ctest_t *test) {
    static posting_page_show_input input;
    show_page_price_at_len(test, 128u, 139u, 0u);
    show_page_reset();
    show_page_base_input(&input);
    input.tickets = NULL;
    input.ticket_count = 2u;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.prices.len, 0u);
    CHECK_EQ_U64(test, show_page_built.unread & 32u, 32u);
    input.ticket_count = 0u;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.prices.len, 0u);
    CHECK_EQ_U64(test, show_page_built.unread & 32u, 0u);
}

static void t_show_page_price_note_forms(ctest_t *test) {
    static const char *const hits[] = {
        "10\xe2\x82\xac", "10 \xe2\x82\xac", "\xe2\x82\xac\x31\x30", "\xe2\x82\xac 10",
        "10EUR", "10 eur", "EUR 10", "10euro", "Euro 5", "5BGN", "5 bgn", "5\xd0\xbb\xd0\xb2", "\xd0\xbb\xd0\xb2 5"};
    static const char *const misses[] = {
        "10  \xe2\x82\xac", "10  EUR", "10\tEUR", "EUR", "2027", "no price here", ""};
    posting_view_buf sheet = {.data = show_page_row_text, .cap = sizeof show_page_row_text};
    posting_page_said_out out = {.notes = show_page_work.notes, .note_ids = show_page_work.note_ids[0],
                                 .note_id_cap = POSTING_PAGE_NOTE_ID_BYTES, .note_cap = POSTING_PAGE_NOTES_MAX};
    posting_page_said_context ctx = {.show = &show_page_built};
    show_page_reset();
    show_page_built = (posting_columns_show){0};
    for (size_t idx = 0u; idx < sizeof hits / sizeof hits[0]; idx++) {
        show_page_built.text = core_str_from_cstr(hits[idx]);
        posting_page_said_walk(&sheet, &ctx, &out);
        CHECK_EQ_U64(test, out.note_count, 1u);
        CHECK_EQ_STR(test, out.notes[0].note_id.ptr, "price");
        CHECK_EQ_STR(test, out.notes[0].text.ptr, "price: the text names an amount, the calendar has no prices");
    }
    for (size_t idx = 0u; idx < sizeof misses / sizeof misses[0]; idx++) {
        show_page_built.text = core_str_from_cstr(misses[idx]);
        posting_page_said_walk(&sheet, &ctx, &out);
        CHECK_EQ_U64(test, out.note_count, 0u);
    }
}

static void t_show_page_test_account_on_and_off(ctest_t *test) {
    posting_page_show_input input;
    show_page_reset();
    show_page_base_input(&input);
    CHECK(test, posting_route_take_account(&show_page_content.places, 1u, EDITORIAL_ACCOUNT_TEST));
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.item.test, 1u);
    CHECK_EQ_U64(test, show_page_built.channel_state, 1u);
    input.switched_off = 1u;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.item.test, 1u);
    CHECK_EQ_U64(test, show_page_built.channel_state, 2u);
    input.deed_kind = APPROVAL_WORDS_DOES_NOTHING;
    show_page_build_with_hash(&input);
    CHECK_EQ_U64(test, show_page_built.deed, POSTING_COLUMNS_DEED_BY_HAND);
    CHECK_EQ_U64(test, show_page_built.deed, 3u);
}

static void t_show_page_hostile_amount_scan(ctest_t *test) {
    posting_view_buf sheet = {.data = show_page_row_text, .cap = sizeof show_page_row_text};
    posting_page_said_out out = {.notes = show_page_work.notes, .note_ids = show_page_work.note_ids[0],
                                 .note_id_cap = POSTING_PAGE_NOTE_ID_BYTES, .note_cap = POSTING_PAGE_NOTES_MAX};
    posting_page_said_context ctx = {.show = &show_page_built};
    show_page_reset();
    show_page_built = (posting_columns_show){0};
    memset(show_page_text, '1', 8192u);
    show_page_built.text = (core_str_t){show_page_text, 8192u};
    posting_page_said_walk(&sheet, &ctx, &out);
    CHECK_EQ_U64(test, out.note_count, 0u);
    memset(show_page_text, ' ', 8192u);
    show_page_text[0] = '1';
    show_page_text[8191] = 'E';
    posting_page_said_walk(&sheet, &ctx, &out);
    CHECK_EQ_U64(test, out.note_count, 0u);
    for (size_t pos = 0u; pos + 3u <= 8192u; pos += 3u) memcpy(show_page_text + pos, "eur", 3u);
    posting_page_said_walk(&sheet, &ctx, &out);
    CHECK_EQ_U64(test, out.note_count, 0u);
}

CTEST_SUITE("posting_page_show",
            {"state_tables", t_show_page_state_tables},
            {"prices_format_and_cut", t_show_page_prices_format_and_cut},
            {"prices_exact_256_and_257", t_show_page_prices_exact_256_and_257},
            {"unread_bits_individually", t_show_page_unread_bits_individually},
            {"unread_text_pics_hash", t_show_page_unread_text_pics_hash},
            {"max_size_and_drop_places", t_show_page_max_size_and_drop_places},
            {"deeds", t_show_page_deeds}, {"channel_states", t_show_page_channel_states},
            {"channel_disabled_pub", t_show_page_channel_disabled_pub}, {"channel_pairs", t_show_page_channel_pairs},
            {"price_limits_255_256_257", t_show_page_price_limits_255_256_257},
            {"price_note_forms", t_show_page_price_note_forms},
            {"test_account_on_and_off", t_show_page_test_account_on_and_off},
            {"hostile_amount_scan", t_show_page_hostile_amount_scan})
