#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"
#include "lib/view/screenframe/tests/screenframe_page_kit.h"

enum { STATE_PICTURES = 8 };

static void state_rows(page_kit *kit, uint32_t source, const char *unit, uint32_t count) {
    kit->sources[source].rows = page_kit_rows(unit, 0, count);
    kit->sources[source].state = SCREENFRAME_ROWS;
}

static size_t state_list(const page_kit *kit, const char *source, const char *list) {
    return json_len(json_obj_get(json_obj_get(kit->data, core_str_from_cstr(source)), core_str_from_cstr(list)));
}

static bool state_says(const char *words) {
    return strstr(page_kit_lines(), words) != NULL;
}

static void t_a_calm_day_has_calm_words(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_U64(test, state_list(kit, "waiting", "none"), 1);
    CHECK_EQ_U64(test, state_list(kit, "waiting", "may"), 1);
    CHECK(test, state_says("No post waits.") && page_kit_part(kit, "_nothing") != NULL && page_kit_part(kit, "_page") != NULL);
    state_rows(kit, PAGE_KIT_WAITING, page_kit_post, 1);
    CHECK(test, page_kit_write(kit));
    CHECK(test, !state_says("No post waits.") && page_kit_part(kit, "_nothing") == NULL);
}

static void t_what_was_not_read_is_never_calm(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    kit->sources[PAGE_KIT_WAITING].state = 0;
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "state__waiting"), "The posts could not be read just now. Load the page again.");
    CHECK(test, page_kit_part(kit, "_state__waiting") != NULL && !state_says("No post waits.") && page_kit_part(kit, "_nothing") == NULL);
}

static void t_states_that_contradict_count_as_not_read(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    kit->sources[PAGE_KIT_WAITING].state = UINT8_MAX;
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_state__waiting") != NULL);
    kit->sources[PAGE_KIT_WAITING].state = SCREENFRAME_ROWS;
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_state__waiting") != NULL);
    kit->sources[PAGE_KIT_WAITING].rows = page_kit_rows(page_kit_post, 0, 2);
    kit->sources[PAGE_KIT_WAITING].state = SCREENFRAME_NONE;
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_state__waiting") != NULL && page_kit_shown(kit, "waiting") == 0);
    kit->sources[PAGE_KIT_WAITING] = (screenframe_source){.name = core_str_from_cstr("The posts"), .state = SCREENFRAME_NONE, .cut = true};
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_state__waiting") != NULL);
}

static void t_without_the_right_nothing_is_shown(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    state_rows(kit, PAGE_KIT_WAITING, page_kit_post, 20);
    state_rows(kit, PAGE_KIT_SHIFTS, page_kit_shift, 20);
    kit->sources[PAGE_KIT_WAITING].state = SCREENFRAME_DENIED;
    kit->sources[PAGE_KIT_SHIFTS].state = SCREENFRAME_DENIED;
    CHECK(test, page_kit_write(kit));
    CHECK(test, !state_says("Night 0") && !state_says("p0") && !state_says(" more posts wait"));
    CHECK_EQ_U64(test, state_list(kit, "waiting", "may"), 0);
    CHECK(test, page_kit_part(kit, "_state__waiting") == NULL);
    CHECK_EQ_STR(test, page_kit_word(kit, "state__shifts"), "You do not have access to the rota. An owner can give it to you: Linden.");
}

static void t_without_an_owner_the_sentence_is_still_whole(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    kit->sources[PAGE_KIT_SHIFTS].state = SCREENFRAME_DENIED;
    kit->page.owners = (core_str_t){0};
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "state__shifts"), "You do not have access to the rota. An owner can give it to you.");
}

static void t_a_login_that_is_no_person_is_sent_to_no_owner(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    kit->sources[PAGE_KIT_SHIFTS].state = SCREENFRAME_DENIED;
    kit->page.closed = core_str_from_cstr("Not for this login: ");
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "state__shifts"), "Not for this login: the rota.");
    CHECK(test, !state_says("Linden") && !state_says("An owner can give it to you"));
}

static void t_one_area_is_named_once(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    kit->sources[PAGE_KIT_SHIFTS].state = SCREENFRAME_DENIED;
    kit->sources[PAGE_KIT_NIGHTS].state = SCREENFRAME_DENIED;
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_state__shifts") != NULL && page_kit_part(kit, "_state__nights") != NULL);
    kit->sources[PAGE_KIT_NIGHTS].area = kit->sources[PAGE_KIT_SHIFTS].area;
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_state__shifts") != NULL && page_kit_part(kit, "_state__nights") == NULL);
}

static void t_what_a_person_may_read_is_never_called_closed(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    state_rows(kit, PAGE_KIT_SHIFTS, page_kit_shift, 2);
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_state__shifts") == NULL && !state_says("You do not have access"));
    kit->sources[PAGE_KIT_NIGHTS].state = SCREENFRAME_DENIED;
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_state__shifts") == NULL && page_kit_part(kit, "_state__nights") != NULL);
}

static void t_a_person_without_any_right_sees_no_screen(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    for (uint32_t index = 0; index < PAGE_KIT_SOURCES; index++) kit->sources[index].state = SCREENFRAME_DENIED;
    CHECK(test, page_kit_write(kit));
    CHECK(test, page_kit_part(kit, "_page") == NULL && page_kit_part(kit, "waiting_list") == NULL && page_kit_part(kit, "_nothing") == NULL);
    CHECK(test, page_kit_part(kit, "_state__shifts") != NULL && page_kit_part(kit, "_who_t") != NULL);
}

static const char *state_all_ask(void) {
    static const char sources[] = "\"one\":{\"read\":\"diary.upcoming\"},\"two\":{\"read\":\"diary.upcoming\"},"
                                  "\"three\":{\"read\":\"diary.upcoming\"},\"four\":{\"read\":\"diary.upcoming\"}";
    static const char parts[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"a\",\"b\",\"c\",\"d\"]},"
        "{\"id\":\"a\",\"component\":\"Column\",\"children\":{\"path\":\"/one/may\",\"componentId\":\"a_t\"}},"
        "{\"id\":\"b\",\"component\":\"Column\",\"children\":{\"path\":\"/two/may\",\"componentId\":\"b_t\"}},"
        "{\"id\":\"c\",\"component\":\"Column\",\"children\":{\"path\":\"/three/may\",\"componentId\":\"c_t\"}},"
        "{\"id\":\"d\",\"component\":\"Column\",\"children\":{\"path\":\"/four/may\",\"componentId\":\"d_t\"}},"
        "{\"id\":\"a_t\",\"component\":\"Text\",\"text\":\"One\"},{\"id\":\"b_t\",\"component\":\"Text\",\"text\":\"Two\"},"
        "{\"id\":\"c_t\",\"component\":\"Text\",\"text\":\"Three\"},{\"id\":\"d_t\",\"component\":\"Text\",\"text\":\"Four\"}";
    return screendoc_kit_small(sources, parts);
}

static uint32_t state_times(const char *words) {
    uint32_t times = 0;
    for (const char *place = page_kit_lines(); (place = strstr(place, words)) != NULL; place++) times++;
    return times;
}

static void t_without_any_right_each_area_is_named_once_though_the_screen_asks(ctest_t *test) {
    page_kit *kit = page_kit_begin(state_all_ask());
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    for (uint32_t index = 0; index < PAGE_KIT_SOURCES; index++) kit->sources[index].state = SCREENFRAME_DENIED;
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_page") == NULL);
    CHECK_EQ_U64(test, state_times("You do not have access to "), 3);
    CHECK_EQ_U64(test, state_times("You do not have access to posting."), 1);
    CHECK_EQ_U64(test, state_times("You do not have access to the rota."), 1);
    CHECK_EQ_U64(test, state_times("You do not have access to the calendar."), 1);
    kit->sources[0].state = SCREENFRAME_NONE;
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_page") != NULL && !state_says("You do not have access to "));
}

static void t_an_alert_the_screen_does_not_show_stands_on_top(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    kit->page.alerts.state = SCREENFRAME_ROWS;
    kit->page.alerts.open = 2;
    state_rows(kit, PAGE_KIT_ALERTS, page_kit_alert, 2);
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_alerts") == NULL);
    kit->page.alerts.open = 3;
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "alerts"), "1 alert needs you");
    CHECK(test, page_kit_part(kit, "_alerts__button") != NULL);
    kit->sources[PAGE_KIT_ALERTS].state = SCREENFRAME_NONE;
    kit->sources[PAGE_KIT_ALERTS].rows = NULL;
    kit->page.alerts.drawn_here = true;
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "alerts"), "3 alerts need you");
    CHECK(test, page_kit_part(kit, "_alerts__button") == NULL);
    const json_value_t *scroll = json_obj_get(page_kit_part(kit, "_scroll"), core_str_from_cstr("children"));
    core_str_t first = {0};
    CHECK(test, json_get_str(json_at(scroll, 0), &first) && core_str_eq(first, core_str_from_cstr("_alerts")));
}

static void t_the_answers_stand_at_the_end_of_what_scrolls(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    core_str_t last = {0};
    CHECK(test, page_kit_write(kit));
    const json_value_t *scroll = json_obj_get(page_kit_part(kit, "_scroll"), core_str_from_cstr("children"));
    const json_value_t *root = json_obj_get(page_kit_part(kit, "root"), core_str_from_cstr("children"));
    CHECK(test, json_get_str(json_at(scroll, json_len(scroll) - 1), &last) && core_str_eq(last, core_str_from_cstr("_answers")));
    CHECK(test, json_len(root) > 0 && json_get_str(json_at(root, 0), &last) && core_str_eq(last, core_str_from_cstr("_scroll")));
}

static void t_alerts_not_read_are_said_and_denied_ones_are_not(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    kit->page.alerts.open = 4;
    kit->page.alerts.state = SCREENFRAME_FAILED;
    CHECK(test, page_kit_write(kit));
    CHECK(test, page_kit_part(kit, "_unsure") != NULL && page_kit_part(kit, "_alerts") == NULL);
    kit->page.alerts.state = SCREENFRAME_DENIED;
    CHECK(test, page_kit_write(kit));
    CHECK(test, page_kit_part(kit, "_unsure") == NULL && page_kit_part(kit, "_alerts") == NULL && !state_says("alert needs") && !state_says("alerts need"));
}

static bool state_alerts_unread(page_kit *kit, uint8_t state, uint32_t open) {
    kit->page.alerts.state = state;
    kit->page.alerts.open = open;
    return page_kit_write(kit) && page_kit_part(kit, "_unsure") != NULL && page_kit_part(kit, "_nothing") == NULL;
}

static void t_no_alerts_but_a_count_means_not_read(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_unsure") == NULL && page_kit_part(kit, "_nothing") != NULL);
    CHECK(test, state_alerts_unread(kit, SCREENFRAME_NONE, 1));
    CHECK(test, state_alerts_unread(kit, SCREENFRAME_FAILED, 0));
    CHECK(test, state_alerts_unread(kit, UINT8_MAX, 0));
}

static void t_pictures_have_a_largest_number(ctest_t *test) {
    static const char part[] =
        "{\"id\":\"p#.1\",\"post\":\"p#\",\"content_hash\":\"c\",\"channel\":\"1\",\"channel_name\":\"T\",\"title\":\"Night\",\"beginning\":\"x\","
        "\"goes_out\":\"today\",\"pictures\":[{\"picture\":\"/screens/pictures/0/a.webp\",\"picture_words\":\"Poster\"}],\"picture_note\":[],"
        "\"needs\":[],\"look\":[]}";
    const char *large = screendoc_kit_edited(page_kit_today(), (screendoc_kit_edit){"\"smallFeature\"", "\"largeFeature\""});
    page_kit *kit = page_kit_begin(large);
    size_t pictures = 0;
    state_rows(kit, PAGE_KIT_WAITING, part, STATE_PICTURES);
    CHECK(test, page_kit_write(kit));
    for (const char *place = page_kit_lines(); (place = strstr(place, "0/a.webp")) != NULL; place++) pictures++;
    CHECK_EQ_U64(test, pictures, 6);
    CHECK(test, state_says("Its picture is shown when you open it."));
    kit = page_kit_begin(page_kit_today());
    state_rows(kit, PAGE_KIT_WAITING, part, STATE_PICTURES);
    CHECK(test, page_kit_write(kit) && !state_says("Its picture is shown when you open it."));
}

static void t_the_bar_is_there_for_two_screens(ctest_t *test) {
    static const screenframe_tab tabs[] = {
        {.screen = {"today", 5}, .title = {"Today", 5}, .icon = {"home", 4}},
        {.screen = {"week", 4}, .title = {"Week", 4}, .icon = {"info", 4}},
    };
    page_kit *kit = page_kit_begin(page_kit_today());
    kit->page.tabs = tabs;
    kit->page.tab_count = 1;
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_bar") == NULL);
    kit->page.tab_count = 2;
    kit->page.shown = core_str_from_cstr("ask");
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_go__1") != NULL);
    CHECK_EQ_STR(test, page_kit_word(kit, "route"), "today");
    CHECK(test, strstr(page_kit_lines(), "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"ask\"}}\n") == page_kit_lines());
}

CTEST_SUITE("screenframe_state", {"a_calm_day_has_calm_words", t_a_calm_day_has_calm_words},
            {"what_was_not_read_is_never_calm", t_what_was_not_read_is_never_calm},
            {"states_that_contradict_count_as_not_read", t_states_that_contradict_count_as_not_read},
            {"without_the_right_nothing_is_shown", t_without_the_right_nothing_is_shown},
            {"without_an_owner_the_sentence_is_still_whole", t_without_an_owner_the_sentence_is_still_whole},
            {"a_login_that_is_no_person_is_sent_to_no_owner", t_a_login_that_is_no_person_is_sent_to_no_owner},
            {"one_area_is_named_once", t_one_area_is_named_once},
            {"what_a_person_may_read_is_never_called_closed", t_what_a_person_may_read_is_never_called_closed},
            {"a_person_without_any_right_sees_no_screen", t_a_person_without_any_right_sees_no_screen},
            {"an_alert_the_screen_does_not_show_stands_on_top", t_an_alert_the_screen_does_not_show_stands_on_top},
            {"the_answers_stand_at_the_end_of_what_scrolls", t_the_answers_stand_at_the_end_of_what_scrolls},
            {"alerts_not_read_are_said_and_denied_ones_are_not", t_alerts_not_read_are_said_and_denied_ones_are_not},
            {"no_alerts_but_a_count_means_not_read", t_no_alerts_but_a_count_means_not_read},
            {"without_any_right_each_area_is_named_once_though_the_screen_asks", t_without_any_right_each_area_is_named_once_though_the_screen_asks},
            {"pictures_have_a_largest_number", t_pictures_have_a_largest_number},
            {"the_bar_is_there_for_two_screens", t_the_bar_is_there_for_two_screens})
