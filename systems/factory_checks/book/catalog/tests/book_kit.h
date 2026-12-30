#ifndef SYSTEMS_FACTORY_CHECKS_BOOK_CATALOG_TESTS_BOOK_KIT_H
#define SYSTEMS_FACTORY_CHECKS_BOOK_CATALOG_TESTS_BOOK_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/factory_checks/book/catalog/checks_book_catalog.h"

enum { BOOK_KIT_ENTRIES = 12, BOOK_KIT_BYTES = 62000 };

enum {
    BOOK_KIT_KNOWN = 0,
    BOOK_KIT_COUNTED,
    BOOK_KIT_MISSED,
    BOOK_KIT_MOVED,
    BOOK_KIT_NOISY,
    BOOK_KIT_STAGE_SET,
    BOOK_KIT_CORNER,
    BOOK_KIT_GONE,
    BOOK_KIT_HANDED,
    BOOK_KIT_PART_TAKEN,
    BOOK_KIT_LIST_ANSWERED,
    BOOK_KIT_LOOKED
};

typedef enum book_kit_line {
    BOOK_KIT_TEST,
    BOOK_KIT_TRIAL,
    BOOK_KIT_GOES,
    BOOK_KIT_FIGURES,
    BOOK_KIT_SLIP,
    BOOK_KIT_SLIP_GIT,
    BOOK_KIT_QUIET,
    BOOK_KIT_BACK,
    BOOK_KIT_TRIAL_GOOD,
    BOOK_KIT_LISTED,
    BOOK_KIT_GONE_BY_LIST,
    BOOK_KIT_BY_HAND,
    BOOK_KIT_NEW_VERSION,
    BOOK_KIT_FALSE_ALARMS,
    BOOK_KIT_UNSTEADY,
    BOOK_KIT_TRIAL_NEVER_RAN,
    BOOK_KIT_STAGE,
    BOOK_KIT_WHOLE,
    BOOK_KIT_FOLDER,
    BOOK_KIT_LOST,
    BOOK_KIT_LIST_CHECKS,
    BOOK_KIT_LIST_FIGURES,
    BOOK_KIT_LIST_SLIPS,
    BOOK_KIT_LIST_WISH,
    BOOK_KIT_LIST_STAGE,
    BOOK_KIT_PART,
    BOOK_KIT_PART_FIGURES,
    BOOK_KIT_ANSWER_CHECKS,
    BOOK_KIT_ANSWER_FIGURES,
    BOOK_KIT_ANSWER_SAME,
    BOOK_KIT_ANSWER_REFUSED,
    BOOK_KIT_LOOK,
    BOOK_KIT_GOOD
} book_kit_line;

typedef struct book_kit_field {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} book_kit_field;

typedef struct book_kit_layout {
    const char *name;
    const book_kit_field *fields;
    size_t field_count;
    const book_kit_field *row;
    size_t row_count;
    ev_tail_form tail;
    uint32_t fixed_bytes;
    uint32_t tail_max_bytes;
    uint32_t row_bytes;
} book_kit_layout;

typedef struct book_kit_record {
    uint64_t number;
    uint32_t entry;
    uint32_t length;
    unsigned char bytes[BOOK_KIT_BYTES];
} book_kit_record;

typedef struct book_kit_change {
    book_kit_line line;
    const char *head;
    const char *row;
} book_kit_change;

extern const char *const book_kit_good[BOOK_KIT_GOOD];
extern const book_kit_layout book_kit_layouts[BOOK_KIT_ENTRIES];

__attribute__((warn_unused_result)) uint32_t book_kit_width(ev_scalar scalar);
void catalog_book_kit_set(unsigned char *place, uint32_t width, uint64_t value);
__attribute__((warn_unused_result)) bool book_kit_read(core_str_t line, book_kit_record *record);
__attribute__((warn_unused_result)) bool catalog_book_kit_apply(book_kit_record *record, const book_kit_change *change);
__attribute__((warn_unused_result)) bool book_kit_is_valid(const book_kit_record *record);
__attribute__((warn_unused_result)) bool book_kit_is_sound(const book_kit_record *record);

#endif
