#include "ctest/ctest.h"
#include "tools/parity/new/tests/newkit.h"

static const char void_story[] =
    "case cash-writes\n"
    "at 1796119200\n"
    "call token:caller01 cash.add {\"direction\":\"in\",\"amount\":500,\"date\":\"2026-11-20\",\"kind\":\"opening\","
    "\"counterparty\":\"Float\",\"note\":\"opening float\"}\n"
    "call token:caller01 cash.add {\"direction\":\"out\",\"amount\":45,\"date\":\"2026-11-21\",\"counterparty\":\"Ice Works\",\"note\":\"ice\"}\n"
    "call token:caller02 cash.void {\"entry_id\":2,\"reason\":\"paid by card\"}\n"
    "call token:caller01 cash.list {\"from_date\":\"2026-11-20\",\"to_date\":\"2026-11-23\"}\n";

static const char till_story[] =
    "case till-writes\n"
    "at 1796119200\n"
    "answer icash login 200 login\n"
    "answer icash get-sale-item-groups 200 empty\n"
    "answer icash get-sale-items 200 empty\n"
    "answer icash operations-list.normal 200 night\n"
    "answer icash get-operation 200 receipt\n"
    "answer icash operations-list.deleted 200 empty\n"
    "answer icash operations-list.pos_open 200 empty\n"
    "answer icash get-sale-item-groups 200 empty\n"
    "answer icash get-sale-items 200 empty\n"
    "answer icash operations-list.normal 200 empty\n"
    "answer icash operations-list.deleted 200 empty\n"
    "answer icash operations-list.pos_open 200 empty\n"
    "crash\n"
    "ticks 60\n"
    "call token:caller01 sync.run {}\n"
    "ticks 60\n"
    "call token:caller01 cash.book_till {\"date\":\"2026-11-28\"}\n"
    "call token:caller01 cash.list {\"from_date\":\"2026-11-28\",\"to_date\":\"2026-11-28\"}\n";

static const char registers[] =
    "ICASH_DOOR_REGISTERS=1\nICASH_BAR_REGISTERS=2,3\n"
    "ICASH_CASH_PAY_TYPES=1\nICASH_CARD_PAY_TYPES=2\nICASH_TIP_ITEMS=TIP\n";

static const char login_body[] =
    "{\"status\":1,\"data\":{\"session_id\":\"ParitySession01\"}}";

static const char empty_body[] =
    "{\"status\":1,\"data\":{\"TotalRecords\":0,\"Data\":[]}}";

static const char night_body[] =
    "{\"status\":1,\"data\":{\"TotalRecords\":1,\"Data\":[{\"OperationID\":7001,\"OperationStatus\":\"NORMAL\","
    "\"OperationType\":\"Sell\",\"OperationCompleteDate\":\"2026-11-28 23:30:00\","
    "\"OperationCreateDate\":\"2026-11-28 23:25:00\",\"OperationCashRegisterID\":2,\"OperationPayedSum\":\"14.00\"}]}}";

static const char receipt_body[] =
    "{\"status\":1,\"data\":{\"OperationID\":7001,\"OperationStatus\":\"NORMAL\",\"OperationType\":\"Sell\","
    "\"OperationCompleteDate\":\"2026-11-28 23:30:00\",\"OperationCreateDate\":\"2026-11-28 23:25:00\","
    "\"OperationCashRegisterID\":2,\"OperationPosCompleteDate\":\"2026-11-28 23:30:00\","
    "\"OperationPayments\":[{\"PaymentPayTypeID\":1,\"PaymentSum\":\"14.00000\"}],"
    "\"OperationSaleItems\":[{\"OperationSaleItemStatus\":\"NORMAL\",\"SaleItemInventoryID\":\"INV-1001\","
    "\"OperationSaleItemPMUQuantity\":\"2.00000\",\"OperationSaleItemPrice\":\"4.50000\"},"
    "{\"OperationSaleItemStatus\":\"NORMAL\",\"SaleItemInventoryID\":\"INV-1002\",\"OperationSaleItemPMUQuantity\":\"1.00000\","
    "\"OperationSaleItemPrice\":\"5.00000\"}]}}";

static const char entry_voided[] =
    "3 0 Voided entry 2.\\n"
    "2026-11-21 entry 2: VOIDED, was out 45.00 | expense/operations | Ice Works | balance 500.00 | by caller01 2026-12-01 12:00 | "
    "voided by caller02 2026-12-01 12:00: paid by card | note: ice\\n"
    "Book balance now: 500.00 EUR.\\n"
    "To enter it again with the right values, call add_cash_entry with replaces_entry_id 2.\\n";

static const char ledger_voided[] =
    "4 0 2 lines in the cash ledger from 2026-11-20 to 2026-11-23. Amounts in EUR. Book balance before 2026-11-20: 0.00.\\n"
    "2026-11-20 entry 1: in 500.00 | opening/operations | Float | balance 500.00 | by caller01 2026-12-01 12:00 | note: opening float\\n"
    "2026-11-21 entry 2: VOIDED, was out 45.00 | expense/operations | Ice Works | balance 500.00 | by caller01 2026-12-01 12:00 | "
    "voided by caller02 2026-12-01 12:00: paid by card | note: ice\\n"
    "Book balance after 2026-11-23: 500.00.\\n";

static const char till_booked[] =
    "17 0 Booked entry 1: in 14.00 from the POS cash of night 2026-11-28 (Sat).\\n"
    "2026-11-28 entry 1: in 14.00 | income/operations | till both registers (POS) | POS cash | balance 14.00 | by caller01 2026-12-01 "
    "12:02 | note: Cash of 1 POS receipt of night 2026-11-28, refunds subtracted, tips recorded at the POS included.\\n"
    "Book balance now: 14.00 EUR.\\n";

static const char ledger_booked[] =
    "18 0 1 line in the cash ledger from 2026-11-28 to 2026-11-28. Amounts in EUR. Book balance before 2026-11-28: 0.00.\\n"
    "2026-11-28 entry 1: in 14.00 | income/operations | till both registers (POS) | POS cash | balance 14.00 | by caller01 2026-12-01 "
    "12:02 | note: Cash of 1 POS receipt of night 2026-11-28, refunds subtracted, tips recorded at the POS included.\\n"
    "Book balance after 2026-11-28: 14.00.\\n";

typedef struct pos_body {
    const char *name;
    const char *text;
} pos_body;

static const pos_body pos_bodies[] = {
    {"login", login_body},
    {"empty", empty_body},
    {"night", night_body},
    {"receipt", receipt_body},
};

static bool read_pos(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    for (size_t index = 0; index < sizeof pos_bodies / sizeof pos_bodies[0]; index++) {
        if (!core_str_eq(path, core_str_from_cstr(pos_bodies[index].name))) continue;
        core_buf_put_str(into, core_str_from_cstr(pos_bodies[index].text));
        return true;
    }
    return false;
}

static void t_a_voided_cash_entry_is_read_back(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(void_story), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_line(3), entry_voided);
    CHECK_EQ_STR(test, newkit_line(4), ledger_voided);
}

static void t_till_cash_of_a_pulled_receipt_is_booked_and_read_back(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run_icash(till_story, registers, read_pos), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_line(17), till_booked);
    CHECK_EQ_STR(test, newkit_line(18), ledger_booked);
    CHECK_EQ_U64(test, newkit_runner()->outside_queue.count, 0);
    CHECK_EQ_U64(test, newkit_runner()->counts.scripted, 12);
}

CTEST_SUITE("new_cash_writes",
            {"a_voided_cash_entry_is_read_back", t_a_voided_cash_entry_is_read_back},
            {"till_cash_of_a_pulled_receipt_is_booked_and_read_back", t_till_cash_of_a_pulled_receipt_is_booked_and_read_back})
