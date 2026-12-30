#include "lib/view/screenfile/shelf/screenshelf.h"

#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screenfile/tests/screenfile_kit.h"

static screenshelf shelf_one;

static screenfile_ask shelf_ask(core_str_t text, uint32_t number) {
    return (screenfile_ask){.name = core_str_from_cstr("loans"), .text = text, .number = number};
}

static core_str_t shelf_renamed(const char *title) {
    return file_kit_changed(file_kit_block, "\"title\":\"Loans\"", title);
}

static bool shelf_holds(const void *place) {
    const unsigned char *byte = place;
    return byte >= shelf_one.bytes && byte < shelf_one.bytes + sizeof shelf_one.bytes;
}

static const screenfile_desk *shelf_begin(void) {
    const screenfile_desk *desk = file_kit_begin(FILE_KIT_ROOM_BYTES);
    screenshelf_clear(&shelf_one);
    return desk;
}

static const screenfile_block *shelf_read(const screenfile_desk *desk, core_str_t text, uint32_t number) {
    const screenfile_ask ask = shelf_ask(text, number);
    return screenshelf_block(&shelf_one, desk, &ask);
}

static void t_one_text_is_read_once(ctest_t *test) {
    const screenfile_desk *desk = shelf_begin();
    screenfile_glance glance;
    const screenfile_block *first = shelf_read(desk, core_str_from_cstr(file_kit_block), 0);
    const screenfile_ask ask = shelf_ask(core_str_from_cstr(file_kit_block), 0);
    CHECK(test, first != NULL && shelf_holds(first) && first->bound.doc != NULL && shelf_holds(first->bound.doc));
    CHECK(test, shelf_read(desk, shelf_renamed("\"title\":\"Loans\""), 0) == first);
    CHECK(test, screenshelf_glance(&shelf_one, desk, &ask, &glance) && glance.look_count == 1);
    CHECK_EQ_U64(test, shelf_one.count, 1);
    CHECK_EQ_U64(test, core_arena_mark(desk->room), 0);
}

static void t_other_words_are_another_document(ctest_t *test) {
    const screenfile_desk *desk = shelf_begin();
    const screenfile_block *old = shelf_read(desk, core_str_from_cstr(file_kit_block), 0);
    const screenfile_block *new = shelf_read(desk, shelf_renamed("\"title\":\"Lent\""), 0);
    CHECK(test, old != NULL && new != NULL && old != new);
    CHECK_EQ_STR(test, new->row.title, "Lent");
    CHECK(test, shelf_read(desk, shelf_renamed("\"title\":\"Late\""), 0) != new);
    CHECK_EQ_STR(test, new->row.title, "Lent");
    CHECK(test, shelf_read(desk, core_str_from_cstr(file_kit_block), 0) == old);
    CHECK_EQ_STR(test, old->row.title, "Loans");
}

static void t_each_form_has_its_place(ctest_t *test) {
    const screenfile_desk *desk = shelf_begin();
    screenfile_ask ask = shelf_ask(core_str_from_cstr(file_kit_block), 0);
    const screenfile_block *wide = screenshelf_block(&shelf_one, desk, &ask);
    ask.form = SCREENFILE_NARROW;
    const screenfile_block *narrow = screenshelf_block(&shelf_one, desk, &ask);
    ask.form = SCREENFILE_PRESSED;
    CHECK(test, wide != NULL && narrow != NULL && wide != narrow);
    CHECK(test, screenshelf_block(&shelf_one, desk, &ask) == wide);
    CHECK(test, strstr(wide->drawn.document, "\"book\"") != NULL && strstr(narrow->drawn.document, "\"book\"") == NULL);
    CHECK_EQ_U64(test, shelf_one.count, 2);
}

static bool shelf_filled(const screenfile_desk *desk) {
    if (shelf_read(desk, core_str_from_cstr(file_kit_block), 0) == NULL) return false;
    screenshelf_stand(&shelf_one);
    for (uint32_t number = 1; number < SCREENSHELF_SLOTS; number++) {
        const screenfile_ask page = {.name = core_str_from_cstr("shelf"), .text = core_str_from_cstr(file_kit_page), .number = number};
        if (!shelf_holds(screenshelf_page(&shelf_one, desk, &page))) return false;
    }
    return !shelf_one.full && shelf_one.count == SCREENSHELF_SLOTS;
}

static void t_a_full_shelf_reads_as_without_one(ctest_t *test) {
    const screenfile_desk *desk = shelf_begin();
    screenfile_glance glance = {0};
    CHECK(test, shelf_filled(desk));
    const screenfile_ask late = shelf_ask(shelf_renamed("\"title\":\"Late\""), 0);
    const screenfile_block *plain = screenshelf_block(&shelf_one, desk, &late);
    CHECK(test, plain != NULL && !shelf_holds(plain) && shelf_one.full);
    CHECK_EQ_STR(test, plain->row.title, "Late");
    CHECK(test, screenshelf_glance(&shelf_one, desk, &late, &glance));
    CHECK_EQ_U64(test, glance.look_count, 1);
}

static void t_a_full_shelf_makes_room(ctest_t *test) {
    const screenfile_desk *desk = shelf_begin();
    CHECK(test, shelf_filled(desk));
    const screenfile_ask late = shelf_ask(shelf_renamed("\"title\":\"Late\""), 0);
    CHECK(test, !shelf_holds(screenshelf_block(&shelf_one, desk, &late)));
    screenshelf_make_room(&shelf_one);
    CHECK_EQ_U64(test, shelf_one.count, 1);
    CHECK(test, shelf_holds(screenshelf_block(&shelf_one, desk, &late)));
    CHECK(test, shelf_read(desk, core_str_from_cstr(file_kit_block), 0) == shelf_one.slots[0].block);
}

static void t_without_bytes_left_it_reads_as_without_one(ctest_t *test) {
    const screenfile_desk *desk = shelf_begin();
    const screenfile_ask page = {.name = core_str_from_cstr("shelf"), .text = core_str_from_cstr(file_kit_page)};
    CHECK(test, shelf_read(desk, core_str_from_cstr(file_kit_block), 0) != NULL);
    CHECK(test, core_arena_alloc(&shelf_one.arena, SCREENSHELF_BYTES - core_arena_mark(&shelf_one.arena) - 1, 1) != NULL);
    size_t used = core_arena_mark(&shelf_one.arena);
    const screenfile_page *found = screenshelf_page(&shelf_one, desk, &page);
    CHECK(test, found != NULL && !shelf_holds(found) && shelf_one.full && core_arena_mark(&shelf_one.arena) == used);
    CHECK_EQ_U64(test, found->entry_count, 2);
    screenshelf_make_room(&shelf_one);
    found = screenshelf_page(&shelf_one, desk, &page);
    CHECK(test, shelf_holds(found) && screenshelf_page(&shelf_one, desk, &page) == found);
    CHECK_EQ_U64(test, shelf_one.count, 1);
}

static void t_what_stands_is_never_made_room_of(ctest_t *test) {
    const screenfile_desk *desk = shelf_begin();
    const screenfile_block *first = shelf_read(desk, core_str_from_cstr(file_kit_block), 0);
    CHECK(test, core_arena_alloc(&shelf_one.arena, SCREENSHELF_BYTES - core_arena_mark(&shelf_one.arena) - 1, 1) != NULL);
    screenshelf_stand(&shelf_one);
    CHECK(test, !shelf_holds(shelf_read(desk, shelf_renamed("\"title\":\"Late\""), 0)) && shelf_one.full);
    screenshelf_make_room(&shelf_one);
    CHECK(test, shelf_one.full && shelf_one.count == 1 && shelf_read(desk, core_str_from_cstr(file_kit_block), 0) == first);
}

static void t_what_is_unsound_is_not_kept(ctest_t *test) {
    const screenfile_desk *desk = shelf_begin();
    const screenfile_ask page = {.name = core_str_from_cstr("shelf"), .text = core_str_from_cstr("{}")};
    CHECK(test, shelf_read(desk, shelf_renamed("\"title\":4"), 0) == NULL);
    CHECK(test, screenshelf_page(&shelf_one, desk, &page) == NULL);
    CHECK(test, shelf_one.count == 0 && !shelf_one.full && core_arena_mark(&shelf_one.arena) == 0);
}

static void t_without_a_shelf_it_is_read(ctest_t *test) {
    const screenfile_desk *desk = shelf_begin();
    const screenfile_ask page = {.name = core_str_from_cstr("shelf"), .text = core_str_from_cstr(file_kit_page)};
    const screenfile_ask block = shelf_ask(core_str_from_cstr(file_kit_block), 0);
    screenfile_glance glance;
    CHECK(test, screenshelf_block(NULL, desk, &block) != NULL && screenshelf_page(NULL, desk, &page) != NULL);
    CHECK(test, screenshelf_glance(NULL, desk, &block, &glance) && glance.look_count == 1);
}

CTEST_SUITE("screenshelf", {"one_text_is_read_once", t_one_text_is_read_once},
            {"other_words_are_another_document", t_other_words_are_another_document}, {"each_form_has_its_place", t_each_form_has_its_place},
            {"a_full_shelf_reads_as_without_one", t_a_full_shelf_reads_as_without_one},
            {"a_full_shelf_makes_room", t_a_full_shelf_makes_room},
            {"without_bytes_left_it_reads_as_without_one", t_without_bytes_left_it_reads_as_without_one},
            {"what_stands_is_never_made_room_of", t_what_stands_is_never_made_room_of},
            {"what_is_unsound_is_not_kept", t_what_is_unsound_is_not_kept}, {"without_a_shelf_it_is_read", t_without_a_shelf_it_is_read})
