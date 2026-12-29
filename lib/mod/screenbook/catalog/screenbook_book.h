#ifndef LIB_MOD_SCREENBOOK_CATALOG_SCREENBOOK_BOOK_H
#define LIB_MOD_SCREENBOOK_CATALOG_SCREENBOOK_BOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/screenbook/catalog/screenbook_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum {
    SCREENBOOK_DOCUMENTS = 128,
    SCREENBOOK_VERSIONS = 544,
    SCREENBOOK_TRIES = 32,
    SCREENBOOK_STEPS = 8,
    SCREENBOOK_STORE_BYTES = 4194304
};

enum { SCREENBOOK_TAKEN_OUT = 3 };

extern const char screenbook_state_name[];

typedef struct screenbook_version {
    uint64_t standard;
    int64_t when_us;
    uint32_t number;
    uint32_t made_from;
    uint32_t whose;
    uint32_t person;
    uint32_t text_bytes;
    uint32_t text_at;
    uint8_t kind;
    uint8_t doer;
    uint8_t name_bytes;
    uint8_t reason_bytes;
    bool kept;
    uint8_t reserved[3];
    char name[SCREENBOOK_NAME_BYTES];
    char reason[SCREENBOOK_REASON_BYTES];
} screenbook_version;

typedef struct screenbook_step {
    int64_t when_us;
    uint32_t number;
    uint32_t before;
    uint32_t person;
    uint8_t doer;
    uint8_t how;
    uint8_t reason_bytes;
    uint8_t reserved;
    char reason[SCREENBOOK_REASON_BYTES];
} screenbook_step;

typedef struct screenbook_document {
    uint64_t changed_seq;
    uint32_t whose;
    uint32_t current;
    uint32_t step_count;
    uint8_t kind;
    uint8_t name_bytes;
    uint8_t reserved[2];
    char name[SCREENBOOK_NAME_BYTES];
    screenbook_step steps[SCREENBOOK_STEPS];
} screenbook_document;

typedef struct screenbook_book {
    uint64_t changes;
    uint32_t last_number;
    uint32_t document_count;
    uint32_t refused;
    uint32_t store_used;
    screenbook_document documents[SCREENBOOK_DOCUMENTS];
    screenbook_version versions[SCREENBOOK_VERSIONS];
    char store[SCREENBOOK_STORE_BYTES];
} screenbook_book;

_Static_assert(sizeof(screenbook_version) == 288, "a version is 288 bytes");
_Static_assert(sizeof(screenbook_step) == 224, "a step is 224 bytes");
_Static_assert(sizeof(screenbook_document) == 1856, "a document is 1,856 bytes");
_Static_assert(sizeof(screenbook_book) == 4588568, "the book is 4,588,568 bytes");

typedef struct screenbook_name {
    core_str_t name;
    uint32_t whose;
    uint8_t kind;
    uint8_t reserved[3];
} screenbook_name;

typedef struct screenbook_found {
    const screenbook_version *version;
    core_str_t name;
    core_str_t text;
    core_str_t reason;
    uint32_t number;
    uint32_t reserved;
} screenbook_found;

typedef struct screenbook_asker {
    uint32_t person;
    bool owner;
    uint8_t reserved[3];
} screenbook_asker;

typedef enum {
    SCREENBOOK_TAKEN = 0,
    SCREENBOOK_NO_NAME,
    SCREENBOOK_NO_TEXT,
    SCREENBOOK_NO_NUMBER,
    SCREENBOOK_NOT_NEWEST,
    SCREENBOOK_STANDS_ALREADY,
    SCREENBOOK_OTHER_DOCUMENT,
    SCREENBOOK_NOT_THERE,
    SCREENBOOK_FULL,
    SCREENBOOK_NO_ROOM
} screenbook_answer;

__attribute__((warn_unused_result)) bool screenbook_now(const screenbook_book *book, const screenbook_name *name, screenbook_found *found);
__attribute__((warn_unused_result)) bool screenbook_a_try(const screenbook_book *book, uint32_t number, const screenbook_asker *asker,
                                                         screenbook_found *found);
__attribute__((warn_unused_result)) uint64_t screenbook_changes(const screenbook_book *book);
__attribute__((warn_unused_result)) uint32_t screenbook_names(const screenbook_book *book, uint8_t kind, core_str_t *names, uint32_t room);

__attribute__((warn_unused_result)) bool screenbook_a_version(const screenbook_book *book, uint32_t number, screenbook_found *found);
__attribute__((warn_unused_result)) const screenbook_document *screenbook_document_of(const screenbook_book *book, const screenbook_name *name);
__attribute__((warn_unused_result)) uint32_t screenbook_steps_held(const screenbook_document *document);
__attribute__((warn_unused_result)) uint32_t screenbook_next_number(const screenbook_book *book);
__attribute__((warn_unused_result)) uint32_t screenbook_before(const screenbook_book *book, const screenbook_name *name);
__attribute__((warn_unused_result)) bool screenbook_may_open(const screenbook_book *book, const screenbook_name *name);
__attribute__((warn_unused_result)) bool screenbook_try_has_room(const screenbook_book *book, uint32_t text_bytes);
__attribute__((warn_unused_result)) uint32_t screenbook_try_that_leaves(const screenbook_book *book);
__attribute__((warn_unused_result)) uint32_t screenbook_oldest_in_wait(const screenbook_book *book, uint32_t above);
__attribute__((warn_unused_result)) screenbook_answer screenbook_may_try(const screenbook_book *book, const screenbook_tried *event, ev_bytes tail);
__attribute__((warn_unused_result)) screenbook_answer screenbook_may_keep(const screenbook_book *book, const screenbook_kept *event, ev_bytes tail);
__attribute__((warn_unused_result)) screenbook_answer screenbook_may_drop(const screenbook_book *book, const screenbook_dropped *event, ev_bytes tail);

void screenbook_book_on_tried(screenbook_book *book, const ev_head *head, const screenbook_tried *event, ev_bytes tail);
void screenbook_book_on_kept(screenbook_book *book, const ev_head *head, const screenbook_kept *event, ev_bytes tail);
void screenbook_book_on_dropped(screenbook_book *book, const ev_head *head, const screenbook_dropped *event, ev_bytes tail);

#endif
