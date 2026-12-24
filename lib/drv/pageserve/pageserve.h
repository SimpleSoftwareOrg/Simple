#ifndef LIB_DRV_PAGESERVE_PAGESERVE_H
#define LIB_DRV_PAGESERVE_PAGESERVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/drv/webhead/webhead.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "lib/mod/signin/catalog/signin_catalog.h"

enum {
    PAGESERVE_CONNECTIONS = 8,
    PAGESERVE_BACKLOG = 16
};

enum {
    PAGESERVE_HEAD_MS = 10000,
    PAGESERVE_STALL_MS = 10000,
    PAGESERVE_ANSWER_MS = 30000,
    PAGESERVE_WORK_MS = 5000,
    PAGESERVE_DRAIN_MS = 2000,
    PAGESERVE_LISTEN_MS = 50,
    PAGESERVE_POLL_MS = 10,
    PAGESERVE_AWAKE_MS = 30000,
    PAGESERVE_WINDOW_MS = 60000
};

enum {
    PAGESERVE_LEAD_BYTES = 1536,
    PAGESERVE_TEXT_BYTES = 65536,
    PAGESERVE_SHELL_BYTES = 4096,
    PAGESERVE_AT_BYTES = 128,
    PAGESERVE_HOLDS_BYTES = 128,
    PAGESERVE_NAME_BYTES = 24,
    PAGESERVE_LINE_BYTES = 1024,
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
    PAGESERVE_FILES = 8,
    PAGESERVE_TROUBLES = 8
};

typedef enum pageserve_standing {
    PAGESERVE_NOBODY = 0,
    PAGESERVE_KNOWN,
    PAGESERVE_LEFT,
    PAGESERVE_PAUSED
} pageserve_standing;

typedef struct pageserve_person {
    uint32_t number;
    uint8_t standing;
    uint8_t reserved[3];
} pageserve_person;

typedef struct pageserve_ask {
    core_str_t at;
    core_str_t from;
    core_str_t holds;
    core_str_t email;
    pageserve_person person;
    uint16_t wide;
    uint8_t line;
    bool ground;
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
    PAGESERVE_FAILED
} pageserve_step;

typedef struct pageserve_asks {
    void *context;
    pageserve_person (*person)(void *context, core_str_t email);
    bool (*begin)(void *context, const pageserve_ask *ask);
    pageserve_step (*step)(void *context, core_buf_t *lines);
    void (*drop)(void *context);
    core_str_t (*page_name)(void *context);
    pageserve_read (*slowest_read)(void *context);
} pageserve_asks;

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
    pageserve_sink sink;
    pageserve_text shell;
    const pageserve_file *files;
    size_t file_count;
    const char *files_mark;
    int32_t base_offset_s;
} pageserve_config;

typedef enum pageserve_phase {
    PAGESERVE_FREE = 0,
    PAGESERVE_HEAD,
    PAGESERVE_WAITING,
    PAGESERVE_WORKING,
    PAGESERVE_SENDING,
    PAGESERVE_DRAINING
} pageserve_phase;

typedef struct pageserve_slot {
    uint64_t deadline_ms;
    uint64_t until_ms;
    pageserve_phase phase;
    bool signed_in;
    bool blocked;
    bool drain;
    size_t head_len;
    size_t lead_len;
    size_t lead_sent;
    const char *rest;
    size_t rest_len;
    uint16_t email_len;
    char email[EDGETOKEN_EMAIL_BYTES];
    unsigned char head[WEBHEAD_BYTES_MAX];
    char lead[PAGESERVE_LEAD_BYTES];
    char text[PAGESERVE_TEXT_BYTES];
} pageserve_slot;

typedef struct pageserve_work {
    _Alignas(16) unsigned char scratch[EDGETOKEN_SCRATCH_BYTES];
    edgetoken_result_t result;
} pageserve_work;

typedef struct pageserve {
    pageserve_config config;
    uint64_t starts;
    uint64_t ended_ms;
    size_t shell_len;
    char mark[PAGESERVE_MARK_SIGNS];
    char shell[PAGESERVE_SHELL_BYTES];
    pageserve_work work;
    pageserve_slot slots[PAGESERVE_CONNECTIONS];
} pageserve;

bool pageserve_init(pageserve *driver, const pageserve_config *config);
bool pageserve_listen(pageserve *driver, uint16_t *port);
drv pageserve_driver(pageserve *driver);
core_str_t pageserve_policy(void);

#endif
