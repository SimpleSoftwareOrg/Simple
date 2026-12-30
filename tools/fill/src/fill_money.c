#include "systems/money/bank/payreq/payreq.h"
#include "systems/money/bank/wallet/wallet.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/fiscal/fiscal.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/money/costs_rules/costs_rules.h"
#include "systems/money/money/forecast/forecast.h"
#include "systems/money/pos/items/items.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "tools/fill/fill_tables.h"

static const fill_table tables[] = {
    {"money", "money.costs", "line", sizeof(costs_book), offsetof(costs_book, line),
     sizeof(((const costs_book *)0)->line[0]), sizeof(((const costs_book *)0)->line), FILL_PLACES, NULL},
    {"money", "money.costs", "position", sizeof(costs_book), offsetof(costs_book, position),
     sizeof(((const costs_book *)0)->position[0]), sizeof(((const costs_book *)0)->position), FILL_PLACES, NULL},
    {"money", "money.costs", "rate", sizeof(costs_book), offsetof(costs_book, rate),
     sizeof(((const costs_book *)0)->rate[0]), sizeof(((const costs_book *)0)->rate), FILL_PLACES, NULL},
    {"money", "money.costs", "usual", sizeof(costs_book), offsetof(costs_book, usual),
     sizeof(((const costs_book *)0)->usual[0]), sizeof(((const costs_book *)0)->usual), FILL_PLACES, NULL},
    {"money", "money.costs", "entry", sizeof(costs_book), offsetof(costs_book, entry),
     sizeof(((const costs_book *)0)->entry[0]), sizeof(((const costs_book *)0)->entry), FILL_PLACES, NULL},
    {"money", "money.costs", "bill", sizeof(costs_book), offsetof(costs_book, bill),
     sizeof(((const costs_book *)0)->bill[0]), sizeof(((const costs_book *)0)->bill), FILL_PLACES, NULL},
    {"money", "money.costs", "income", sizeof(costs_book), offsetof(costs_book, income),
     sizeof(((const costs_book *)0)->income[0]), sizeof(((const costs_book *)0)->income), FILL_PLACES, NULL},
    {"money", "money.costs", "salaried", sizeof(costs_book), offsetof(costs_book, salaried),
     sizeof(((const costs_book *)0)->salaried[0]), sizeof(((const costs_book *)0)->salaried), FILL_PLACES, NULL},
    {"money", "money.forecast", "record", sizeof(forecast_nights), offsetof(forecast_nights, record),
     sizeof(((const forecast_nights *)0)->record[0]), sizeof(((const forecast_nights *)0)->record), FILL_PLACES, NULL},
    {"money", "pos.menu", "items", sizeof(items_menu), offsetof(items_menu, items),
     sizeof(((const items_menu *)0)->items[0]), sizeof(((const items_menu *)0)->items), FILL_PLACES, NULL},
    {"money", "pos.menu", "groups", sizeof(items_menu), offsetof(items_menu, groups),
     sizeof(((const items_menu *)0)->groups[0]), sizeof(((const items_menu *)0)->groups), FILL_PLACES, NULL},
    {"money", "pos.menu", "categories.entries", sizeof(items_menu), offsetof(items_menu, categories.entries),
     sizeof(((const items_menu *)0)->categories.entries[0]), sizeof(((const items_menu *)0)->categories.entries), FILL_PLACES, NULL},
    {"money", "money.sales_shared", "nights", sizeof(money_sales_shared_sales), offsetof(money_sales_shared_sales, nights),
     sizeof(((const money_sales_shared_sales *)0)->nights[0]), sizeof(((const money_sales_shared_sales *)0)->nights), FILL_PLACES, NULL},
    {"money", "money.bank", "night", sizeof(money_bank_bank), offsetof(money_bank_bank, night),
     sizeof(((const money_bank_bank *)0)->night[0]), sizeof(((const money_bank_bank *)0)->night), FILL_PLACES, NULL},
    {"money", "money.bank", "request", sizeof(money_bank_bank), offsetof(money_bank_bank, request),
     sizeof(((const money_bank_bank *)0)->request[0]), sizeof(((const money_bank_bank *)0)->request), FILL_PLACES, NULL},
    {"money", "bank.wallet", "wallets", sizeof(wallet_book), offsetof(wallet_book, wallets),
     sizeof(((const wallet_book *)0)->wallets[0]), sizeof(((const wallet_book *)0)->wallets), FILL_PLACES, NULL},
    {"money", "bank.wallet", "payees", sizeof(wallet_book), offsetof(wallet_book, payees),
     sizeof(((const wallet_book *)0)->payees[0]), sizeof(((const wallet_book *)0)->payees), FILL_PLACES, NULL},
    {"money", "money.invoices", "records", sizeof(money_invoices_slice), offsetof(money_invoices_slice, records),
     sizeof(((const money_invoices_slice *)0)->records[0]), sizeof(((const money_invoices_slice *)0)->records), FILL_PLACES, NULL},
    {"money", "money.invoices", "ibans", sizeof(money_invoices_slice), offsetof(money_invoices_slice, ibans),
     sizeof(((const money_invoices_slice *)0)->ibans[0]), sizeof(((const money_invoices_slice *)0)->ibans), FILL_PLACES, NULL},
    {"money", "money.invoices", "text_used", sizeof(money_invoices_slice), offsetof(money_invoices_slice, text_used),
     sizeof(((const money_invoices_slice *)0)->text_used), sizeof(((const money_invoices_slice *)0)->pool), FILL_NUMBER, NULL},
    {"money", "money.ledger_shared", "entries", sizeof(money_ledger_shared_ledger), offsetof(money_ledger_shared_ledger, entries),
     sizeof(((const money_ledger_shared_ledger *)0)->entries[0]), sizeof(((const money_ledger_shared_ledger *)0)->entries), FILL_PLACES, NULL},
    {"money", "money.ledger_shared", "counts", sizeof(money_ledger_shared_ledger), offsetof(money_ledger_shared_ledger, counts),
     sizeof(((const money_ledger_shared_ledger *)0)->counts[0]), sizeof(((const money_ledger_shared_ledger *)0)->counts), FILL_PLACES, NULL},
    {"money", "money.ledger_shared", "voids", sizeof(money_ledger_shared_ledger), offsetof(money_ledger_shared_ledger, voids),
     sizeof(((const money_ledger_shared_ledger *)0)->voids[0]), sizeof(((const money_ledger_shared_ledger *)0)->voids), FILL_PLACES, NULL},
    {"money", "money.ledger_shared", "pool_used", sizeof(money_ledger_shared_ledger), offsetof(money_ledger_shared_ledger, pool_used),
     sizeof(((const money_ledger_shared_ledger *)0)->pool_used), sizeof(((const money_ledger_shared_ledger *)0)->pool), FILL_NUMBER, NULL},
    {"money", "books.book", "accounts", sizeof(bankbook_book), offsetof(bankbook_book, accounts),
     sizeof(((const bankbook_book *)0)->accounts[0]), sizeof(((const bankbook_book *)0)->accounts), FILL_PLACES, NULL},
    {"money", "books.book", "statements", sizeof(bankbook_book), offsetof(bankbook_book, statements),
     sizeof(((const bankbook_book *)0)->statements[0]), sizeof(((const bankbook_book *)0)->statements), FILL_PLACES, NULL},
    {"money", "books.book", "lines", sizeof(bankbook_book), offsetof(bankbook_book, lines),
     sizeof(((const bankbook_book *)0)->lines[0]), sizeof(((const bankbook_book *)0)->lines), FILL_PLACES, NULL},
    {"money", "books.book", "pool_used", sizeof(bankbook_book), offsetof(bankbook_book, pool_used),
     sizeof(((const bankbook_book *)0)->pool_used), sizeof(((const bankbook_book *)0)->pool), FILL_NUMBER, NULL},
    {"money", "books.matches", "matches", sizeof(recon_matches), offsetof(recon_matches, matches),
     sizeof(((const recon_matches *)0)->matches[0]), sizeof(((const recon_matches *)0)->matches), FILL_PLACES, NULL},
    {"money", "books.fiscal", "reports", sizeof(fiscal_book), offsetof(fiscal_book, reports),
     sizeof(((const fiscal_book *)0)->reports[0]), sizeof(((const fiscal_book *)0)->reports), FILL_PLACES, NULL},
    {"money", "books.months", "months", sizeof(monthend_months), offsetof(monthend_months, months),
     sizeof(((const monthend_months *)0)->months[0]), sizeof(((const monthend_months *)0)->months), FILL_PLACES, NULL},
    {"money", "books.months", "marks", sizeof(monthend_months), offsetof(monthend_months, marks),
     sizeof(((const monthend_months *)0)->marks[0]), sizeof(((const monthend_months *)0)->marks), FILL_PLACES, NULL},
    {"money", "books.matches", "members", sizeof(recon_matches), offsetof(recon_matches, members),
     sizeof(((const recon_matches *)0)->members[0]), sizeof(((const recon_matches *)0)->members), FILL_PLACES, NULL},
    {"money", "books.matches", "pool_used", sizeof(recon_matches), offsetof(recon_matches, pool_used),
     sizeof(((const recon_matches *)0)->pool_used), RECON_POOL_BYTES, FILL_NUMBER, NULL},
    {"money", "books.matches", "months", sizeof(recon_matches), offsetof(recon_matches, months),
     sizeof(((const recon_matches *)0)->months[0]), sizeof(((const recon_matches *)0)->months), FILL_PLACES, NULL},
    {"money", "books.months", "classes", sizeof(monthend_months), offsetof(monthend_months, classes),
     sizeof(((const monthend_months *)0)->classes[0]), sizeof(((const monthend_months *)0)->classes), FILL_PLACES, NULL},
    {"money", "books.fiscal", "devices", sizeof(fiscal_book), offsetof(fiscal_book, devices),
     sizeof(((const fiscal_book *)0)->devices[0]), sizeof(((const fiscal_book *)0)->devices), FILL_PLACES, NULL},
    {"money", "money.bank", "reasons_used", sizeof(money_bank_bank), offsetof(money_bank_bank, reasons_used),
     sizeof(((const money_bank_bank *)0)->reasons_used), MONEY_BANK_REASON_POOL_BYTES, FILL_NUMBER, NULL},
    {"money", "bank.payreq_reasons", "used", sizeof(payreq_reasons), offsetof(payreq_reasons, used),
     sizeof(((const payreq_reasons *)0)->used), PAYREQ_REASON_POOL_BYTES, FILL_NUMBER, NULL},
};

const fill_list fill_money = {.tables = tables, .count = sizeof tables / sizeof tables[0]};
