#include <stddef.h>
#include <stdint.h>

#include "apps/club/face/pages.h"
#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"
#include "lib/view/screenblock/screenblock.h"

typedef struct class_approved {
    rows_column_class class;
    uint8_t kind;
    const char *words;
} class_approved;

static const class_approved CLASS_APPROVED[] = {
    {ROWS_CLASS_OPEN, SCREENBLOCK_BASIC, "this"},          {ROWS_CLASS_STAFF, SCREENBLOCK_OWNER, "the team"},
    {ROWS_CLASS_PAY, SCREENBLOCK_OWNER, "pay"},            {ROWS_CLASS_MONEY, SCREENBLOCK_OWNER, "the money"},
    {ROWS_CLASS_GUEST, SCREENBLOCK_OWNER, "guests"},       {ROWS_CLASS_CONTACT, SCREENBLOCK_OWNER, "contacts"},
    {ROWS_CLASS_SPECIAL, SCREENBLOCK_OWNER, "notes"},      {ROWS_CLASS_ACCOUNT, SCREENBLOCK_OWNER, "accounts"},
    {ROWS_CLASS_SIGNIN, SCREENBLOCK_OWNER, "keys"},
};
enum { CLASS_ROWS = sizeof CLASS_APPROVED / sizeof CLASS_APPROVED[0] };

static uint32_t class_place(rows_column_class class) {
    switch (class) {
        case ROWS_CLASS_OPEN:
        case ROWS_CLASS_STAFF:
        case ROWS_CLASS_PAY:
        case ROWS_CLASS_MONEY:
        case ROWS_CLASS_GUEST:
        case ROWS_CLASS_CONTACT:
        case ROWS_CLASS_SPECIAL:
        case ROWS_CLASS_ACCOUNT:
        case ROWS_CLASS_SIGNIN:
            return class - 1u;
    }
    return SCREENBLOCK_CLASSES;
}

static void t_who_sees_a_class_of_column_is_the_approved_table(ctest_t *test) {
    for (uint32_t index = 0; index < CLASS_ROWS && index < SCREENBLOCK_CLASSES; index++) {
        const class_approved *row = &CLASS_APPROVED[index];
        CHECK_EQ_U64(test, class_place(row->class), index);
        CHECK_EQ_U64(test, club_class_needs[index].kind, row->kind);
        CHECK_EQ_U64(test, club_class_needs[index].rule, SCREENBLOCK_ALL);
        CHECK_EQ_U64(test, club_class_needs[index].term_count, 0);
        CHECK_EQ_STR(test, club_class_words[index], row->words);
    }
}

static void t_every_class_has_its_row(ctest_t *test) {
    CHECK_EQ_U64(test, CLASS_ROWS, SCREENBLOCK_CLASSES);
    CHECK_EQ_U64(test, class_place(ROWS_CLASS_SIGNIN), SCREENBLOCK_CLASSES - 1);
}

CTEST_SUITE("club_class_needs", {"who_sees_a_class_of_column_is_the_approved_table", t_who_sees_a_class_of_column_is_the_approved_table},
            {"every_class_has_its_row", t_every_class_has_its_row})
