#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { LIST_KEYS = 1 };

static const char *const list_keys[LIST_KEYS] = {"offset"};

typedef struct list_shown {
    const cases_ask_run *run;
    uint32_t offset;
    uint32_t shown;
    uint32_t total;
    uint32_t next;
} list_shown;

void cases_ask_put_case(rows *builder, const cases_keep_case *found, bool owner) {
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, found->case_id);
    if (!owner) return;
    rows_literal(builder, " (");
    cases_words_put_number(builder, found->number);
    rows_literal(builder, ")");
}

static void put_row(rows *builder, const list_shown *list, const cases_keep_case *found) {
    cases_keep_texts texts = {0};
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "- case ");
    cases_ask_put_case(builder, found, list->run->caller.role == HOUSE_ROLE_OWNER);
    rows_literal(builder, ", ");
    cases_words_put_status(builder, found->status);
    rows_literal(builder, ", changed ");
    cases_words_put_day(builder, cases_words_today(found->changed_us));
    rows_literal(builder, ": ");
    if (cases_keep_text_of(list->run->facts.text, found, &texts)) cases_words_put_plain(builder, texts.title);
    rows_literal(builder, "\n");
}

static void put_tail(rows *builder, const list_shown *list) {
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    if (list->total == 0u) rows_literal(builder, "No cases that you may see.\n");
    if (list->total == 0u) return;
    rows_literal(builder, "Showing ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, list->shown);
    rows_literal(builder, " of ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, list->total);
    rows_literal(builder, " cases that you may see");
    if (list->next != 0u) {
        rows_literal(builder, "; ask list_cases with offset ");
        rows_unsigned(builder, CASES_ASK_KEY_NUMBER, list->next);
        rows_literal(builder, " for more");
    }
    rows_literal(builder, ".\n");
}

static void fill_list(rows *builder, const void *subject) {
    const list_shown *list = subject;
    const cases_book *book = list->run->facts.book;
    uint32_t count = cases_keep_count(book);
    uint32_t seen = 0;
    for (uint32_t index = count; index > 0u; index--) {
        const cases_keep_case *found = &book->cases[index - 1u];
        if (!cases_ask_may_see(list->run, found)) continue;
        seen++;
        if (seen > list->offset && seen <= list->offset + list->shown) put_row(builder, list, found);
    }
    put_tail(builder, list);
}

static void count_rows(list_shown *list) {
    const cases_book *book = list->run->facts.book;
    uint32_t count = cases_keep_count(book);
    for (uint32_t index = 0; index < count; index++) {
        if (cases_ask_may_see(list->run, &book->cases[index])) list->total++;
    }
    if (list->total > list->offset) list->shown = list->total - list->offset;
    if (list->shown > CASES_ASK_LIST_PAGE) list->shown = CASES_ASK_LIST_PAGE;
    if (list->offset + list->shown < list->total) list->next = list->offset + list->shown;
}

void cases_ask_list(const cases_ask_run *run) {
    list_shown list = {.run = run};
    rows_reply reply = {.fill = fill_list, .subject = &list};
    cases_ask_known(run, list_keys, LIST_KEYS);
    list.offset = cases_words_offset(run->reader);
    if (cases_ask_allowed(run, HOUSE_CASE_LIST)) count_rows(&list);
    if (cases_ask_refused(run)) return;
    run->seen->items = core_at_most_u16(list.shown, CASES_ASK_LIST_PAGE);
    cases_ask_reply(run, &reply);
}
