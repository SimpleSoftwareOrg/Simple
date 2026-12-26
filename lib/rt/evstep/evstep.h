#ifndef LIB_RT_EVSTEP_EVSTEP_H
#define LIB_RT_EVSTEP_EVSTEP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/rawfile/rawfile.h"

typedef enum {
    EVSTEP_DONE = 0,
    EVSTEP_REFUSED,
    EVSTEP_ARG,
    EVSTEP_NO_ROOM,
    EVSTEP_NOT_INPUT,
    EVSTEP_INVALID
} evstep_rc;

enum { EVSTEP_BLOB_WINDOWS = 2, EVSTEP_PAGE_BYTES = 4096 };

typedef const unsigned char *(*evstep_blob_fn)(void *context, const unsigned char *hash, uint32_t *bytes);

typedef struct evstep_page {
    const unsigned char *source;
    uint64_t first_word;
    uint64_t sum;
    uint64_t seal;
    unsigned char copy[EVSTEP_PAGE_BYTES];
} evstep_page;

typedef struct evstep_watch {
    const unsigned char *state;
    uint32_t bytes;
    bool stale;
    uint64_t sum;
} evstep_watch;

typedef struct evstep_near_room {
    evstep_watch *watches;
    uint32_t cap;
    evstep_page *pages;
    uint32_t page_count;
} evstep_near_room;

typedef struct evstep_near {
    evstep_near_room room;
    evstep_watch *watches;
    uint32_t count;
    bool broken;
    bool tracking;
} evstep_near;

typedef struct evstep_stretch {
    uint32_t offset;
    uint32_t bytes;
} evstep_stretch;

typedef uint32_t (*evstep_zeros_fn)(void *context, const unsigned char *bytes, uint32_t count,
                                    const evstep_stretch **found);

typedef struct evstep_teller {
    evstep_zeros_fn zeros;
    void *context;
} evstep_teller;

typedef struct evstep_engine {
    const evplan *plan;
    void *scratch;
    uint32_t scratch_bytes;
    bool check_states;
    evstep_blob_fn blobs;
    void *blob_context;
    evstep_page *pages;
    uint32_t page_count;
    evstep_near *near;
} evstep_engine;

typedef struct evstep_told {
    evstep_engine engine;
    evstep_teller teller;
} evstep_told;

typedef struct evstep_input {
    uint16_t system;
    bool stored;
    const rawfile_origin *origin;
    ev_head head;
    const unsigned char *payload;
} evstep_input;

typedef struct evstep_area {
    unsigned char *bytes;
    uint32_t used;
    uint32_t cap;
} evstep_area;

typedef struct evstep_result {
    uint64_t next_seq;
    uint32_t start;
    uint32_t bytes;
    uint32_t records;
    ev_refusal reason;
    uint16_t instance;
    uint16_t kind;
    uint16_t emit_kind;
    uint64_t at_seq;
} evstep_result;

typedef struct evstep_call_args {
    uint16_t system;
    uint16_t instance;
    ev_head head;
    const unsigned char *payload;
} evstep_call_args;

evstep_rc evstep_run(const evstep_engine *engine, const evstep_input *input, evstep_area *area,
                     evstep_result *result);
evstep_rc evstep_call(const evstep_engine *engine, const evstep_call_args *call, evstep_area *area,
                      evstep_result *result);
evstep_rc evstep_run_told(const evstep_told *told, const evstep_input *input, evstep_area *area,
                          evstep_result *result);
evstep_rc evstep_call_told(const evstep_told *told, const evstep_call_args *call, evstep_area *area,
                           evstep_result *result);
ev_head evstep_head_of(const rawfile_record *record);
void evstep_fold(const evplan *plan, uint16_t system, const ev_head *head, const unsigned char *payload);
void evstep_fold_watched(const evplan *plan, evstep_near *near, const evstep_input *input);
bool evstep_near_init(evstep_near *near, const evstep_near_room *room, const evplan *plan);
bool evstep_near_holds(evstep_near *near);
void evstep_near_rescan(evstep_near *near);
void evstep_near_settle(evstep_near *near);
uint32_t evstep_reservation(const evplan *plan, uint16_t system, uint16_t kind, bool routed);

#endif
