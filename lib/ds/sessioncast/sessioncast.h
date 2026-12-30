#ifndef LIB_DS_SESSIONCAST_SESSIONCAST_H
#define LIB_DS_SESSIONCAST_SESSIONCAST_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/demand/demand.h"

enum { SESSIONCAST_RUNS = 16, SESSIONCAST_SLOTS = 8, SESSIONCAST_ENOUGH = 3 };

enum {
    SESSIONCAST_TIME_MS = 0,
    SESSIONCAST_PROCESSOR_MS,
    SESSIONCAST_REST_KIB,
    SESSIONCAST_PEAK_KIB,
    SESSIONCAST_SPACE_KIB,
    SESSIONCAST_WRITTEN_KIB,
    SESSIONCAST_FIGURES
};

typedef enum {
    SESSIONCAST_FROM_NOTHING = 0,
    SESSIONCAST_FROM_SIZE,
    SESSIONCAST_FROM_MODEL,
    SESSIONCAST_FROM_ROLE,
    SESSIONCAST_FROM_FIRST
} sessioncast_from;

typedef struct sessioncast_figures {
    uint32_t of[SESSIONCAST_FIGURES];
} sessioncast_figures;

typedef struct sessioncast_who {
    uint32_t role;
    uint32_t model;
    uint32_t lines;
} sessioncast_who;

typedef struct sessioncast_key {
    uint32_t width;
    uint32_t role;
    uint32_t model;
    uint32_t size;
} sessioncast_key;

typedef struct sessioncast_row {
    sessioncast_key key;
    uint32_t used_at;
    uint32_t stop_lasts;
    uint32_t at_least[SESSIONCAST_FIGURES];
    uint32_t values[SESSIONCAST_FIGURES][SESSIONCAST_RUNS];
} sessioncast_row;

_Static_assert(sizeof(sessioncast_row) == 432, "a row is 432 bytes");

typedef struct sessioncast_end {
    sessioncast_who who;
    uint32_t ended_at;
    bool stopped;
    sessioncast_figures used;
} sessioncast_end;

typedef struct sessioncast_question {
    sessioncast_who who;
    sessioncast_figures first;
} sessioncast_question;

typedef struct sessioncast_forecast {
    uint32_t middle;
    uint32_t careful;
    uint32_t runs;
    sessioncast_from from;
    bool raised;
} sessioncast_forecast;

typedef struct sessioncast_answer {
    sessioncast_forecast of[SESSIONCAST_FIGURES];
} sessioncast_answer;

typedef struct sessioncast_mix {
    const demand_session *sessions;
    uint32_t count;
    uint32_t most;
    uint32_t memory_kib;
} sessioncast_mix;

__attribute__((warn_unused_result)) bool sessioncast_add(sessioncast_row *rows, uint32_t capacity, const sessioncast_end *end);
__attribute__((warn_unused_result)) sessioncast_answer sessioncast_expect(const sessioncast_row *rows, uint32_t capacity, const sessioncast_question *question);
__attribute__((warn_unused_result)) demand_session sessioncast_session_of(const sessioncast_answer *answer);
__attribute__((warn_unused_result)) uint32_t sessioncast_fit(const sessioncast_mix *mix);

#endif
