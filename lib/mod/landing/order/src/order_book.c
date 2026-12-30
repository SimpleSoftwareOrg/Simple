#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/order/src/order_part.h"

order_line *order_line_row(order_book *book, uint32_t project) {
    for (uint32_t index = 0; index < ORDER_PROJECTS && project != 0; index++) {
        if (book->lines[index].project == project) return &book->lines[index];
    }
    return NULL;
}

const order_line *order_line_of(const order_book *book, uint32_t project) {
    for (uint32_t index = 0; index < ORDER_PROJECTS && project != 0; index++) {
        if (book->lines[index].project == project) return &book->lines[index];
    }
    return NULL;
}

order_line *order_line_of_build(order_book *book, uint32_t build) {
    for (uint32_t index = 0; index < ORDER_PROJECTS; index++) {
        order_line *line = &book->lines[index];
        if (order_has_build_out(&line->now) && line->now.build == build) return line;
    }
    return NULL;
}

order_line *order_line_of_wanted(order_book *book, uint64_t wanted) {
    for (uint32_t index = 0; index < ORDER_PROJECTS; index++) {
        order_line *line = &book->lines[index];
        if (line->now.out != 0 && !order_has_build_out(&line->now) && line->now.wanted == wanted && wanted != 0) return line;
    }
    return NULL;
}

order_change *order_change_row(order_book *book, uint32_t change) {
    for (uint32_t index = 0; index < ORDER_CHANGES && change != 0; index++) {
        if (book->changes[index].change == change) return &book->changes[index];
    }
    return NULL;
}

const order_change *order_change_of(const order_book *book, uint32_t change) {
    for (uint32_t index = 0; index < ORDER_CHANGES && change != 0; index++) {
        if (book->changes[index].change == change) return &book->changes[index];
    }
    return NULL;
}

uint32_t order_check_of(const order_book *book, uint64_t key, uint32_t project) {
    for (uint32_t index = 0; index < ORDER_CHECKS; index++) {
        if (book->checks[index].key == key && book->checks[index].project == project) return book->checks[index].check;
    }
    return 0;
}
