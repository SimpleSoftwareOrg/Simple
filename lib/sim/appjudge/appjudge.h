#ifndef LIB_SIM_APPJUDGE_APPJUDGE_H
#define LIB_SIM_APPJUDGE_APPJUDGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/sim/hostsim/hostsim.h"

enum {
    APPJUDGE_CALLS = 128,
    APPJUDGE_PRESSES = 64,
    APPJUDGE_SELECTORS = 2048,
    APPJUDGE_REASONS = 32,
    APPJUDGE_WINDOW_BYTES = 262144,
    APPJUDGE_REST_MS = 3600000,
    APPJUDGE_NO_SYSTEM = 0xFFFF
};

_Static_assert(APPJUDGE_WINDOW_BYTES >= RAWFILE_MAX_RECORD_BYTES, "the window holds the longest record");

typedef enum appjudge_rule {
    APPJUDGE_NEVER_QUIET = 0,
    APPJUDGE_TOO_MANY_EVENTS,
    APPJUDGE_BUSY_AT_REST,
    APPJUDGE_GROWS,
    APPJUDGE_OTHER_REPLAY,
    APPJUDGE_OTHER_AFTER_RESTART,
    APPJUDGE_NO_END,
    APPJUDGE_RULES
} appjudge_rule;

typedef enum appjudge_state { APPJUDGE_NEVER_LOOKED = 0, APPJUDGE_HOLDS, APPJUDGE_BROKEN } appjudge_state;

typedef struct appjudge_limit {
    appjudge_rule rule;
    uint32_t most;
    const char *reason;
} appjudge_limit;

typedef struct appjudge_unseen {
    const char *selector;
    const char *reason;
} appjudge_unseen;

typedef struct appjudge_config {
    const ev_application *application;
    const appjudge_limit *limits;
    const appjudge_unseen *unseen;
    uint32_t limit_count;
    uint32_t unseen_count;
} appjudge_config;

typedef struct appjudge_place {
    uint64_t step;
    uint64_t seq;
    uint64_t value;
    const char *what;
    uint32_t system;
    uint32_t reserved;
} appjudge_place;

typedef struct appjudge_row {
    const char *name;
    const char *reason;
    uint32_t limit;
    appjudge_state state;
    uint64_t looked;
    uint64_t passed_over;
    const char *why;
    uint64_t broken;
    uint64_t most;
    appjudge_place first;
} appjudge_row;

typedef struct appjudge_reason {
    const char *why;
    uint64_t count;
} appjudge_reason;

typedef struct appjudge_press {
    uint64_t seq;
    uint64_t conn;
    uint32_t system;
    uint32_t reserved;
} appjudge_press;

typedef struct appjudge_call {
    uint64_t seq;
    int64_t due_us;
    uint32_t call;
    uint16_t service;
    uint16_t system;
    uint32_t scope;
    uint32_t reserved;
} appjudge_call;

typedef struct appjudge_note {
    uint64_t digest;
    uint64_t bytes;
    const char *why;
    appjudge_place lost;
    bool held;
    bool started;
    bool calls_open;
    uint8_t reserved[5];
} appjudge_note;

typedef struct appjudge_rounding {
    uint64_t bytes;
    uint32_t count;
    uint32_t longer;
    bool open;
    uint8_t reserved[7];
} appjudge_rounding;

typedef struct appjudge {
    const ev_application *application;
    appjudge_row rows[APPJUDGE_RULES];
    appjudge_reason reasons[APPJUDGE_REASONS];
    uint64_t offset;
    uint64_t step;
    uint64_t records;
    uint64_t others;
    uint64_t visitor;
    appjudge_press presses[APPJUDGE_PRESSES];
    appjudge_call calls[APPJUDGE_CALLS];
    appjudge_note note;
    appjudge_rounding round;
    uint32_t press_count;
    uint32_t call_count;
    uint32_t visitors;
    uint32_t origin;
    uint64_t digest_at;
    uint64_t digests[APPJUDGE_SELECTORS];
    uint64_t noted[APPJUDGE_SELECTORS];
    uint8_t marks[APPJUDGE_SELECTORS];
    bool unseen[APPJUDGE_SELECTORS];
    bool digested;
    bool counting;
    bool cut;
    bool visiting;
    bool on_socket;
    uint64_t window_at;
    size_t window_held;
    _Alignas(16) unsigned char window[APPJUDGE_WINDOW_BYTES];
} appjudge;

__attribute__((warn_unused_result)) bool appjudge_init(appjudge *judge, const appjudge_config *config);

__attribute__((warn_unused_result)) bool appjudge_begin(appjudge *judge, hostsim *sim);
__attribute__((warn_unused_result)) int32_t appjudge_end(appjudge *judge, hostsim *sim);
__attribute__((warn_unused_result)) int32_t appjudge_rest(appjudge *judge, hostsim *sim);

__attribute__((warn_unused_result)) uint32_t appjudge_press_count(const appjudge *judge);
__attribute__((warn_unused_result)) const appjudge_press *appjudge_press_at(const appjudge *judge, uint32_t index);
__attribute__((warn_unused_result)) bool appjudge_pressed(appjudge *judge, const appjudge_press *press, core_str_t lines);

void appjudge_rounds(appjudge *judge, core_str_t screen);
__attribute__((warn_unused_result)) bool appjudge_round(appjudge *judge, core_str_t screen);

__attribute__((warn_unused_result)) bool appjudge_visit(appjudge *judge, hostsim *sim);
__attribute__((warn_unused_result)) bool appjudge_screen(appjudge *judge, hostsim *sim, core_str_t screen);
__attribute__((warn_unused_result)) bool appjudge_back(appjudge *judge, hostsim *sim, core_str_t screen);

__attribute__((warn_unused_result)) int32_t appjudge_stop(appjudge *judge, hostsim *sim);
__attribute__((warn_unused_result)) bool appjudge_replay(appjudge *judge, hostsim *sim);

__attribute__((warn_unused_result)) const appjudge_row *appjudge_row_of(const appjudge *judge, appjudge_rule rule);
__attribute__((warn_unused_result)) const appjudge_reason *appjudge_reason_at(const appjudge *judge, uint32_t index);
__attribute__((warn_unused_result)) uint32_t appjudge_broken(const appjudge *judge);

#endif
