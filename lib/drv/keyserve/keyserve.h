#ifndef LIB_DRV_KEYSERVE_KEYSERVE_H
#define LIB_DRV_KEYSERVE_KEYSERVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/drv/webhead/webhead.h"
#include "lib/fmt/keybook/keybook.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "lib/mod/signin/catalog/signin_catalog.h"

enum {
    KEYSERVE_CONNECTIONS = 4,
    KEYSERVE_HEAD_MS = 10000,
    KEYSERVE_BODY_MS = 10000,
    KEYSERVE_STALL_MS = 10000,
    KEYSERVE_ANSWER_MS = 30000,
    KEYSERVE_DRAIN_MS = 2000,
    KEYSERVE_LISTEN_MS = 50,
    KEYSERVE_POLL_MS = 10
};

enum {
    KEYSERVE_BODY_BYTES = KEYBOOK_VALUE_MAX,
    KEYSERVE_LEAD_BYTES = 1024,
    KEYSERVE_TEXT_BYTES = 40960,
    KEYSERVE_ADDRESS_BYTES = 256,
    KEYSERVE_EVENT_BYTES = 320,
    KEYSERVE_LINE_BYTES = 256,
    KEYSERVE_ROOM_BYTES = 188480
};

enum { KEYSERVE_RUN_BYTES = 16, KEYSERVE_RUN_SIGNS = 32 };

enum { KEYSERVE_PERSONS = 8, KEYSERVE_CHANGES = 10, KEYSERVE_REFUSALS = 30, KEYSERVE_WINDOW_MS = 600000 };

typedef enum keyserve_action {
    KEYSERVE_ACTION_SET = 1,
    KEYSERVE_ACTION_BACK = 2,
    KEYSERVE_ACTION_REMOVED = 3,
    KEYSERVE_ACTION_FOUND_AT_START = 5,
    KEYSERVE_ACTION_MISSING_AT_START = 6
} keyserve_action;

typedef struct keyserve_news {
    int64_t at_utc;
    uint32_t change;
    uint32_t person;
    uint32_t number;
    keyserve_action action;
    bool is_set;
    bool has_previous;
    uint8_t fingerprint[KEYBOOK_FINGERPRINT_BYTES];
} keyserve_news;

typedef struct keyserve_asks_ops {
    uint32_t (*owner)(const void *context, core_str_t email);
    uint32_t (*known)(const void *context, uint32_t number);
    core_str_t (*page)(const void *context);
} keyserve_asks_ops;

typedef struct keyserve_asks {
    const void *context;
    const keyserve_asks_ops *ops;
} keyserve_asks;

typedef struct keyserve_events_ops {
    uint32_t (*changed)(const keyserve_news *news, unsigned char *bytes, uint32_t capacity);
    uint32_t (*page)(core_str_t address, unsigned char *bytes, uint32_t capacity);
    bool (*valid)(uint16_t kind, const unsigned char *bytes, uint32_t len);
} keyserve_events_ops;

typedef struct keyserve_events {
    uint16_t system;
    uint16_t changed_kind;
    uint16_t page_kind;
    uint16_t reserved;
    const keyserve_events_ops *ops;
} keyserve_events;

typedef struct keyserve_signin {
    webhead_site site;
    void *context;
    const signin_store *(*keys)(void *context);
} keyserve_signin;

typedef struct keyserve_text {
    const unsigned char *bytes;
    size_t len;
} keyserve_text;

typedef struct keyserve_row {
    const keybook_rule *rule;
    keybook_fact fact;
    bool found;
} keyserve_row;

typedef struct keyserve_view {
    core_str_t email;
    core_str_t run;
    uint32_t person;
    bool again;
    const keyserve_row *rows;
    size_t row_count;
    void *room;
    size_t room_bytes;
} keyserve_view;

typedef struct keyserve_screen {
    const void *context;
    bool (*write)(const void *context, const keyserve_view *view, core_buf_t *text);
} keyserve_screen;

typedef struct keyserve_sink {
    void *context;
    void (*say)(void *context, bool error, core_str_t line);
} keyserve_sink;

typedef struct keyserve_config {
    evhost *host;
    plis_t *listener;
    secrets *store;
    const keybook_rule *rules;
    size_t rule_count;
    ports_clock_t mono;
    ports_wall_t wall;
    ports_random_t random;
    keyserve_signin signin;
    keyserve_asks asks;
    keyserve_events events;
    keyserve_sink sink;
    keyserve_text page;
    keyserve_text script;
    keyserve_text style;
    keyserve_screen screen;
    keyserve_text shell;
} keyserve_config;

typedef enum keyserve_phase {
    KEYSERVE_FREE = 0,
    KEYSERVE_HEAD = 1,
    KEYSERVE_BODY = 2,
    KEYSERVE_SENDING = 3,
    KEYSERVE_DRAINING = 4
} keyserve_phase;

typedef enum keyserve_route {
    KEYSERVE_ROUTE_NONE = 0,
    KEYSERVE_ROUTE_PAGE = 1,
    KEYSERVE_ROUTE_SCRIPT = 2,
    KEYSERVE_ROUTE_STYLE = 3,
    KEYSERVE_ROUTE_LIST = 4,
    KEYSERVE_ROUTE_SET = 5,
    KEYSERVE_ROUTE_BACK = 6,
    KEYSERVE_ROUTE_REMOVE = 7,
    KEYSERVE_ROUTE_SCREEN = 8,
    KEYSERVE_ROUTE_SCREEN_AGAIN = 9,
    KEYSERVE_ROUTE_SHELL = 10
} keyserve_route;

typedef struct keyserve_address {
    keyserve_route route;
    uint32_t number;
    uint32_t change;
    char run[KEYSERVE_RUN_SIGNS];
} keyserve_address;

typedef struct keyserve_slot {
    uint64_t deadline_ms;
    uint64_t until_ms;
    keyserve_phase phase;
    keyserve_address address;
    uint32_t person;
    uint16_t email_len;
    bool blocked;
    bool drain;
    bool logged;
    bool unsure;
    size_t head_len;
    size_t body_len;
    size_t received;
    size_t lead_len;
    size_t lead_sent;
    const char *rest;
    size_t rest_len;
    char email[EDGETOKEN_EMAIL_BYTES];
    char body[KEYSERVE_BODY_BYTES];
    unsigned char head[WEBHEAD_BYTES_MAX];
    char lead[KEYSERVE_LEAD_BYTES];
    char text[KEYSERVE_TEXT_BYTES];
} keyserve_slot;

typedef struct keyserve_ring {
    uint64_t stamps[KEYSERVE_REFUSALS];
    uint32_t first;
    uint32_t count;
} keyserve_ring;

typedef struct keyserve_rate {
    uint32_t person;
    keyserve_ring changes;
    keyserve_ring refusals;
} keyserve_rate;

typedef struct keyserve_opening {
    size_t cursor;
    bool missing_told;
    bool settled;
} keyserve_opening;

typedef struct keyserve_work {
    _Alignas(16) unsigned char scratch[EDGETOKEN_SCRATCH_BYTES];
    edgetoken_result_t result;
} keyserve_work;

typedef struct keyserve {
    keyserve_config config;
    uint64_t starts;
    keyserve_opening opening;
    bool low_space;
    bool shut;
    size_t address_len;
    char address[KEYSERVE_ADDRESS_BYTES];
    char run[KEYSERVE_RUN_SIGNS];
    drv_inlet inlet;
    unsigned char held[KEYSERVE_EVENT_BYTES];
    uint32_t event_len;
    unsigned char event[KEYSERVE_EVENT_BYTES];
    keyserve_rate rates[KEYSERVE_PERSONS];
    keyserve_work work;
    keyserve_row rows[KEYBOOK_KEYS];
    _Alignas(16) unsigned char room[KEYSERVE_ROOM_BYTES];
    keyserve_slot slots[KEYSERVE_CONNECTIONS];
} keyserve;

_Static_assert(KEYSERVE_CHANGES <= KEYSERVE_REFUSALS, "one ring holds either count");
_Static_assert(KEYSERVE_RUN_SIGNS == 2 * KEYSERVE_RUN_BYTES, "a run is written in hex");

__attribute__((warn_unused_result)) bool keyserve_init(keyserve *driver, const keyserve_config *config);
__attribute__((warn_unused_result)) bool keyserve_listen(keyserve *driver, uint16_t *port);
__attribute__((warn_unused_result)) drv keyserve_driver(keyserve *driver);
__attribute__((warn_unused_result)) drv_open keyserve_still_open(const keyserve *driver);
void keyserve_take_over(keyserve *driver, drv_open left);

#endif
