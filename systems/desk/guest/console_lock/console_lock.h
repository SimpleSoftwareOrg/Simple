#ifndef SYSTEMS_DESK_GUEST_CONSOLE_LOCK_CONSOLE_LOCK_H
#define SYSTEMS_DESK_GUEST_CONSOLE_LOCK_CONSOLE_LOCK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/guest/catalog/guest_catalog.h"

enum {
    CONSOLE_SITES_MAX = 32,
    CONSOLE_SITE_ENTRY_BYTES = 40,
    CONSOLE_STATE_HEADER_BYTES = 80
};

enum {
    CONSOLE_SITE_PENDING = 0,
    CONSOLE_SITE_PASSED = 1,
    CONSOLE_SITE_FAILED = 2
};

enum {
    CONSOLE_LANDMARK_NONE = 0,
    CONSOLE_LANDMARK_PASSED = 1,
    CONSOLE_LANDMARK_FAILED = 2
};

enum {
    CONSOLE_LOCK_REASON_NONE = 0,
    CONSOLE_LOCK_REASON_START = 1,
    CONSOLE_LOCK_REASON_HELD = 2,
    CONSOLE_LOCK_REASON_UNKNOWN = 3,
    CONSOLE_LOCK_REASON_PROBE_TIMEOUT = 4,
    CONSOLE_LOCK_REASON_REST = 5,
    CONSOLE_LOCK_REASON_NO_LANDMARK = 6,
    CONSOLE_LOCK_REASON_LANDMARK_PENDING = 7,
    CONSOLE_LOCK_REASON_SIGNIN = 8
};

typedef struct console_site_entry {
    uint8_t playbook_hash[EV_BLOB_HASH_BYTES];
    uint32_t landmark_code;
    uint16_t site_id;
    uint8_t check_state;
    uint8_t reserved;
} console_site_entry;

typedef struct console_lock_state {
    uint64_t connect_count;
    uint64_t held_ticks;
    int64_t last_change_time_us;
    uint64_t next_check_id;
    uint64_t active_check_id;
    uint32_t probe_limit_ticks;
    uint32_t rest_ticks;
    uint32_t ticks_since_probe;
    uint32_t rest_remaining;
    uint32_t site_count;
    uint32_t wake_s;
    uint16_t active_site_id;
    uint8_t last_probe;
    uint8_t probe_timed_out;
    uint8_t in_held_episode;
    uint8_t locked_emitted;
    uint8_t work_allowed;
    uint8_t awaiting_check;
    uint8_t stop_emitted;
    uint8_t last_landmark;
    uint8_t settings_set;
    uint8_t rest_fresh;
    uint8_t reserved[4];
    console_site_entry sites[CONSOLE_SITES_MAX];
} console_lock_state;

typedef struct console_lock_status {
    uint64_t connect_count;
    uint64_t held_ticks;
    int64_t last_change_time_us;
    uint8_t last_landmark;
    uint8_t work_allowed;
    uint8_t lock_reason;
    uint8_t reserved[5];
} console_lock_status;

_Static_assert(sizeof(console_site_entry) == CONSOLE_SITE_ENTRY_BYTES, "console_site_entry is 40 bytes");
_Static_assert(offsetof(console_lock_state, sites) == CONSOLE_STATE_HEADER_BYTES,
               "console_lock_state.sites at 80");
_Static_assert(sizeof(console_lock_state) == CONSOLE_STATE_HEADER_BYTES + CONSOLE_SITES_MAX * CONSOLE_SITE_ENTRY_BYTES,
               "console_lock_state size matches header and sites");
_Static_assert(sizeof(console_lock_status) == 32, "console_lock_status is 32 bytes");

void console_lock_get_status(const console_lock_state *state, console_lock_status *out_status);
__attribute__((warn_unused_result)) bool console_lock_work_allowed(const console_lock_state *state);
__attribute__((warn_unused_result)) uint8_t console_lock_reason(const console_lock_state *state);
__attribute__((warn_unused_result)) uint64_t console_lock_connect_count(const console_lock_state *state);
__attribute__((warn_unused_result)) uint64_t console_lock_held_ticks(const console_lock_state *state);
__attribute__((warn_unused_result)) int64_t console_lock_last_change_time(const console_lock_state *state);
__attribute__((warn_unused_result)) uint8_t console_lock_last_landmark(const console_lock_state *state);

extern const ev_module console_lock_module;

#endif
