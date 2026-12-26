#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_page/posting_page.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static const char page_extra_missing[] =
    "The event of this post cannot be read here; look at the post before you decide.";
static const char page_extra_hash[] =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

static posting_content_state page_extra_content;
static posting_parts page_extra_parts;
static posting_page_show_room page_extra_room;
static posting_page_show_input page_extra_input;
static posting_columns_show page_extra_show;
static posting_columns_waiting page_extra_wait;
static posting_columns_note page_extra_notes[POSTING_PAGE_NOTES_MAX];
static char page_extra_note_ids[POSTING_PAGE_NOTES_MAX][POSTING_PAGE_NOTE_ID_BYTES];
static char page_extra_sheet[4096];
static char page_extra_row_text[POSTING_PAGE_ROW_TEXT_BYTES];
static char page_extra_channel[POSTING_COLUMNS_CHANNEL_BYTES];
static char page_extra_beginning[POSTING_COLUMNS_BEGINNING_BYTES];
static char page_extra_moment[POSTING_PAGE_MOMENT_BYTES];
static char page_extra_lang[POSTING_PAGE_LANG_BYTES];
static posting_route_address page_extra_picture;
static char page_extra_prices[POSTING_PAGE_PRICES_MAX];
static char page_extra_ticket[POSTING_PAGE_TICKET_BYTES];
static char page_extra_pic_addr[POSTING_PAGE_PICTURES_MAX][POSTING_ROUTE_ADDRESS_BYTES];
static char page_extra_place_chan[POSTING_PAGE_PLACES_MAX][POSTING_COLUMNS_CHANNEL_BYTES];
static uint8_t page_extra_post_id[EDITORIAL_ID_BYTES];
static uint8_t page_extra_event_id[EDITORIAL_ID_BYTES];

static void page_extra_reset(void) {
    memset(&page_extra_content, 0, sizeof page_extra_content);
    memset(&page_extra_parts, 0, sizeof page_extra_parts);
    memset(&page_extra_show, 0, sizeof page_extra_show);
    memset(&page_extra_wait, 0, sizeof page_extra_wait);
    memset(page_extra_sheet, 0, sizeof page_extra_sheet);
    memset(page_extra_post_id, 0x11u, sizeof page_extra_post_id);
    memset(page_extra_event_id, 0x22u, sizeof page_extra_event_id);
    page_extra_content.channels[0] = (posting_content_channel){
        .has_desc = 1u, .has_set = 1u, .enabled = 1u, .mode = EDITORIAL_MODE_API,
        .desc = {.channel = 1u, .enabled = 1u, .mode = EDITORIAL_MODE_API}};
    page_extra_room = (posting_page_show_room){
        .wait = {.row_text = page_extra_row_text, .row_text_cap = sizeof page_extra_row_text,
                 .channel = page_extra_channel, .channel_cap = sizeof page_extra_channel,
                 .beginning = page_extra_beginning, .beginning_cap = sizeof page_extra_beginning,
                 .moment = page_extra_moment, .moment_cap = sizeof page_extra_moment,
                 .lang = page_extra_lang, .picture = &page_extra_picture, .parts = &page_extra_parts},
        .prices = page_extra_prices, .prices_cap = sizeof page_extra_prices,
        .ticket = page_extra_ticket, .ticket_cap = sizeof page_extra_ticket,
        .pic_addr = page_extra_pic_addr[0], .pic_addr_cap = sizeof page_extra_pic_addr[0],
        .place_chan = page_extra_place_chan[0], .place_chan_cap = sizeof page_extra_place_chan[0]};
    page_extra_input = (posting_page_show_input){
        .base = {.content = &page_extra_content, .event_id = page_extra_event_id,
                 .title = core_str_from_cstr("Sample"), .channel_name = core_str_from_cstr("news"),
                 .text = core_str_from_cstr("Body"), .has_post_id = 1u, .channel = 1u,
                 .can_approve = 0u, .group = 1u},
        .revision = 2u, .post_state = EDITORIAL_POST_DRAFT, .has_event = 0u};
    memcpy(page_extra_input.base.item_id, page_extra_post_id, EDITORIAL_ID_BYTES);
    memcpy(page_extra_input.base.post_id, page_extra_post_id, EDITORIAL_ID_BYTES);
}

static posting_view_buf page_extra_buf(void) {
    return (posting_view_buf){.data = page_extra_sheet, .cap = sizeof page_extra_sheet,
                              .parts = &page_extra_parts};
}

static void t_page_extra_missing_event_sets_reason_and_empties_step(ctest_t *test) {
    posting_view_buf sheet = page_extra_buf();
    page_extra_reset();
    posting_view_buf_part_cstr(&sheet, POSTING_PART_DO, "do: ", "approve this change");
    posting_view_buf_mark_step(&sheet, "approve");
    posting_view_buf_part_cstr(&sheet, POSTING_PART_HASH, "\ncontent_hash: ", page_extra_hash);
    posting_lines_put_row_end(&sheet);
    posting_page_build_show(&page_extra_input, &sheet, &page_extra_room, &page_extra_show);
    CHECK_EQ_U64(test, page_extra_show.item.can_approve, 0u);
    CHECK(test, core_str_eq(page_extra_show.item.needs, core_str_from_cstr(page_extra_missing)));
    CHECK_EQ_U64(test, page_extra_show.item.step.len, 0u);
}

static void t_page_extra_missing_event_keeps_existing_reason(ctest_t *test) {
    posting_view_buf sheet = page_extra_buf();
    page_extra_reset();
    posting_view_buf_part_cstr(&sheet, POSTING_PART_REASON, "needs: ", "already stated");
    posting_view_buf_part_cstr(&sheet, POSTING_PART_DO, "\ndo: ", "approve this change");
    posting_view_buf_mark_step(&sheet, "approve");
    posting_lines_put_row_end(&sheet);
    posting_page_build_show(&page_extra_input, &sheet, &page_extra_room, &page_extra_show);
    CHECK_EQ_U64(test, page_extra_show.item.can_approve, 0u);
    CHECK(test, core_str_eq(page_extra_show.item.needs, core_str_from_cstr("already stated")));
    CHECK_EQ_U64(test, page_extra_show.item.step.len, 0u);
}

static void t_page_extra_event_present_or_no_event_id_unchanged(ctest_t *test) {
    posting_view_buf sheet = page_extra_buf();
    page_extra_reset();
    page_extra_input.has_event = 1u;
    posting_view_buf_part_cstr(&sheet, POSTING_PART_DO, "do: ", "approve this change");
    posting_view_buf_mark_step(&sheet, "approve");
    posting_lines_put_row_end(&sheet);
    posting_page_build_show(&page_extra_input, &sheet, &page_extra_room, &page_extra_show);
    CHECK_EQ_U64(test, page_extra_show.item.needs.len, 0u);
    CHECK(test, core_str_eq(page_extra_show.item.step, core_str_from_cstr("approve this change")));
    page_extra_input.has_event = 0u;
    posting_approval_mark_no_event(page_extra_event_id);
    posting_page_build_show(&page_extra_input, &sheet, &page_extra_room, &page_extra_show);
    CHECK_EQ_U64(test, page_extra_show.item.needs.len, 0u);
    CHECK(test, core_str_eq(page_extra_show.item.step, core_str_from_cstr("approve this change")));
}

static void t_page_extra_online_only_fills_needs(ctest_t *test) {
    static const char online_line[] = "this post was withdrawn and waits for deletion.";
    posting_view_buf sheet = page_extra_buf();
    page_extra_reset();
    page_extra_input.has_event = 1u;
    page_extra_input.base.can_approve = 1u;
    posting_view_buf_part_cstr(&sheet, POSTING_PART_ONLINE, "online: ", online_line);
    posting_view_buf_mark_online(&sheet, "withdraw");
    posting_lines_put_row_end(&sheet);
    posting_view_buf_part_cstr(&sheet, POSTING_PART_HASH, "content_hash: ", page_extra_hash);
    posting_lines_put_row_end(&sheet);
    posting_page_build_show(&page_extra_input, &sheet, &page_extra_room, &page_extra_show);
    CHECK_EQ_U64(test, page_extra_show.item.can_approve, 0u);
    CHECK(test, core_str_eq(page_extra_show.item.needs, core_str_from_cstr(online_line)));
}

static void t_page_extra_refused_wins_over_online(ctest_t *test) {
    static const char online_line[] = "this post is still live on the channel.";
    static const char refused_line[] = "the channel refused this change.";
    posting_view_buf sheet = page_extra_buf();
    page_extra_reset();
    page_extra_input.has_event = 1u;
    page_extra_input.base.can_approve = 1u;
    posting_view_buf_part_cstr(&sheet, POSTING_PART_OTHER, "refused: ", refused_line);
    posting_view_buf_mark_action(&sheet, "withdraw");
    posting_lines_put_row_end(&sheet);
    posting_view_buf_part_cstr(&sheet, POSTING_PART_ONLINE, "online: ", online_line);
    posting_view_buf_mark_online(&sheet, "withdraw");
    posting_lines_put_row_end(&sheet);
    posting_page_build_show(&page_extra_input, &sheet, &page_extra_room, &page_extra_show);
    CHECK_EQ_U64(test, page_extra_show.item.can_approve, 0u);
    CHECK(test, core_str_eq(page_extra_show.item.needs, core_str_from_cstr(refused_line)));
}

static void t_page_extra_said_look_and_settle_notes(ctest_t *test) {
    static const char settle_line[] = "settle first: earlier change has no answer";
    static const char look_line[] = "look first: check the channel first";
    posting_view_buf sheet = page_extra_buf();
    posting_page_said_context ctx = {.show = &page_extra_show};
    posting_page_said_out out = {.notes = page_extra_notes, .note_ids = page_extra_note_ids[0],
                                 .note_id_cap = POSTING_PAGE_NOTE_ID_BYTES,
                                 .note_cap = POSTING_PAGE_NOTES_MAX};
    page_extra_reset();
    posting_view_buf_cstr(&sheet, "publications: none\n");
    posting_view_buf_cstr(&sheet, settle_line);
    posting_lines_put_row_end(&sheet);
    posting_view_buf_cstr(&sheet, look_line);
    posting_lines_put_row_end(&sheet);
    posting_view_buf_cstr(&sheet, "text: none\n");
    posting_page_said_walk(&sheet, &ctx, &out);
    CHECK_EQ_U64(test, out.overflow, 0u);
    CHECK_EQ_U64(test, out.note_count, 2u);
    CHECK(test, core_str_eq(page_extra_notes[0].note_id, core_str_from_cstr("settle_first")));
    CHECK(test, core_str_eq(page_extra_notes[0].text, core_str_from_cstr(settle_line)));
    CHECK(test, core_str_eq(page_extra_notes[1].note_id, core_str_from_cstr("look_first")));
    CHECK(test, core_str_eq(page_extra_notes[1].text, core_str_from_cstr(look_line)));
}

static void t_page_extra_said_look_first_own_slot(ctest_t *test) {
    static const char look_line[] = "look first: check the channel first";
    posting_view_buf sheet = page_extra_buf();
    posting_page_said_context ctx = {.show = &page_extra_show};
    posting_page_said_out out = {.notes = page_extra_notes, .note_ids = page_extra_note_ids[0],
                                 .note_id_cap = POSTING_PAGE_NOTE_ID_BYTES,
                                 .note_cap = POSTING_PAGE_NOTES_MAX};
    page_extra_reset();
    posting_view_buf_cstr(&sheet, "publications: none\n");
    posting_view_buf_cstr(&sheet, look_line);
    posting_lines_put_row_end(&sheet);
    posting_view_buf_cstr(&sheet, look_line);
    posting_lines_put_row_end(&sheet);
    posting_view_buf_cstr(&sheet, "text: none\n");
    posting_page_said_walk(&sheet, &ctx, &out);
    CHECK_EQ_U64(test, out.overflow, 0u);
    CHECK_EQ_U64(test, out.note_count, 2u);
    CHECK(test, core_str_eq(page_extra_notes[0].note_id, core_str_from_cstr("look_first")));
    CHECK(test, core_str_eq(page_extra_notes[1].note_id, core_str_from_cstr("look_first_2")));
}

static void t_page_extra_wait_online_fallback(ctest_t *test) {
    static const char online_note[] = "look first: check the channel";
    posting_view_buf text_buf = page_extra_buf();
    page_extra_reset();
    posting_approval_mark_no_event(page_extra_event_id);
    page_extra_input.base.can_approve = 1u;
    page_extra_input.base.group = 1u;
    posting_view_buf_part_cstr(&text_buf, POSTING_PART_ONLINE, " reason=", online_note);
    posting_view_buf_part_end(&text_buf);
    posting_page_build_wait(&page_extra_input.base, &text_buf, &page_extra_room.wait, &page_extra_wait);
    CHECK_EQ_U64(test, page_extra_wait.item.can_approve, 1u);
    CHECK(test, core_str_eq(page_extra_wait.item.needs, core_str_from_cstr(online_note)));
    memset(&page_extra_parts, 0, sizeof page_extra_parts);
    text_buf.used = 0u;
    posting_view_buf_part_cstr(&text_buf, POSTING_PART_REASON, " reason=", "no text");
    posting_view_buf_part_cstr(&text_buf, POSTING_PART_ONLINE, "; ", online_note);
    posting_view_buf_part_end(&text_buf);
    posting_page_build_wait(&page_extra_input.base, &text_buf, &page_extra_room.wait, &page_extra_wait);
    CHECK(test, core_str_eq(page_extra_wait.item.needs, core_str_from_cstr("no text")));
}

CTEST_SUITE("posting_page_show_extra",
            {"missing_event_sets_reason_and_empties_step", t_page_extra_missing_event_sets_reason_and_empties_step},
            {"missing_event_keeps_existing_reason", t_page_extra_missing_event_keeps_existing_reason},
            {"event_present_or_no_event_id_unchanged", t_page_extra_event_present_or_no_event_id_unchanged},
            {"online_only_fills_needs", t_page_extra_online_only_fills_needs},
            {"refused_wins_over_online", t_page_extra_refused_wins_over_online},
            {"said_look_and_settle_notes", t_page_extra_said_look_and_settle_notes},
            {"said_look_first_own_slot", t_page_extra_said_look_first_own_slot},
            {"wait_online_fallback", t_page_extra_wait_online_fallback})
