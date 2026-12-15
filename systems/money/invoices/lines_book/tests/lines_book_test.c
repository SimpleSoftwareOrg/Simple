#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/lines_book/lines_book.h"

enum { SET_BYTES = sizeof(invoices_lines_set), LINE_BYTES = sizeof(invoices_line), ISSUED = 20790 };

static lines_book_state state;
static unsigned char payload[SET_BYTES + (INVOICES_LINES_PART_MAX + 1) * LINE_BYTES];

typedef struct part_shape {
    uint32_t invoice;
    uint8_t part;
    uint8_t parts;
    uint8_t count;
    uint8_t reserved;
} part_shape;

static void fold_raw(part_shape shape, uint32_t tail_lines) {
    const ev_fold *fold = &lines_book_module.selectors[0].folds[0];
    invoices_lines_set event = {.invoice = shape.invoice, .part = shape.part, .parts = shape.parts, .count = shape.count,
                                .issued = ISSUED};
    ev_head head = {.len = SET_BYTES + tail_lines * LINE_BYTES, .kind = fold->kind, .seq = 1};
    memcpy(event.eik, "123456789", 9);
    memcpy(payload, &event, sizeof event);
    for (uint32_t index = 0; index < tail_lines; index++) {
        invoices_line line = {.quantity_milli = 1000 * (int64_t)(index + 1u), .net_unit_cents = 250, .vat_permille = 200,
                              .unit = INVOICES_UNIT_PIECE};
        memcpy(line.code, "A-1", 3);
        line.name[0] = (char)('a' + index % 26u);
        memcpy(payload + SET_BYTES + index * LINE_BYTES, &line, sizeof line);
    }
    fold->fold(&state, &head, payload);
}

static void fold_part(uint32_t invoice, uint8_t part, uint8_t parts, uint8_t count) {
    fold_raw((part_shape){invoice, part, parts, count, 0}, count);
}

static void t_the_module_is_pinned(ctest_t *test) {
    CHECK_EQ_STR(test, lines_book_module.name, "invoices.lines_book");
    CHECK_EQ_U64(test, lines_book_module.selector_count, 1);
    CHECK_EQ_STR(test, lines_book_module.selectors[0].name, "invoices.lines");
    CHECK_EQ_U64(test, lines_book_module.state_bytes, 221200);
    CHECK_EQ_U64(test, lines_book_module.selectors[0].folds[0].kind, INVOICES_LINES_SET);
}

static const lines_book_set *set_of(uint32_t invoice) {
    static const lines_book_set none;
    const lines_book_set *set = lines_book_find(&state.book, invoice);
    return set == NULL ? &none : set;
}

static int64_t quantity_at(uint32_t invoice, uint32_t index) {
    const invoices_line *line = lines_book_line_at(&state.book, lines_book_find(&state.book, invoice), index);
    return line == NULL ? -1 : line->quantity_milli;
}

static void t_a_set_of_lines_is_kept_and_found(ctest_t *test) {
    memset(&state, 0, sizeof state);
    fold_part(7, 0, 1, 3);
    CHECK_EQ_U64(test, set_of(7)->count, 3);
    CHECK_EQ_U64(test, set_of(7)->seen, 1);
    CHECK_EQ_U64(test, set_of(7)->parts, 1);
    CHECK_EQ_I64(test, set_of(7)->issued, ISSUED);
    CHECK_EQ_STR(test, set_of(7)->eik, "123456789");
    CHECK(test, lines_book_kept(&state.book, lines_book_find(&state.book, 7)));
    CHECK_EQ_I64(test, quantity_at(7, 2), 3000);
    CHECK_EQ_I64(test, quantity_at(7, 3), -1);
    CHECK(test, lines_book_find(&state.book, 8) == NULL);
    CHECK(test, lines_book_find(&state.book, 0) == NULL);
    CHECK_EQ_U64(test, state.book.kept, 1);
}

static void t_parts_join_in_order_and_others_are_refused(ctest_t *test) {
    const lines_book_set *set;
    memset(&state, 0, sizeof state);
    fold_part(7, 0, 2, 32);
    fold_part(8, 1, 2, 4);
    fold_part(7, 0 + 1, 3, 4);
    fold_part(7, 1, 2, 8);
    fold_part(7, 1, 2, 8);
    set = lines_book_find(&state.book, 7);
    CHECK(test, set != NULL && set->count == 40u && set->seen == 2u);
    CHECK_EQ_U64(test, state.book.refused, 3);
    CHECK(test, lines_book_line_at(&state.book, set, 39) != NULL && lines_book_line_at(&state.book, set, 39)->quantity_milli == 8000);
}

static void t_a_new_set_replaces_the_older_one(ctest_t *test) {
    const lines_book_set *set;
    memset(&state, 0, sizeof state);
    fold_part(7, 0, 1, 3);
    fold_part(9, 0, 1, 2);
    fold_part(7, 0, 1, 0);
    set = lines_book_find(&state.book, 7);
    CHECK(test, set != NULL && set->count == 0u && set->seen == 1u);
    CHECK_EQ_U64(test, state.book.submitted, 3);
    CHECK_EQ_U64(test, state.book.written, 5);
}

static void t_old_lines_leave_the_ring(ctest_t *test) {
    const lines_book_set *first;
    memset(&state, 0, sizeof state);
    fold_part(1, 0, 1, 32);
    for (uint32_t invoice = 2; invoice <= 64u; invoice++) fold_part(invoice, 0, 1, 32);
    first = lines_book_find(&state.book, 1);
    CHECK(test, lines_book_kept(&state.book, first));
    fold_part(65, 0, 1, 1);
    CHECK(test, !lines_book_kept(&state.book, first));
    CHECK(test, lines_book_line_at(&state.book, first, 0) == NULL);
    CHECK(test, lines_book_kept(&state.book, lines_book_find(&state.book, 2)));
}

static void t_a_set_leaves_after_256_newer_sets(ctest_t *test) {
    memset(&state, 0, sizeof state);
    for (uint32_t invoice = 1; invoice <= 256u; invoice++) fold_part(invoice, 0, 1, 0);
    CHECK(test, lines_book_find(&state.book, 1) != NULL);
    fold_part(300, 0, 1, 0);
    CHECK(test, lines_book_find(&state.book, 1) == NULL);
    CHECK(test, lines_book_find(&state.book, 300) != NULL);
}

static void t_broken_sets_are_counted_and_not_kept(ctest_t *test) {
    memset(&state, 0, sizeof state);
    fold_raw((part_shape){7, 0, 1, 33, 0}, 33);
    fold_raw((part_shape){7, 0, 1, 2, 0}, 3);
    fold_raw((part_shape){7, 1, 1, 0, 0}, 0);
    fold_raw((part_shape){0, 0, 1, 0, 0}, 0);
    fold_raw((part_shape){7, 0, 9, 0, 0}, 0);
    CHECK_EQ_U64(test, state.book.refused, 5);
    CHECK_EQ_U64(test, state.book.submitted, 0);
    CHECK(test, lines_book_find(&state.book, 7) == NULL);
    CHECK(test, lines_book_find(NULL, 7) == NULL && !lines_book_kept(NULL, NULL));
}

CTEST_SUITE("lines_book", {"the_module_is_pinned", t_the_module_is_pinned},
            {"a_set_of_lines_is_kept_and_found", t_a_set_of_lines_is_kept_and_found},
            {"parts_join_in_order_and_others_are_refused", t_parts_join_in_order_and_others_are_refused},
            {"a_new_set_replaces_the_older_one", t_a_new_set_replaces_the_older_one},
            {"old_lines_leave_the_ring", t_old_lines_leave_the_ring},
            {"a_set_leaves_after_256_newer_sets", t_a_set_leaves_after_256_newer_sets},
            {"broken_sets_are_counted_and_not_kept", t_broken_sets_are_counted_and_not_kept})
