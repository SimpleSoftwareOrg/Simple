#ifndef LIB_DRV_MEDIASERVE_TESTS_PORTER_H
#define LIB_DRV_MEDIASERVE_TESTS_PORTER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/media/tests/mediakit.h"
#include "lib/drv/mediaserve/mediaserve.h"

enum {
    PORTER_INBOX = 4,
    PORTER_ITEMS = 4,
    PORTER_CLIENTS = 48,
    PORTER_HEAD_BYTES = 2048,
    PORTER_OUT_BYTES = 3 * 1024 * 1024,
    PORTER_STEP_BYTES = EV_MAX_EVENT_BYTES + 4096,
    PORTER_LISTENER_FD = 3,
    PORTER_FIRST_FD = 10,
    PORTER_CONTENT_BYTES = 3 * UPLOAD_PART_BYTES
};

enum { PORTER_PHOTO = 1, PORTER_VIDEO = 2, PORTER_EXPORT = 3, PORTER_LOST = 4, PORTER_UNMADE = 7, PORTER_SILENT = 8, PORTER_BROKEN = 9 };

enum { PORTER_PHOTO_BYTES = 3000, PORTER_VIDEO_BYTES = 2 * UPLOAD_PART_BYTES + 100, PORTER_EXPORT_BYTES = 700 };

enum {
    KIND_ASKED = EV_SCOPE_KINDS + 0,
    KIND_FINISHED = EV_SCOPE_KINDS + 2,
    KIND_ANSWER = EV_SCOPE_KINDS + 3,
    KIND_SERVE = EV_SCOPE_KINDS + 4,
    KIND_SENT = EV_SCOPE_KINDS + 5,
    KIND_REVOKED = EV_SCOPE_KINDS + 6,
    KIND_SWEEP = EV_SCOPE_KINDS + 7,
    KIND_RULE = EV_SCOPE_KINDS + 8
};

typedef struct porter_rule {
    uint64_t starts;
    uint64_t conn;
} porter_rule;

typedef struct porter_state {
    uint64_t asked;
    uint64_t exports;
    uint64_t sent;
    uint64_t sent_bytes;
    uint64_t last_conn;
    uint32_t last_number;
    uint32_t last_route;
    uint32_t last_outcome;
    uint32_t email_bytes;
    uint32_t case_id;
    uint64_t opens;
    uint64_t dones;
    uint64_t finished;
    uint64_t open_bytes;
    uint32_t open_kind;
    uint32_t open_scope;
    uint32_t finished_outcome;
    uint32_t finished_type;
    uint32_t finished_parts;
    uint32_t recorded;
    upload_hash last_hash;
} porter_state;

typedef enum porter_mood {
    PORTER_AGREES = 0,
    PORTER_REFUSES_OPEN = 1,
    PORTER_REFUSES_DONE = 2,
    PORTER_REFUSES_RECORD = 3,
    PORTER_BREAKS_OPEN = 4,
    PORTER_BREAKS_DONE = 5,
    PORTER_BREAKS_RECORD = 6
} porter_mood;

typedef struct porter_item {
    uint32_t number;
    uint32_t bytes;
    uint8_t type;
    uint8_t store;
    uint8_t parts;
    upload_hash hashes[3];
} porter_item;

typedef struct porter_client {
    unsigned char given[PORTER_HEAD_BYTES];
    size_t given_len;
    size_t taken;
    const unsigned char *more;
    size_t more_len;
    size_t out_len;
    size_t window;
    bool accepted;
    bool closed;
    bool gone;
} porter_client;

extern const ev_application porter_application;
extern porter_state porter_book;
extern porter_item porter_items[PORTER_ITEMS];
extern evhost porter_host;
extern mserve porter_driver;
extern unsigned char porter_content[PORTER_CONTENT_BYTES];
extern bool porter_wall_known;
extern bool porter_uploads;
extern porter_mood porter_mind;
extern upload_hash porter_used;
extern upload_hash porter_erased;

const plis_sys_t *porter_net(void);
void porter_net_reset(void);
porter_client *porter_connect(const unsigned char *bytes, size_t len);
const unsigned char *porter_out(const porter_client *client);
bool porter_says(const porter_client *client, const char *text);
size_t porter_body(const porter_client *client, const unsigned char **body);

bool porter_start(void);
bool porter_restart(void);
mserve_config porter_config(void);
void porter_turn(void);
void porter_turn_as(const drv_turn *turn);
bool porter_run(void);
bool porter_settle(uint32_t rounds);
void porter_wait(uint64_t millis);
bool porter_rule_push(uint64_t conn);
bool porter_sweep_push(uint64_t starts);
uint32_t porter_queued(void);
bool porter_log_dies(uint64_t step);

porter_client *porter_ask(const mediakit_head *spec);
porter_client *porter_post(const char *target, const char *body);
porter_client *porter_put(const char *target, const unsigned char *bytes, size_t len);
porter_client *porter_get(const char *target, const char *extra);
uint32_t porter_status(const porter_client *client);
uint32_t porter_number(const porter_client *client, const char *name);
porter_client *porter_settle_one(porter_client *client);
porter_client *porter_open(uint64_t bytes);
porter_client *porter_part(uint32_t upload, uint32_t part, size_t len);
porter_client *porter_done(uint32_t upload);
uint32_t porter_loaded(uint32_t bytes, uint32_t seed);
bool porter_holds(const porter_client *client, uint32_t number, uint32_t first, uint32_t bytes);

#endif
