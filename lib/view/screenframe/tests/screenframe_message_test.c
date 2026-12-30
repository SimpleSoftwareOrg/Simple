#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/screenframe/tests/screenframe_page_kit.h"

enum { MESSAGE_ARENA_BYTES = 4194304, MESSAGE_LINES_BYTES = SCREENFRAME_LINES_MAX, MESSAGE_NAME_BYTES = 16 };

static const char message_part[] = "{\"id\":\"root\",\"component\":\"Text\",\"text\":\"Lanterns\"}";
static const char message_catalog[] = "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"";
static char message_lines[MESSAGE_LINES_BYTES];
static char message_parts[MESSAGE_LINES_BYTES];
static char message_values[MESSAGE_LINES_BYTES];
static screenframe_room message_room;

static core_str_t message_str(const char *words) {
    return core_str_from_cstr(words);
}

static bool message_counted(core_str_t lines, bool refresh) {
    static _Alignas(16) unsigned char bytes[MESSAGE_ARENA_BYTES];
    core_arena_t arena;
    (void)core_arena_init(&arena, bytes, sizeof bytes);
    return refresh ? screenframe_room_refresh(&message_room, lines, &arena) : screenframe_room_of(&message_room, lines, &arena);
}

static const char *message_written(const screenframe_message *message) {
    core_buf_t lines;
    (void)core_buf_init(&lines, message_lines, sizeof message_lines);
    return screenframe_message_write(&lines, message) ? core_buf_cstr(&lines) : "";
}

static uint32_t message_members_of(const page_kit *kit, screenframe_member *members) {
    core_buf_t values;
    (void)core_buf_init(&values, message_values, sizeof message_values);
    for (size_t index = 0; index < json_len(kit->data); index++) {
        size_t from = core_buf_len(&values);
        (void)json_write(&values, json_at(kit->data, index));
        members[index] = (screenframe_member){.name = json_key_at(kit->data, index),
                                              .value = {.ptr = message_values + from, .len = core_buf_len(&values) - from}};
    }
    return (uint32_t)json_len(kit->data);
}

static core_str_t message_parts_of(const page_kit *kit) {
    core_buf_t parts;
    (void)core_buf_init(&parts, message_parts, sizeof message_parts);
    (void)json_write(&parts, kit->parts);
    core_str_t text = core_buf_str(&parts);
    return (core_str_t){.ptr = text.ptr + 1, .len = text.len - 2};
}

static void t_the_three_outputs_count_like_the_three_lines(ctest_t *test) {
    static screenframe_member members[SCREENFRAME_MEMBERS_MAX];
    page_kit *kit = page_kit_begin(page_kit_today());
    kit->sources[PAGE_KIT_WAITING].rows = page_kit_rows(page_kit_post, 0, 8);
    kit->sources[PAGE_KIT_WAITING].state = SCREENFRAME_ROWS;
    CHECK(test, page_kit_write(kit));
    screenframe_room old = kit->room;
    screenframe_message message = {.surface = message_str("p7"), .parts = message_parts_of(kit), .members = members,
                                   .member_count = message_members_of(kit, members)};
    for (uint8_t how = SCREENFRAME_NEW; how <= SCREENFRAME_STAY; how++) {
        message.how = how;
        CHECK(test, message_counted(message_str(message_written(&message)), how == SCREENFRAME_STAY));
        CHECK_EQ_U64(test, message_room.values, old.values);
        CHECK_EQ_U64(test, message_room.bytes, old.bytes);
        CHECK_EQ_U64(test, message_room.components, how == SCREENFRAME_STAY ? 0 : old.components);
        CHECK_EQ_U64(test, message_room.weight.kept, how == SCREENFRAME_STAY ? 0 : old.weight.kept);
        CHECK(test, how == SCREENFRAME_STAY ? message_room.message < old.message : message_room.message > old.message);
    }
    CHECK_EQ_U64(test, old.data_lines, 1);
}

static screenframe_message message_small(uint8_t how) {
    static const screenframe_member members[] = {
        {.name = {"_", 1}, .value = {"{\"title\":\"Now\"}", 15}},
        {.name = {"b12", 3}, .value = {"{\"rows\":[]}", 11}},
        {.name = {"form", 4}, .value = {"{}", 2}},
    };
    return (screenframe_message){.surface = {"p2", 2}, .parts = {message_part, sizeof message_part - 1}, .members = members, .member_count = 3, .how = how};
}

static void t_a_new_page_comes_before_the_old_one_goes(ctest_t *test) {
    screenframe_message message = message_small(SCREENFRAME_NEW);
    message.drops[0] = message_str("page");
    message.drops[1] = message_str("p1");
    message.drop_count = 2;
    const char *lines = message_written(&message);
    CHECK(test, strncmp(lines, "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"p2\",", 51) == 0 && strstr(lines, message_catalog) != NULL);
    CHECK(test, strstr(lines, "\"dataModel\":{\"_\":{\"title\":\"Now\"},\"b12\":{\"rows\":[]},\"form\":{}}}}\n"
                              "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"page\"}}\n"
                              "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"p1\"}}\n") != NULL);
    message.drop_first = true;
    lines = message_written(&message);
    CHECK(test, strncmp(lines, "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"page\"}}\n", 54) == 0);
    CHECK(test, strstr(lines, "\"form\":{}}}}\n") == lines + strlen(lines) - 13);
    CHECK(test, message_counted(message_str(lines), false));
}

static void t_a_refresh_never_writes_what_a_person_types(ctest_t *test) {
    screenframe_message message = message_small(SCREENFRAME_STAY);
    CHECK_EQ_STR(test, message_written(&message),
                 "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"p2\",\"path\":\"/_\",\"value\":{\"title\":\"Now\"}}}\n"
                 "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"p2\",\"path\":\"/b12\",\"value\":{\"rows\":[]}}}\n");
    message.member_count = 1;
    message.members += 2;
    CHECK_EQ_STR(test, message_written(&message), "");
}

static void t_a_message_that_is_not_whole_is_not_written(ctest_t *test) {
    static const screenframe_member twice[] = {{.name = {"b1", 2}, .value = {"1", 1}}, {.name = {"b1", 2}, .value = {"2", 1}}};
    static const screenframe_member hostile[] = {{.name = {"b1\"", 3}, .value = {"1", 1}}};
    static screenframe_message wrong[9];
    for (size_t index = 0; index < 9; index++) wrong[index] = message_small(SCREENFRAME_NEW);
    wrong[0].surface = message_str("page");
    wrong[1].how = SCREENFRAME_STAY + 1;
    wrong[2].members = twice;
    wrong[2].member_count = 2;
    wrong[3].members = hostile;
    wrong[3].member_count = 1;
    wrong[4].parts.len = 0;
    wrong[5].drops[0] = message_str("p2");
    wrong[5].drop_count = 1;
    wrong[6].drops[0] = wrong[6].drops[1] = message_str("p1");
    wrong[6].drop_count = 2;
    wrong[7] = message_small(SCREENFRAME_STAY);
    wrong[7].drops[0] = message_str("p1");
    wrong[7].drop_count = 1;
    wrong[8].member_count = 0;
    for (size_t index = 0; index < 9; index++) CHECK_EQ_STR(test, message_written(&wrong[index]), "");
}

static bool message_many(uint32_t members, uint32_t drops) {
    static char names[SCREENFRAME_MEMBERS_MAX + 1][2];
    static screenframe_member many[SCREENFRAME_MEMBERS_MAX + 1];
    screenframe_message message = message_small(SCREENFRAME_NEW);
    for (uint32_t index = 0; index <= SCREENFRAME_MEMBERS_MAX; index++) {
        names[index][0] = (char)('a' + index);
        many[index] = (screenframe_member){.name = {names[index], 1}, .value = {"1", 1}};
    }
    message.members = many;
    message.member_count = members;
    message.drops[0] = message_str("p1");
    message.drops[1] = message_str("p3");
    message.drop_count = drops;
    return message_written(&message)[0] != '\0';
}

static void t_sixteen_members_and_two_drops_are_the_most(ctest_t *test) {
    CHECK(test, message_many(16, 2));
    CHECK(test, !message_many(17, 2));
    CHECK(test, !message_many(16, 3));
}

static const char *message_next(const char *one, const char *other) {
    static char name[MESSAGE_NAME_BYTES];
    core_str_t held[2] = {message_str(one), message_str(other)};
    core_buf_t out;
    (void)core_buf_init(&out, name, sizeof name);
    return screenframe_surface_next(&out, held, other[0] == '\0' ? 1 : 2) ? core_buf_cstr(&out) : "";
}

static void t_the_next_surface_has_a_name_nobody_holds(ctest_t *test) {
    char name[MESSAGE_NAME_BYTES];
    core_buf_t out;
    (void)core_buf_init(&out, name, sizeof name);
    CHECK(test, screenframe_surface_next(&out, NULL, 0));
    CHECK_EQ_STR(test, core_buf_cstr(&out), "p1");
    CHECK_EQ_STR(test, message_next("p1", ""), "p2");
    CHECK_EQ_STR(test, message_next("p9", "p3"), "p10");
    CHECK_EQ_STR(test, message_next("p999998", ""), "p999999");
    CHECK_EQ_STR(test, message_next("p999999", ""), "p1");
    CHECK_EQ_STR(test, message_next("p999999", "p1"), "p2");
}

static void t_a_name_that_is_not_ours_gives_no_next_one(ctest_t *test) {
    static const char *const names[] = {"page", "p", "p0", "p01", "p1000000", "p-1", "q1", "p1\""};
    static const core_str_t many[SCREENFRAME_SURFACES_MAX + 1] = {{0}};
    char name[MESSAGE_NAME_BYTES];
    core_buf_t out;
    (void)core_buf_init(&out, name, sizeof name);
    for (size_t index = 0; index < sizeof names / sizeof *names; index++) CHECK_EQ_STR(test, message_next(names[index], "p1"), "");
    CHECK(test, !screenframe_surface_next(&out, many, 17));
    CHECK(test, !screenframe_surface_next(&out, NULL, 1));
}

CTEST_SUITE("screenframe_message", {"the_three_outputs_count_like_the_three_lines", t_the_three_outputs_count_like_the_three_lines},
            {"a_new_page_comes_before_the_old_one_goes", t_a_new_page_comes_before_the_old_one_goes},
            {"a_refresh_never_writes_what_a_person_types", t_a_refresh_never_writes_what_a_person_types},
            {"a_message_that_is_not_whole_is_not_written", t_a_message_that_is_not_whole_is_not_written},
            {"sixteen_members_and_two_drops_are_the_most", t_sixteen_members_and_two_drops_are_the_most},
            {"the_next_surface_has_a_name_nobody_holds", t_the_next_surface_has_a_name_nobody_holds},
            {"a_name_that_is_not_ours_gives_no_next_one", t_a_name_that_is_not_ours_gives_no_next_one})
