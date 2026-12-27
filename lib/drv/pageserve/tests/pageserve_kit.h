#ifndef LIB_DRV_PAGESERVE_TESTS_PAGESERVE_KIT_H
#define LIB_DRV_PAGESERVE_TESTS_PAGESERVE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/pageserve/pageserve.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/sim/simfs/simfs.h"

enum {
    PAGESERVE_KIT_NOW = 1800000000,
    PAGESERVE_KIT_CLIENTS = 96,
    PAGESERVE_KIT_GIVEN = 12288,
    PAGESERVE_KIT_TAKEN = 73728,
    PAGESERVE_KIT_LINES = 32768,
    PAGESERVE_KIT_ORDER = 256
};

typedef struct pageserve_kit_client {
    unsigned char given[PAGESERVE_KIT_GIVEN];
    size_t given_len;
    size_t taken;
    char output[PAGESERVE_KIT_TAKEN];
    size_t out_len;
    size_t window;
    bool accepted;
    bool closed;
    bool gone;
} pageserve_kit_client;

typedef struct pageserve_kit_ask {
    const char *method;
    const char *target;
    const char *origin;
    const char *fetch_site;
    const char *token;
    const char *extra;
    const char *host;
} pageserve_kit_ask;

typedef struct pageserve_kit_place {
    uint32_t steps;
    uint32_t waits;
    char address[PAGESERVE_AT_BYTES + 1];
} pageserve_kit_place;

typedef struct pageserve_kit_club {
    pageserve_kit_place places[PAGESERVE_CONNECTIONS];
    uint32_t place;
    uint32_t slow_steps;
    uint32_t turned;
    pageserve_person person;
    bool refuses;
    uint32_t steps_needed;
    uint32_t step_ms;
    size_t step_bytes;
    pageserve_step ends;
    const char *page;
    pageserve_read read;
    uint32_t persons;
    uint32_t begins;
    uint32_t steps;
    uint32_t drops;
    uint32_t dropped;
    pageserve_ask ask;
    char address[PAGESERVE_AT_BYTES + 1];
    char from[PAGESERVE_AT_BYTES + 1];
    char holds[PAGESERVE_HOLDS_BYTES + 1];
    char email[EDGETOKEN_EMAIL_BYTES + 1];
    char order[PAGESERVE_KIT_ORDER];
    uint32_t order_len;
} pageserve_kit_club;

extern const char pageserve_kit_origin[];
extern pageserve pageserve_kit_driver;
extern evhost pageserve_kit_host;
extern signin_store pageserve_kit_keys;
extern bool pageserve_kit_wall_known;
extern int32_t pageserve_kit_backlog;
extern pageserve_kit_club pageserve_kit_asked;
extern pageserve_kit_client pageserve_kit_clients[PAGESERVE_KIT_CLIENTS];

pageserve_asks pageserve_kit_asks(void);
void pageserve_kit_asks_reset(void);
void pageserve_kit_open_places(uint32_t places);

pageserve_config pageserve_kit_config(void);
bool pageserve_kit_start(void);
bool pageserve_kit_restart(void);
extern bool pageserve_kit_low_space;
void pageserve_kit_turn_away(uint32_t away_ms);
void pageserve_kit_turn_outside(uint32_t outside_ms);
void pageserve_kit_turns(uint32_t rounds);
void pageserve_kit_wait(uint64_t millis);
uint32_t pageserve_kit_idle(void);
void pageserve_kit_say(void *context, bool error, core_str_t line);
const char *pageserve_kit_lines(void);
void pageserve_kit_lines_reset(void);

const plis_sys_t *pageserve_kit_net(void);
void pageserve_kit_net_reset(void);
void pageserve_kit_net_forget(void);
pageserve_kit_client *pageserve_kit_connect(const void *bytes, size_t len);
bool pageserve_kit_feed(pageserve_kit_client *client, const void *bytes, size_t len);

const char *pageserve_kit_token(const char *name);
pageserve_kit_ask pageserve_kit_get(const char *target);
size_t pageserve_kit_write_ask(const pageserve_kit_ask *ask, char *out, size_t capacity);
pageserve_kit_client *pageserve_kit_send(const pageserve_kit_ask *ask);
uint32_t pageserve_kit_status(const pageserve_kit_client *client);
uint32_t pageserve_kit_told(const pageserve_kit_ask *ask);
uint32_t pageserve_kit_told_look(const char *query);
pageserve_kit_client *pageserve_kit_look(const char *address);
uint32_t pageserve_kit_told_target(const char *target);
core_str_t pageserve_kit_head(const pageserve_kit_client *client);
core_str_t pageserve_kit_body(const pageserve_kit_client *client);
bool pageserve_kit_body_is(const pageserve_kit_client *client, const char *text);
bool pageserve_kit_says(const pageserve_kit_client *client, const char *text);
uint32_t pageserve_kit_open_slots(void);
bool pageserve_kit_slots_clean(void);

#endif
