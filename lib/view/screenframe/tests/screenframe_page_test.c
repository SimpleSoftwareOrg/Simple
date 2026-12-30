#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"
#include "lib/view/screenframe/screenframe_put.h"
#include "lib/view/screenframe/tests/screenframe_page_kit.h"

enum { PAGE_POSTS = 40, PAGE_TURNS = 45 };

static const char *page_document(void) {
    return screendoc_kit_edited(page_kit_today(), (screendoc_kit_edit){"\"read\":\"desk.waiting\",\"rows\":8", "\"read\":\"desk.waiting\",\"rows\":40"});
}

static page_kit *page_with(const char *unit, uint32_t count) {
    page_kit *kit = page_kit_begin(page_document());
    kit->sources[PAGE_KIT_WAITING].rows = page_kit_rows(unit, 0, count);
    kit->sources[PAGE_KIT_WAITING].state = SCREENFRAME_ROWS;
    return kit;
}

static uint32_t page_number(core_str_t name) {
    uint32_t number = 0;
    for (size_t index = 1; index < name.len && name.ptr[index] != '.'; index++) number = number * 10 + (uint32_t)(name.ptr[index] - '0');
    return number;
}

static void page_follow(page_kit *kit, uint32_t until) {
    screenframe_source *waiting = &kit->sources[PAGE_KIT_WAITING];
    uint32_t after = page_number(core_str_from_cstr(page_kit_word(kit, "after__waiting"))) + 1;
    waiting->before = after;
    waiting->rows = page_kit_rows(page_kit_long, after, until - after);
}

static void t_forty_long_posts_come_page_by_page_each_once(ctest_t *test) {
    page_kit *kit = page_with(page_kit_long, PAGE_POSTS);
    uint32_t next = 0;
    uint32_t turns = 0;
    for (bool more = true; more && turns < PAGE_TURNS; turns++) {
        CHECK(test, page_kit_write(kit));
        for (size_t row = 0; row < page_kit_shown(kit, "waiting"); row++) CHECK_EQ_U64(test, page_number(page_kit_id(kit, "waiting", row)), next++);
        more = page_kit_part(kit, "waiting_list__next") != NULL;
        CHECK(test, more == (next < PAGE_POSTS));
        if (more) page_follow(kit, PAGE_POSTS);
    }
    CHECK_EQ_U64(test, next, PAGE_POSTS);
    CHECK(test, turns >= 2 && turns <= 5);
}

static void t_the_line_says_how_many_more_wait(ctest_t *test) {
    page_kit *kit = page_with(page_kit_post, 9);
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "waiting_list__more") == NULL);
    kit = page_kit_begin(page_kit_today());
    kit->sources[PAGE_KIT_WAITING].rows = page_kit_rows(page_kit_post, 0, 9);
    kit->sources[PAGE_KIT_WAITING].state = SCREENFRAME_ROWS;
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_U64(test, page_kit_shown(kit, "waiting"), 8);
    CHECK_EQ_STR(test, page_kit_word(kit, "more__waiting"), "1 more post waits.");
    CHECK_EQ_STR(test, page_kit_word(kit, "after__waiting"), "p7.1");
    kit->sources[PAGE_KIT_WAITING].rows = page_kit_rows(page_kit_post, 0, 20);
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "more__waiting"), "12 more posts wait.");
    kit->sources[PAGE_KIT_WAITING].cut = true;
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "more__waiting"), "More posts wait.");
    kit->sources[PAGE_KIT_WAITING].rows = page_kit_rows(page_kit_post, 0, 3);
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "waiting_list__next") != NULL);
}

static void t_short_rows_end_where_the_page_draws_no_more(ctest_t *test) {
    page_kit *kit = page_with(page_kit_post, PAGE_POSTS);
    CHECK(test, page_kit_write(kit));
    CHECK(test, page_kit_shown(kit, "waiting") >= 20 && page_kit_shown(kit, "waiting") < PAGE_POSTS);
    CHECK(test, kit->room.bytes < SCREENFRAME_ROOM_BYTES / 2 && kit->room.values < SCREENFRAME_ROOM_VALUES);
}

static void t_a_later_page_says_where_it_stands(ctest_t *test) {
    page_kit *kit = page_with(page_kit_post, 4);
    kit->sources[PAGE_KIT_WAITING].before = 28;
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "head__waiting"), "You see 29 to 32 of 32.");
    CHECK(test, page_kit_part(kit, "waiting_list__first") != NULL);
    kit->sources[PAGE_KIT_WAITING].before = 0;
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "waiting_list__head") == NULL);
    kit->sources[PAGE_KIT_WAITING].gone = true;
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "head__waiting"), "This list has changed, so it starts at the first one again. You see 1 to 4 of 4.");
    CHECK(test, page_kit_part(kit, "waiting_list__first") == NULL);
}

static void t_rows_without_an_id_lead_to_claude(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    kit->sources[PAGE_KIT_SHIFTS].rows = page_kit_rows(page_kit_shift, 0, 9);
    kit->sources[PAGE_KIT_SHIFTS].state = SCREENFRAME_ROWS;
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "more__shifts"), "5 more shifts. Ask Claude for the whole list.");
    CHECK(test, page_kit_part(kit, "shifts_list__more") != NULL && page_kit_part(kit, "shifts_list__next") == NULL);
}

static void t_the_button_for_the_next_ones_waits_for_an_answer(ctest_t *test) {
    page_kit *kit = page_with(page_kit_post, PAGE_POSTS);
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "waiting_list__next") != NULL);
    kit->page.next_answered = false;
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "waiting_list__more") != NULL);
    CHECK(test, page_kit_part(kit, "waiting_list__next") == NULL && page_kit_word(kit, "after__waiting")[0] == '\0');
    CHECK(test, strstr(page_kit_lines(), "_next") == NULL && strstr(page_kit_lines(), "Show the next ones") == NULL);
    CHECK(test, strstr(page_kit_word(kit, "more__waiting"), ". Ask Claude for the whole list.") != NULL);
}

static void t_two_lists_too_long_both_say_so(ctest_t *test) {
    const char *document = screendoc_kit_edited(page_document(), (screendoc_kit_edit){"\"diary.upcoming\",\"rows\":5", "\"diary.upcoming\",\"rows\":40"});
    page_kit *kit = page_kit_begin(document);
    kit->sources[PAGE_KIT_WAITING].rows = page_kit_rows(page_kit_long, 0, PAGE_POSTS);
    kit->sources[PAGE_KIT_WAITING].state = SCREENFRAME_ROWS;
    kit->sources[PAGE_KIT_NIGHTS].rows = page_kit_rows(page_kit_night, 0, PAGE_POSTS);
    kit->sources[PAGE_KIT_NIGHTS].state = SCREENFRAME_ROWS;
    CHECK(test, page_kit_write(kit));
    CHECK(test, page_kit_part(kit, "waiting_list__more") != NULL && page_kit_part(kit, "nights_list__more") != NULL);
    CHECK(test, page_kit_shown(kit, "waiting") > 0 && page_kit_shown(kit, "nights") > 0);
}

static void t_alerts_get_shorter_only_after_all_others(ctest_t *test) {
    page_kit *kit = page_with(page_kit_long, PAGE_POSTS);
    kit->sources[PAGE_KIT_ALERTS].rows = page_kit_rows(page_kit_alert, 0, 10);
    kit->sources[PAGE_KIT_ALERTS].state = SCREENFRAME_ROWS;
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_U64(test, page_kit_shown(kit, "alerts"), 10);
    CHECK(test, page_kit_shown(kit, "waiting") < PAGE_POSTS);
}

static void t_a_page_without_a_name_is_not_written(ctest_t *test) {
    page_kit *kit = page_with(page_kit_post, 1);
    kit->page.person = (core_str_t){0};
    CHECK(test, !page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_lines(), "");
    kit->page.person = core_str_from_cstr("Ash");
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "who"), "Signed in as Ash");
    kit->page.source_count--;
    CHECK(test, !page_kit_write(kit));
}

static void t_words_from_people_cannot_break_out(ctest_t *test) {
    page_kit *kit = page_with(page_kit_post, 1);
    const char *name = "\"},{\"id\":\"root\"}]\\ '~ \n x";
    kit->page.person = core_str_from_cstr(name);
    kit->page.owners = kit->page.person;
    kit->page.said = kit->page.person;
    kit->page.maker = kit->page.person;
    kit->sources[PAGE_KIT_WAITING].many = kit->page.person;
    kit->sources[PAGE_KIT_WAITING].cut = true;
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "said"), name);
    CHECK_EQ_STR(test, page_kit_word(kit, "who") + strlen("Signed in as "), name);
    CHECK_EQ_U64(test, json_len(json_obj_get(page_kit_part(kit, "root"), core_str_from_cstr("children"))), 1);
}

static const char *page_big(uint32_t bytes) {
    return screendoc_kit_joined("{\"title\":\"", screendoc_kit_repeated("a", bytes), "\"}");
}

static page_kit *page_big_lists(uint32_t lists, uint32_t bytes) {
    page_kit *kit = page_kit_begin(page_kit_today());
    for (uint32_t index = 0; index < lists; index++) {
        kit->sources[index].rows = page_kit_rows(page_big(bytes), 0, 3);
        kit->sources[index].state = SCREENFRAME_ROWS;
    }
    return kit;
}

static void t_when_one_row_of_each_list_is_too_much_nothing_is_written(ctest_t *test) {
    page_kit *kit = page_big_lists(3, 7000);
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_U64(test, page_kit_shown(kit, "alerts"), 1);
    CHECK_EQ_U64(test, page_kit_shown(kit, "waiting"), 1);
    CHECK_EQ_U64(test, page_kit_shown(kit, "shifts"), 1);
    CHECK(test, !page_kit_write(page_big_lists(4, 7000)));
    CHECK_EQ_STR(test, page_kit_lines(), "");
    CHECK(test, page_kit_write(page_big_lists(4, 5000)));
}

static bool page_context_sound(const json_value_t *value) {
    core_str_t path = {0};
    if (json_type(value) == JSON_STRING) return true;
    (void)json_get_str(json_obj_get(value, core_str_from_cstr("@path")), &path);
    static const char *const fixed[] = {"post", "content_hash", "step", "/_/after__waiting"};
    for (size_t index = 0; index < sizeof fixed / sizeof *fixed; index++) {
        if (core_str_eq(path, core_str_from_cstr(fixed[index]))) return true;
    }
    return false;
}

static void t_no_button_carries_a_count_or_a_time(ctest_t *test) {
    page_kit *kit = page_with(page_kit_long, PAGE_POSTS);
    uint32_t buttons = 0;
    kit->sources[PAGE_KIT_WAITING].before = 3;
    kit->page.trying = true;
    CHECK(test, page_kit_write(kit));
    for (size_t index = 0; index < json_len(kit->parts); index++) {
        const json_value_t *action = json_obj_get(json_at(kit->parts, index), core_str_from_cstr("action"));
        const json_value_t *context = json_obj_get(json_obj_get(action, core_str_from_cstr("event")), core_str_from_cstr("context"));
        if (action != NULL) buttons++;
        for (size_t word = 0; word < json_len(context); word++) CHECK(test, page_context_sound(json_at(context, word)));
    }
    CHECK_EQ_U64(test, buttons, 6);
}

static bool page_own(const json_value_t *part) {
    core_str_t name = {0};
    core_str_t before = {0};
    core_str_t after = {0};
    (void)json_get_str(json_obj_get(part, core_str_from_cstr("id")), &name);
    bool joined = core_str_split_once(name, core_str_from_cstr("__"), &before, &after);
    if (core_str_eq(name, core_str_from_cstr("_page")) || (joined && core_str_eq(after, core_str_from_cstr("rows")))) return false;
    return joined || core_str_starts_with(name, core_str_from_cstr("_"));
}

static void t_the_frame_uses_nothing_that_is_weighed_too_light(ctest_t *test) {
    static const char *const known[] = {"Button", "Card", "Column", "Icon", "List", "NavBar", "NavItem", "Row", "Text"};
    page_kit *kit = page_with(page_kit_long, PAGE_POSTS);
    static const screenframe_tab tabs[] = {
        {.screen = {"today", 5}, .title = {"A", 1}, .icon = {"home", 4}},
        {.screen = {"week", 4}, .title = {"B", 1}, .icon = {"info", 4}},
    };
    uint32_t own = 0;
    kit->page.said = kit->page.maker = core_str_from_cstr("Ash");
    kit->page.trying = true;
    kit->page.tabs = tabs;
    kit->page.tab_count = 2;
    CHECK(test, page_kit_write(kit));
    for (size_t index = 0; index < json_len(kit->parts); index++) {
        static char text[4096];
        core_buf_t out;
        core_str_t kind = {0};
        bool listed = false;
        const json_value_t *part = json_at(kit->parts, index);
        if (!page_own(part)) continue;
        own++;
        (void)core_buf_init(&out, text, sizeof text);
        (void)json_write(&out, part);
        (void)json_get_str(json_obj_get(part, core_str_from_cstr("component")), &kind);
        for (size_t name = 0; name < sizeof known / sizeof *known; name++) listed = listed || core_str_eq(kind, core_str_from_cstr(known[name]));
        CHECK(test, listed && strstr(core_buf_cstr(&out), "@call") == NULL);
    }
    CHECK(test, own > 20);
}

static const json_value_t *parse_rows_limit(core_arena_t *arena, const char *text) {
    const json_value_t *value = NULL;
    return json_parse(arena, core_str_from_cstr(text), NULL, (json_output_t){&value, NULL}) == JSON_OK ? value : NULL;
}

static void t_rows_wanted_stops_at_zero_and_forty(ctest_t *test) {
    static _Alignas(16) unsigned char room[4096];
    core_arena_t arena;
    const json_value_t *rows;
    screendoc_source source;
    screenframe_source feed;
    (void)page_kit_begin(page_kit_today());
    rows = page_kit_rows("1", 0, 300);
    feed = (screenframe_source){.rows = rows};
    CORE_ARENA_START(&arena, room);
    CHECK(test, rows != NULL);
    CHECK_EQ_U64(test, json_len(rows), 300);
    source.value = parse_rows_limit(&arena, "{\"rows\":-1}");
    CHECK(test, source.value != NULL);
    CHECK_EQ_U64(test, frame_wanted(&source, &feed), 0);
    source.value = parse_rows_limit(&arena, "{\"rows\":300}");
    CHECK(test, source.value != NULL);
    CHECK_EQ_U64(test, frame_wanted(&source, &feed), SCREENDOC_ROWS_MAX);
}

CTEST_SUITE("screenframe_page", {"forty_long_posts_come_page_by_page_each_once", t_forty_long_posts_come_page_by_page_each_once},
            {"the_line_says_how_many_more_wait", t_the_line_says_how_many_more_wait},
            {"short_rows_end_where_the_page_draws_no_more", t_short_rows_end_where_the_page_draws_no_more},
            {"a_later_page_says_where_it_stands", t_a_later_page_says_where_it_stands},
            {"rows_without_an_id_lead_to_claude", t_rows_without_an_id_lead_to_claude},
            {"the_button_for_the_next_ones_waits_for_an_answer", t_the_button_for_the_next_ones_waits_for_an_answer},
            {"two_lists_too_long_both_say_so", t_two_lists_too_long_both_say_so},
            {"alerts_get_shorter_only_after_all_others", t_alerts_get_shorter_only_after_all_others},
            {"a_page_without_a_name_is_not_written", t_a_page_without_a_name_is_not_written},
            {"when_one_row_of_each_list_is_too_much_nothing_is_written", t_when_one_row_of_each_list_is_too_much_nothing_is_written},
            {"words_from_people_cannot_break_out", t_words_from_people_cannot_break_out},
            {"the_frame_uses_nothing_that_is_weighed_too_light", t_the_frame_uses_nothing_that_is_weighed_too_light},
            {"no_button_carries_a_count_or_a_time", t_no_button_carries_a_count_or_a_time},
            {"rows_wanted_stops_at_zero_and_forty", t_rows_wanted_stops_at_zero_and_forty})
