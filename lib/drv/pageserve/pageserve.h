#ifndef LIB_DRV_PAGESERVE_PAGESERVE_H
#define LIB_DRV_PAGESERVE_PAGESERVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/drv/pageserve/felt/pageserve_given.h"
#include "lib/drv/pageserve/target/pageserve_target.h"
#include "lib/drv/webhead/webhead.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/fmt/pressbody/pressbody.h"

enum {
    PAGESERVE_CONNECTIONS = 8,
    PAGESERVE_BACKLOG = 16,
    PAGESERVE_PRESS_PLACES = 2,
    PAGESERVE_PRESS_BODY_MAX = 1024
};

enum {
    PAGESERVE_HEAD_MS = 10000,
    PAGESERVE_STALL_MS = 10000,
    PAGESERVE_ANSWER_MS = 30000,
    PAGESERVE_WORK_MS = 5000,
    PAGESERVE_BODY_MS = 5000,
    PAGESERVE_DRAIN_MS = 2000,
    PAGESERVE_LISTEN_MS = 50,
    PAGESERVE_POLL_MS = 10,
    PAGESERVE_AGAIN_MS = 10,
    PAGESERVE_AWAKE_MS = 30000,
    PAGESERVE_WINDOW_MS = 60000
};

enum {
    PAGESERVE_LEAD_BYTES = 1536,
    PAGESERVE_TEXT_BYTES = 65536,
    PAGESERVE_SHELL_BYTES = 4096,
    PAGESERVE_NAME_BYTES = 24,
    PAGESERVE_LINE_BYTES = 1536,
    PAGESERVE_MARK_SIGNS = 12
};

enum {
    PAGESERVE_PERSONS = 32,
    PAGESERVE_LOOKS = 30,
    PAGESERVE_CHANGES = 90,
    PAGESERVE_RECEIPTS = 60,
    PAGESERVE_PICTURES = 200
};

enum {
    PAGESERVE_VIEWER_LOOKS = 10,
    PAGESERVE_VIEWER_OTHERS = 60,
    PAGESERVE_VIEWER_CONNECTIONS = 4,
    PAGESERVE_VIEWER_NAME_BYTES = EDGETOKEN_CLIENT_ID_BYTES - 1
};

enum {
    PAGESERVE_FILES = 8,
    PAGESERVE_NAMES = 32,
    PAGESERVE_NIGHT_PEOPLE = 128
};

typedef enum pageserve_standing {
    PAGESERVE_NOBODY = 0,
    PAGESERVE_KNOWN,
    PAGESERVE_LEFT,
    PAGESERVE_PAUSED,
    PAGESERVE_VIEWER
} pageserve_standing;

typedef struct pageserve_person {
    uint32_t number;
    uint8_t standing;
    uint8_t reserved[3];
    uint64_t mark;
} pageserve_person;

typedef struct pageserve_ask {
    core_str_t address;
    core_str_t from;
    core_str_t holds;
    core_str_t was;
    core_str_t email;
    pageserve_person person;
    uint16_t wide;
    uint8_t line;
    bool ground;
    bool emoji;
    int64_t now_utc;
    uint64_t starts;
    uint64_t counter;
} pageserve_ask;

typedef struct pageserve_read {
    core_str_t name;
    uint32_t micros;
} pageserve_read;

typedef enum pageserve_step {
    PAGESERVE_MORE = 0,
    PAGESERVE_DONE,
    PAGESERVE_FAILED,
    PAGESERVE_WAITS
} pageserve_step;

typedef struct pageserve_asks {
    void *context;
    pageserve_person (*person)(void *context, core_str_t email);
    bool (*begin)(void *context, const pageserve_ask *ask);
    pageserve_step (*step)(void *context, core_buf_t *lines);
    void (*drop)(void *context);
    core_str_t (*page_name)(void *context);
    pageserve_read (*slowest_read)(void *context);
    void (*turn_to)(void *context, uint32_t place);
    bool marks;
    uint32_t places;
} pageserve_asks;

typedef struct pageserve_press_handle {
    uint64_t ticket;
    uint32_t person;
    uint32_t place;
} pageserve_press_handle;

typedef struct pageserve_press_answer {
    pageserve_press_handle handle;
    core_buf_t *text;
} pageserve_press_answer;

typedef struct pageserve_press {
    pageserve_press_handle handle;
    core_str_t tap;
    core_str_t thing;
    core_str_t seen;
    core_str_t fields;
    core_str_t email;
    int64_t now_utc;
    uint64_t now_ms;
    uint64_t starts;
    pageserve_person person;
    pressbody_form form;
    uint8_t number[PRESSBODY_NUMBER_BYTES];
    uint8_t who[PRESSBODY_WHO_BYTES];
    uint8_t has_who;
    uint8_t reserved[3];
} pageserve_press;

typedef struct pageserve_presses {
    void *context;
    bool (*begin)(void *context, const pageserve_press *press);
    pageserve_step (*step)(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer);
    void (*drop)(void *context, const pageserve_press_handle *handle);
} pageserve_presses;

typedef struct pageserve_file {
    const char *name;
    const char *type;
    const unsigned char *bytes;
    size_t len;
} pageserve_file;

typedef struct pageserve_text {
    const unsigned char *bytes;
    size_t len;
} pageserve_text;

typedef struct pageserve_signin {
    webhead_site site;
    void *context;
    const signin_store *(*keys)(void *context);
} pageserve_signin;

typedef struct pageserve_sink {
    void *context;
    void (*say)(void *context, bool error, core_str_t line);
} pageserve_sink;

typedef struct pageserve_config {
    evhost *host;
    plis_t *listener;
    ports_clock_t mono;
    ports_wall_t wall;
    pageserve_signin signin;
    pageserve_asks asks;
    pageserve_presses presses;
    pageserve_sink sink;
    pageserve_text shell;
    const pageserve_file *files;
    size_t file_count;
    const char *files_mark;
    int32_t base_offset_s;
} pageserve_config;

typedef enum pageserve_kind {
    PAGESERVE_KIND_LOOK = 0,
    PAGESERVE_KIND_CHANGE,
    PAGESERVE_KIND_RECEIPT,
    PAGESERVE_KIND_PICTURE,
    PAGESERVE_KINDS
} pageserve_kind;

typedef struct pageserve_counter {
    uint32_t number;
    bool used;
    uint16_t first[PAGESERVE_KINDS];
    uint16_t count[PAGESERVE_KINDS];
    uint64_t stamps[PAGESERVE_LOOKS + PAGESERVE_CHANGES + PAGESERVE_RECEIPTS + PAGESERVE_PICTURES];
} pageserve_counter;

typedef enum pageserve_phase {
    PAGESERVE_FREE = 0,
    PAGESERVE_HEAD,
    PAGESERVE_PRESS_BODY,
    PAGESERVE_WAITING,
    PAGESERVE_WORKING,
    PAGESERVE_SENDING,
    PAGESERVE_DRAINING
} pageserve_phase;

typedef struct pageserve_slot {
    uint64_t deadline_ms;
    uint64_t until_ms;
    uint64_t order;
    uint64_t again_ms;
    int64_t now_utc;
    uint64_t began_ms;
    uint64_t number;
    uint32_t outside_ms;
    uint32_t work_ms;
    uint32_t place;
    pageserve_phase phase;
    pageserve_person person;
    pageserve_target target;
    core_buf_t lines;
    bool signed_in;
    bool blocked;
    bool drain;
    bool press;
    size_t head_len;
    size_t lead_len;
    size_t lead_sent;
    const unsigned char *rest;
    size_t rest_len;
    uint16_t email_len;
    char email[EDGETOKEN_EMAIL_BYTES];
    unsigned char head[WEBHEAD_BYTES_MAX];
    char lead[PAGESERVE_LEAD_BYTES];
    char text[PAGESERVE_TEXT_BYTES + 1];
} pageserve_slot;

typedef struct pageserve_name {
    char text[PAGESERVE_NAME_BYTES];
    size_t len;
} pageserve_name;

typedef struct pageserve_page_looks {
    pageserve_name name;
    uint32_t looks;
} pageserve_page_looks;

typedef struct pageserve_hour {
    uint64_t number;
    pageserve_page_looks pages[PAGESERVE_NAMES];
    uint32_t page_count;
    uint32_t others;
    uint32_t troubles[PAGESERVE_TROUBLES];
    pageserve_name slow_page;
    pageserve_name slow_read;
    uint32_t slow_page_ms;
    uint32_t slow_read_us;
    uint32_t failed;
    uint32_t limited;
    uint32_t viewed;
} pageserve_hour;

typedef struct pageserve_night {
    int32_t number;
    uint32_t people_count;
    uint32_t phone;
    uint32_t wide;
    uint32_t presses;
    uint32_t people[PAGESERVE_NIGHT_PEOPLE];
} pageserve_night;

typedef struct pageserve_viewer {
    uint64_t looks[PAGESERVE_VIEWER_LOOKS];
    uint64_t others[PAGESERVE_VIEWER_OTHERS];
    uint32_t look_next;
    uint32_t other_next;
} pageserve_viewer;

typedef struct pageserve_work {
    _Alignas(16) unsigned char scratch[EDGETOKEN_SCRATCH_BYTES];
    edgetoken_result_t result;
} pageserve_work;

typedef struct pageserve_press_room {
    size_t body_len;
    size_t body_got;
    pageserve_press_handle handle;
    uint32_t connection;
    pressbody parsed;
    bool used;
    uint8_t reserved[3];
    unsigned char body[PAGESERVE_PRESS_BODY_MAX];
} pageserve_press_room;

typedef struct pageserve {
    pageserve_config config;
    uint64_t starts;
    uint64_t ended_ms;
    uint64_t looks;
    uint64_t slow_told_ms;
    uint64_t slow_minute_ms;
    uint32_t slow_lines;
    uint32_t slow_left_out;
    uint32_t outside_ms;
    pageserve_hour hour;
    pageserve_night night;
    char line[PAGESERVE_LINE_BYTES];
    size_t shell_len;
    bool listening;
    bool press_turn;
    bool low_space;
    bool shut;
    char mark[PAGESERVE_MARK_SIGNS];
    char shell[PAGESERVE_SHELL_BYTES];
    pageserve_work work;
    pageserve_viewer viewer;
    pageserve_given given;
    pageserve_counter counters[PAGESERVE_PERSONS];
    pageserve_press_room press_rooms[PAGESERVE_PRESS_PLACES];
    pageserve_slot slots[PAGESERVE_CONNECTIONS];
} pageserve;

__attribute__((warn_unused_result)) bool pageserve_init(pageserve *driver, const pageserve_config *config);
__attribute__((warn_unused_result)) bool pageserve_listen(pageserve *driver, uint16_t *port);
__attribute__((warn_unused_result)) drv pageserve_driver(pageserve *driver);
__attribute__((warn_unused_result)) drv_open pageserve_still_open(const pageserve *driver);
void pageserve_take_over(pageserve *driver, drv_open left);
__attribute__((warn_unused_result)) core_str_t pageserve_policy(void);

#endif
