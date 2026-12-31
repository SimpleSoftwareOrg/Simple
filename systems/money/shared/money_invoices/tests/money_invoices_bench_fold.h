#ifndef SYSTEMS_MONEY_SHARED_MONEY_INVOICES_TESTS_MONEY_INVOICES_BENCH_FOLD_H
#define SYSTEMS_MONEY_SHARED_MONEY_INVOICES_TESTS_MONEY_INVOICES_BENCH_FOLD_H

#include "systems/money/shared/money_invoices/money_invoices.h"

void money_invoices_bench_fold_direct(money_invoices_slice *state, const ev_head *head, const unsigned char *bytes);

#endif
