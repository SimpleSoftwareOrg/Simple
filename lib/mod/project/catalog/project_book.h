#ifndef LIB_MOD_PROJECT_CATALOG_PROJECT_BOOK_H
#define LIB_MOD_PROJECT_CATALOG_PROJECT_BOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/project/catalog/project_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum { PROJECT_MOST = 32, PROJECT_HOLDERS = PROJECT_BY_LIMIT };

typedef struct project_hold {
    uint64_t seq;
    uint64_t question;
    uint64_t reference;
    int64_t time_us;
    uint32_t person;
    uint16_t note_bytes;
    uint8_t runs;
    uint8_t writer;
    char note[PROJECT_NOTE_MOST];
    uint8_t held;
    uint8_t reserved[7];
} project_hold;

typedef struct project_row {
    project_set facts;
    uint64_t seq;
    int64_t time_us;
    char name[PROJECT_NAME_MOST];
    char repository[PROJECT_REPOSITORY_MOST];
    char branch[PROJECT_BRANCH_MOST];
    char label[PROJECT_LABEL_MOST];
    project_hold holds[PROJECT_HOLDERS];
} project_row;

typedef struct project_book {
    uint32_t count;
    uint32_t refused;
    project_row rows[PROJECT_MOST];
} project_book;

typedef struct project_texts {
    core_str_t name;
    core_str_t repository;
    core_str_t branch;
    core_str_t label;
} project_texts;

typedef enum project_answer {
    PROJECT_TAKEN = 0,
    PROJECT_NOT_WHOLE,
    PROJECT_UNKNOWN,
    PROJECT_OTHER_REPOSITORY,
    PROJECT_REPOSITORY_IN_USE,
    PROJECT_NAME_IN_USE,
    PROJECT_OUT_OF_DATE,
    PROJECT_NO_ROOM
} project_answer;

_Static_assert(sizeof(project_hold) == 248, "a hold is 248 bytes");
_Static_assert(sizeof(project_row) == 1424, "a project is 1,424 bytes");
_Static_assert(sizeof(project_book) == 45576, "the book is 45,576 bytes");

__attribute__((warn_unused_result)) project_texts project_texts_of(const project_row *row);
__attribute__((warn_unused_result)) bool project_texts_in(const project_set *event, ev_bytes tail, project_texts *texts);

__attribute__((warn_unused_result)) project_answer project_may_set(const project_book *book, const project_set *event, ev_bytes tail);
__attribute__((warn_unused_result)) project_answer project_may_hold(const project_book *book, const project_held *event);
void project_book_on_set(project_book *book, const ev_head *head, const project_set *event, ev_bytes tail);
void project_book_on_held(project_book *book, const ev_head *head, const project_held *event, ev_bytes tail);

__attribute__((warn_unused_result)) const project_row *project_find(const project_book *book, uint32_t project);
__attribute__((warn_unused_result)) const project_row *project_named(const project_book *book, core_str_t name);
__attribute__((warn_unused_result)) const project_hold *project_hold_of(const project_row *row, uint8_t holder);
__attribute__((warn_unused_result)) bool project_is_held(const project_row *row);
__attribute__((warn_unused_result)) bool project_may_start(const project_row *row);
__attribute__((warn_unused_result)) bool project_stops_runs(const project_row *row);

#endif
