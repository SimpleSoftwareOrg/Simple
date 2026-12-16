#include "ctest/ctest.h"
#include "tools/parity/new/tests/newkit.h"

static const char books_story[] =
    "case books-reads\n"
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
    "call token:caller01 books.accounts {\"month\":\"2026-11\"}\n"
    "call token:caller01 books.lines {\"month\":\"2026-11\"}\n"
    "call token:caller01 books.suggest {\"month\":\"2026-11\"}\n";

static const char books_accounts[] =
    "7 0 Accounts: 2.\\n"
    "Account 1 bank-one | bank | EUR | IBAN BG51EXMP96611020345678 | opened 2026-11-01 | last balance 560.00 EUR on 2026-11-30\\n"
    "  2026-11: statement 1 has no file\\n"
    "Account 2 wallet-one | acquirer wallet | EUR | opened 2026-11-01 | last balance 0.00 EUR on 2026-11-30\\n"
    "  2026-11: statement 2 has no file\\n";

static const char books_lines[] =
    "8 0 Bank lines 2026-11: 4 lines, in 500.00 EUR, out -540.00 EUR; unmatched 4, 1040.00 EUR.\\n"
    "Line 1 | 2026-11-04 | bank-one | 500.00 EUR | own_transfer | unmatched\\n"
    "Line 4 | 2026-11-05 | wallet-one | -500.00 EUR | own_transfer | unmatched\\n"
    "Line 2 | 2026-11-10 | bank-one | -2.50 EUR | fee | Example Bank | Monthly fee | unmatched\\n"
    "Line 3 | 2026-11-12 | bank-one | -37.50 EUR | transfer_out | Example Ice Ltd | Ice | unmatched\\n";

static const char books_suggest[] =
    "9 0 Suggestions 2026-11: 4 items, 3 certain.\\n"
    "Line 1 | 2026-11-04 | bank-one | 500.00 EUR | own_transfer | unmatched\\n"
    "  -> certain: line 4 of wallet-one (R1 own transfer) | match {\"line_ids\":[1,4]}\\n"
    "Line 4 | 2026-11-05 | wallet-one | -500.00 EUR | own_transfer | unmatched\\n"
    "  -> certain: line 1 of bank-one (R1 own transfer) | match {\"line_ids\":[1,4]}\\n"
    "Line 2 | 2026-11-10 | bank-one | -2.50 EUR | fee | Example Bank | Monthly fee | unmatched\\n"
    "  -> certain: reason fee (R3 fee row) | match {\"line_ids\":[2],\"reason\":\"fee\"}\\n"
    "Line 3 | 2026-11-12 | bank-one | -37.50 EUR | transfer_out | Example Ice Ltd | Ice | unmatched\\n"
    "  -> no suggestion\\n";

static const char cash_story[] =
    "case cash-reads\n"
    "at 1796119200\n"
    "call token:caller01 cash.add {\"direction\":\"in\",\"amount\":500,\"date\":\"2026-11-20\",\"kind\":\"opening\","
    "\"counterparty\":\"Float\",\"note\":\"opening float\"}\n"
    "call token:caller01 cash.add {\"direction\":\"out\",\"amount\":45,\"date\":\"2026-11-21\",\"counterparty\":\"Ice Works\",\"note\":\"ice\"}\n"
    "call token:caller01 cash.count {\"date\":\"2026-11-22\",\"total\":450}\n"
    "call token:caller01 cash.add {\"direction\":\"in\",\"amount\":100,\"date\":\"2026-11-23\",\"till\":\"door\","
    "\"counterparty\":\"Door till\",\"note\":\"door\"}\n"
    "call token:caller01 cash.list {\"from_date\":\"2026-11-20\",\"to_date\":\"2026-11-23\"}\n"
    "call token:caller01 cash.balance {}\n"
    "call token:caller01 cash.summary {\"from_date\":\"2026-11-20\",\"to_date\":\"2026-11-23\"}\n"
    "call token:caller01 cash.counts {\"from_date\":\"2026-11-20\",\"to_date\":\"2026-11-23\"}\n";

static const char cash_list[] =
    "5 0 5 lines in the cash ledger from 2026-11-20 to 2026-11-23. Amounts in EUR. Book balance before 2026-11-20: 0.00.\\n"
    "2026-11-20 entry 1: in 500.00 | opening/operations | Float | balance 500.00 | by caller01 2026-12-01 12:00 | note: opening float\\n"
    "2026-11-21 entry 2: out 45.00 | expense/operations | Ice Works | balance 455.00 | by caller01 2026-12-01 12:00 | note: ice\\n"
    "2026-11-22 count 1: counted 450.00 | book 455.00 | difference -5.00 (within 10.00: till change) | by caller01 2026-12-01 12:00 | "
    "difference booked as entry 3\\n"
    "2026-11-22 entry 3: out 5.00 | correction/count_reconciliation | (none) | balance 450.00 | by caller01 2026-12-01 12:00 | "
    "correction of count 1\\n"
    "2026-11-23 entry 4: in 100.00 | income/operations | till door | Door till | balance 550.00 | by caller01 2026-12-01 12:00 | note: door\\n"
    "Book balance after 2026-11-23: 550.00.\\n";

static const char cash_balance[] =
    "6 0 Book balance now: 550.00 EUR; the last line is on night 2026-11-23.\\n"
    "Last count: count 1 of 2026-11-22, counted 450.00 EUR by caller01 2026-12-01 12:00; the book said 455.00 before it; difference "
    "-5.00 EUR (within 10.00: till change). Booked as correction entry 3.\\n"
    "Since then: in 100.00 EUR in 1 entry, out 0.00 EUR in 0 entries.\\n";

static const char cash_summary[] =
    "7 0 Cash ledger from 2026-11-20 to 2026-11-23 (4 nights). Amounts in EUR.\\n"
    "Book balance before 2026-11-20: 0.00; after 2026-11-23: 550.00; change +550.00.\\n"
    "In 600.00 in 2 entries; out 50.00 in 2 entries.\\n"
    "in income/operations 100.00 (1 entry)\\n"
    "in opening/operations 500.00 (1 entry)\\n"
    "out expense/operations 45.00 (1 entry)\\n"
    "out correction/count_reconciliation 5.00 (1 entry)\\n"
    "Till cash booked: 100.00 in 1 entry.\\n"
    "Counts: 1: exact 0, till change 1, recheck 0, real gap 0; differences sum -5.00; 1 booked as a correction.\\n"
    "Till cash against the POS receipts (cash paid on the night's receipts, refunds subtracted, tips recorded at the POS included):\\n"
    "2026-11-23 Mon | POS cash 0.00 | booked 100.00 | difference +100.00\\n"
    "POS cash 0.00 on 1 night; till cash booked on that night 100.00; difference +100.00; 0 nights not booked.\\n";

static const char cash_counts[] =
    "8 0 1 count from 2026-11-20 to 2026-11-23. Amounts in EUR.\\n"
    "2026-11-22 count 1: counted 450.00 | book 455.00 | difference -5.00 (within 10.00: till change) | by caller01 2026-12-01 12:00 | "
    "difference booked as entry 3 | since the start: in 500.00, out 45.00 in 2 entries\\n";

static const char invoices_story[] =
    "case invoices-reads\n"
    "at 1796889600\n"
    "call token:caller01 invoices.submit_file {\"drive_file_id\":\"1Exmpl0Fi1e0000000000000000000001\","
    "\"path\":\"inbox/scan_0001.pdf\",\"md5\":\"0000000000000000000000005a5a5a5b\",\"size_bytes\":20001,"
    "\"mime_type\":\"application/pdf\",\"modified_utc_s\":1796000001}\n"
    "call token:caller01 invoices.submit_file {\"drive_file_id\":\"1Exmpl0Fi1e0000000000000000000002\","
    "\"path\":\"inbox/scan_0002.pdf\",\"md5\":\"0000000000000000000000005a5a5a5c\",\"size_bytes\":20002,"
    "\"mime_type\":\"application/pdf\",\"modified_utc_s\":1796000002}\n"
    "call token:caller01 invoices.submit_reading {\"invoice_id\":1,\"outcome\":\"read\",\"supplier_name\":\"Example Ice "
    "Ltd\",\"invoice_number\":\"1234\",\"issue_date\":\"2026-11-10\",\"due_date\":\"2026-12-20\",\"gross\":245.8,\"currency\":\"EUR\","
    "\"payment_method\":\"bank_transfer\",\"document_kind\":\"invoice\",\"paid_on_document\":false,\"iban\":\"BG95EXMP12341012345678\"}\n"
    "call token:caller01 invoices.list_files {}\n"
    "call token:caller01 invoices.list {}\n"
    "call token:caller01 invoices.get {\"invoice_id\":1}\n";

static const char invoices_list_files[] =
    "4 0 1 file waiting to be read.\\n"
    "invoice 2 | found 2026-12-10 10:00 | waiting to be read | pdf | 20002 bytes | md5 0000000000000000000000005a5a5a5c | Drive file "
    "1Exmpl0Fi1e0000000000000000000002 | inbox/scan_0002.pdf\\n";

static const char invoices_list[] =
    "5 0 1 unpaid invoice.\\n"
    "invoice 1 | 2026-11-10 | Example Ice Ltd | EIK none | no 1234 | 245.80 EUR | due 2026-12-20 | bank_transfer | IBAN "
    "BG95EXMP12341012345678 | unpaid | check: supplier_eik\\n"
    "To pay, by supplier and IBAN (1 group):\\n"
    "Example Ice Ltd | EIK none | IBAN BG95EXMP12341012345678 | 1 invoice | 245.80 EUR\\n"
    "Total unpaid: 245.80 EUR in 1 invoice.\\n";

static const char invoices_get[] =
    "6 0 Invoice 1: read; unpaid, due 2026-12-20.\\n"
    "File: inbox/scan_0001.pdf | Drive file 1Exmpl0Fi1e0000000000000000000001 "
    "(https://drive.google.com/file/d/1Exmpl0Fi1e0000000000000000000001/view) | pdf | 20001 bytes | md5 "
    "0000000000000000000000005a5a5a5b | modified 2026-11-30 02:53 | found 2026-12-10 10:00\\n"
    "supplier_name: Example Ice Ltd\\n"
    "supplier_eik: not read\\n"
    "supplier_vat_number: not read\\n"
    "iban: BG95EXMP12341012345678\\n"
    "bic: not read\\n"
    "invoice_number: 1234\\n"
    "issue_date: 2026-11-10\\n"
    "tax_event_date: not read\\n"
    "due_date: 2026-12-20\\n"
    "net: not read\\n"
    "vat: not read\\n"
    "gross: 245.80 EUR\\n"
    "currency: EUR\\n"
    "payment_method: bank_transfer\\n"
    "document_kind: invoice\\n"
    "paid_on_document: no\\n"
    "Read by local models.\\n"
    "Check: supplier_eik not read.\\n";

static void t_every_books_read_answers_in_full(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(books_story), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_line(7), books_accounts);
    CHECK_EQ_STR(test, newkit_line(8), books_lines);
    CHECK_EQ_STR(test, newkit_line(9), books_suggest);
}

static void t_every_cash_read_answers_in_full(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(cash_story), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_line(5), cash_list);
    CHECK_EQ_STR(test, newkit_line(6), cash_balance);
    CHECK_EQ_STR(test, newkit_line(7), cash_summary);
    CHECK_EQ_STR(test, newkit_line(8), cash_counts);
}

static void t_every_invoices_read_answers_in_full(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(invoices_story), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_line(4), invoices_list_files);
    CHECK_EQ_STR(test, newkit_line(5), invoices_list);
    CHECK_EQ_STR(test, newkit_line(6), invoices_get);
}

CTEST_SUITE("new_reads",
            {"every_books_read_answers_in_full", t_every_books_read_answers_in_full},
            {"every_cash_read_answers_in_full", t_every_cash_read_answers_in_full},
            {"every_invoices_read_answers_in_full", t_every_invoices_read_answers_in_full})
