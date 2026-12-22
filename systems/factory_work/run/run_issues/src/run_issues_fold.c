#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_issues/src/run_issues_glue.h"
#include "systems/factory_work/run/steps/steps.h"

bool run_issues_mine(const run_issues_book *book, uint64_t step_id) {
    return book != NULL && book->asking != 0u && step_id != 0u && book->step_id == step_id;
}

core_str_t run_issues_text(const run_issues_book *book) {
    if (book == NULL || book->text_bytes > RUN_ISSUES_TEXT_MAX) return (core_str_t){.ptr = NULL, .len = 0};
    return (core_str_t){.ptr = book->text, .len = book->text_bytes};
}

void run_issues_book_on_wanted(run_issues_book *book, const ev_head *head, const run_issues_wanted *event) {
    (void)event;
    if (book->asking != 0u) return;
    book->step_id = steps_id(head->seq, STEPS_ISSUES);
    book->asking = 1;
}

void run_issues_book_on_listed(run_issues_book *book, const ev_head *head, const run_issues_listed *event, ev_bytes tail) {
    if (tail.len != event->text_bytes || tail.len > RUN_ISSUES_TEXT_MAX) return;
    memset(book->text, 0, sizeof book->text);
    if (tail.len > 0u) memcpy(book->text, tail.bytes, tail.len);
    book->text_bytes = tail.len;
    book->count = event->count;
    book->at_us = head->time_us;
    book->reason = 0;
}

void run_issues_book_on_failed(run_issues_book *book, const ev_head *head, const run_issues_failed *event) {
    (void)head;
    book->asking = 0;
    book->reason = event->reason;
}

void run_issues_book_on_exited(run_issues_book *book, const ev_head *head, const proc_exited *event) {
    (void)head;
    if (run_issues_mine(book, event->run_id) && event->term_kind == PROC_TERM_EXITED && event->exit_code == 0) {
        book->asking = 0;
    }
}
