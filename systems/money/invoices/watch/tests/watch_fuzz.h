#ifndef SYSTEMS_MONEY_INVOICES_WATCH_TESTS_WATCH_FUZZ_H
#define SYSTEMS_MONEY_INVOICES_WATCH_TESTS_WATCH_FUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/front/notify/catalog/tests/full_list_model.h"
#include "systems/money/invoices/watch/tests/watch_direct.h"

enum { FUZZ_STORED_MAX = 12, MODEL_TITLE_MAX = 32 };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_reader;

typedef struct model_world {
    const money_invoices_slice *invoices;
    const money_bank_bank *bank;
    const money_ledger_shared_ledger *ledger;
    const watch_raises *raises;
    uint16_t system;
} model_world;

typedef struct model_raise {
    bool raised;
    uint32_t invoice;
    int64_t amount_cents;
    char title[MODEL_TITLE_MAX];
    uint32_t title_bytes;
} model_raise;

__attribute__((warn_unused_result)) uint8_t watch_fuzz_byte(fuzz_reader *input);
__attribute__((warn_unused_result)) uint32_t watch_fuzz_u32(fuzz_reader *input);
__attribute__((warn_unused_result)) int64_t watch_fuzz_i64(fuzz_reader *input);
__attribute__((warn_unused_result)) int64_t watch_fuzz_time_us(fuzz_reader *input);
__attribute__((warn_unused_result)) uint16_t fuzz_kind(fuzz_reader *input);
void watch_fuzz_subject(fuzz_reader *input, uint8_t subject[INVOICES_SUBJECT_BYTES]);
__attribute__((warn_unused_result)) uint64_t watch_fuzz_seq(fuzz_reader *input);
void fuzz_place(fuzz_reader *input, int64_t time_us);

__attribute__((warn_unused_result)) model_raise watch_model_tick(const model_world *world, int64_t time_us);
__attribute__((warn_unused_result)) model_raise watch_model_refusal(const model_world *world, const ev_step_refused *refusal);
void model_fold_raise(watch_raises *raises, uint16_t kind, const uint8_t *subject, uint64_t seq);
void model_fold_opened(watch_raises *raises, uint16_t kind, const uint8_t *subject);
void model_fold_release(watch_raises *raises, uint16_t kind, const uint8_t *subject);
__attribute__((warn_unused_result)) bool watch_model_fold_rejected(watch_raises *raises, uint16_t kind, const uint8_t *subject);

#endif
