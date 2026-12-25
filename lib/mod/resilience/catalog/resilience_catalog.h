#ifndef LIB_MOD_RESILIENCE_CATALOG_RESILIENCE_CATALOG_H
#define LIB_MOD_RESILIENCE_CATALOG_RESILIENCE_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/resilience/catalog/resilience_codes.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct resilience_machine_seen {
    uint64_t boot;
    int64_t heard_us;
    uint32_t disk;
    uint8_t machine;
    uint8_t state;
    uint8_t spare_bytes[2];
} resilience_machine_seen;

typedef struct resilience_list_seen {
    uint64_t place;
    uint64_t whole;
    uint64_t voters;
    uint64_t votes;
    uint64_t forgot;
    int64_t gap_from_us;
    uint32_t list;
    uint32_t number;
    uint32_t asides;
    uint8_t writer;
    uint8_t reason;
    uint8_t by_itself;
    uint8_t state;
    uint8_t known;
    uint8_t gap_because;
    uint8_t spare_bytes[6];
} resilience_list_seen;

typedef struct resilience_copy_seen {
    uint64_t place;
    uint64_t differs_at;
    uint32_t list;
    uint32_t disk;
    uint32_t behind_ms;
    uint16_t differs_system;
    uint8_t machine;
    uint8_t state;
    uint8_t reason;
    uint8_t known;
    uint8_t spare_bytes[6];
} resilience_copy_seen;

typedef struct resilience_tail_aside {
    uint64_t place;
    uint64_t bytes;
    uint32_t list;
    uint32_t writer;
    uint32_t records;
    uint32_t disk;
    uint8_t machine;
    uint8_t spare_bytes[7];
} resilience_tail_aside;

typedef struct resilience_act_unknown {
    uint64_t seq;
    uint64_t asked;
    int64_t sent_us;
    uint32_t cluster;
    uint32_t list;
    uint32_t writer;
    uint32_t service;
    uint16_t system;
    uint16_t tries;
    uint8_t kind;
    uint8_t why;
    uint8_t machine;
    uint8_t spare_byte;
    uint32_t project;
    uint32_t spare;
} resilience_act_unknown;

typedef struct resilience_event_aside {
    uint64_t seq;
    uint64_t machines;
    uint32_t cluster;
    uint32_t list;
    uint32_t writer;
    uint16_t deaths;
    uint16_t system;
    uint16_t kind;
    uint8_t state;
    uint8_t spare_byte;
    uint32_t spare;
} resilience_event_aside;

typedef struct resilience_file_missing {
    uint8_t digest[RESILIENCE_DIGEST_BYTES];
    uint64_t seq;
    uint32_t cluster;
    uint32_t list;
    uint32_t writer;
    uint16_t system;
    uint16_t kind;
    uint8_t machine;
    uint8_t state;
    uint8_t spare_bytes[6];
} resilience_file_missing;

typedef struct resilience_files_seen {
    char set[RESILIENCE_SET_BYTES];
    uint64_t behind_bytes;
    uint32_t left_out;
    uint32_t drops;
    uint8_t from;
    uint8_t into;
    uint8_t place;
    uint8_t state;
    uint32_t spare;
} resilience_files_seen;

typedef struct resilience_way_seen {
    int64_t heard_us;
    uint32_t from_list;
    uint32_t into_list;
    uint8_t state;
    uint8_t spare_bytes[7];
} resilience_way_seen;

typedef struct resilience_outside_seen {
    char set[RESILIENCE_SET_BYTES];
    int64_t taken_us;
    uint64_t bytes;
    int64_t oldest_us;
    int64_t restored_us;
    uint8_t outcome;
    uint8_t equal;
    uint8_t spare_bytes[6];
} resilience_outside_seen;

typedef struct resilience_restart_asked {
    uint64_t boot;
    int64_t latest_us;
    uint32_t person;
    uint8_t machine;
    uint8_t why;
    uint8_t wish;
    uint8_t spare_byte;
} resilience_restart_asked;

typedef struct resilience_machine_busy {
    uint64_t boot;
    uint32_t jobs;
    uint8_t machine;
    uint8_t refuses;
    uint8_t spare_bytes[2];
} resilience_machine_busy;

typedef struct resilience_hold_restart {
    uint64_t boot;
    uint64_t hold;
    int64_t since_us;
    uint8_t machine;
    uint8_t sign;
    uint8_t why;
    uint8_t spare_bytes[5];
} resilience_hold_restart;

typedef struct resilience_empty_machine {
    uint64_t asked;
    uint64_t boot;
    uint8_t machine;
    uint8_t sign;
    uint8_t why;
    uint8_t spare_bytes[5];
} resilience_empty_machine;

typedef struct resilience_restart_now {
    uint64_t asked;
    uint64_t boot;
    uint32_t jobs;
    uint8_t machine;
    uint8_t why;
    uint8_t spare_bytes[2];
} resilience_restart_now;

typedef struct resilience_restart_done {
    uint64_t asked;
    uint64_t boot_before;
    uint64_t boot_after;
    uint8_t machine;
    uint8_t how;
    uint8_t spare_bytes[6];
} resilience_restart_done;

typedef struct resilience_hand_over {
    uint64_t asked;
    uint32_t list;
    uint32_t writer;
    uint8_t from;
    uint8_t into;
    uint8_t why;
    uint8_t spare_byte;
    uint32_t spare;
} resilience_hand_over;

typedef struct resilience_warned {
    char set[RESILIENCE_SET_BYTES];
    uint64_t about;
    int64_t since_us;
    uint32_t list;
    uint8_t machine;
    uint8_t what;
    uint8_t because;
    uint8_t spare_byte;
    uint64_t spare;
} resilience_warned;

typedef struct resilience_over {
    char set[RESILIENCE_SET_BYTES];
    uint64_t about;
    int64_t since_us;
    int64_t until_us;
    uint32_t list;
    uint8_t machine;
    uint8_t what;
    uint8_t how;
    uint8_t spare_byte;
} resilience_over;

_Static_assert(sizeof(resilience_machine_seen) == 24, "resilience.machine_seen is 24 bytes");
_Static_assert(sizeof(resilience_list_seen) == 72, "resilience.list_seen is 72 bytes");
_Static_assert(sizeof(resilience_copy_seen) == 40, "resilience.copy_seen is 40 bytes");
_Static_assert(sizeof(resilience_tail_aside) == 40, "resilience.tail_aside is 40 bytes");
_Static_assert(sizeof(resilience_act_unknown) == 56, "resilience.act_unknown is 56 bytes");
_Static_assert(sizeof(resilience_event_aside) == 40, "resilience.event_aside is 40 bytes");
_Static_assert(sizeof(resilience_file_missing) == 64, "resilience.file_missing is 64 bytes");
_Static_assert(sizeof(resilience_files_seen) == 40, "resilience.files_seen is 40 bytes");
_Static_assert(sizeof(resilience_way_seen) == 24, "resilience.way_seen is 24 bytes");
_Static_assert(sizeof(resilience_outside_seen) == 56, "resilience.outside_seen is 56 bytes");
_Static_assert(sizeof(resilience_restart_asked) == 24, "resilience.restart_asked is 24 bytes");
_Static_assert(sizeof(resilience_machine_busy) == 16, "resilience.machine_busy is 16 bytes");
_Static_assert(sizeof(resilience_hold_restart) == 32, "resilience.hold_restart is 32 bytes");
_Static_assert(sizeof(resilience_empty_machine) == 24, "resilience.empty_machine is 24 bytes");
_Static_assert(sizeof(resilience_restart_now) == 24, "resilience.restart_now is 24 bytes");
_Static_assert(sizeof(resilience_restart_done) == 32, "resilience.restart_done is 32 bytes");
_Static_assert(sizeof(resilience_hand_over) == 24, "resilience.hand_over is 24 bytes");
_Static_assert(sizeof(resilience_warned) == 48, "resilience.warned is 48 bytes");
_Static_assert(sizeof(resilience_over) == 48, "resilience.over is 48 bytes");

extern const ev_entry resilience_machine_seen_entry;
extern const ev_entry resilience_list_seen_entry;
extern const ev_entry resilience_copy_seen_entry;
extern const ev_entry resilience_tail_aside_entry;
extern const ev_entry resilience_act_unknown_entry;
extern const ev_entry resilience_event_aside_entry;
extern const ev_entry resilience_file_missing_entry;
extern const ev_entry resilience_files_seen_entry;
extern const ev_entry resilience_way_seen_entry;
extern const ev_entry resilience_outside_seen_entry;
extern const ev_entry resilience_restart_asked_entry;
extern const ev_entry resilience_machine_busy_entry;
extern const ev_entry resilience_hold_restart_entry;
extern const ev_entry resilience_empty_machine_entry;
extern const ev_entry resilience_restart_now_entry;
extern const ev_entry resilience_restart_done_entry;
extern const ev_entry resilience_hand_over_entry;
extern const ev_entry resilience_warned_entry;
extern const ev_entry resilience_over_entry;
extern const ev_catalog resilience_library;

#endif
