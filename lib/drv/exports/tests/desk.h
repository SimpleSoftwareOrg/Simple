#ifndef LIB_DRV_EXPORTS_TESTS_DESK_H
#define LIB_DRV_EXPORTS_TESTS_DESK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/exports/exports.h"
#include "lib/sim/simfs/simfs.h"

enum { DESK_INBOX = 4, DESK_FILES = 64, DESK_CASE = 7, DESK_LOST_CASE = 8, DESK_EDITOR = 3, DESK_STEP_BYTES = EV_MAX_EVENT_BYTES + 4096 };

enum {
    KIND_WRITE = EV_SCOPE_KINDS + 0,
    KIND_WRITTEN = EV_SCOPE_KINDS + 1,
    KIND_DROP = EV_SCOPE_KINDS + 2,
    KIND_ASK = EV_SCOPE_KINDS + 3
};

typedef struct desk_ask {
    uint64_t starts;
    uint64_t stream;
    uint32_t case_id;
    uint32_t erase;
    uint8_t hash[EXPORT_HASH_BYTES];
} desk_ask;

typedef struct desk_state {
    uint64_t waiting;
    uint64_t unknown;
    uint64_t failed;
    uint64_t written;
    uint64_t usable;
    uint64_t expired;
    export_written last;
} desk_state;

typedef struct desk_parcel {
    const unsigned char *payload;
    uint32_t len;
    uint16_t system;
    uint16_t kind;
    bool again;
} desk_parcel;

typedef struct desk_census {
    uint32_t files;
    uint32_t stagings;
    uint32_t unsound;
} desk_census;

extern const ev_application desk_application;
extern desk_state desk;
extern exports desk_driver;
extern media_store desk_store;
extern evhost desk_host;
extern bool desk_stopped;
extern simfs_t desk_files;
extern uint32_t desk_len;
extern uint32_t desk_told;
extern uint8_t desk_outcome;
extern uint32_t desk_made;
extern exports_ask desk_asked;
extern uint64_t desk_cap;
extern uint64_t desk_floor;

void desk_reset(void);
__attribute__((warn_unused_result)) bool desk_start(void);
__attribute__((warn_unused_result)) bool desk_restart(void);
__attribute__((warn_unused_result)) bool desk_run(void);
void desk_turn(bool low_space);
void desk_wait(uint64_t millis);
__attribute__((warn_unused_result)) exports_config desk_config(void);
__attribute__((warn_unused_result)) media_store_config desk_store_config(void);

__attribute__((warn_unused_result)) bool desk_push(const desk_ask *ask);
__attribute__((warn_unused_result)) bool desk_export(uint64_t stream, uint32_t case_id);
__attribute__((warn_unused_result)) bool desk_erase(const uint8_t *hash);
__attribute__((warn_unused_result)) bool desk_deliver(const desk_parcel *parcel);
__attribute__((warn_unused_result)) bool desk_write(uint64_t stream);
__attribute__((warn_unused_result)) uint32_t desk_queued(void);

void desk_source_reset(void);
__attribute__((warn_unused_result)) exports_source desk_source(void);

void desk_text(uint32_t case_id, unsigned char *bytes, uint32_t len);
void desk_hash(uint32_t case_id, uint32_t len, uint8_t *hash);
__attribute__((warn_unused_result)) bool desk_holds(const uint8_t *hash, uint32_t case_id, uint32_t len);
__attribute__((warn_unused_result)) desk_census desk_count(void);
__attribute__((warn_unused_result)) bool desk_fault(simfs_fault_kind_t kind, uint64_t arg);

#endif
