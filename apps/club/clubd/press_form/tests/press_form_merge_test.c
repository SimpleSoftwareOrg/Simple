#include <string.h>

#include "apps/club/clubd/press_form/src/press_form_internal.h"
#include "ctest/ctest.h"

enum { MERGE_PAD_BYTES = PRESS_FORM_ARGS_MAX - 26, MERGE_NOW_MS = 1000 };

static press_form_desk merge_desk;

static void fill_looking(press_form_looking *looking, size_t pad_bytes, const char *sets_text) {
    press_form_room *room = &merge_desk.room;
    memset(&merge_desk, 0, sizeof merge_desk);
    *looking = (press_form_looking){.room = room, .now_ms = MERGE_NOW_MS, .person = 7u};
    core_buf_start(&room->args, room->args_bytes, sizeof room->args_bytes);
    core_buf_start(&room->words, room->words_bytes, sizeof room->words_bytes);
    core_buf_start(&room->sets, room->sets_bytes, sizeof room->sets_bytes);
    core_buf_put_str(&room->args, core_str_from_cstr("{\"a\":\""));
    for (size_t index = 0; index < pad_bytes; index++) core_buf_put_char(&room->args, 'x');
    core_buf_put_str(&room->args, core_str_from_cstr("\"}"));
    core_buf_put_str(&room->sets, core_str_from_cstr(sets_text));
}

static void t_keep_refuses_when_merged_args_exceed_limit(ctest_t *test) {
    press_form_looking looking;
    const front_press_name *name = press_form_named(core_str_from_cstr("money.set_income"));
    screenasks_number number = {.bytes = {1}};
    fill_looking(&looking, MERGE_PAD_BYTES, "{\"confirm\":true,\"seen\":9007199254740991}");
    CHECK(test, name != NULL);
    CHECK(test, core_arena_init(&looking.room->arena, looking.room->arena_bytes, sizeof looking.room->arena_bytes));
    CHECK(test, json_parse(&looking.room->arena, core_buf_str(&looking.room->args), NULL,
                           (json_output_t){&looking.args, NULL}) == JSON_OK);
    CHECK(test, core_buf_len(&looking.room->args) <= PRESS_FORM_ARGS_MAX);
    CHECK(test, press_form_keep(&merge_desk, &looking, name, &number) != NULL);
    CHECK(test, merge_desk.kept[0].name == NULL);
}

static void t_keep_allows_merged_args_within_limit(ctest_t *test) {
    press_form_looking looking;
    const front_press_name *name = press_form_named(core_str_from_cstr("money.set_income"));
    screenasks_number number = {.bytes = {2}};
    fill_looking(&looking, 100u, "{\"confirm\":true,\"seen\":42}");
    CHECK(test, name != NULL);
    CHECK(test, core_arena_init(&looking.room->arena, looking.room->arena_bytes, sizeof looking.room->arena_bytes));
    CHECK(test, json_parse(&looking.room->arena, core_buf_str(&looking.room->args), NULL,
                           (json_output_t){&looking.args, NULL}) == JSON_OK);
    CHECK(test, press_form_keep(&merge_desk, &looking, name, &number) == NULL);
    CHECK(test, merge_desk.kept[0].name == name);
}

CTEST_SUITE("press_form_merge",
            {"keep_refuses_when_merged_args_exceed_limit", t_keep_refuses_when_merged_args_exceed_limit},
            {"keep_allows_merged_args_within_limit", t_keep_allows_merged_args_within_limit})
