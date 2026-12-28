#include <stddef.h>

#include "apps/club/face/face_blocks_at.h"
#include "apps/club/face/looks.h"
#include "ctest/ctest.h"

static const face_look unlisted = {.read = "money.not_listed"};
static const face_look nameless = {.read = NULL};

static bool gets(const face_source *sources, uint8_t count) {
    const screenblock_drawn drawn = {.name = "invented", .sources = sources, .source_count = count};
    return face_viewer_gets_drawn(&drawn);
}

static void t_one_read_off_the_list_closes_the_block(ctest_t *test) {
    const face_source listed[] = {{.name = "money", .look = &club_look_money_night}};
    const face_source other[] = {{.name = "money", .look = &unlisted}};
    CHECK(test, gets(listed, 1));
    CHECK(test, !gets(other, 1));
}

static void t_the_second_read_counts_as_much(ctest_t *test) {
    const face_source sources[] = {{.name = "money", .look = &club_look_money_night}, {.name = "more", .look = &unlisted}};
    CHECK(test, gets(sources, 1));
    CHECK(test, !gets(sources, 2));
}

static void t_an_unknown_read_closes(ctest_t *test) {
    const face_source without_look[] = {{.name = "money", .look = NULL}};
    const face_source without_name[] = {{.name = "money", .look = &nameless}};
    CHECK(test, !gets(without_look, 1));
    CHECK(test, !gets(without_name, 1));
    CHECK(test, !face_viewer_gets("no_such_block"));
    CHECK(test, !face_viewer_gets_drawn(NULL));
}

static void t_every_block_of_today_stays(ctest_t *test) {
    for (uint32_t index = 0; index < FACE_BLOCKS_ALL; index++) {
        const screenblock_drawn *drawn = face_block_at(index);
        CHECK_EQ_STR(test, face_viewer_gets(drawn->name) ? "" : drawn->name, "");
    }
}

CTEST_SUITE("face_viewer", {"one_read_off_the_list_closes_the_block", t_one_read_off_the_list_closes_the_block},
            {"the_second_read_counts_as_much", t_the_second_read_counts_as_much},
            {"an_unknown_read_closes", t_an_unknown_read_closes},
            {"every_block_of_today_stays", t_every_block_of_today_stays})
