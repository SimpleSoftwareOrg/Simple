#include "ctest/ctest.h"
#include "tools/parity/new/tests/newkit.h"

static const char invoices_story[] =
    "case invoices-writes\n"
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
    "call token:caller01 cash.add {\"direction\":\"out\",\"amount\":245.8,\"date\":\"2026-11-12\",\"counterparty\":\"Example "
    "Ice Ltd\",\"note\":\"ice, paid in cash\"}\n"
    "call token:caller02 invoices.correct {\"invoice_id\":1,\"supplier_eik\":\"204123454\",\"due_date\":\"2026-12-24\"}\n"
    "call token:caller01 invoices.get {\"invoice_id\":1}\n"
    "call token:caller02 invoices.link_payment {\"invoice_id\":1,\"cash_entry_id\":1}\n"
    "call token:caller01 invoices.list {\"status\":\"all\"}\n"
    "call token:caller02 invoices.unlink_payment {\"invoice_id\":1}\n"
    "call token:caller01 invoices.list {\"status\":\"all\"}\n"
    "call token:caller02 invoices.mark_not_invoice {\"invoice_id\":2,\"reason\":\"second scan of invoice 1234\"}\n"
    "call token:caller01 invoices.get {\"invoice_id\":2}\n";

static const char corrected[] =
    "5 0 Corrected invoice 1: supplier_eik, due_date.\\n"
    "invoice 1 | 2026-11-10 | Example Ice Ltd | EIK 204123454 | no 1234 | 245.80 EUR | due 2026-12-24 | bank_transfer | IBAN "
    "BG95EXMP12341012345678 | unpaid\\n";

static const char reading_corrected[] =
    "6 0 Invoice 1: read; unpaid, due 2026-12-24.\\n"
    "File: inbox/scan_0001.pdf | Drive file 1Exmpl0Fi1e0000000000000000000001 "
    "(https://drive.google.com/file/d/1Exmpl0Fi1e0000000000000000000001/view) | pdf | 20001 bytes | md5 "
    "0000000000000000000000005a5a5a5b | modified 2026-11-30 02:53 | found 2026-12-10 10:00\\n"
    "supplier_name: Example Ice Ltd\\n"
    "supplier_eik: 204123454 (corrected)\\n"
    "supplier_vat_number: not read\\n"
    "iban: BG95EXMP12341012345678\\n"
    "bic: not read\\n"
    "invoice_number: 1234\\n"
    "issue_date: 2026-11-10\\n"
    "tax_event_date: not read\\n"
    "due_date: 2026-12-24 (corrected)\\n"
    "net: not read\\n"
    "vat: not read\\n"
    "gross: 245.80 EUR\\n"
    "currency: EUR\\n"
    "payment_method: bank_transfer\\n"
    "document_kind: invoice\\n"
    "paid_on_document: no\\n"
    "Read by local models.\\n"
    "Corrected by caller02 2026-12-10 10:00.\\n";

static const char linked[] =
    "7 0 Linked invoice 1 to cash entry 1: paid in cash.\\n"
    "invoice 1 | 2026-11-10 | Example Ice Ltd | EIK 204123454 | no 1234 | 245.80 EUR | due 2026-12-24 | bank_transfer | IBAN "
    "BG95EXMP12341012345678 | paid in cash (cash entry 1)\\n"
    "Cash entry 1: out 245.80 EUR on 2026-11-12 | Example Ice Ltd; it pays invoices 1.\\n";

static const char list_linked[] =
    "8 0 2 files.\\n"
    "invoice 1 | 2026-11-10 | Example Ice Ltd | EIK 204123454 | no 1234 | 245.80 EUR | due 2026-12-24 | bank_transfer | IBAN "
    "BG95EXMP12341012345678 | paid in cash (cash entry 1)\\n"
    "invoice 2 | found 2026-12-10 10:00 | waiting to be read | pdf | 20002 bytes | md5 0000000000000000000000005a5a5a5c | Drive file "
    "1Exmpl0Fi1e0000000000000000000002 | inbox/scan_0002.pdf\\n";

static const char unlinked[] =
    "9 0 Unlinked invoice 1; it was paid in cash (cash entry 1).\\n"
    "invoice 1 | 2026-11-10 | Example Ice Ltd | EIK 204123454 | no 1234 | 245.80 EUR | due 2026-12-24 | bank_transfer | IBAN "
    "BG95EXMP12341012345678 | unpaid\\n";

static const char list_unlinked[] =
    "10 0 2 files.\\n"
    "invoice 1 | 2026-11-10 | Example Ice Ltd | EIK 204123454 | no 1234 | 245.80 EUR | due 2026-12-24 | bank_transfer | IBAN "
    "BG95EXMP12341012345678 | unpaid\\n"
    "invoice 2 | found 2026-12-10 10:00 | waiting to be read | pdf | 20002 bytes | md5 0000000000000000000000005a5a5a5c | Drive file "
    "1Exmpl0Fi1e0000000000000000000002 | inbox/scan_0002.pdf\\n";

static const char marked[] =
    "11 0 Marked invoice 2 as not an invoice.\\n"
    "invoice 2 | found 2026-12-10 10:00 | not an invoice, marked by caller02 2026-12-10 10:00: second scan of invoice 1234 | pdf | "
    "20002 bytes | md5 0000000000000000000000005a5a5a5c | Drive file 1Exmpl0Fi1e0000000000000000000002 | inbox/scan_0002.pdf\\n";

static const char file_marked[] =
    "12 0 Invoice 2: not an invoice, marked by caller02 2026-12-10 10:00: second scan of invoice 1234.\\n"
    "File: inbox/scan_0002.pdf | Drive file 1Exmpl0Fi1e0000000000000000000002 "
    "(https://drive.google.com/file/d/1Exmpl0Fi1e0000000000000000000002/view) | pdf | 20002 bytes | md5 "
    "0000000000000000000000005a5a5a5c | modified 2026-11-30 02:53 | found 2026-12-10 10:00\\n"
    "Note: second scan of invoice 1234\\n";

static void t_every_invoices_write_is_read_back(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(invoices_story), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_line(5), corrected);
    CHECK_EQ_STR(test, newkit_line(6), reading_corrected);
    CHECK_EQ_STR(test, newkit_line(7), linked);
    CHECK_EQ_STR(test, newkit_line(8), list_linked);
    CHECK_EQ_STR(test, newkit_line(9), unlinked);
    CHECK_EQ_STR(test, newkit_line(10), list_unlinked);
    CHECK_EQ_STR(test, newkit_line(11), marked);
    CHECK_EQ_STR(test, newkit_line(12), file_marked);
}

CTEST_SUITE("new_invoices_writes",
            {"every_invoices_write_is_read_back", t_every_invoices_write_is_read_back})
