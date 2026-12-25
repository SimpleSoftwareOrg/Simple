#ifndef LIB_SIM_TILLSIM_TILLSIM_H
#define LIB_SIM_TILLSIM_TILLSIM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/simrng/simrng.h"

enum {
    TILLSIM_SALES = 512,
    TILLSIM_LINES = 80,
    TILLSIM_WAITING = 64,
    TILLSIM_ANSWERS = 64,
    TILLSIM_RATE_CALLS = 20,
    TILLSIM_RATE_MS = 5000,
    TILLSIM_LATE_PRINT_MS = 60000,
    TILLSIM_FISCAL_DEVICE = 10000001
};

typedef enum tillsim_do { TILLSIM_OPEN = 1, TILLSIM_ADD, TILLSIM_REMOVE, TILLSIM_CLOSE, TILLSIM_LOOK, TILLSIM_DOS } tillsim_do;

typedef enum tillsim_way { TILLSIM_CARD = 1, TILLSIM_CASH } tillsim_way;

typedef enum tillsim_state {
    TILLSIM_TEMP = 1,
    TILLSIM_NORMAL,
    TILLSIM_EDITED,
    TILLSIM_DELETED,
    TILLSIM_FOR_DOWNLOAD,
    TILLSIM_DOWNLOADED,
    TILLSIM_POS_OPEN,
    TILLSIM_STATES
} tillsim_state;

typedef enum tillsim_result { TILLSIM_DONE = 0, TILLSIM_REFUSED, TILLSIM_TOO_MANY, TILLSIM_NOT_FOUND } tillsim_result;

typedef enum tillsim_fault {
    TILLSIM_NO_FAULT = 0,
    TILLSIM_SLOW,
    TILLSIM_LOST_CALL,
    TILLSIM_LOST_ANSWER,
    TILLSIM_DOUBLED_ANSWER,
    TILLSIM_LATE_ANSWER,
    TILLSIM_PRINTS_LATE,
    TILLSIM_NO_NUMBER,
    TILLSIM_CARD_REFUSED,
    TILLSIM_FAULTS
} tillsim_fault;

typedef struct tillsim_call {
    uint32_t reference;
    uint32_t seller;
    uint32_t sale;
    uint32_t line;
    uint32_t product;
    int32_t price_cents;
    uint16_t pieces;
    uint8_t percent_off;
    uint8_t way;
    uint8_t act;
    bool all_states;
} tillsim_call;

typedef struct tillsim_answer {
    int64_t total_cents;
    int64_t printed_ms;
    uint32_t call;
    uint32_t sale;
    uint32_t line;
    uint32_t reference;
    uint32_t seller;
    uint32_t receipt;
    uint32_t fiscal_device;
    uint32_t hits;
    uint8_t act;
    uint8_t result;
    uint8_t state;
} tillsim_answer;

typedef struct tillsim_line {
    uint32_t number;
    uint32_t product;
    int32_t price_cents;
    uint16_t pieces;
    uint8_t percent_off;
    bool removed;
} tillsim_line;

typedef struct tillsim_sale {
    int64_t printed_ms;
    uint32_t number;
    uint32_t reference;
    uint32_t seller;
    uint32_t receipt;
    uint32_t receipts;
    uint32_t jobs;
    uint16_t lines;
    uint8_t state;
    uint8_t way;
    bool hides_number;
    tillsim_line line[TILLSIM_LINES];
} tillsim_sale;

typedef struct tillsim_event {
    int64_t due_ms;
    tillsim_call call;
    tillsim_answer answer;
    uint32_t number;
    uint32_t order;
    uint8_t kind;
    uint8_t fault;
} tillsim_event;

typedef struct tillsim_counts {
    int64_t printed_cents;
    int64_t charged_cents;
    uint32_t opened;
    uint32_t printed;
    uint32_t charged;
    uint32_t faults[TILLSIM_FAULTS];
} tillsim_counts;

typedef struct tillsim {
    simrng_t random;
    tillsim_sale sales[TILLSIM_SALES];
    tillsim_event waiting[TILLSIM_WAITING];
    tillsim_answer answers[TILLSIM_ANSWERS];
    int64_t arrived_ms[TILLSIM_RATE_CALLS];
    tillsim_counts counts;
    uint32_t one_in[TILLSIM_FAULTS];
    uint32_t sale_count;
    uint32_t waiting_count;
    uint32_t answer_count;
    uint32_t arrived;
    uint32_t calls;
    uint32_t orders;
    uint32_t last_line;
    uint32_t last_receipt;
    uint8_t next_fault;
    bool is_off;
    bool rounds_once;
} tillsim;

void tillsim_init(tillsim *till, uint64_t seed);
uint32_t tillsim_ask(tillsim *till, int64_t now_ms, const tillsim_call *call);
bool tillsim_take(tillsim *till, int64_t now_ms, tillsim_answer *answer);
void tillsim_switch(tillsim *till, int64_t now_ms, bool is_on);
bool tillsim_set_state(tillsim *till, uint32_t sale, tillsim_state state);
uint32_t tillsim_old_sale(tillsim *till, uint32_t reference, int32_t price_cents, int64_t printed_ms);
const tillsim_sale *tillsim_find(const tillsim *till, uint32_t sale);
int64_t tillsim_total(const tillsim *till, const tillsim_sale *sale);

#endif
