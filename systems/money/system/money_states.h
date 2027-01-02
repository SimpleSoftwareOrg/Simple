#ifndef SYSTEMS_MONEY_SYSTEM_MONEY_STATES_H
#define SYSTEMS_MONEY_SYSTEM_MONEY_STATES_H

#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "systems/money/bank/payreq/payreq.h"
#include "systems/money/bank/wallet/wallet.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/fiscal/fiscal.h"
#include "systems/money/books/monthchange/monthchange.h"
#include "systems/money/books/monthcheck/monthcheck.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/invoices/lines_book/lines_book.h"
#include "systems/money/invoices/watch/watch.h"
#include "systems/money/money/costs/costs.h"
#include "systems/money/money/forecast/forecast.h"
#include "systems/money/pos/items/items.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_till_days/money_till_days.h"
#include "systems/money/shared/money_venue/money_venue.h"

typedef struct money_states {
    money_sales_shared_state shared_sales;
    money_ledger_shared_state shared_ledger;
    money_bank_state shared_bank;
    money_invoices_state shared_invoices;
    money_venue_state shared_venue;
    money_till_days_state shared_till_days;
    forecast_state forecast;
    costs_state costs;
    declare_state money_declare;
    call_state money_call;
    items_state items;
    declare_state pos_declare;
    call_state pos_call;
    wallet_state wallet;
    payreq_state payreq;
    declare_state bank_declare;
    call_state bank_call;
    watch_state watch;
    declare_state invoices_declare;
    call_state invoices_call;
    lines_book_state lines_book;
    bankbook_state bankbook;
    recon_state recon;
    fiscal_state fiscal;
    monthend_state monthend;
    monthcheck_state monthcheck;
    monthchange_state monthchange;
    declare_state books_declare;
    call_state books_call;
} money_states;

extern money_states money_memory;

#endif
