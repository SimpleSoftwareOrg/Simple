#ifndef LIB_DRV_USEKEY_USEKEY_H
#define LIB_DRV_USEKEY_USEKEY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/edge/usemark/usemark.h"
#include "lib/io/qmp/qmp_io.h"

enum {
    USEKEY_DAY_S = 86400,
    USEKEY_OLD_S = 600,
    USEKEY_FIRST_WAIT_MS = 1000,
    USEKEY_LAST_WAIT_MS = 60000,
    USEKEY_LINE_BYTES = 96,
    USEKEY_HEARD_BYTES = 64,
    USEKEY_SLOTS = 2
};

typedef enum usekey_place {
    USEKEY_PLACE_MISSING = 0,
    USEKEY_PLACE_GOOD,
    USEKEY_PLACE_OPEN
} usekey_place;

typedef enum usekey_why {
    USEKEY_NO_GATE = 0,
    USEKEY_FINE,
    USEKEY_NOT_PRIVATE,
    USEKEY_NO_RANDOM,
    USEKEY_NO_TIME,
    USEKEY_BAD_ANSWER,
    USEKEY_WHYS
} usekey_why;

typedef enum usekey_state {
    USEKEY_EMPTY = 0,
    USEKEY_MADE,
    USEKEY_SENT,
    USEKEY_TOLD
} usekey_state;

typedef struct usekey_guard {
    usekey_place (*look)(void *context, const char *place);
    bool (*is_ours)(void *context, int32_t descriptor);
    void *context;
} usekey_guard;

extern const usekey_guard usekey_guard_real;

typedef struct usekey_say_ops {
    void (*say)(void *context, core_str_t line);
} usekey_say_ops;

typedef struct usekey_settings {
    uint32_t application;
    uint32_t build;
    const char *place;
    ports_random_t random;
    const qmp_sys *sys;
    void *sys_context;
    const usekey_guard *guard;
    const usekey_say_ops *say;
    void *say_context;
} usekey_settings;

typedef struct usekey_time {
    uint64_t steady_ms;
    int64_t utc_s;
} usekey_time;

typedef struct usekey_person {
    uint32_t person;
    uint8_t person_class;
    uint8_t role;
    uint8_t sort;
    uint8_t word;
} usekey_person;

typedef struct usekey_slot {
    uint8_t key[USEMARK_KEY_BYTES];
    uint32_t day;
    usekey_state state;
} usekey_slot;

typedef struct usekey {
    usekey_settings settings;
    qmp_io line;
    usekey_slot slots[USEKEY_SLOTS];
    uint64_t now_ms;
    uint64_t try_at_ms;
    size_t written;
    size_t sent;
    uint32_t wait_ms;
    uint32_t day;
    uint32_t telling;
    usekey_why why;
    bool is_on;
    bool has_day;
    char text[USEKEY_LINE_BYTES];
    char heard[USEKEY_HEARD_BYTES];
    uint8_t reserved[6];
} usekey;

__attribute__((warn_unused_result)) bool usekey_init(usekey *key, const usekey_settings *settings);
void usekey_turn(usekey *key, usekey_time now);
__attribute__((warn_unused_result)) uint8_t usekey_ticket(const usekey *key, const usekey_person *person, char text[USEMARK_TICKET_SIGNS]);
__attribute__((warn_unused_result)) usekey_why usekey_why_of(const usekey *key);
void usekey_close(usekey *key);

#endif
