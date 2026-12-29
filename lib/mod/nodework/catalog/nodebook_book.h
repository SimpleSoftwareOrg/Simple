#ifndef LIB_MOD_NODEWORK_CATALOG_NODEBOOK_BOOK_H
#define LIB_MOD_NODEWORK_CATALOG_NODEBOOK_BOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum {
    NODEBOOK_JOBS = 256,
    NODEBOOK_TRIES = 256,
    NODEBOOK_NODES = NODEWORK_NODE_LAST + 1,
    NODEBOOK_EPOCH = 1,
    NODEBOOK_FAILURES_MOST = 8,
    NODEBOOK_OPEN_MOST = 2
};

enum { NODEBOOK_JOB_FREE = 0, NODEBOOK_JOB_OPEN = 1, NODEBOOK_JOB_FINISHED = 2 };

enum {
    NODEBOOK_FREE = 0,
    NODEBOOK_ORDERED = 1,
    NODEBOOK_STARTED = 2,
    NODEBOOK_STOPPING = 3,
    NODEBOOK_STOPPING_STARTED = 4,
    NODEBOOK_CLOSED = 5
};

typedef enum nodebook_action {
    NODEBOOK_NOTHING = 0,
    NODEBOOK_RUN,
    NODEBOOK_START,
    NODEBOOK_STOP,
    NODEBOOK_START_AND_STOP,
    NODEBOOK_STORE,
    NODEBOOK_LOSE,
    NODEBOOK_REFUSE,
    NODEBOOK_FORGET,
    NODEBOOK_RELEASE
} nodebook_action;

typedef struct nodebook_job {
    uint64_t number;
    nodework_demand demand;
    uint32_t wall_limit_ms;
    uint32_t processor_ms;
    uint8_t phase;
    uint8_t work_class;
    uint8_t failures;
    uint8_t reserved[5];
    uint8_t spec_digest[NODEWORK_DIGEST_BYTES];
} nodebook_job;

typedef struct nodebook_try {
    nodework_key key;
    uint64_t job;
    uint16_t node;
    uint8_t phase;
    uint8_t reserved[5];
    uint8_t spec_digest[NODEWORK_DIGEST_BYTES];
} nodebook_try;

typedef struct nodebook_node {
    nodework_demand size;
    uint64_t boot;
    uint64_t starts;
    uint64_t number;
    uint8_t health;
    uint8_t no_new_work;
    uint8_t no_room;
    uint8_t reserved[5];
} nodebook_node;

typedef struct nodebook_state {
    nodebook_job jobs[NODEBOOK_JOBS];
    nodebook_try tries[NODEBOOK_TRIES];
    nodebook_node nodes[NODEBOOK_NODES];
} nodebook_state;

_Static_assert(sizeof(nodebook_job) == 88, "a job row is 88 bytes");
_Static_assert(sizeof(nodebook_try) == 64, "a try row is 64 bytes");
_Static_assert(sizeof(nodebook_node) == 64, "a node row is 64 bytes");
_Static_assert(sizeof(nodebook_state) == 40448, "the book is 40,448 bytes");

__attribute__((warn_unused_result)) nodebook_action nodebook_compare(const nodebook_try *row, const nodework_seen *seen);
__attribute__((warn_unused_result)) bool nodebook_try_open(const nodebook_try *row);
__attribute__((warn_unused_result)) bool nodebook_never_started(const nodebook_try *row);
__attribute__((warn_unused_result)) bool nodebook_cause_is_result(uint8_t cause);

__attribute__((warn_unused_result)) const nodebook_job *nodebook_find_job(const nodebook_state *state, uint64_t number);
__attribute__((warn_unused_result)) const nodebook_try *nodebook_find_try(const nodebook_state *state, const nodework_key *key);
__attribute__((warn_unused_result)) const nodebook_try *nodebook_open_try(const nodebook_state *state, uint64_t job, const nodework_key *except);
__attribute__((warn_unused_result)) bool nodebook_find_seen(ev_bytes list, const nodework_key *key, nodework_seen *seen);
__attribute__((warn_unused_result)) bool nodebook_job_waits(const nodebook_state *state, const nodebook_job *job);
__attribute__((warn_unused_result)) bool nodebook_has_job_room(const nodebook_state *state);
__attribute__((warn_unused_result)) bool nodebook_takes_report(const nodebook_state *state, const nodework_report *report);
__attribute__((warn_unused_result)) bool nodebook_takes_placed(const nodebook_state *state, const nodework_placed *placed);
__attribute__((warn_unused_result)) uint32_t nodebook_places_used(const nodebook_state *state, uint16_t node);
__attribute__((warn_unused_result)) nodework_demand nodebook_room_used(const nodebook_state *state, uint16_t node);

void nodebook_book_on_job_wanted(nodebook_state *state, const ev_head *head, const nodework_job_wanted *event);
void nodebook_book_on_placed(nodebook_state *state, const ev_head *head, const nodework_placed *event);
void nodebook_book_on_want(nodebook_state *state, const ev_head *head, const nodework_want *event);
void nodebook_book_on_report(nodebook_state *state, const ev_head *head, const nodework_report *event, ev_bytes tail);
void nodebook_book_on_ended(nodebook_state *state, const ev_head *head, const nodework_ended *event);
void nodebook_book_on_not_started(nodebook_state *state, const ev_head *head, const nodework_not_started *event);
void nodebook_book_on_node_changed(nodebook_state *state, const ev_head *head, const nodework_node_changed *event);
void nodebook_book_on_started(nodebook_state *state, const ev_head *head, const ev_started *event);

#endif
