#include <stdint.h>

#include "tools/dump/new/dump_new.h"

static void print_row(dump_new_writer *writer, const press_row *row) {
    dump_new_begin(writer, "press.row");
    dump_new_hex(writer, "number", row->number, sizeof row->number);
    dump_new_unsigned(writer, "person", row->person);
    dump_new_unsigned(writer, "family", row->family);
    dump_new_unsigned(writer, "action", row->action);
    dump_new_unsigned(writer, "outcome", row->outcome);
    dump_new_string(writer, "args", (core_str_t){(const char *)row->args, row->args_bytes});
    dump_new_unsigned(writer, "not_kept", row->args_left_out);
    dump_new_string(writer, "reason", (core_str_t){row->told, row->told_bytes});
    dump_new_unsigned(writer, "cut", row->told_cut);
    dump_new_end(writer);
}

static const press_row *next_by_age(const press_book *book, uint64_t after) {
    const press_row *next = NULL;
    for (uint32_t index = 0; index < PRESS_BOOK_MAX; index++) {
        const press_row *row = &book->rows[index];
        if (row->born <= after) continue;
        if (next == NULL || row->born < next->born) next = row;
    }
    return next;
}

void dump_new_press_book(dump_new_writer *writer, const press_book *book) {
    const press_row *row = next_by_age(book, 0);
    while (row != NULL && dump_new_status(writer) == DUMP_NEW_OK) {
        print_row(writer, row);
        row = next_by_age(book, row->born);
    }
    dump_new_begin(writer, "press.counts");
    dump_new_unsigned(writer, "used", book->used_count);
    dump_new_unsigned(writer, "open", book->open_count);
    dump_new_unsigned(writer, "taken", book->next_order);
    dump_new_end(writer);
}

void dump_new_press(dump_new_writer *writer) {
    const press_book *book = dump_new_state_of(writer, "press.book", sizeof(press_book));
    if (book != NULL) dump_new_press_book(writer, book);
}
