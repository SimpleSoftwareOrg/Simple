#ifndef LIB_MOD_MEASURE_CATALOG_MEASURE_CATALOG_H
#define LIB_MOD_MEASURE_CATALOG_MEASURE_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    MEASURE_VERSION_BYTES = 32,
    MEASURE_LABEL_MOST = 64,
    MEASURE_FIGURES_MOST = 53,
    MEASURE_SCREEN_MOST = 80,
    MEASURE_ELEMENT_MOST = 80,
    MEASURE_BRAND_MOST = 32,
    MEASURE_NAME_MOST = 32,
    MEASURE_NOT_HAPPENED = -1,
    MEASURE_TAP_MOST_US = 600000000,
    MEASURE_VISIT_MOST_S = 86400
};

enum { MEASURE_FOLD_ONE = 1, MEASURE_FOLD_MEAN = 2, MEASURE_FOLD_MIN = 3, MEASURE_FOLD_MAX = 4 };

enum { MEASURE_RECEIVED = 1, MEASURE_SENT = 2 };

enum { MEASURE_ANSWERED = 1, MEASURE_FAILED = 2, MEASURE_UNANSWERED = 3, MEASURE_NOTHING_SENT = 4 };

enum { MEASURE_BEGINS = 1, MEASURE_ENDS = 2 };

enum {
    MEASURE_PLATFORM_OTHER = 0,
    MEASURE_PLATFORM_ANDROID = 1,
    MEASURE_PLATFORM_IOS = 2,
    MEASURE_PLATFORM_LINUX = 3,
    MEASURE_PLATFORM_MACOS = 4,
    MEASURE_PLATFORM_WINDOWS = 5
};

enum {
    MEASURE_BROWSER_OTHER = 0,
    MEASURE_BROWSER_CHROME = 1,
    MEASURE_BROWSER_EDGE = 2,
    MEASURE_BROWSER_FIREFOX = 3,
    MEASURE_BROWSER_SAFARI = 4,
    MEASURE_BROWSER_SAMSUNG = 5,
    MEASURE_BROWSER_NONE = 6
};

enum { MEASURE_VISIBLE = 1, MEASURE_USED = 2 };

enum {
    MEASURE_TAP_ON_NOTHING = 1,
    MEASURE_TAP_BESIDE = 2,
    MEASURE_TAP_WITHOUT_REACTION = 3,
    MEASURE_TAP_ANSWERED_LATE = 4,
    MEASURE_TAP_REPEATED = 5,
    MEASURE_TAP_OPENED_AND_CLOSED = 6,
    MEASURE_FORM_LEFT = 7
};

enum { MEASURE_LOST_BY_SENDER = 1, MEASURE_LOST_BY_HUB = 2, MEASURE_LOST_BY_FILE = 3 };

typedef struct measure_figure {
    int64_t figure;
} measure_figure;

typedef struct measure_source {
    uint32_t source;
    uint32_t machine;
    uint64_t starts;
    int64_t clock_us;
    uint8_t version[MEASURE_VERSION_BYTES];
    uint8_t label_bytes;
    uint8_t reserved[7];
} measure_source;

typedef struct measure_machine {
    uint32_t source;
    uint32_t span_ms;
    uint64_t known;
    uint32_t seen;
    uint8_t fold;
    uint8_t count;
    uint8_t reserved[10];
} measure_machine;

typedef struct measure_step {
    uint32_t source;
    uint16_t system;
    uint16_t kind;
    uint64_t seq;
    int64_t begin_us;
    uint64_t work_us;
    uint64_t wait_us;
    uint64_t longest_us;
    uint32_t steps;
    uint32_t records;
    uint32_t refused;
    uint8_t reserved[4];
} measure_step;

typedef struct measure_wire {
    uint32_t source;
    uint32_t press_number;
    uint64_t press_session;
    uint64_t connection;
    uint64_t line;
    int64_t at_us;
    uint16_t system;
    uint8_t way;
    uint8_t reserved[13];
} measure_wire;

typedef struct measure_tap {
    uint32_t source;
    uint32_t press_number;
    uint64_t press_session;
    int64_t reacted_us;
    int64_t sent_us;
    int64_t answered_us;
    int64_t drawn_us;
    uint8_t result;
    uint8_t screen_bytes;
    uint8_t element_bytes;
    uint8_t reserved[21];
} measure_tap;

typedef struct measure_visit {
    uint32_t source;
    uint8_t phase;
    uint8_t role;
    uint8_t platform;
    uint8_t browser;
    uint64_t visit;
    uint64_t mark;
    uint32_t length_s;
    uint16_t browser_version;
    uint16_t width_tens;
    uint16_t height_tens;
    uint8_t brand_bytes;
    uint8_t reserved[13];
} measure_visit;

typedef struct measure_seen {
    uint32_t source;
    uint32_t place;
    uint64_t visit;
    uint8_t what;
    uint8_t screen_bytes;
    uint8_t element_bytes;
    uint8_t reserved[13];
} measure_seen;

typedef struct measure_trouble {
    uint32_t source;
    uint32_t place;
    uint64_t visit;
    uint8_t what;
    uint8_t screen_bytes;
    uint8_t element_bytes;
    uint8_t touched;
    uint8_t reserved[12];
} measure_trouble;

typedef struct measure_count {
    uint32_t source;
    uint32_t span_ms;
    uint64_t cases;
    uint64_t total;
    uint8_t name_bytes;
    uint8_t reserved[7];
} measure_count;

typedef struct measure_lost {
    uint32_t source;
    uint8_t stage;
    uint8_t reserved[3];
    uint64_t dropped;
    uint64_t total;
} measure_lost;

typedef struct measure_closed {
    uint32_t source;
    uint8_t reserved[4];
    uint64_t records;
} measure_closed;

_Static_assert(sizeof(measure_figure) == 8, "a figure of measure.machine has 8 bytes");
_Static_assert(sizeof(measure_source) == 64, "measure.source has a 64-byte fixed part");
_Static_assert(sizeof(measure_machine) == 32, "measure.machine has a 32-byte fixed part");
_Static_assert(sizeof(measure_step) == 64, "measure.step has a 64-byte fixed part");
_Static_assert(sizeof(measure_wire) == 56, "measure.wire has a 56-byte fixed part");
_Static_assert(sizeof(measure_tap) == 72, "measure.tap has a 72-byte fixed part");
_Static_assert(sizeof(measure_visit) == 48, "measure.visit has a 48-byte fixed part");
_Static_assert(sizeof(measure_seen) == 32, "measure.seen has a 32-byte fixed part");
_Static_assert(sizeof(measure_trouble) == 32, "measure.trouble has a 32-byte fixed part");
_Static_assert(sizeof(measure_count) == 32, "measure.count has a 32-byte fixed part");
_Static_assert(sizeof(measure_lost) == 24, "measure.lost has a 24-byte fixed part");
_Static_assert(sizeof(measure_closed) == 16, "measure.closed has a 16-byte fixed part");

extern const ev_entry measure_source_entry;
extern const ev_entry measure_machine_entry;
extern const ev_entry measure_step_entry;
extern const ev_entry measure_wire_entry;
extern const ev_entry measure_tap_entry;
extern const ev_entry measure_visit_entry;
extern const ev_entry measure_seen_entry;
extern const ev_entry measure_trouble_entry;
extern const ev_entry measure_count_entry;
extern const ev_entry measure_lost_entry;
extern const ev_entry measure_closed_entry;
extern const ev_catalog measure_library;

#endif
