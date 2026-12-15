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
    PORTER_FIRST_FD = 10
};

enum { PORTER_PHOTO = 1, PORTER_VIDEO = 2, PORTER_EXPORT = 3, PORTER_LOST = 4, PORTER_SILENT = 8, PORTER_BROKEN = 9 };

enum { PORTER_PHOTO_BYTES = 3000, PORTER_VIDEO_BYTES = 2 * UPLOAD_PART_BYTES + 100, PORTER_EXPORT_BYTES = 700 };

enum {
    KIND_ASKED = EV_SCOPE_KINDS + 0,
    KIND_ANSWER = EV_SCOPE_KINDS + 3,
    KIND_SERVE = EV_SCOPE_KINDS + 4,
    KIND_SENT = EV_SCOPE_KINDS + 5,
    KIND_REVOKED = EV_SCOPE_KINDS + 6,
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
    uint32_t last_outcome;
    uint32_t email_bytes;
    uint32_t reserved;
} porter_state;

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
extern bool porter_wall_known;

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
uint32_t porter_queued(void);

porter_client *porter_ask(const mediakit_head *spec);
porter_client *porter_get(const char *target, const char *extra);
bool porter_holds(const porter_client *client, uint32_t number, uint32_t first, uint32_t bytes);

#endif
