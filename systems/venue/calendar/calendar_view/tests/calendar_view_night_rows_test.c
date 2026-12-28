#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_rows_kit.h"

enum { NIGHT_HOUR = 3600, NIGHT_DECEMBER_4 = 20791, NIGHT_STATES = 5 };

static calendar_view_kit_reply night_reply;
static _Alignas(16) calendar_view_scratch night_scratch;

static const char *night_shown(const char *date, const char *now) {
    calendar_view_night_read read = {.calendar = vb_staged(), .content = vb_staged_content(), .scratch = &night_scratch,
                                     .now_utc = calendar_view_kit_local(now), .night = calendar_view_vb_day(date)};
    if (!calendar_view_night_collect(&read, night_reply.place, sizeof night_reply.place, &night_reply.bytes)) {
        return "not collected";
    }
    return calendar_view_kit_written(&night_reply, &calendar_view_night_table);
}

static bool night_says(const char *date, const char *now, const char *part) {
    return calendar_view_kit_holds(night_shown(date, now), part);
}

static venue_calendar_entry *night_event(unsigned number, const char *start, const char *end, const char *name) {
    venue_calendar_entry *entry = vb_event(number, calendar_view_kit_local(start), calendar_view_kit_local(end), name);
    if (entry == NULL || calendar_view_vb_publish() != EVTEST_OK) return NULL;
    return entry;
}

static void night_stage_ticket(calendar_ticket_row *ticket, const char *name, int64_t price, uint8_t couple) {
    ticket->en_len = (uint8_t)strlen(name);
    memcpy(ticket->name_en, name, strlen(name));
    ticket->price = price;
    ticket->per_couple = couple;
}

static void night_stage_text(char *part, uint16_t *bytes, const char *text) {
    *bytes = (uint16_t)strlen(text);
    memcpy(part, text, strlen(text));
}

static bool night_stage_content(void) {
    venue_calendar_content_entry *entry = &vb_staged_content()->entries[0];
    memset(entry, 0, sizeof *entry);
    vb_event_id(entry->event_id, 1);
    entry->used = 1;
    entry->has_content = 1;
    entry->has_tickets = 1;
    entry->tickets_count = 2;
    night_stage_ticket(&entry->tickets[0], "Single", 1500, 0);
    night_stage_ticket(&entry->tickets[1], "Couple", 2500, 1);
    night_stage_text(entry->djs, &entry->djs_bytes, "DJ Alpha\nDJ Beta");
    night_stage_text(entry->short_description_en, &entry->short_description_en_bytes, "Short EN");
    night_stage_text(entry->dress_code, &entry->dress_code_bytes, "Black");
    vb_staged_content()->n_entries = 1;
    return calendar_view_vb_publish() == EVTEST_OK;
}

static const char golden_night[] =
    "[{\"id\":\"2026-12-04\",\"night\":20791,\"day_words\":\"Today, Fri 4 Dec\",\"count\":1,\"earlier\":\"night:2026-12-03\","
    "\"earlier_words\":\"Thu 3 Dec\",\"later\":\"night:2026-12-05\",\"later_words\":\"Sat 5 Dec\",\"calm\":[],"
    "\"events\":[{\"id\":\"e1000000-0000-0000-0000-000000000001\",\"title\":\"Velvet\",\"time_words\":\"22:00 to 06:00\","
    "\"start\":1320,\"end\":360,\"kind\":\"Party\",\"series\":\"\",\"state\":\"open\",\"state_words\":\"\",\"over\":false,"
    "\"line_up\":\"DJ Alpha, DJ Beta\",\"beginning\":\"Short EN\",\"dress\":\"Black\","
    "\"to\":\"event:e1000000-0000-0000-0000-000000000001\",\"tickets\":["
    "{\"id\":\"e1000000-0000-0000-0000-000000000001.1\",\"name\":\"Single\",\"price\":1500,"
    "\"price_words\":\"15.00\xC2\xA0\xE2\x82\xAC\"},"
    "{\"id\":\"e1000000-0000-0000-0000-000000000001.2\",\"name\":\"Couple\",\"price\":2500,"
    "\"price_words\":\"25.00\xC2\xA0\xE2\x82\xAC for two\"}],\"notes\":[]}]}]";

static bool night_one(void) {
    return vb_standard() && night_event(1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Velvet") != NULL &&
           night_stage_content();
}

static void t_a_night_with_one_event_has_all_its_facts(ctest_t *test) {
    CHECK(test, night_one());
    CHECK_EQ_STR(test, night_shown("2026-12-04", "2026-12-04 12:00:00"), golden_night);
}

static void t_an_event_that_has_ended_is_over(ctest_t *test) {
    CHECK(test, night_one());
    CHECK(test, night_says("2026-12-04", "2026-12-05 05:59:59", "\"over\":false"));
    CHECK(test, night_says("2026-12-04", "2026-12-05 06:00:00", "\"over\":true"));
    CHECK(test, night_says("2026-12-04", "2026-12-05 06:59:59", "\"day_words\":\"Today, Fri 4 Dec\""));
    CHECK(test, night_says("2026-12-04", "2026-12-05 07:00:00", "\"day_words\":\"Fri 4 Dec\""));
    CHECK(test, night_says("2026-12-05", "2026-12-04 12:00:00", "\"day_words\":\"Tomorrow, Sat 5 Dec\""));
}

static void t_two_events_of_an_evening_stand_by_their_start(ctest_t *test) {
    CHECK(test, night_one());
    CHECK(test, night_event(2, "2026-12-04 21:00:00", "2026-12-04 23:00:00", "Early") != NULL);
    const char *shown = night_shown("2026-12-04", "2026-12-04 12:00:00");
    CHECK(test, calendar_view_kit_holds(shown, "\"count\":2"));
    CHECK(test, strstr(shown, "\"title\":\"Early\"") < strstr(shown, "\"title\":\"Velvet\""));
}

static void t_a_start_after_midnight_belongs_to_the_night_before(ctest_t *test) {
    CHECK(test, vb_standard() && night_event(1, "2026-12-05 01:00:00", "2026-12-05 05:00:00", "Late") != NULL);
    CHECK(test, night_says("2026-12-04", "2026-12-04 12:00:00", "\"title\":\"Late\""));
    CHECK(test, night_says("2026-12-05", "2026-12-04 12:00:00", "\"events\":[]"));
    CHECK(test, night_says("2026-12-05", "2026-12-04 12:00:00", "\"earlier\":\"night:2026-12-04\""));
}

static bool night_of_state(uint8_t status, uint8_t flags, const char *words) {
    venue_calendar_entry *entry = vb_standard() ? night_event(1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "One") : NULL;
    if (entry == NULL) return false;
    entry->core.status = status;
    entry->core.flags = flags;
    if (calendar_view_vb_publish() != EVTEST_OK) return false;
    return night_says("2026-12-04", "2026-12-04 12:00:00", words);
}

static void t_each_state_has_its_word(ctest_t *test) {
    static const char *const words[NIGHT_STATES] = {
        "\"state\":\"draft\",\"state_words\":\"Draft, not public\"", "\"state\":\"open\",\"state_words\":\"\"",
        "\"state\":\"completed\",\"state_words\":\"Over\"", "\"state\":\"cancelled\",\"state_words\":\"Cancelled\"",
        "\"state\":\"hidden\",\"state_words\":\"Not public\""};
    for (uint8_t status = 0; status < NIGHT_STATES; status++) CHECK(test, night_of_state(status, 0, words[status]));
    CHECK(test, night_of_state(9, 0, words[0]));
}

static void t_cancelled_wins_over_sold_out(ctest_t *test) {
    CHECK(test, night_of_state(1, 1, "\"state\":\"sold_out\",\"state_words\":\"Sold out\""));
    CHECK(test, night_of_state(3, 1, "\"state\":\"cancelled\""));
    CHECK(test, night_of_state(0, 1, "\"state\":\"draft\""));
}

static void t_a_night_without_an_event_names_the_next_one(ctest_t *test) {
    CHECK(test, vb_standard() && night_event(1, "2026-12-20 22:00:00", "2026-12-21 04:00:00", "Later") != NULL);
    const char *shown = night_shown("2026-12-10", "2026-12-04 12:00:00");
    CHECK(test, calendar_view_kit_holds(shown, "\"count\":0"));
    CHECK(test, calendar_view_kit_holds(shown, "\"calm\":[{\"text\":\"No event on this night. Next: Later, Sun 20 Dec.\"}]"));
    CHECK(test, calendar_view_kit_holds(shown, "\"later\":\"night:2026-12-20\""));
    CHECK(test, calendar_view_kit_holds(shown, "\"earlier\":\"night:2026-12-09\""));
    CHECK(test, calendar_view_kit_holds(shown, "\"found_later\":\"night:2026-12-20\""));
    CHECK(test, strstr(shown, "found_earlier") == NULL);
}

static void t_a_night_with_nothing_after_it_is_only_calm(ctest_t *test) {
    venue_calendar_entry *entry = NULL;
    CHECK(test, vb_standard());
    CHECK(test, (entry = night_event(1, "2026-12-20 22:00:00", "2026-12-21 04:00:00", "Off")) != NULL);
    entry->core.status = 3;
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK);
    const char *shown = night_shown("2026-12-10", "2026-12-04 12:00:00");
    CHECK(test, calendar_view_kit_holds(shown, "\"calm\":[{\"text\":\"No event on this night.\"}]"));
    CHECK(test, calendar_view_kit_holds(shown, "\"later\":\"night:2026-12-20\""));
}

static bool night_offers_later(const char *start, const char *end, uint8_t status) {
    venue_calendar_entry *entry = vb_standard() ? night_event(1, start, end, "Far") : NULL;
    if (entry == NULL) return false;
    entry->core.status = status;
    if (calendar_view_vb_publish() != EVTEST_OK) return false;
    return night_says("2026-12-04", "2026-12-04 12:00:00", "\"found_later\":");
}

static void t_a_night_is_offered_up_to_the_reach_of_the_search(ctest_t *test) {
    CHECK(test, night_offers_later("2027-02-04 22:00:00", "2027-02-05 04:00:00", 1));
    CHECK(test, !night_offers_later("2027-02-05 22:00:00", "2027-02-06 04:00:00", 1));
}

static void t_a_cancelled_night_is_offered_and_a_draft_is_not(ctest_t *test) {
    CHECK(test, night_offers_later("2026-12-20 22:00:00", "2026-12-21 04:00:00", 3));
    CHECK(test, !night_offers_later("2026-12-20 22:00:00", "2026-12-21 04:00:00", 0));
}

static void t_a_neighbour_of_another_year_has_its_year(ctest_t *test) {
    CHECK(test, vb_standard() && night_event(1, "2026-12-31 22:00:00", "2027-01-01 04:00:00", "Old") != NULL);
    CHECK(test, night_event(2, "2027-01-02 22:00:00", "2027-01-03 04:00:00", "New") != NULL);
    const char *shown = night_shown("2027-01-01", "2027-01-02 12:00:00");
    CHECK(test, calendar_view_kit_holds(shown, "\"earlier_words\":\"Thu 31 Dec 2026\""));
    CHECK(test, calendar_view_kit_holds(shown, "\"later_words\":\"Sat 2 Jan\""));
}

static bool night_around_hidden(uint8_t status) {
    venue_calendar_entry *entry = vb_standard() ? night_event(1, "2026-12-07 22:00:00", "2026-12-08 04:00:00", "No") : NULL;
    if (entry == NULL) return false;
    entry->core.status = status;
    return calendar_view_vb_publish() == EVTEST_OK &&
           night_says("2026-12-05", "2026-12-04 12:00:00", "\"later\":\"night:2026-12-06\"");
}

static void t_the_arrows_pass_over_drafts_and_hidden_nights(ctest_t *test) {
    CHECK(test, night_around_hidden(0));
    CHECK(test, night_around_hidden(4));
    CHECK(test, !night_around_hidden(2));
}

static void t_the_arrows_reach_sixty_two_nights(ctest_t *test) {
    CHECK(test, vb_standard() && night_event(1, "2027-02-04 22:00:00", "2027-02-05 04:00:00", "Far") != NULL);
    CHECK(test, night_says("2026-12-04", "2026-12-04 12:00:00", "\"later\":\"night:2027-02-04\""));
    CHECK(test, night_says("2026-12-03", "2026-12-04 12:00:00", "\"later\":\"night:2026-12-04\""));
    CHECK(test, night_says("2027-04-07", "2026-12-04 12:00:00", "\"earlier\":\"night:2027-02-04\""));
    CHECK(test, night_says("2027-04-08", "2026-12-04 12:00:00", "\"earlier\":\"night:2027-04-07\""));
}

static void t_new_year_s_night_is_the_night_of_its_start_also_while_it_runs(ctest_t *test) {
    CHECK(test, vb_standard() && night_event(1, "2026-12-31 22:00:00", "2027-01-01 09:00:00", "New year") != NULL);
    CHECK(test, night_says("2026-12-31", "2027-01-01 06:59:59", "\"title\":\"New year\""));
    CHECK(test, night_says("2026-12-31", "2027-01-01 08:00:00", "\"title\":\"New year\""));
    CHECK(test, night_says("2027-01-01", "2027-01-01 08:00:00", "\"events\":[]"));
    CHECK(test, night_says("2026-12-30", "2026-12-30 12:00:00", "\"later_words\":\"Thu 31 Dec\""));
    CHECK(test, night_says("2027-01-02", "2026-12-30 12:00:00", "\"day_words\":\"Sat 2 Jan 2027\""));
}

static bool night_over_the_change(const char *start, const char *end, const char *date, const char *words) {
    if (!vb_standard() || night_event(1, start, end, "Change") == NULL) return false;
    return night_says(date, "2026-12-04 12:00:00", words);
}

static void t_the_change_of_clocks_moves_no_hour(ctest_t *test) {
    CHECK(test, night_over_the_change("2027-03-27 22:00:00", "2027-03-28 07:00:00", "2027-03-27",
                                      "\"time_words\":\"22:00 to 07:00\",\"start\":1320,\"end\":420"));
    CHECK(test, night_over_the_change("2027-10-30 22:00:00", "2027-10-31 04:00:00", "2027-10-30",
                                      "\"time_words\":\"22:00 to 04:00\",\"start\":1320,\"end\":240"));
}

static bool night_asked(int32_t night, bool with_calendar, bool with_scratch) {
    calendar_view_night_read read = {.calendar = with_calendar ? vb_staged() : NULL,
                                     .scratch = with_scratch ? &night_scratch : NULL, .night = night};
    return calendar_view_night_collect(&read, night_reply.place, sizeof night_reply.place, &night_reply.bytes);
}

static void t_a_question_that_is_not_whole_gives_nothing(ctest_t *test) {
    CHECK(test, vb_standard() && night_asked(0, true, true) && night_asked(84005, true, true));
    CHECK(test, !night_asked(-1, true, true) && !night_asked(84006, true, true));
    CHECK(test, !night_asked(NIGHT_DECEMBER_4, false, true));
    CHECK(test, !night_asked(NIGHT_DECEMBER_4, true, false));
    CHECK(test, !calendar_view_night_collect(NULL, night_reply.place, sizeof night_reply.place, &night_reply.bytes));
}

static const uint8_t night_expected_shapes[30] = {
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 10, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 8, 8, 8, 8, 9
};

static const uint8_t night_expected_keys[30] = {
    16, 2, 14, 6, 22, 23, 24, 25, 35, 36, 11, 16, 13, 3, 15, 17, 18, 4, 19, 20, 26, 27, 28, 29, 21, 16, 1, 30,
    31, 11
};

static const uint8_t night_expected_kinds[30] = {
    2, 7, 1, 5, 11, 11, 1, 1, 11, 11, 1, 2, 1, 1, 9, 9, 1, 1, 10, 1, 4, 1, 1, 1, 11, 2, 1, 6, 1, 1
};

static const uint8_t night_expected_ranks[30] = {
    3, 1, 3, 2, 1, 1, 3, 3, 3, 3, 1, 3, 1, 3, 2, 2, 2, 2, 1, 3, 3, 1, 1, 2, 1, 3, 1, 1, 3, 1
};

static const uint8_t night_expected_classes[30] = {
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1
};

static const uint8_t night_expected_words_of[30] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 30, 0
};

static const char *const night_expected_names[30] = {
    "id", "night", "day_words", "count", "earlier", "later", "earlier_words", "later_words", "found_earlier",
    "found_later", "text", "id", "title", "time_words", "start", "end", "kind", "series", "state",
    "state_words", "over", "line_up", "beginning", "dress", "to", "id", "name", "price", "price_words", "text"
};

static const char *const night_expected_labels[30] = {
    "Number", "Night", "Day", "Events", "Night before", "Night after", "Night before", "Night after",
    "Night before with an event", "Night after with an event", "No event", "Number", "Event", "Time", "From",
    "To", "Kind", "Series", "State", "Status", "Over", "Line-up", "About", "Dress code", "Open", "Number",
    "Ticket", "Price", "Price", "Note"
};

static void calendar_view_night_rows_meta_check(ctest_t *test, uint32_t index) {
    const rows_field *col = &calendar_view_night_table.columns[index];
    CHECK_EQ_STR(test, col->name, night_expected_names[index]);
    CHECK_EQ_STR(test, col->label, night_expected_labels[index]);
    CHECK_EQ_U64(test, col->shape, night_expected_shapes[index]);
    CHECK_EQ_U64(test, col->key, night_expected_keys[index]);
    CHECK_EQ_U64(test, col->kind, night_expected_kinds[index]);
    CHECK_EQ_U64(test, col->rank, night_expected_ranks[index]);
    CHECK_EQ_U64(test, col->class, night_expected_classes[index]);
    CHECK_EQ_U64(test, col->words_of, night_expected_words_of[index]);
}

static void calendar_view_night_rows_t_table_pairs_price_words(ctest_t *test) {
    uint32_t paired = 0;
    CHECK(test, rows_table_sound(&calendar_view_night_table));
    CHECK(test, rows_table_told(&calendar_view_night_table));
    CHECK_EQ_U64(test, calendar_view_night_table.column_count, 30);
    for (uint32_t index = 0; index < 30u; index++) {
        calendar_view_night_rows_meta_check(test, index);
        if (calendar_view_night_table.columns[index].words_of != 0u) {
            paired++;
            CHECK_EQ_STR(test, calendar_view_night_table.columns[index].name, "price_words");
            CHECK_EQ_U64(test, calendar_view_night_table.columns[index].words_of, 30);
        }
    }
    CHECK_EQ_U64(test, paired, 1);
    CHECK_EQ_STR(test, calendar_view_night_table.columns[27].name, "price");
    CHECK_EQ_U64(test, calendar_view_night_table.columns[27].key, 30);
}

static bool night_stage_free_and_couple(void) {
    venue_calendar_content_entry *entry = &vb_staged_content()->entries[0];
    memset(entry, 0, sizeof *entry);
    vb_event_id(entry->event_id, 1);
    entry->used = 1;
    entry->has_content = 1;
    entry->has_tickets = 1;
    entry->tickets_count = 2;
    night_stage_ticket(&entry->tickets[0], "Free", 0, 0);
    night_stage_ticket(&entry->tickets[1], "Pair", 3000, 1);
    vb_staged_content()->n_entries = 1;
    return calendar_view_vb_publish() == EVTEST_OK;
}

static void calendar_view_night_rows_t_free_and_couple_tickets(ctest_t *test) {
    CHECK(test, vb_standard() && night_event(1, "2026-12-04 22:00:00", "2026-12-05 06:00:00", "Velvet") != NULL);
    CHECK(test, night_stage_free_and_couple());
    const char *shown = night_shown("2026-12-04", "2026-12-04 12:00:00");
    CHECK(test, calendar_view_kit_holds(shown, "\"name\":\"Free\",\"price\":0,\"price_words\":\"0.00\xC2\xA0\xE2\x82\xAC\""));
    CHECK(test, calendar_view_kit_holds(shown, "\"name\":\"Pair\",\"price\":3000,\"price_words\":\"30.00\xC2\xA0\xE2\x82\xAC for two\""));
}

static bool calendar_view_night_rows_around(const char *date, calendar_view_night_page *page) {
    calendar_view_night_read read = {.calendar = vb_staged(), .scratch = &night_scratch, .night = calendar_view_vb_day(date)};
    return calendar_view_night_around_page(&read, page);
}

static void calendar_view_night_rows_check_page_side(ctest_t *test, const char *date, const char *before, const char *after) {
    calendar_view_night_page page;
    CHECK(test, calendar_view_night_rows_around(date, &page));
    CHECK(test, page.earlier_found == (before != NULL));
    CHECK(test, page.later_found == (after != NULL));
    if (before != NULL) CHECK_EQ_U64(test, (uint64_t)page.earlier, (uint64_t)calendar_view_vb_day(before));
    if (after != NULL) CHECK_EQ_U64(test, (uint64_t)page.later, (uint64_t)calendar_view_vb_day(after));
}

static void calendar_view_night_rows_t_around_page_matches_first_and_sides(ctest_t *test) {
    calendar_view_night_page page;
    CHECK(test, !calendar_view_night_around_page(NULL, &page) && vb_standard());
    CHECK(test, !calendar_view_night_around_page(&(calendar_view_night_read){.calendar = vb_staged(), .scratch = &night_scratch}, NULL));
    CHECK(test, calendar_view_night_rows_around("2026-12-04", &page));
    CHECK(test, page.count == 0 && !page.earlier_found && !page.later_found);
    night_event(1, "2026-12-03 22:00:00", "2026-12-04 04:00:00", "Before Night");
    night_event(2, "2026-12-04 20:00:00", "2026-12-04 23:00:00", "Draft Early")->core.status = 0;
    night_event(3, "2026-12-04 22:00:00", "2026-12-05 04:00:00", "Public Late");
    night_event(4, "2026-12-06 22:00:00", "2026-12-07 04:00:00", "After Night");
    CHECK(test, calendar_view_night_rows_around("2026-12-04", &page));
    CHECK_EQ_U64(test, page.count, 2);
    CHECK_EQ_MEM(test, page.title.bytes, page.title.len, "Public Late", 11);
    calendar_view_night_rows_check_page_side(test, "2026-12-04", "2026-12-03", "2026-12-06");
}

static void calendar_view_night_rows_t_around_page_matches_sides(ctest_t *test) {
    CHECK(test, vb_standard());
    night_event(1, "2027-01-15 22:00:00", "2027-01-16 04:00:00", "First Night");
    night_event(2, "2027-01-16 22:00:00", "2027-01-17 04:00:00", "Middle Night");
    night_event(3, "2027-01-17 22:00:00", "2027-01-18 04:00:00", "Last Night");
    calendar_view_night_rows_check_page_side(test, "2027-01-15", NULL, "2027-01-16");
    calendar_view_night_rows_check_page_side(test, "2027-01-16", "2027-01-15", "2027-01-17");
    calendar_view_night_rows_check_page_side(test, "2027-01-17", "2027-01-16", NULL);
    calendar_view_night_rows_check_page_side(test, "2027-09-01", NULL, NULL);
}

static void calendar_view_night_rows_t_around_page_cancelled_first(ctest_t *test) {
    calendar_view_night_page page;
    CHECK(test, vb_standard());
    night_event(1, "2026-12-04 20:00:00", "2026-12-04 23:00:00", "Called Off")->core.status = 3;
    night_event(2, "2026-12-04 22:00:00", "2026-12-05 04:00:00", "Still On");
    CHECK(test, calendar_view_night_rows_around("2026-12-04", &page));
    CHECK_EQ_U64(test, page.count, 2);
    CHECK_EQ_MEM(test, page.title.bytes, page.title.len, "Called Off", 10);
}

CTEST_SUITE("calendar_view_night_rows",
            {"a_night_is_offered_up_to_the_reach_of_the_search", t_a_night_is_offered_up_to_the_reach_of_the_search},
            {"a_cancelled_night_is_offered_and_a_draft_is_not", t_a_cancelled_night_is_offered_and_a_draft_is_not},
            {"a_neighbour_of_another_year_has_its_year", t_a_neighbour_of_another_year_has_its_year},
            {"a_night_with_one_event_has_all_its_facts", t_a_night_with_one_event_has_all_its_facts},
            {"an_event_that_has_ended_is_over", t_an_event_that_has_ended_is_over},
            {"two_events_of_an_evening_stand_by_their_start", t_two_events_of_an_evening_stand_by_their_start},
            {"a_start_after_midnight_belongs_to_the_night_before", t_a_start_after_midnight_belongs_to_the_night_before},
            {"each_state_has_its_word", t_each_state_has_its_word},
            {"cancelled_wins_over_sold_out", t_cancelled_wins_over_sold_out},
            {"a_night_without_an_event_names_the_next_one", t_a_night_without_an_event_names_the_next_one},
            {"a_night_with_nothing_after_it_is_only_calm", t_a_night_with_nothing_after_it_is_only_calm},
            {"the_arrows_pass_over_drafts_and_hidden_nights", t_the_arrows_pass_over_drafts_and_hidden_nights},
            {"the_arrows_reach_sixty_two_nights", t_the_arrows_reach_sixty_two_nights},
            {"new_year_s_night_is_the_night_of_its_start_also_while_it_runs", t_new_year_s_night_is_the_night_of_its_start_also_while_it_runs},
            {"the_change_of_clocks_moves_no_hour", t_the_change_of_clocks_moves_no_hour},
            {"a_question_that_is_not_whole_gives_nothing", t_a_question_that_is_not_whole_gives_nothing},
            {"table_pairs_price_words", calendar_view_night_rows_t_table_pairs_price_words},
            {"free_and_couple_tickets", calendar_view_night_rows_t_free_and_couple_tickets},
            {"around_page_matches_first_and_sides", calendar_view_night_rows_t_around_page_matches_first_and_sides},
            {"around_page_matches_sides", calendar_view_night_rows_t_around_page_matches_sides},
            {"around_page_cancelled_first", calendar_view_night_rows_t_around_page_cancelled_first})
