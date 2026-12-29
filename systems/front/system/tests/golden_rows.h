#ifndef SYSTEMS_FRONT_SYSTEM_TESTS_GOLDEN_ROWS_H
#define SYSTEMS_FRONT_SYSTEM_TESTS_GOLDEN_ROWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/e2e/golden/rows_bank.h"
#include "tools/e2e/golden/rows_books.h"
#include "tools/e2e/golden/rows_calendar.h"
#include "tools/e2e/golden/rows_cash.h"
#include "tools/e2e/golden/rows_feedback.h"
#include "tools/e2e/golden/rows_invoices.h"
#include "tools/e2e/golden/rows_labour.h"
#include "tools/e2e/golden/rows_money.h"
#include "tools/e2e/golden/rows_monthend.h"
#include "tools/e2e/golden/rows_notifications.h"
#include "tools/e2e/golden/rows_people.h"
#include "tools/e2e/golden/rows_pos.h"
#include "tools/e2e/golden/rows_reservations.h"
#include "tools/e2e/golden/rows_server.h"
#include "tools/e2e/golden/rows_shifts.h"
#include "tools/e2e/golden/rows_sync.h"

enum { GOLDEN_VALUE_BYTES = 64 };

enum { FRONT_LEGACY_FAMILIES = 15, FRONT_LEGACY_ACTIONS = 99 };

typedef struct golden_file {
    const unsigned char *bytes;
    size_t length;
} golden_file;

typedef struct golden_key {
    const char *name;
    size_t nth;
} golden_key;

__attribute__((warn_unused_result)) golden_file golden_bank(void);
__attribute__((warn_unused_result)) golden_file golden_books(void);
__attribute__((warn_unused_result)) golden_file golden_calendar(void);
__attribute__((warn_unused_result)) golden_file golden_cash(void);
__attribute__((warn_unused_result)) golden_file golden_feedback(void);
__attribute__((warn_unused_result)) golden_file golden_invoices(void);
__attribute__((warn_unused_result)) golden_file golden_labour(void);
__attribute__((warn_unused_result)) golden_file golden_money(void);
__attribute__((warn_unused_result)) golden_file golden_monthend(void);
__attribute__((warn_unused_result)) golden_file golden_notifications(void);
__attribute__((warn_unused_result)) golden_file golden_people(void);
__attribute__((warn_unused_result)) golden_file golden_pos(void);
__attribute__((warn_unused_result)) golden_file golden_reservations(void);
__attribute__((warn_unused_result)) golden_file golden_server(void);
__attribute__((warn_unused_result)) golden_file golden_shifts(void);
__attribute__((warn_unused_result)) golden_file golden_sync(void);
__attribute__((warn_unused_result)) size_t golden_count(golden_file file, const char *key);
__attribute__((warn_unused_result)) bool golden_value(golden_file file, golden_key key, char *out, size_t capacity);
__attribute__((warn_unused_result)) bool golden_equals(golden_file file, const char *key, size_t nth, const char *expected);
__attribute__((warn_unused_result)) bool golden_number(golden_file file, const char *key, size_t nth, uint32_t *number);

#endif
