#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

static void set_part(char *dest, uint16_t *len_out, const char *text) {
    size_t length = strlen(text);
    memcpy(dest, text, length);
    *len_out = (uint16_t)length;
}

static void stage_content_lists(venue_calendar_content_entry *entry, uint8_t tickets_cut, uint8_t images_cut) {
    static const char url[] = "https://media.club.example/e/p.jpg";
    entry->has_tickets = 1u;
    entry->tickets_count = 1u;
    entry->tickets_cut = tickets_cut;
    entry->tickets[0].price = 1505;
    entry->tickets[0].per_couple = 1u;
    entry->tickets[0].en_len = 6u;
    memcpy(entry->tickets[0].name_en, "Couple", 6u);
    entry->tickets[0].bg_len = 6u;
    memcpy(entry->tickets[0].name_bg, "Couple", 6u);
    entry->has_images = 1u;
    entry->images_count = 1u;
    entry->images_cut = images_cut;
    entry->images[0].order = 3u;
    entry->images[0].var_len = 8u;
    memcpy(entry->images[0].variant, "portrait", 8u);
    entry->images[0].url_len = (uint16_t)(sizeof url - 1u);
    memcpy(entry->images[0].url, url, sizeof url - 1u);
}

static void stage_full_content(unsigned number, uint16_t cut_fields, uint8_t tickets_cut, uint8_t images_cut) {
    venue_calendar_content_entry *entry = &vb_staged_content()->entries[0];
    memset(entry, 0, sizeof *entry);
    vb_event_id(entry->event_id, number);
    entry->used = 1u;
    entry->has_content = 1u;
    entry->cut_fields = cut_fields;
    set_part(entry->djs, &entry->djs_bytes, "DJ Alpha\nDJ Beta");
    set_part(entry->short_description_en, &entry->short_description_en_bytes, "Short EN");
    set_part(entry->short_description_bg, &entry->short_description_bg_bytes, "Short BG");
    set_part(entry->description_en, &entry->description_en_bytes, "Full EN");
    set_part(entry->description_bg, &entry->description_bg_bytes, "Full BG");
    set_part(entry->dress_code, &entry->dress_code_bytes, "Black");
    stage_content_lists(entry, tickets_cut, images_cut);
    vb_staged_content()->n_entries = 1u;
}

static void fill_maximal_lists(venue_calendar_content_entry *entry) {
    entry->tickets_count = 16u;
    for (uint8_t idx = 0; idx < 16u; idx++) {
        entry->tickets[idx].en_len = 64u;
        memset(entry->tickets[idx].name_en, 'T', 64u);
        entry->tickets[idx].bg_len = 128u;
        memset(entry->tickets[idx].name_bg, 'K', 128u);
    }
    entry->images_count = 16u;
    for (uint8_t idx = 0; idx < 16u; idx++) {
        entry->images[idx].var_len = 32u;
        memset(entry->images[idx].variant, 'p', 32u);
        entry->images[idx].url_len = 256u;
        memcpy(entry->images[idx].url, "https://", 8u);
        memset(entry->images[idx].url + 8u, 'x', 248u);
    }
}

static void fill_maximal_entry(venue_calendar_content_entry *entry) {
    memset(entry->djs, 'C', CALENDAR_DJS_MAX);
    entry->djs_bytes = CALENDAR_DJS_MAX;
    memset(entry->description_en, 'A', CALENDAR_DESCRIPTION_EN_MAX);
    entry->description_en_bytes = CALENDAR_DESCRIPTION_EN_MAX;
    memset(entry->description_bg, 'B', CALENDAR_DESCRIPTION_BG_MAX);
    entry->description_bg_bytes = CALENDAR_DESCRIPTION_BG_MAX;
    memset(entry->short_description_en, 'D', CALENDAR_SHORT_DESCRIPTION_EN_MAX);
    entry->short_description_en_bytes = CALENDAR_SHORT_DESCRIPTION_EN_MAX;
    memset(entry->short_description_bg, 'E', CALENDAR_SHORT_DESCRIPTION_BG_MAX);
    entry->short_description_bg_bytes = CALENDAR_SHORT_DESCRIPTION_BG_MAX;
    memset(entry->dress_code, 'F', CALENDAR_DRESS_CODE_MAX);
    entry->dress_code_bytes = CALENDAR_DRESS_CODE_MAX;
    memset(entry->dress_code_bg, 'G', CALENDAR_DRESS_CODE_BG_MAX);
    entry->dress_code_bg_bytes = CALENDAR_DRESS_CODE_BG_MAX;
    fill_maximal_lists(entry);
}

static bool full_content_text_matches(void) {
    return vb_has("Example Night\nid: e1000000-0000-0000-0000-000000000001\n") && vb_has("djs: DJ Alpha, DJ Beta\n") &&
           vb_has("description_en: Full EN\n") && vb_has("dress_code_bg: (none)\n") &&
           vb_has("- Couple / Couple | 15.05 EUR | per couple\n") &&
           vb_has("- portrait | order 3 | https://media.club.example/e/p.jpg\n") &&
           vb_has("cut_fields: description_en, tickets, images\n");
}

static void t_get_event_content_shows_full_event_and_cut_fields(ctest_t *test) {
    calendar_content_answered answered = vb_content(1);
    bool staged = vb_standard() && vb_series(1, "Monthly") && vb_published(1, VB_START, VB_END, "Example Night");
    CHECK(test, staged && vb_link(1, 1));
    stage_full_content(1, CALENDAR_CUT_DESCRIPTION_EN, 1u, 1u);
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, vb_shows_content(&answered));
    CHECK(test, !vb_is_error());
    CHECK(test, full_content_text_matches());
}

static void t_get_event_content_without_content_says_not_mirrored(ctest_t *test) {
    calendar_content_answered answered = vb_content(2);
    CHECK(test, vb_standard() && vb_published(2, VB_START, VB_END, "Plain Night"));
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, vb_shows_content(&answered) && !vb_is_error());
    CHECK(test, vb_has("content not mirrored\n"));
    CHECK(test, vb_has("tickets: (none)\n"));
    CHECK(test, vb_has("images: (none)\n"));
    CHECK(test, !vb_has("cut_fields:"));
}

static void t_get_event_content_invalid_utf8_returns_error(ctest_t *test) {
    calendar_content_answered answered = vb_content(3);
    vb_reply reply = {.is_error = true, .text = "the calendar holds text that is not valid UTF-8"};
    CHECK(test, vb_standard() && vb_published(3, VB_START, VB_END, "Bad Text Night"));
    stage_full_content(3, 0, 0, 0);
    vb_staged_content()->entries[0].description_en[0] = (char)0xFF;
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, vb_content_reply_is(&answered, "", &reply));
}

static void t_get_event_content_truncates_cleanly_at_budget(ctest_t *test) {
    calendar_content_answered answered = vb_content(4);
    CHECK(test, vb_standard() && vb_published(4, VB_START, VB_END, "Huge Night"));
    stage_full_content(4, 0, 0, 0);
    fill_maximal_entry(&vb_staged_content()->entries[0]);
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, vb_shows_content(&answered) && !vb_is_error());
    CHECK(test, vb_text_bytes() <= CALENDAR_VIEW_TEXT_BUDGET);
    CHECK(test, vb_has("truncated\n"));
}

static void t_get_event_content_missing_event_reports_not_found(ctest_t *test) {
    calendar_content_answered answered = vb_content(99);
    CHECK(test, vb_standard() && calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, vb_shows_content(&answered) && !vb_is_error());
    CHECK(test, vb_text_is("event not found: e1000000-0000-0000-0000-000000000063\n"));
}

CTEST_SUITE("calendar_view_content",
            {"get_event_content_shows_full_event_and_cut_fields", t_get_event_content_shows_full_event_and_cut_fields},
            {"get_event_content_without_content_says_not_mirrored",
             t_get_event_content_without_content_says_not_mirrored},
            {"get_event_content_invalid_utf8_returns_error", t_get_event_content_invalid_utf8_returns_error},
            {"get_event_content_truncates_cleanly_at_budget", t_get_event_content_truncates_cleanly_at_budget},
            {"get_event_content_missing_event_reports_not_found", t_get_event_content_missing_event_reports_not_found})
