#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_rows_kit.h"

enum { TEXTS_ROOM = 1024, TEXTS_DECEMBER_4 = 20791, TEXTS_WORDS = 100 };

static calendar_view_kit_reply texts_reply;
static _Alignas(16) calendar_view_scratch texts_scratch;
static char texts_given[TEXTS_ROOM];
static char texts_wanted[TEXTS_ROOM];

static const char *texts_shown_with(const venue_calendar_content *content) {
    calendar_view_night_read read = {.calendar = vb_staged(), .content = content, .scratch = &texts_scratch,
                                     .now_utc = VB_NOON_DEC_4, .night = TEXTS_DECEMBER_4};
    if (calendar_view_vb_publish() != EVTEST_OK) return "not published";
    if (!calendar_view_night_collect(&read, texts_reply.place, sizeof texts_reply.place, &texts_reply.bytes)) {
        return "not collected";
    }
    return calendar_view_kit_written(&texts_reply, &calendar_view_night_table);
}

static bool texts_say(const char *part) {
    return calendar_view_kit_holds(texts_shown_with(vb_staged_content()), part);
}

static venue_calendar_content_entry *texts_entry(void) {
    venue_calendar_content_entry *entry = &vb_staged_content()->entries[0];
    if (!vb_standard() || vb_event(1, VB_START, VB_END, "Velvet") == NULL) return NULL;
    memset(entry, 0, sizeof *entry);
    vb_event_id(entry->event_id, 1);
    entry->used = 1;
    entry->has_content = 1;
    vb_staged_content()->n_entries = 1;
    return entry;
}

static void texts_put(char *part, uint16_t *bytes, const char *text) {
    *bytes = (uint16_t)strlen(text);
    memcpy(part, text, strlen(text));
}

static const char *texts_repeated(char *room, const char *piece, size_t times) {
    size_t used = 0;
    for (size_t index = 0; index < times; index++) {
        memcpy(room + used, piece, strlen(piece));
        used += strlen(piece);
    }
    room[used] = 0;
    return room;
}

static const char *texts_member(char *room, const char *name, const char *value, const char *end) {
    const char *const parts[] = {"\"", name, "\":\"", value, end, "\""};
    size_t used = 0;
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        memcpy(room + used, parts[index], strlen(parts[index]));
        used += strlen(parts[index]);
    }
    room[used] = 0;
    return room;
}

static void t_an_event_without_texts_says_what_is_missing(ctest_t *test) {
    CHECK(test, vb_standard() && vb_event(1, VB_START, VB_END, "Bare") != NULL);
    const char *shown = texts_shown_with(NULL);
    CHECK(test, calendar_view_kit_holds(shown, "\"texts\":\"missing\",\"series\":null,\"line_up\":null,\"line_up_more_count\":null,"
                                               "\"about\":null,\"dress\":null"));
    CHECK(test, calendar_view_kit_holds(shown, "\"tickets\":[]"));
}

static void t_cut_texts_are_told_and_the_other_language_stands_in(ctest_t *test) {
    venue_calendar_content_entry *entry = texts_entry();
    CHECK(test, entry != NULL);
    entry->cut_fields = 1;
    texts_put(entry->short_description_bg, &entry->short_description_bg_bytes, "Only here");
    texts_put(entry->dress_code_bg, &entry->dress_code_bg_bytes, "Black\r\nonly");
    CHECK(test, texts_say("\"texts\":\"cut\""));
    CHECK(test, texts_say("\"about\":\"Only here\",\"dress\":\"Black  only\""));
}

static void t_a_beginning_is_cut_at_a_space_under_280_bytes(ctest_t *test) {
    venue_calendar_content_entry *entry = texts_entry();
    CHECK(test, entry != NULL);
    texts_put(entry->short_description_en, &entry->short_description_en_bytes,
              texts_repeated(texts_given, "abcd ", TEXTS_WORDS));
    CHECK(test, texts_say(texts_member(texts_given, "about", texts_repeated(texts_wanted, "abcd ", 54), "abcd...")));
}

static void t_a_dress_code_of_160_bytes_is_whole_and_161_are_cut(ctest_t *test) {
    venue_calendar_content_entry *entry = texts_entry();
    CHECK(test, entry != NULL);
    texts_put(entry->dress_code, &entry->dress_code_bytes, texts_repeated(texts_given, "x", 160));
    CHECK(test, texts_say(texts_member(texts_wanted, "dress", texts_given, "")));
    texts_put(entry->dress_code, &entry->dress_code_bytes, texts_repeated(texts_given, "x", 161));
    CHECK(test, texts_say(texts_member(texts_wanted, "dress", texts_repeated(texts_given, "x", 157), "...")));
}

static void t_a_cut_never_parts_a_letter(ctest_t *test) {
    venue_calendar_content_entry *entry = texts_entry();
    CHECK(test, entry != NULL);
    texts_put(entry->dress_code, &entry->dress_code_bytes, texts_repeated(texts_given, "\xD0\xB6", TEXTS_WORDS));
    CHECK(test, texts_say(texts_member(texts_given, "dress", texts_repeated(texts_wanted, "\xD0\xB6", 78), "...")));
}

static void t_a_long_line_up_keeps_whole_names(ctest_t *test) {
    venue_calendar_content_entry *entry = texts_entry();
    CHECK(test, entry != NULL);
    texts_put(entry->djs, &entry->djs_bytes, texts_repeated(texts_given, "Invented Disc Jockey\n", 16));
    CHECK(test, texts_say(texts_member(texts_given, "line_up", texts_repeated(texts_wanted, "Invented Disc Jockey, ", 9),
                                       "Invented Disc Jockey")));
    CHECK(test, texts_say("\"line_up_more_count\":6"));
}

static bool texts_two_names(size_t second, const char *words) {
    venue_calendar_content_entry *entry = texts_entry();
    size_t used = 119;
    if (entry == NULL) return false;
    memset(entry->djs, 'a', used);
    entry->djs[used] = '\n';
    memset(entry->djs + used + 1, 'b', second);
    entry->djs_bytes = (uint16_t)(used + 1 + second);
    return texts_say(words);
}

static void t_a_line_up_of_240_bytes_is_whole(ctest_t *test) {
    CHECK(test, texts_two_names(119, "bbbb\",\"line_up_more_count\":0"));
    CHECK(test, texts_two_names(120, "aaaa\",\"line_up_more_count\":1"));
}

static void t_one_name_longer_than_the_line_is_cut(ctest_t *test) {
    venue_calendar_content_entry *entry = texts_entry();
    CHECK(test, entry != NULL);
    texts_put(entry->djs, &entry->djs_bytes, texts_repeated(texts_given, "n", 300));
    CHECK(test, texts_say(texts_member(texts_given, "line_up", texts_repeated(texts_wanted, "n", 221), "...")));
}

static void t_broken_text_costs_one_field(ctest_t *test) {
    venue_calendar_content_entry *entry = texts_entry();
    CHECK(test, entry != NULL);
    texts_put(entry->djs, &entry->djs_bytes, "Fine\n\xFF");
    texts_put(entry->short_description_en, &entry->short_description_en_bytes, "\xFF");
    texts_put(entry->dress_code, &entry->dress_code_bytes, "Black");
    CHECK(test, texts_say("\"line_up\":\"?\",\"line_up_more_count\":0,\"about\":\"?\",\"dress\":\"Black\""));
    CHECK(test, texts_say("\"title\":\"Velvet\""));
}

static void t_a_ticket_without_a_name_has_its_number(ctest_t *test) {
    venue_calendar_content_entry *entry = texts_entry();
    CHECK(test, entry != NULL);
    entry->has_tickets = 1;
    entry->tickets_count = 1;
    memset(&entry->tickets[0], 0, sizeof entry->tickets[0]);
    entry->tickets[0].price = 431050;
    CHECK(test, texts_say("\"number_count\":1,\"price_cents\":431050,\"for_two\":false,\"name\":null"));
}

static uint64_t texts_left_out(void) {
    rows_data data;
    if (!rows_data_open(&data, texts_reply.place, texts_reply.bytes, &calendar_view_night_table)) return 0;
    return rows_data_rest(&data, (rows_place){0, texts_reply.bytes}, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
}

static bool texts_events(unsigned count) {
    if (!vb_standard()) return false;
    for (unsigned number = 1; number <= count; number++) {
        if (vb_event(number, VB_START + (int64_t)number, VB_END, "Many") == NULL) return false;
    }
    return texts_say("\"events_count\":");
}

static void t_a_ninth_event_is_counted_and_not_shown(ctest_t *test) {
    CHECK(test, texts_events(8));
    CHECK_EQ_U64(test, texts_left_out(), 0);
    CHECK(test, texts_events(9));
    CHECK_EQ_U64(test, texts_left_out(), 1);
    CHECK(test, texts_say("\"events_count\":9"));
}

static void t_the_events_above_eight_are_a_number(ctest_t *test) {
    CHECK(test, texts_events(8));
    CHECK(test, texts_say("\"events_count\":8,\"left_out_count\":0"));
    CHECK(test, texts_events(10));
    CHECK(test, texts_say("\"events_count\":10,\"left_out_count\":2"));
}

static bool texts_drafts_before_a_published(void) {
    if (!texts_events(8)) return false;
    for (uint32_t index = 0; index < 8; index++) vb_staged()->events[index].core.status = 0;
    if (vb_event(9, VB_START + 3600, VB_END, "Published last") == NULL) return false;
    return texts_say("\"events_count\":9");
}

static void t_a_published_event_stands_before_eight_earlier_drafts(ctest_t *test) {
    CHECK(test, texts_drafts_before_a_published());
    CHECK(test, texts_say("\"events\":[{\"id\":\"e1000000-0000-0000-0000-000000000009\",\"title\":\"Published last\""));
    CHECK_EQ_U64(test, texts_left_out(), 1);
}

static bool texts_columns_open(void) {
    bool open = calendar_view_night_table.column_count > 0;
    for (uint16_t index = 0; index < calendar_view_night_table.column_count; index++) {
        open = open && calendar_view_night_table.columns[index].class == ROWS_CLASS_OPEN;
    }
    return open;
}

static void t_nothing_but_the_named_texts_leaves(ctest_t *test) {
    venue_calendar_content_entry *entry = texts_entry();
    CHECK(test, entry != NULL);
    texts_put(entry->description_en, &entry->description_en_bytes, "MARKED long text");
    CHECK(test, !texts_say("MARKED"));
    CHECK(test, texts_columns_open());
}

static bool texts_label_plain(const char *label) {
    return strstr(label, "words") == NULL && strstr(label, "Id") == NULL && strstr(label, " id") == NULL &&
           strcmp(label, "Calm") != 0;
}

static bool texts_labels_plain(const rows_table *table) {
    bool plain = table->column_count > 0;
    for (uint16_t index = 0; index < table->column_count; index++) {
        plain = plain && texts_label_plain(table->columns[index].label);
    }
    return plain;
}

static void t_no_label_is_a_word_of_the_program(ctest_t *test) {
    CHECK(test, texts_labels_plain(&calendar_view_night_table));
    CHECK(test, texts_labels_plain(&calendar_view_upcoming_table));
}

CTEST_SUITE("calendar_view_night_texts",
            {"an_event_without_texts_says_what_is_missing", t_an_event_without_texts_says_what_is_missing},
            {"cut_texts_are_told_and_the_other_language_stands_in", t_cut_texts_are_told_and_the_other_language_stands_in},
            {"a_beginning_is_cut_at_a_space_under_280_bytes", t_a_beginning_is_cut_at_a_space_under_280_bytes},
            {"a_dress_code_of_160_bytes_is_whole_and_161_are_cut", t_a_dress_code_of_160_bytes_is_whole_and_161_are_cut},
            {"a_cut_never_parts_a_letter", t_a_cut_never_parts_a_letter},
            {"a_long_line_up_keeps_whole_names", t_a_long_line_up_keeps_whole_names},
            {"a_line_up_of_240_bytes_is_whole", t_a_line_up_of_240_bytes_is_whole},
            {"one_name_longer_than_the_line_is_cut", t_one_name_longer_than_the_line_is_cut},
            {"broken_text_costs_one_field", t_broken_text_costs_one_field},
            {"a_ticket_without_a_name_has_its_number", t_a_ticket_without_a_name_has_its_number},
            {"a_ninth_event_is_counted_and_not_shown", t_a_ninth_event_is_counted_and_not_shown},
            {"the_events_above_eight_are_a_number", t_the_events_above_eight_are_a_number},
            {"a_published_event_stands_before_eight_earlier_drafts", t_a_published_event_stands_before_eight_earlier_drafts},
            {"nothing_but_the_named_texts_leaves", t_nothing_but_the_named_texts_leaves},
            {"no_label_is_a_word_of_the_program", t_no_label_is_a_word_of_the_program})
