#ifndef LIB_RT_EVHOST_EVHOST_H
#define LIB_RT_EVHOST_EVHOST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evinbox/evinbox.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/rawfile/rawfile.h"

enum { EVHOST_NONE = 0xFFFF, EVHOST_MAX_GROUP_STEPS = 4096, EVHOST_LOCK_DEADLINE = 1 };

enum { EVHOST_MAX_SKIPPED_KINDS = 16, EVHOST_NAME_BYTES = EV_MAX_NAME_BYTES + 1 };

enum { EVHOST_MAX_WAIT_KINDS = 16, EVHOST_WAIT_MS = 1000, EVHOST_WAIT_BYTES = 64 };

typedef enum {
    EVHOST_OK = 0,
    EVHOST_IDLE,
    EVHOST_ARG,
    EVHOST_MEMORY,
    EVHOST_WIRING,
    EVHOST_LOCKED,
    EVHOST_POISONED,
    EVHOST_IO,
    EVHOST_NO_SPACE,
    EVHOST_CORRUPT,
    EVHOST_CATALOG,
    EVHOST_SYSTEMS,
    EVHOST_SEQUENCE,
    EVHOST_LINKS,
    EVHOST_GROUP,
    EVHOST_OUTLET,
    EVHOST_REFUSALS,
    EVHOST_NOT_OPEN,
    EVHOST_NOT_INPUT,
    EVHOST_INVALID,
    EVHOST_FULL,
    EVHOST_LOW_SPACE,
    EVHOST_DAMAGED,
    EVHOST_UNSAVED,
    EVHOST_UNREAD,
    EVHOST_STATES,
    EVHOST_PLACE,
    EVHOST_STRANGER,
    EVHOST_SEALED
} evhost_rc;

typedef struct evhost_delivery {
    uint16_t system;
    bool again;
    ev_head head;
    const unsigned char *payload;
} evhost_delivery;

typedef struct evhost_outlet evhost_outlet;

typedef bool (*evhost_deliver_fn)(const evhost_outlet *outlet, const evhost_delivery *delivery);

typedef const unsigned char *(*evhost_blob_fn)(void *context, const unsigned char *hash, uint32_t *bytes);

struct evhost_outlet {
    void *context;
    evhost_deliver_fn deliver;
};

typedef struct evhost_memory {
    unsigned char *bytes;
    size_t size;
} evhost_memory;

typedef struct evhost_wait_kind {
    uint16_t system;
    uint16_t kind;
} evhost_wait_kind;

typedef struct evhost_code {
    unsigned char digest[EV_VERSION_DIGEST_BYTES];
    uint16_t form;
} evhost_code;

typedef struct evhost_left {
    rawfile_place place;
    unsigned char digest[EV_VERSION_DIGEST_BYTES];
} evhost_left;

enum { EVHOST_FOLD_RECORD_COST = 3000, EVHOST_FOLD_BYTE_COST = 3, EVHOST_TURN_COST = 8000000, EVHOST_GROUP_SEARCH = 4 };

typedef struct evhost_beside evhost_beside;

typedef enum { EVHOST_SKIP_ALL = 0, EVHOST_SKIP_LISTED, EVHOST_SKIP_NONE } evhost_skip_rule;

typedef struct evhost_skip_kind {
    uint16_t system;
    uint16_t kind;
} evhost_skip_kind;

typedef struct evhost_skipped {
    char system_name[EVHOST_NAME_BYTES];
    uint16_t system;
    uint16_t kind;
    uint64_t count;
} evhost_skipped;

typedef struct evhost_config {
    const ev_application *application;
    ports_kfs_t files;
    core_str_t file_name;
    ports_lock_t lock;
    core_str_t lock_key;
    ports_wall_t wall;
    ports_random_t random;
    evhost_outlet outlet;
    rawfile_guard *guard;
    evplan_tables tables;
    evhost_memory memory;
    void *scratch;
    uint32_t scratch_bytes;
    uint32_t group_bytes;
    uint32_t window_bytes;
    uint32_t block_bytes;
    uint16_t group_steps;
    uint16_t refusal_limit;
    uint64_t reserve_bytes;
    bool check_states;
    uint16_t wait_kind_count;
    uint16_t skip_kind_count;
    uint16_t code_count;
    const evhost_wait_kind *wait_kinds;
    evlink_head *head_rows;
    uint32_t head_cap;
    evhost_skip_rule skip_rule;
    const evhost_skip_kind *skip_kinds;
    const evhost_code *codes;
    evhost_beside *resume;
} evhost_config;

typedef struct evhost_report {
    evhost_rc result;
    evwire_report wiring;
    rawfile_rc file;
    evlink_rc links;
    uint16_t system;
    bool saved;
    bool more_skipped_kinds;
    bool resumed;
    uint64_t seq;
    uint64_t offset;
    uint64_t records;
    uint64_t torn_bytes;
    uint64_t redelivered;
    uint64_t free_bytes;
    uint64_t saved_at;
    uint64_t skipped;
    uint16_t future_systems;
    uint16_t ahead_catalogs;
    uint16_t skipped_kind_count;
    const evhost_skipped *skipped_kinds;
} evhost_report;

typedef struct evhost_input {
    uint16_t system;
    uint16_t kind;
    uint32_t len;
    const void *payload;
} evhost_input;

typedef struct evhost_ran {
    uint32_t steps;
    uint32_t records;
    uint32_t bytes;
    uint32_t refused;
    uint32_t outlets;
} evhost_ran;

typedef struct evhost_swap_args {
    const ev_application *application;
    const evhost_code *codes;
    evplan_tables tables;
} evhost_swap_args;

typedef struct evhost_swapped {
    evwire_report wiring;
    evplan_misfit misfit;
    uint16_t system;
} evhost_swapped;

typedef struct evhost_waits {
    int64_t stamp_us;
    unsigned char bytes[EVHOST_WAIT_BYTES];
    uint32_t len;
    uint16_t kind;
    bool held;
    bool due;
} evhost_waits;

typedef struct evhost {
    evhost_config config;
    evplan plan;
    evplan fresh;
    rawfile file;
    evlink links;
    evinbox inboxes[EV_MAX_SYSTEMS];
    uint64_t next_seq[EV_MAX_SYSTEMS];
    unsigned char *area;
    uint32_t area_cap;
    uint32_t group_limit;
    unsigned char *spare_window;
    uint64_t floor_bytes;
    uint64_t step_mark;
    uint64_t push_mark;
    uint64_t free_bytes;
    evhost_blob_fn blobs;
    void *blob_context;
    evlink_allowance search;
    uint16_t last_system;
    uint16_t refusals;
    bool open;
    bool delivering;
    bool starting;
    bool flushing;
    bool stopping;
    bool searching;
    bool hurried;
    bool sealed;
    bool written_late;
    evhost_waits waits[EV_MAX_SYSTEMS];
    evhost_skipped skipped_kinds[EVHOST_MAX_SKIPPED_KINDS];
    uint16_t skipped_kind_count;
    bool more_skipped_kinds;
    ev_version versions[EV_MAX_SYSTEMS];
} evhost;

struct evhost_beside {
    evhost folding;
    const evhost *serving;
    evhost_report report;
    rawfile_reader reader;
    bool open;
};

typedef struct evhost_behind {
    uint64_t bytes;
    uint64_t groups;
    uint64_t records;
    uint64_t cost;
} evhost_behind;

__attribute__((warn_unused_result)) size_t evhost_memory_bytes(const evhost_config *config);
__attribute__((warn_unused_result)) uint64_t evhost_drain_bytes(const evhost_config *config);
void evhost_set_blobs(evhost *host, evhost_blob_fn window, void *context);
__attribute__((warn_unused_result)) const unsigned char *evhost_blob(const evhost *host, const unsigned char *hash, uint32_t *bytes);
__attribute__((warn_unused_result)) evhost_rc evhost_open(evhost *host, const evhost_config *config, evhost_report *report);
__attribute__((warn_unused_result)) evhost_rc evhost_push(evhost *host, const evhost_input *input);
__attribute__((warn_unused_result)) evhost_rc evhost_run(evhost *host, evhost_ran *ran);
__attribute__((warn_unused_result)) evhost_rc evhost_swap(evhost *host, const evhost_swap_args *args, evhost_swapped *report);
__attribute__((warn_unused_result)) evhost_rc evhost_beside_open(evhost_beside *beside, const evhost *serving, const evhost_config *config);
__attribute__((warn_unused_result)) evhost_rc evhost_beside_turn(evhost_beside *beside, uint64_t cost, evhost_behind *behind);
void evhost_beside_close(evhost_beside *beside);
__attribute__((warn_unused_result)) evhost_rc evhost_put_back(const evhost_config *config, const evhost_left *left);
void evhost_hurry(evhost *host, bool hurry);
__attribute__((warn_unused_result)) bool evhost_seal(evhost *host);
__attribute__((warn_unused_result)) bool evhost_written_late(const evhost *host);
void evhost_unseal(evhost *host);
void evhost_stop(evhost *host);
void evhost_close(evhost *host);
__attribute__((warn_unused_result)) bool evhost_is_open(const evhost *host);
__attribute__((warn_unused_result)) bool evhost_has_input(const evhost *host);
__attribute__((warn_unused_result)) uint64_t evhost_starts(const evhost *host);
__attribute__((warn_unused_result)) bool evhost_searching(const evhost *host);
__attribute__((warn_unused_result)) uint64_t evhost_search_runs(uint64_t file_bytes);
__attribute__((warn_unused_result)) uint64_t evhost_next_seq(const evhost *host, uint16_t system);
__attribute__((warn_unused_result)) uint64_t evhost_synced_end(const evhost *host);
__attribute__((warn_unused_result)) uint16_t evhost_selector(const evhost *host, uint16_t system, const char *name);
__attribute__((warn_unused_result)) const void *evhost_state(const evhost *host, uint16_t system, uint16_t selector, uint32_t *bytes);

typedef struct evhost_space {
    uint64_t free_bytes;
    uint64_t step_mark;
    uint64_t push_mark;
} evhost_space;

__attribute__((warn_unused_result)) bool evhost_space_read(const evhost *host, evhost_space *space);
__attribute__((warn_unused_result)) evhost_rc evhost_scan(evhost *host, rawfile_visit_fn visit, void *context);

#endif
