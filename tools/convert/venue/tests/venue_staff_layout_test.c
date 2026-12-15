#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/convert/venue/old/old_staff.h"

static void kinds(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_SHIFTS_PUT_POSITION, 1536);
    CHECK_EQ_U64(test, OLD_SHIFTS_PUT_NOTE, 1543);
    CHECK_EQ_U64(test, OLD_SHIFTS_POSITION_SET, 1600);
    CHECK_EQ_U64(test, OLD_SHIFTS_DEFAULTS_STAGED, 1601);
    CHECK_EQ_U64(test, OLD_SHIFTS_DEFAULTS_SET, 1602);
    CHECK_EQ_U64(test, OLD_SHIFTS_ROW_SET, 1603);
    CHECK_EQ_U64(test, OLD_SHIFTS_ROW_DROPPED, 1604);
    CHECK_EQ_U64(test, OLD_SHIFTS_NOTE_SET, 1605);
    CHECK_EQ_U64(test, OLD_SHIFTS_EVENT_FROZEN, 1606);
    CHECK_EQ_U64(test, OLD_SHIFTS_REJECTED, 1607);
    CHECK_EQ_U64(test, OLD_CONTRACTS_PUT, 1552);
    CHECK_EQ_U64(test, OLD_CONTRACTS_PUT_PLANNED, 1555);
    CHECK_EQ_U64(test, OLD_CONTRACTS_CONTRACT_SET, 1616);
    CHECK_EQ_U64(test, OLD_CONTRACTS_ROLE_SET, 1617);
    CHECK_EQ_U64(test, OLD_CONTRACTS_APPROVED, 1618);
    CHECK_EQ_U64(test, OLD_CONTRACTS_REJECTED, 1619);
    CHECK_EQ_U64(test, OLD_CONTRACTS_PLANNED_SET, 1620);
}

static void limits(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_STAFF_ID_BYTES, 16);
    CHECK_EQ_U64(test, OLD_STAFF_NAME_BYTES, 24);
    CHECK_EQ_U64(test, OLD_STAFF_NOTE_BYTES, 52);
    CHECK_EQ_U64(test, OLD_STAFF_STAGE_LINES, 8);
    CHECK_EQ_U64(test, OLD_STAFF_LINES_CAP, 12);
    CHECK_EQ_U64(test, OLD_STAFF_PLANNED_ROWS, 2);
}

static void shift_positions(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_shifts_line_t), 6);
    CHECK_EQ_U64(test, offsetof(old_shifts_line_t, start_offset), 2);
    CHECK_EQ_U64(test, offsetof(old_shifts_line_t, end_offset), 4);
    CHECK_EQ_U64(test, sizeof(old_shifts_position_t), 32);
    CHECK_EQ_U64(test, offsetof(old_shifts_position_t, pay_cents), 4);
    CHECK_EQ_U64(test, offsetof(old_shifts_position_t, name), 8);
    CHECK_EQ_U64(test, sizeof(old_shifts_stage_t), 72);
    CHECK_EQ_U64(test, offsetof(old_shifts_stage_t, first), 16);
    CHECK_EQ_U64(test, offsetof(old_shifts_stage_t, count), 17);
    CHECK_EQ_U64(test, offsetof(old_shifts_stage_t, total), 18);
    CHECK_EQ_U64(test, offsetof(old_shifts_stage_t, line), 20);
    CHECK_EQ_U64(test, offsetof(old_shifts_stage_t, reserved2), 68);
    CHECK_EQ_U64(test, sizeof(old_shifts_commit_t), 32);
    CHECK_EQ_U64(test, offsetof(old_shifts_commit_t, since_utc), 16);
    CHECK_EQ_U64(test, offsetof(old_shifts_commit_t, total), 24);
}

static void shift_rows(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_shifts_row_t), 16);
    CHECK_EQ_U64(test, offsetof(old_shifts_row_t, person), 4);
    CHECK_EQ_U64(test, offsetof(old_shifts_row_t, start_offset), 8);
    CHECK_EQ_U64(test, offsetof(old_shifts_row_t, pay_cents), 12);
    CHECK_EQ_U64(test, sizeof(old_shifts_row_set_t), 32);
    CHECK_EQ_U64(test, offsetof(old_shifts_row_set_t, row), 16);
    CHECK_EQ_U64(test, sizeof(old_shifts_key_t), 20);
    CHECK_EQ_U64(test, offsetof(old_shifts_key_t, position), 16);
    CHECK_EQ_U64(test, sizeof(old_shifts_note_t), 72);
    CHECK_EQ_U64(test, offsetof(old_shifts_note_t, text), 20);
    CHECK_EQ_U64(test, sizeof(old_shifts_frozen_t), 48);
    CHECK_EQ_U64(test, offsetof(old_shifts_frozen_t, start_utc), 32);
    CHECK_EQ_U64(test, offsetof(old_shifts_frozen_t, end_utc), 40);
    CHECK_EQ_U64(test, sizeof(old_shifts_rejected_t), 28);
    CHECK_EQ_U64(test, offsetof(old_shifts_rejected_t, command), 16);
    CHECK_EQ_U64(test, offsetof(old_shifts_rejected_t, person), 24);
}

static void contract_fields(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_contracts_contract_t), 72);
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, kind), 2);
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, person), 4);
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, start_day), 8);
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, end_day), 12);
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, daily_minutes), 16);
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, register_day), 20);
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, medical_day), 24);
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, period_start_day), 28);
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, position), 32);
    CHECK_EQ_U64(test, offsetof(old_contracts_contract_t, reserved), 33);
    CHECK_EQ_U64(test, sizeof(old_contracts_role_t), 8);
}

static void contract_facts(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_contracts_approval_t), 40);
    CHECK_EQ_U64(test, offsetof(old_contracts_approval_t, person), 4);
    CHECK_EQ_U64(test, offsetof(old_contracts_approval_t, decided_utc), 8);
    CHECK_EQ_U64(test, offsetof(old_contracts_approval_t, shifts), 16);
    CHECK_EQ_U64(test, offsetof(old_contracts_approval_t, minutes), 20);
    CHECK_EQ_U64(test, offsetof(old_contracts_approval_t, hash), 24);
    CHECK_EQ_U64(test, offsetof(old_contracts_approval_t, late), 32);
    CHECK_EQ_U64(test, sizeof(old_contracts_row_t), 32);
    CHECK_EQ_U64(test, offsetof(old_contracts_row_t, person), 16);
    CHECK_EQ_U64(test, offsetof(old_contracts_row_t, event_first), 24);
    CHECK_EQ_U64(test, offsetof(old_contracts_row_t, reserved2), 28);
    CHECK_EQ_U64(test, sizeof(old_contracts_planned_t), 72);
    CHECK_EQ_U64(test, offsetof(old_contracts_planned_t, index), 4);
    CHECK_EQ_U64(test, offsetof(old_contracts_planned_t, count), 6);
    CHECK_EQ_U64(test, offsetof(old_contracts_planned_t, rows), 8);
    CHECK_EQ_U64(test, sizeof(old_contracts_rejected_t), 16);
    CHECK_EQ_U64(test, offsetof(old_contracts_rejected_t, command), 4);
    CHECK_EQ_U64(test, offsetof(old_contracts_rejected_t, person), 8);
    CHECK_EQ_U64(test, offsetof(old_contracts_rejected_t, reserved2), 12);
}

static void t_vendored_staff_layouts_equal_old_headers(ctest_t *test) {
    kinds(test);
    limits(test);
    shift_positions(test);
    shift_rows(test);
    contract_fields(test);
    contract_facts(test);
}

CTEST_SUITE("venue_staff_layout", {"vendored_staff_layouts_equal_old_headers", t_vendored_staff_layouts_equal_old_headers})
