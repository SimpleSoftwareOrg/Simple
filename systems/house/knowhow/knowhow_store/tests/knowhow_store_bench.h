#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_STORE_TESTS_KNOWHOW_STORE_BENCH_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_STORE_TESTS_KNOWHOW_STORE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/io/catalog/io_catalog.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

typedef struct store_bench_write {
    uint64_t starts;
    uint32_t article;
    uint32_t version;
    uint32_t bytes;
    uint32_t writes;
} store_bench_write;

bool store_bench_reset(void);
bool store_bench_restart(void);
const char *store_bench_ask(uint16_t tool, const char *arguments);
const store_bench_write *store_bench_open_write(void);
bool store_bench_answer(uint8_t outcome);
bool store_bench_answer_again(void);
bool store_bench_send(const io_blob_stored *answer);
const knowhow_book *store_bench_book(void);
bool store_bench_refolds_same(void);

#endif
