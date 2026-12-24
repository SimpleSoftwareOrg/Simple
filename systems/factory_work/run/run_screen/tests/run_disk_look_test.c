#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/factory_work/run/disk_page/disk_page.h"
#include "systems/factory_work/run/disk_rules/disk_rules.h"
#include "systems/factory_work/run/run_parts/run_parts.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

enum { FREE = 118, PAGE_MOST = 6144, LABEL_COPIES = 3, BUTTON_MOST = 42, MINUTE = 60 };

static const uint64_t one_gib = LOOK_KIT_GIB;

static void open_place(uint8_t level) {
    (void)look_kit_open(RUN_PHASE_FREE);
    look_kit_place(0, FREE * one_gib + one_gib / 2u, level);
}

static bool heads(const char *children, const char *tone) {
    return look_kit_emits() && look_kit_has(children) && look_kit_has(tone);
}

static void t_the_heading_has_the_free_space_and_its_colour(ctest_t *test) {
    static const char children[] = "\"children\":[\"run_title\",\"run_free\",\"run_disks\"]";
    open_place(RUN_DISK_ENOUGH);
    CHECK(test, heads(children, "\"title\":{\"@path\":\"/free\"},\"variant\":\"default\"") && look_kit_has("\"free\":\"118 GiB free\""));
    open_place(RUN_DISK_WARNING);
    CHECK(test, heads(children, "\"title\":{\"@path\":\"/free\"},\"variant\":\"warning\""));
    open_place(RUN_DISK_BELOW);
    CHECK(test, heads(children, "\"title\":{\"@path\":\"/free\"},\"variant\":\"error\""));
}

static void t_without_a_figure_only_the_button_stands_there(ctest_t *test) {
    static const char children[] = "\"children\":[\"run_title\",\"run_disks\"]";
    (void)look_kit_open(RUN_PHASE_FREE);
    CHECK(test, heads(children, "\"free\":\"\""));
    open_place(RUN_DISK_BELOW);
    look_kit_disk.watch = RUN_DISK_WATCH_NO_PROGRAM;
    CHECK(test, heads(children, "\"free\":\"\""));
}

static void open_run_and_page(void) {
    (void)look_kit_open(RUN_PHASE_RUNNING);
    look_kit_place(0, FREE * one_gib, RUN_DISK_ENOUGH);
    look_kit_folder(0, DISK_LABEL_KEEP, LOOK_KIT_SECOND);
}

static void t_the_disk_page_takes_the_place_of_the_run_page(ctest_t *test) {
    open_run_and_page();
    CHECK(test, look_kit_emits() && look_kit_has("\"disk\":{}") && !look_kit_has("[\"disk_card\"]"));
    look_kit_open_disks();
    CHECK(test, look_kit_turns() && look_kit_has("[\"disk_card\"]") && !look_kit_has("run_card"));
    CHECK(test, look_kit_has("\"disk_state\",\"disk_places\",\"disk_largest_title\",\"disk_largest\",\"disk_garbage\"]"));
    CHECK(test, look_kit_has("\"id\":\"f1\",\"s\":\"1.0 GiB\",\"n\":\"box\"") && !look_kit_has("\"/patch\""));
}

static void t_a_closed_page_leaves_nothing_behind(ctest_t *test) {
    open_run_and_page();
    look_kit_open_disks();
    CHECK(test, look_kit_emits());
    look_kit_view.patch.open = 0;
    CHECK(test, look_kit_turns() && look_kit_has("[\"run_card\",\"run_head\",\"run_listing\"]"));
    CHECK(test, look_kit_has("\"path\":\"/disk\",\"value\":{}"));
}

static void t_garbage_has_rows_of_its_own(ctest_t *test) {
    open_place(RUN_DISK_ENOUGH);
    look_kit_folder(0, DISK_LABEL_GARBAGE, LOOK_KIT_SECOND);
    look_kit_open_disks();
    CHECK(test, look_kit_emits() && look_kit_has("\"disk_largest\",\"disk_garbage\",\"disk_rows\"]"));
    CHECK(test, look_kit_has("Can go, by fixed rules: 1 folder, 1.0 GiB. Nothing is deleted from here."));
}

static void t_with_no_size_yet_one_sentence_stands_there(ctest_t *test) {
    open_place(RUN_DISK_ENOUGH);
    look_kit_folder(0, DISK_LABEL_UNKNOWN, 0);
    look_kit_open_disks();
    CHECK(test, look_kit_emits() && look_kit_has("[\"disk_head\",\"disk_state\",\"disk_places\",\"disk_note\",\"disk_garbage\"]"));
    CHECK(test, look_kit_has("No folder has a size yet."));
}

static void t_a_watch_that_is_off_shows_no_old_figure(ctest_t *test) {
    open_place(RUN_DISK_BELOW);
    look_kit_folder(0, DISK_LABEL_GARBAGE, LOOK_KIT_SECOND);
    look_kit_open_disks();
    look_kit_disk.watch = RUN_DISK_WATCH_NO_PROGRAM;
    CHECK(test, look_kit_emits() && look_kit_has("[\"disk_head\",\"disk_state\"]"));
    CHECK(test, look_kit_has("\"places\":[],\"note\":\"\",\"largest\":[],\"garbage\":\"\",\"rows\":[]") && !look_kit_has("GiB"));
    look_kit_disk.book = NULL;
    CHECK(test, look_kit_emits() && look_kit_has("[\"disk_head\",\"disk_state\"]"));
    CHECK(test, look_kit_has("The disk is not watched by this factory"));
}

static void t_the_ages_move_with_the_time(ctest_t *test) {
    open_place(RUN_DISK_ENOUGH);
    look_kit_folder(0, DISK_LABEL_KEEP, LOOK_KIT_SECOND);
    look_kit_open_disks();
    look_kit_disk.now_us = LOOK_KIT_SECOND + (int64_t)MINUTE * LOOK_KIT_SECOND * 2;
    CHECK(test, look_kit_emits() && look_kit_has("read 2 min ago"));
    look_kit_disk.now_us += (int64_t)MINUTE * LOOK_KIT_SECOND;
    CHECK(test, look_kit_turns() && look_kit_has("read 3 min ago") && !look_kit_has("\"updateComponents\""));
}

static size_t fixed_text(const run_screen_part *part) {
    size_t total = 0;
    for (uint32_t index = 0; index < part->count; index++) {
        const run_screen_prop *prop = &part->props[index];
        bool shown = strcmp(prop->key, "text") == 0 || strcmp(prop->key, "title") == 0;
        if (shown && prop->json[0] == '"') total += strlen(prop->json) - 2u;
    }
    return total;
}

static size_t fixed_of(const char *start) {
    size_t total = 0;
    for (uint32_t index = 0; run_screen_part_at(index) != NULL; index++) {
        const run_screen_part *part = run_screen_part_at(index);
        if (strncmp(part->name, start, strlen(start)) != 0) continue;
        total += fixed_text(part) * (strstr(part->name, "_label") == NULL ? 1u : LABEL_COPIES);
    }
    return total;
}

static void t_the_fullest_page_and_the_button_keep_to_their_room(ctest_t *test) {
    CHECK(test, fixed_of("disk_") > 0u && fixed_of("disk_") + DISK_PAGE_BYTES <= PAGE_MOST);
    CHECK_EQ_U64(test, fixed_of("run_disks") + DISK_PAGE_BUTTON_BYTES, BUTTON_MOST);
}

static void fill_longest(char letter) {
    (void)look_kit_open(RUN_PHASE_FREE);
    for (uint8_t root = 0; root < DISK_BOOK_ROOTS; root++) {
        look_kit_place(root, UINT64_MAX / 2u, RUN_DISK_BELOW);
        look_kit_book.roots[root].path_bytes = RUN_DISK_PATH_MAX;
        memset(look_kit_book.roots[root].path + 2, letter, RUN_DISK_PATH_MAX - 2u);
    }
    for (uint32_t place = 0; place < DISK_BOOK_ROWS; place++) {
        disk_book_row *row = &look_kit_book.rows[place];
        look_kit_folder(place, DISK_LABEL_GARBAGE, LOOK_KIT_SECOND);
        *row = (disk_book_row){.number = UINT64_MAX - place, .bytes = UINT64_MAX, .run_id = UINT64_MAX, .read_us = LOOK_KIT_SECOND,
                               .name_bytes = RUN_DISK_NAME_MAX, .root = DISK_BOOK_ROOTS - 1, .label = DISK_LABEL_GARBAGE,
                               .reason = DISK_REASON_MIRROR_TOO_NEW, .used = 1, .cut = 1};
        memset(row->name, letter, sizeof row->name);
    }
    look_kit_open_disks();
}

static void t_the_longest_names_still_make_a_page(ctest_t *test) {
    static const char letters[] = {'W', '"', '\\', '\n'};
    for (size_t index = 0; index < sizeof letters; index++) {
        fill_longest(letters[index]);
        CHECK(test, look_kit_emits() && look_kit_has("\"disk_garbage\",\"disk_rows\"]") && look_kit_has("\"id\":\"more\",\"w\":\"And "));
    }
}

CTEST_SUITE("run_disk_look",
            {"the_heading_has_the_free_space_and_its_colour", t_the_heading_has_the_free_space_and_its_colour},
            {"without_a_figure_only_the_button_stands_there", t_without_a_figure_only_the_button_stands_there},
            {"the_disk_page_takes_the_place_of_the_run_page", t_the_disk_page_takes_the_place_of_the_run_page},
            {"a_closed_page_leaves_nothing_behind", t_a_closed_page_leaves_nothing_behind},
            {"garbage_has_rows_of_its_own", t_garbage_has_rows_of_its_own},
            {"with_no_size_yet_one_sentence_stands_there", t_with_no_size_yet_one_sentence_stands_there},
            {"a_watch_that_is_off_shows_no_old_figure", t_a_watch_that_is_off_shows_no_old_figure},
            {"the_ages_move_with_the_time", t_the_ages_move_with_the_time},
            {"the_fullest_page_and_the_button_keep_to_their_room", t_the_fullest_page_and_the_button_keep_to_their_room},
            {"the_longest_names_still_make_a_page", t_the_longest_names_still_make_a_page})
