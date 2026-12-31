#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screenframe/tests/screenframe_page_kit.h"
#include "rt/require.h"

enum { NOTES_GIVEN = 5 };

static const char notes_hostile[] = "a\"}},{\"id\":\"root\"}]\\ '~ \n b";

static screenframe_note notes_named(const char *name) {
    return (screenframe_note){.name = core_str_from_cstr(name), .words = core_str_from_cstr("Words.")};
}

static page_kit *notes_with(const screenframe_note *notes, uint32_t count) {
    static screenframe_note saved[NOTES_GIVEN];
    page_kit *kit = page_kit_begin(page_kit_today());
    rigor_require(count <= NOTES_GIVEN);
    if (notes != NULL) {
        memcpy(saved, notes, count * sizeof *saved);
        kit->page.notes = saved;
    }
    kit->page.note_count = count;
    return kit;
}

static bool notes_pass(screenframe_note note) {
    return page_kit_write(notes_with(&note, 1));
}

static bool notes_unwritten(const screenframe_note *notes, uint32_t count) {
    return !page_kit_write(notes_with(notes, count)) && page_kit_lines()[0] == '\0';
}

static bool notes_refused(screenframe_note note) {
    return notes_unwritten(&note, 1);
}

static bool notes_text_is(const json_value_t *value, const char *words) {
    core_str_t text = {0};
    return json_get_str(value, &text) && core_str_eq(text, core_str_from_cstr(words));
}

static const json_value_t *notes_get(const json_value_t *value, const char *name) {
    return json_obj_get(value, core_str_from_cstr(name));
}

static void t_a_note_of_the_caller_stands_in_its_own_words(ctest_t *test) {
    page_kit *kit = notes_with(&page_kit_unseen, 1);
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "note__unseen"), "You may approve posts, but you cannot see the list. An owner can change that: Linden.");
    CHECK(test, page_kit_part(kit, "_note__unseen") != NULL);
    CHECK(test, page_kit_part(kit, "_note__unseen__top") == NULL && page_kit_part(kit, "_note__unseen__button") == NULL);
    kit->page.note_count = 0;
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_note__unseen") == NULL && strstr(page_kit_lines(), "approve posts") == NULL);
}

static void t_a_note_can_warn_and_carry_a_button(ctest_t *test) {
    screenframe_note note = notes_named("late");
    note.warns = true;
    note.button = core_str_from_cstr("Look");
    note.action = core_str_from_cstr("late.look");
    page_kit *kit = notes_with(&note, 1);
    CHECK(test, page_kit_write(kit));
    CHECK(test, page_kit_part(kit, "_note__late__top") != NULL);
    CHECK(test, notes_text_is(notes_get(page_kit_part(kit, "_note__late__label"), "text"), "Look"));
    const json_value_t *action = notes_get(page_kit_part(kit, "_note__late__button"), "action");
    CHECK(test, notes_text_is(notes_get(notes_get(action, "event"), "name"), "late.look"));
}

static void t_notes_of_the_caller_stand_below_the_alerts(ctest_t *test) {
    static const char *const order[] = {"_alerts", "_note__first", "_note__second", "_try", "_page"};
    const screenframe_note notes[] = {notes_named("first"), notes_named("second")};
    page_kit *kit = notes_with(notes, 2);
    kit->page.trying = true;
    kit->page.alerts.state = SCREENFRAME_ROWS;
    kit->page.alerts.open = 1;
    CHECK(test, page_kit_write(kit));
    const json_value_t *children = notes_get(page_kit_part(kit, "_scroll"), "children");
    for (size_t index = 0; index < sizeof order / sizeof *order; index++) CHECK(test, notes_text_is(json_at(children, index), order[index]));
}

static void t_four_notes_are_the_most(ctest_t *test) {
    const screenframe_note notes[NOTES_GIVEN] = {notes_named("one"), notes_named("two"), notes_named("three"), notes_named("four"), notes_named("five")};
    CHECK_EQ_U64(test, SCREENFRAME_NOTES_MAX, 4);
    page_kit *kit = notes_with(notes, 4);
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_note__four") != NULL);
    CHECK(test, notes_unwritten(notes, 5));
    CHECK(test, notes_unwritten(NULL, 1));
}

static void t_a_note_that_is_not_whole_is_refused(ctest_t *test) {
    const screenframe_note twice[] = {notes_named("same"), notes_named("same")};
    screenframe_note note = notes_named("fine");
    CHECK(test, notes_pass(note));
    CHECK(test, notes_unwritten(twice, 2));
    note.words = (core_str_t){0};
    CHECK(test, notes_refused(note));
    note = notes_named("fine");
    note.button = core_str_from_cstr("Look");
    CHECK(test, notes_refused(note));
    note.action = note.button;
    CHECK(test, notes_pass(note));
    note.button = (core_str_t){0};
    CHECK(test, notes_refused(note));
}

static void t_the_name_of_a_note_can_be_part_of_an_id(ctest_t *test) {
    CHECK(test, notes_pass(notes_named("a_name_of_32_letters_is_the_most")));
    CHECK(test, notes_refused(notes_named("a_name_of_33_letters_is_too_muchh")));
    CHECK(test, notes_refused(notes_named("")));
    CHECK(test, notes_refused(notes_named("Late")));
    CHECK(test, notes_refused(notes_named("a-b")));
    CHECK(test, notes_refused(notes_named("a\"b")));
}

static void t_what_a_note_says_and_does_stays_one_value(ctest_t *test) {
    screenframe_note note = notes_named("said");
    note.words = note.button = note.action = core_str_from_cstr(notes_hostile);
    page_kit *kit = notes_with(&note, 1);
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "note__said"), notes_hostile);
    CHECK(test, notes_text_is(notes_get(page_kit_part(kit, "_note__said__label"), "text"), notes_hostile));
    const json_value_t *action = notes_get(page_kit_part(kit, "_note__said__button"), "action");
    CHECK(test, notes_text_is(notes_get(notes_get(action, "event"), "name"), notes_hostile));
}

static void t_the_surface_and_the_bar_stay_one_value_each(ctest_t *test) {
    const screenframe_tab tabs[] = {
        {.screen = {"today", 5}, .title = {"Today", 5}, .icon = {"home", 4}},
        {.screen = core_str_from_cstr(notes_hostile), .title = core_str_from_cstr(notes_hostile), .icon = core_str_from_cstr(notes_hostile)},
    };
    page_kit *kit = notes_with(NULL, 0);
    kit->page.shown = core_str_from_cstr(notes_hostile);
    kit->page.tabs = tabs;
    kit->page.tab_count = 2;
    CHECK(test, page_kit_write(kit));
    CHECK(test, notes_text_is(page_kit_field("deleteSurface", "surfaceId"), notes_hostile));
    const json_value_t *tab = page_kit_part(kit, "_go__1");
    CHECK(test, notes_text_is(notes_get(tab, "route"), notes_hostile) && notes_text_is(notes_get(tab, "icon"), notes_hostile));
    const json_value_t *event = notes_get(notes_get(tab, "action"), "event");
    CHECK(test, notes_text_is(notes_get(notes_get(event, "context"), "screen"), notes_hostile));
}

CTEST_SUITE("screenframe_notes", {"a_note_of_the_caller_stands_in_its_own_words", t_a_note_of_the_caller_stands_in_its_own_words},
            {"a_note_can_warn_and_carry_a_button", t_a_note_can_warn_and_carry_a_button},
            {"notes_of_the_caller_stand_below_the_alerts", t_notes_of_the_caller_stand_below_the_alerts},
            {"four_notes_are_the_most", t_four_notes_are_the_most},
            {"a_note_that_is_not_whole_is_refused", t_a_note_that_is_not_whole_is_refused},
            {"the_name_of_a_note_can_be_part_of_an_id", t_the_name_of_a_note_can_be_part_of_an_id},
            {"what_a_note_says_and_does_stays_one_value", t_what_a_note_says_and_does_stays_one_value},
            {"the_surface_and_the_bar_stay_one_value_each", t_the_surface_and_the_bar_stay_one_value_each})
