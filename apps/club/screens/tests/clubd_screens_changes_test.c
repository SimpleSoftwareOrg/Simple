#include <stdio.h>
#include <string.h>

#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/view/screendiff/screendiff.h"

enum { CHANGES_TEXT_BYTES = SCREENBOOK_TEXT_BYTES + 8, CHANGES_ROOM_BYTES = 1048576 };

typedef struct changes_place {
    core_str_t text;
    size_t from;
    size_t until;
    uint8_t kind;
    uint8_t reserved[7];
} changes_place;

static char changes_text[CHANGES_TEXT_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char changes_room[CHANGES_ROOM_BYTES];
static screendiff changes_found;

static bool changes_read(uint8_t kind, core_str_t before, core_str_t after) {
    core_arena_t arena;
    const screendiff_ask ask = {.before = before, .after = after, .page = kind == SCREENBOOK_PAGE};
    CORE_ARENA_START(&arena, changes_room);
    return screendiff_read(&ask, &arena, &changes_found);
}

static size_t changes_end(const changes_place *place) {
    size_t spot = place->from;
    if (place->text.ptr[spot] != '"') {
        while (strchr(",]} \n", place->text.ptr[spot]) == NULL) spot++;
        return spot;
    }
    spot++;
    while (place->text.ptr[spot] != '"') spot += place->text.ptr[spot] == '\\' ? 2 : 1;
    return spot + 1;
}

static bool changes_is_key(const changes_place *place) {
    size_t spot = place->until;
    while (spot < place->text.len && (place->text.ptr[spot] == ' ' || place->text.ptr[spot] == '\n')) spot++;
    return spot < place->text.len && place->text.ptr[spot] == ':';
}

static bool changes_next(changes_place *place) {
    place->from = place->until;
    while (place->from < place->text.len) {
        if (strchr("{}[],: \n", place->text.ptr[place->from]) != NULL) {
            place->from++;
            continue;
        }
        place->until = changes_end(place);
        if (!changes_is_key(place)) return true;
        place->from = place->until;
    }
    return false;
}

static core_str_t changes_slice(core_str_t text, size_t from, size_t until) {
    return (core_str_t){.ptr = text.ptr + from, .len = until - from};
}

static void changes_value(core_buf_t *out, core_str_t value) {
    char first = value.ptr[0];
    if (first == 't') core_buf_put_str(out, core_str_from_cstr("false"));
    else if (first == 'f') core_buf_put_str(out, core_str_from_cstr("true"));
    else if (first == '"') core_buf_put_str(out, core_str_from_cstr("\"z"));
    else core_buf_put_str(out, core_str_from_cstr(first == '-' ? "-7" : "7"));
    if (first == '"' || first == '-') core_buf_put_str(out, changes_slice(value, 1, value.len));
    else if (first != 't' && first != 'f') core_buf_put_str(out, value);
}

static core_str_t changes_made(const changes_place *place) {
    core_buf_t out;
    CORE_BUF_START(&out, changes_text);
    core_buf_put_str(&out, changes_slice(place->text, 0, place->from));
    changes_value(&out, changes_slice(place->text, place->from, place->until));
    core_buf_put_str(&out, changes_slice(place->text, place->until, place->text.len));
    return core_buf_overflow(&out) ? (core_str_t){0} : core_buf_str(&out);
}

static uint32_t changes_silent(const changes_place *first) {
    changes_place place = *first;
    uint32_t silent = 0;
    while (changes_next(&place)) {
        if (changes_read(place.kind, place.text, changes_made(&place)) && changes_found.count > 0) continue;
        (void)printf("nothing is said of %.60s\n", place.text.ptr + place.from);
        silent++;
    }
    return silent;
}

static void changes_all(ctest_t *test, uint8_t kind, uint32_t from, uint32_t step) {
    changes_place place = {.kind = kind};
    core_str_t name = {0};
    for (uint32_t index = from; clubd_screens_standard_at(kind, index, &name, &place.text); index += step) {
        CHECK_EQ_U64(test, changes_silent(&place), 0);
    }
}

static void t_a_changed_value_of_a_page_is_told(ctest_t *test) {
    changes_all(test, SCREENBOOK_PAGE, 0, 1);
}

static void t_a_changed_value_of_a_block_is_told(ctest_t *test) {
    changes_all(test, SCREENBOOK_BLOCK, 0, 2);
}

static void t_a_changed_value_of_the_other_blocks_is_told(ctest_t *test) {
    changes_all(test, SCREENBOOK_BLOCK, 1, 2);
}

static bool changes_again(core_buf_t *out, const json_value_t *root) {
    size_t count = json_len(root);
    core_buf_put_char(out, '{');
    for (size_t left = count; left > 0; left--) {
        core_buf_put_str(out, core_str_from_cstr(left == count ? " \"" : " ,\n \""));
        core_buf_put_str(out, json_key_at(root, left - 1));
        core_buf_put_str(out, core_str_from_cstr("\" : "));
        if (!json_write(out, json_at(root, left - 1))) return false;
    }
    core_buf_put_char(out, '}');
    return !core_buf_overflow(out);
}

static void t_the_order_of_keys_and_spaces_are_no_change(ctest_t *test) {
    core_str_t name = {0};
    core_str_t text = {0};
    for (uint8_t kind = SCREENBOOK_BLOCK; kind <= SCREENBOOK_PAGE; kind++) {
        for (uint32_t index = 0; clubd_screens_standard_at(kind, index, &name, &text); index++) {
            const json_value_t *root = NULL;
            core_arena_t arena;
            core_buf_t out;
            CORE_ARENA_START(&arena, changes_room);
            CORE_BUF_START(&out, changes_text);
            CHECK(test, json_parse(&arena, text, NULL, (json_output_t){&root, NULL}) == JSON_OK && changes_again(&out, root));
            CHECK(test, changes_read(kind, text, core_buf_str(&out)) && changes_found.count == 0);
        }
    }
}

CTEST_SUITE("clubd_screens_changes", {"a_changed_value_of_a_page_is_told", t_a_changed_value_of_a_page_is_told},
            {"a_changed_value_of_a_block_is_told", t_a_changed_value_of_a_block_is_told},
            {"a_changed_value_of_the_other_blocks_is_told", t_a_changed_value_of_the_other_blocks_is_told},
            {"the_order_of_keys_and_spaces_are_no_change", t_the_order_of_keys_and_spaces_are_no_change})
