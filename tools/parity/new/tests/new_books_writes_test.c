#include "ctest/ctest.h"
#include "tools/parity/new/tests/newkit.h"

static const char books_story[] =
    "case books-writes\n"
    "at 1796889600\n"
    "call token:caller01 books.set_account {\"label\":\"bank-one\",\"kind\":\"bank\",\"currency\":\"EUR\","
    "\"opened_date\":\"2026-11-01\",\"iban\":\"BG51EXMP96611020345678\"}\n"
    "call token:caller01 books.set_account {\"label\":\"wallet-one\",\"kind\":\"acquirer_wallet\",\"currency\":\"EUR\","
    "\"opened_date\":\"2026-11-01\"}\n"
    "call token:caller01 books.submit_statement {\"account\":\"bank-one\",\"from_date\":\"2026-11-01\","
    "\"to_date\":\"2026-11-30\",\"opening\":100,\"closing\":560,\"line_count\":3}\n"
    "call token:caller01 books.submit_lines {\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-04\",\"amount\":500,"
    "\"bank_ref\":\"A1\",\"seq\":1,\"kind\":\"own_transfer\"},{\"booked_date\":\"2026-11-10\",\"amount\":-2.5,\"bank_ref\":\"A2\","
    "\"seq\":2,\"kind\":\"fee\",\"name\":\"Example Bank\",\"reference\":\"Monthly fee\"},{\"booked_date\":\"2026-11-12\","
    "\"amount\":-37.5,\"bank_ref\":\"A3\",\"seq\":3,\"kind\":\"transfer_out\",\"name\":\"Example Ice Ltd\",\"reference\":\"Ice\"}]}\n"
    "call token:caller01 books.submit_statement {\"account\":\"wallet-one\",\"from_date\":\"2026-11-01\","
    "\"to_date\":\"2026-11-30\",\"opening\":500,\"closing\":0,\"line_count\":1}\n"
    "call token:caller01 books.submit_lines {\"statement_id\":2,\"lines\":[{\"booked_date\":\"2026-11-05\",\"amount\":-500,"
    "\"bank_ref\":\"B1\",\"seq\":1,\"kind\":\"own_transfer\"}]}\n"
    "call token:service_other books.match {\"line_ids\":[1,4]}\n"
    "call token:caller01 books.lines {\"month\":\"2026-11\",\"status\":\"all\"}\n"
    "call token:caller01 books.match {\"line_ids\":[1,4]}\n"
    "call token:caller01 books.lines {\"month\":\"2026-11\",\"status\":\"all\"}\n"
    "call token:caller01 books.unmatch {\"match_id\":1,\"why\":\"paired by mistake\"}\n"
    "call token:caller01 books.lines {\"month\":\"2026-11\",\"status\":\"all\"}\n"
    "call token:caller01 books.apply_suggestions {\"month\":\"2026-11\"}\n"
    "call token:caller01 books.lines {\"month\":\"2026-11\",\"status\":\"all\"}\n"
    "call token:caller01 books.void {\"line_id\":3,\"void_reason\":\"wrong_import\"}\n"
    "call token:caller01 books.lines {\"month\":\"2026-11\",\"status\":\"all\"}\n";

static const char match_refused[] =
    "7 1 Refused: this service token is not allowed here.";

static const char lines_untouched[] =
    "8 0 Bank lines 2026-11: 4 lines, in 500.00 EUR, out -540.00 EUR; unmatched 4, 1040.00 EUR.\\n"
    "Line 1 | 2026-11-04 | bank-one | 500.00 EUR | own_transfer | unmatched\\n"
    "Line 4 | 2026-11-05 | wallet-one | -500.00 EUR | own_transfer | unmatched\\n"
    "Line 2 | 2026-11-10 | bank-one | -2.50 EUR | fee | Example Bank | Monthly fee | unmatched\\n"
    "Line 3 | 2026-11-12 | bank-one | -37.50 EUR | transfer_out | Example Ice Ltd | Ice | unmatched\\n";

static const char matched[] =
    "9 0 Matched 2 items as match 1: money 0.00 EUR, explained by each other.\\n"
    "Line 1 | 2026-11-04 | bank-one | 500.00 EUR | own_transfer | matched (match 1)\\n"
    "Line 4 | 2026-11-05 | wallet-one | -500.00 EUR | own_transfer | matched (match 1)\\n";

static const char lines_matched[] =
    "10 0 Bank lines 2026-11: 4 lines, in 500.00 EUR, out -540.00 EUR; unmatched 2, 40.00 EUR.\\n"
    "Line 1 | 2026-11-04 | bank-one | 500.00 EUR | own_transfer | matched (match 1)\\n"
    "Line 4 | 2026-11-05 | wallet-one | -500.00 EUR | own_transfer | matched (match 1)\\n"
    "Line 2 | 2026-11-10 | bank-one | -2.50 EUR | fee | Example Bank | Monthly fee | unmatched\\n"
    "Line 3 | 2026-11-12 | bank-one | -37.50 EUR | transfer_out | Example Ice Ltd | Ice | unmatched\\n";

static const char unmatched[] =
    "11 0 Dissolved match 1.\\n"
    "Line 1 | 2026-11-04 | bank-one | 500.00 EUR | own_transfer | unmatched\\n"
    "Line 4 | 2026-11-05 | wallet-one | -500.00 EUR | own_transfer | unmatched\\n";

static const char lines_unmatched[] =
    "12 0 Bank lines 2026-11: 4 lines, in 500.00 EUR, out -540.00 EUR; unmatched 4, 1040.00 EUR.\\n"
    "Line 1 | 2026-11-04 | bank-one | 500.00 EUR | own_transfer | unmatched\\n"
    "Line 4 | 2026-11-05 | wallet-one | -500.00 EUR | own_transfer | unmatched\\n"
    "Line 2 | 2026-11-10 | bank-one | -2.50 EUR | fee | Example Bank | Monthly fee | unmatched\\n"
    "Line 3 | 2026-11-12 | bank-one | -37.50 EUR | transfer_out | Example Ice Ltd | Ice | unmatched\\n";

static const char applied[] =
    "13 0 Applied certain suggestions for 2026-11: 2 matches made, 0 not made.\\n"
    "Match 2: line 1 500.00 EUR, line 4 -500.00 EUR (R1 own transfer)\\n"
    "Match 3: line 2 -2.50 EUR, reason fee (R3 fee row)\\n"
    "Still unmatched in 2026-11: 1 bank line, 37.50 EUR; 0 cash entries, 0.00 EUR.\\n";

static const char lines_applied[] =
    "14 0 Bank lines 2026-11: 4 lines, in 500.00 EUR, out -540.00 EUR; unmatched 1, 37.50 EUR.\\n"
    "Line 1 | 2026-11-04 | bank-one | 500.00 EUR | own_transfer | matched (match 2)\\n"
    "Line 4 | 2026-11-05 | wallet-one | -500.00 EUR | own_transfer | matched (match 2)\\n"
    "Line 2 | 2026-11-10 | bank-one | -2.50 EUR | fee | Example Bank | Monthly fee | matched (match 3)\\n"
    "Line 3 | 2026-11-12 | bank-one | -37.50 EUR | transfer_out | Example Ice Ltd | Ice | unmatched\\n";

static const char voided[] =
    "15 0 Voided line 3 (wrong_import).\\n"
    "Line 3 | 2026-11-12 | bank-one | -37.50 EUR | transfer_out | Example Ice Ltd | Ice | voided (wrong_import)\\n";

static const char lines_voided[] =
    "16 0 Bank lines 2026-11: 3 lines, in 500.00 EUR, out -502.50 EUR; unmatched 0, 0.00 EUR.\\n"
    "Line 1 | 2026-11-04 | bank-one | 500.00 EUR | own_transfer | matched (match 2)\\n"
    "Line 4 | 2026-11-05 | wallet-one | -500.00 EUR | own_transfer | matched (match 2)\\n"
    "Line 2 | 2026-11-10 | bank-one | -2.50 EUR | fee | Example Bank | Monthly fee | matched (match 3)\\n"
    "Line 3 | 2026-11-12 | bank-one | -37.50 EUR | transfer_out | Example Ice Ltd | Ice | voided (wrong_import)\\n";

static void t_a_service_without_the_right_changes_no_line(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(books_story), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_line(7), match_refused);
    CHECK_EQ_STR(test, newkit_line(8), lines_untouched);
}

static void t_every_books_match_write_is_read_back(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(books_story), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_line(9), matched);
    CHECK_EQ_STR(test, newkit_line(10), lines_matched);
    CHECK_EQ_STR(test, newkit_line(11), unmatched);
    CHECK_EQ_STR(test, newkit_line(12), lines_unmatched);
    CHECK_EQ_STR(test, newkit_line(13), applied);
    CHECK_EQ_STR(test, newkit_line(14), lines_applied);
    CHECK_EQ_STR(test, newkit_line(15), voided);
    CHECK_EQ_STR(test, newkit_line(16), lines_voided);
}

CTEST_SUITE("new_books_writes",
            {"a_service_without_the_right_changes_no_line", t_a_service_without_the_right_changes_no_line},
            {"every_books_match_write_is_read_back", t_every_books_match_write_is_read_back})
