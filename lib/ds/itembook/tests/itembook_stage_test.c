#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/tests/itembook_kit.h"

enum { LAST = ITEMBOOK_STAGES_MOST - 1, UNKNOWN = 99 };

static const uint64_t first_bit = 1u << KIT_STAGE;

static void refused(ctest_t *test, itembook_rc answer, itembook_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, itembook_kit_unchanged());
}

static void open_two(void) {
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    (void)itembook_kit_open(2, 0);
}

static void t_two_stages_are_open_at_once(ctest_t *test) {
    open_two();
    CHECK_EQ_U64(test, itembook_kit_end_stage(1, KIT_STAGE), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_stages(1), 0);
    CHECK_EQ_U64(test, itembook_kit_begin_stage(1, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_begin_stage(1, LAST), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_stages(1), UINT64_C(0x8000000000000001));
    CHECK_EQ_U64(test, itembook_kit_end_stage(1, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_stages(1), UINT64_C(0x8000000000000000));
    CHECK_EQ_U64(test, itembook_kit_end_stage(1, LAST), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_stages(1), 0);
    CHECK_EQ_U64(test, itembook_kit_stages(2), first_bit);
}

static void t_the_same_stage_twice_is_refused(ctest_t *test) {
    open_two();
    (void)itembook_kit_begin_stage(1, 0);
    (void)itembook_kit_begin_stage(1, LAST);
    itembook_kit_remember();
    refused(test, itembook_kit_begin_stage(1, KIT_STAGE), ITEMBOOK_SAME_STAGE);
    refused(test, itembook_kit_begin_stage(1, 0), ITEMBOOK_SAME_STAGE);
    refused(test, itembook_kit_begin_stage(1, LAST), ITEMBOOK_SAME_STAGE);
    refused(test, itembook_kit_end_stage(1, 1), ITEMBOOK_STAGE_NOT_OPEN);
    (void)itembook_kit_end_stage(1, LAST);
    itembook_kit_remember();
    refused(test, itembook_kit_end_stage(1, LAST), ITEMBOOK_STAGE_NOT_OPEN);
}

static void t_an_unknown_stage_or_item_is_refused(ctest_t *test) {
    open_two();
    itembook_kit_remember();
    refused(test, itembook_kit_begin_stage(1, ITEMBOOK_STAGES_MOST), ITEMBOOK_UNKNOWN_VALUE);
    refused(test, itembook_kit_end_stage(1, ITEMBOOK_STAGES_MOST), ITEMBOOK_UNKNOWN_VALUE);
    refused(test, itembook_kit_end_stage(1, ITEMBOOK_STAGES_MOST + KIT_STAGE), ITEMBOOK_UNKNOWN_VALUE);
    refused(test, itembook_kit_begin_stage(UNKNOWN, 0), ITEMBOOK_NO_SUCH_ITEM);
    refused(test, itembook_kit_end_stage(UNKNOWN, 0), ITEMBOOK_NO_SUCH_ITEM);
    CHECK_EQ_U64(test, itembook_kit_stages(UNKNOWN), 0);
}

static void t_a_closed_item_keeps_the_stages_it_had(ctest_t *test) {
    open_two();
    (void)itembook_kit_begin_stage(1, LAST);
    (void)itembook_kit_close(1);
    CHECK_EQ_U64(test, itembook_kit_stages(1), first_bit | UINT64_C(1) << LAST);
}

CTEST_SUITE("itembook_stage",
            {"two_stages_are_open_at_once", t_two_stages_are_open_at_once},
            {"the_same_stage_twice_is_refused", t_the_same_stage_twice_is_refused},
            {"an_unknown_stage_or_item_is_refused", t_an_unknown_stage_or_item_is_refused},
            {"a_closed_item_keeps_the_stages_it_had", t_a_closed_item_keeps_the_stages_it_had})
