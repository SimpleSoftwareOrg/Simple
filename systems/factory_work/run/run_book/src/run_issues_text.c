#include <stddef.h>

#include "systems/factory_work/run/run_book/run_book_issues.h"

core_str_t run_issues_text(const run_issues_book *book) {
    if (book == NULL || book->text_bytes > RUN_ISSUES_TEXT_MAX) return (core_str_t){.ptr = NULL, .len = 0};
    return (core_str_t){.ptr = book->text, .len = book->text_bytes};
}
