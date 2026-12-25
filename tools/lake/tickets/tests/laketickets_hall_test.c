#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/tickets/amber_json.h"
#include "tools/lake/tickets/birch_json.h"
#include "tools/lake/tickets/hall_jsonl.h"
#include "tools/lake/tickets/hall_tsv.h"
#include "tools/lake/tickets/members_txt.h"
#include "tools/lake/tickets/tests/laketickets_kit.h"

enum { HALL_OUT_BYTES = 16384 };

static laketickets_book hall_book;
static char hall_first[HALL_OUT_BYTES];
static char hall_second[HALL_OUT_BYTES];
static char hall_line[LAKETICKETS_LINE_BYTES];

static void read_hall_project(const char *name, const unsigned char *bytes, size_t length) {
    (void)laketickets_kit_read_text(&hall_book, laketickets_kit_place(&hall_book, name), (core_str_t){(const char *)bytes, length}, 7);
}

static void load_hall(bool birch_first_add, bool birch_first_read, bool with_members) {
    laketickets_project amber = {core_str_from_cstr("amber"), core_str_from_cstr("demo/amber"), 0, false};
    laketickets_project birch = {core_str_from_cstr("birch"), core_str_from_cstr("demo/birch"), 1, true};
    uint32_t line = 0;
    laketickets_start(&hall_book);
    if (with_members) (void)laketickets_add_members(&hall_book, (core_str_t){(const char *)laketickets_members_text, laketickets_members_text_len}, &line);
    (void)laketickets_add_project(&hall_book, birch_first_add ? &birch : &amber);
    (void)laketickets_add_project(&hall_book, birch_first_add ? &amber : &birch);
    if (birch_first_read) {
        read_hall_project("birch", laketickets_birch, laketickets_birch_len);
        read_hall_project("amber", laketickets_amber, laketickets_amber_len);
    } else {
        read_hall_project("amber", laketickets_amber, laketickets_amber_len);
        read_hall_project("birch", laketickets_birch, laketickets_birch_len);
    }
    laketickets_finish(&hall_book);
}

static size_t dump_json(char *target, size_t room) {
    core_buf_t out;
    core_buf_t line;
    (void)core_buf_init(&out, target, room);
    for (uint32_t index = 0; index < hall_book.row_count; index++) {
        (void)core_buf_init(&line, hall_line, sizeof hall_line);
        (void)laketickets_put_json(&hall_book, index, &line);
        core_buf_put_str(&out, core_buf_str(&line));
    }
    return core_buf_len(&out);
}

static void t_the_hall_gives_these_rows(ctest_t *test) {
    size_t got;
    load_hall(true, false, true);
    CHECK_EQ_U64(test, hall_book.row_count, 13);
    got = dump_json(hall_first, sizeof hall_first);
    CHECK_EQ_MEM(test, hall_first, got, laketickets_hall_json, laketickets_hall_json_len);
}

static void add_twins(void) {
    laketickets_kit_begin();
    laketickets_kit_ticket(1, "OPEN", "words");
    laketickets_kit_ticket(1, "OPEN", "sword");
    laketickets_kit_titled(2, "a", laketickets_kit_work);
    laketickets_kit_titled(2, "b", laketickets_kit_work);
    laketickets_kit_ticket(3, "OPEN", laketickets_kit_work);
    laketickets_kit_raw("{\"number\":3,\"state\":\"OPEN\",\"title\":\"t\","
                        "\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n\",\"author\":{\"login\":\"stranger\"}}");
    laketickets_kit_raw("{\"number\":4,\"state\":\"OPEN\",\"title\":\"t\","
                        "\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n\",\"author\":{\"login\":\"stranger\"}}");
    laketickets_kit_raw("{\"number\":4,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n\"}");
}

static void check_before(ctest_t *test, const char *first_word, const char *second_word) {
    const char *first = strstr(hall_first, first_word);
    const char *second = strstr(hall_first, second_word);
    CHECK(test, first != NULL && second != NULL && first < second);
}

static void check_twins(ctest_t *test) {
    check_before(test, "\"sha256\":\"a44c47b1ee24", "\"sha256\":\"dba36bffa5ca");
    check_before(test, "\"title\":\"a\"", "\"title\":\"b\"");
    check_before(test, "\"number\":3,\"title\":\"t\",\"becomes\":\"look\",\"look\":[\"twice\"],\"origin\":\"foreign\"",
                 "\"number\":3,\"title\":\"t\",\"becomes\":\"look\",\"look\":[\"twice\"],\"origin\":\"user\"");
    check_before(test, "\"number\":4,\"title\":\"t\",\"becomes\":\"look\",\"look\":[\"twice\"],\"origin\":\"foreign\"",
                 "\"number\":4,\"title\":\"t\",\"becomes\":\"look\",\"look\":[\"unreadable\",\"twice\"]");
}

static void t_the_same_lists_give_the_same_bytes(ctest_t *test) {
    core_buf_t first;
    core_buf_t second;
    size_t len_first;
    size_t len_second;
    load_hall(false, true, true);
    len_first = dump_json(hall_first, sizeof hall_first);
    load_hall(false, false, true);
    len_second = dump_json(hall_second, sizeof hall_second);
    CHECK_EQ_MEM(test, hall_first, len_first, hall_second, len_second);
    add_twins();
    (void)core_buf_init(&first, hall_first, sizeof hall_first);
    (void)core_buf_init(&second, hall_second, sizeof hall_second);
    laketickets_kit_json(false, &first);
    laketickets_kit_json(true, &second);
    CHECK_EQ_MEM(test, hall_first, core_buf_len(&first), hall_second, core_buf_len(&second));
    CHECK_EQ_U64(test, laketickets_kit_book()->row_count, 8);
    check_twins(test);
}

static void t_the_table_is_as_written_down(ctest_t *test) {
    core_buf_t out;
    core_buf_t line;
    load_hall(true, false, true);
    (void)core_buf_init(&out, hall_first, sizeof hall_first);
    (void)core_buf_init(&line, hall_line, sizeof hall_line);
    laketickets_put_head(&line);
    core_buf_put_str(&out, core_buf_str(&line));
    for (uint32_t index = 0; index < hall_book.row_count; index++) {
        (void)core_buf_init(&line, hall_line, sizeof hall_line);
        CHECK(test, laketickets_put_row(&hall_book, index, &line));
        core_buf_put_str(&out, core_buf_str(&line));
    }
    CHECK_EQ_MEM(test, hall_first, core_buf_len(&out), laketickets_hall_table, laketickets_hall_table_len);
}

static void t_every_ticket_of_the_list_has_exactly_one_row(ctest_t *test) {
    uint32_t amber;
    uint32_t birch;
    const laketickets_count *broken;
    load_hall(true, false, true);
    amber = laketickets_kit_place(&hall_book, "amber");
    birch = laketickets_kit_place(&hall_book, "birch");
    CHECK_EQ_U64(test, hall_book.counts[amber].listed, 13);
    CHECK_EQ_U64(test, hall_book.counts[amber].closed, 1);
    CHECK_EQ_U64(test, hall_book.counts[amber].rows, 12);
    CHECK_EQ_U64(test, hall_book.counts[birch].listed, 1);
    CHECK_EQ_U64(test, hall_book.counts[birch].closed, 0);
    CHECK_EQ_U64(test, hall_book.counts[birch].rows, 1);
    laketickets_kit_begin();
    laketickets_kit_broken();
    (void)laketickets_kit_said(false);
    broken = &laketickets_kit_book()->counts[0];
    CHECK_EQ_U64(test, broken->listed, 10);
    CHECK_EQ_U64(test, broken->closed, 0);
    CHECK_EQ_U64(test, broken->rows, 10);
}

static void t_a_private_project_gives_private_rows(ctest_t *test) {
    core_buf_t line;
    load_hall(true, false, true);
    (void)core_buf_init(&line, hall_line, sizeof hall_line);
    CHECK(test, laketickets_put_json(&hall_book, 12, &line));
    CHECK(test, strstr(core_buf_cstr(&line), "\"private\":true") != NULL);
    (void)core_buf_init(&line, hall_line, sizeof hall_line);
    CHECK(test, laketickets_put_json(&hall_book, 0, &line));
    CHECK(test, strstr(core_buf_cstr(&line), "\"private\":false") != NULL);
}

static void t_without_a_member_list_all_are_foreign(ctest_t *test) {
    load_hall(true, false, false);
    for (uint32_t index = 0; index < hall_book.row_count; index++) CHECK(test, !hall_book.rows[index].is_user);
}

static void t_an_unknown_author_is_foreign(ctest_t *test) {
    uint32_t amber;
    load_hall(true, false, true);
    amber = laketickets_kit_place(&hall_book, "amber");
    for (uint32_t index = 0; index < hall_book.row_count; index++) {
        const laketickets_row *row = &hall_book.rows[index];
        bool foreign = row->project == amber && row->number == 4;
        CHECK(test, row->is_user == !foreign);
    }
    CHECK(test, hall_book.rows[0].number == 1 && hall_book.rows[0].is_user);
}

CTEST_SUITE("laketickets_hall",
            {"the_hall_gives_these_rows", t_the_hall_gives_these_rows},
            {"the_same_lists_give_the_same_bytes", t_the_same_lists_give_the_same_bytes},
            {"the_table_is_as_written_down", t_the_table_is_as_written_down},
            {"every_ticket_of_the_list_has_exactly_one_row", t_every_ticket_of_the_list_has_exactly_one_row},
            {"a_private_project_gives_private_rows", t_a_private_project_gives_private_rows},
            {"without_a_member_list_all_are_foreign", t_without_a_member_list_all_are_foreign},
            {"an_unknown_author_is_foreign", t_an_unknown_author_is_foreign})
