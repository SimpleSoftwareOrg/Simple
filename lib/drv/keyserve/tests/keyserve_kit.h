#ifndef LIB_DRV_KEYSERVE_TESTS_KEYSERVE_KIT_H
#define LIB_DRV_KEYSERVE_TESTS_KEYSERVE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/keyserve/keyserve.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/sim/simfs/simfs.h"

enum {
    KEYSERVE_KIT_NBF = 1765000000,
    KEYSERVE_KIT_EXP = KEYSERVE_KIT_NBF + 3600,
    KEYSERVE_KIT_NOW = KEYSERVE_KIT_NBF + 200,
    KEYSERVE_KIT_CLIENTS = 64,
    KEYSERVE_KIT_GIVEN = 12288,
    KEYSERVE_KIT_TAKEN = 49152,
    KEYSERVE_KIT_SEEN = 64,
    KEYSERVE_KIT_LINES = 16384,
    KEYSERVE_KIT_INBOX = 4,
    KEYSERVE_KIT_ANA = 6,
    KEYSERVE_KIT_BORIS = 9
};

enum { KEYSERVE_KIT_TEST_KEY = 1, KEYSERVE_KIT_LIVE_KEY = 2, KEYSERVE_KIT_HOOK_KEY = 5, KEYSERVE_KIT_RULES = 3 };

enum { KEYSERVE_KIT_CHANGED = EV_SCOPE_KINDS + 0, KEYSERVE_KIT_PAGE = EV_SCOPE_KINDS + 1 };

typedef struct keyserve_kit_changed {
    int64_t at_utc;
    uint32_t change;
    uint32_t person;
    uint8_t fingerprint[KEYBOOK_FINGERPRINT_BYTES];
    uint8_t number;
    uint8_t action;
    uint8_t is_set;
    uint8_t has_previous;
    uint8_t reserved[4];
} keyserve_kit_changed;

typedef struct keyserve_kit_paged {
    uint16_t address_bytes;
    uint8_t reserved[6];
} keyserve_kit_paged;

typedef struct keyserve_kit_state {
    uint32_t known[KEYBOOK_KEYS + 1];
    uint32_t count;
    keyserve_kit_changed seen[KEYSERVE_KIT_SEEN];
    uint32_t pages;
    uint32_t page_len;
    char page[KEYSERVE_ADDRESS_BYTES];
} keyserve_kit_state;

typedef struct keyserve_kit_client {
    unsigned char given[KEYSERVE_KIT_GIVEN];
    size_t given_len;
    size_t taken;
    char output[KEYSERVE_KIT_TAKEN];
    size_t out_len;
    size_t window;
    bool accepted;
    bool closed;
    bool gone;
} keyserve_kit_client;

typedef struct keyserve_kit_ask {
    const char *method;
    const char *target;
    const char *origin;
    const char *fetch_site;
    const char *token;
    const char *type;
    const char *length;
    const char *extra;
    const char *body;
    const char *run;
} keyserve_kit_ask;

extern const char keyserve_kit_owner_token[];
extern const char keyserve_kit_second_token[];
extern const char keyserve_kit_guest_token[];
extern const char keyserve_kit_other_page_token[];
extern const char keyserve_kit_service_token[];
extern const char keyserve_kit_origin[];
extern const char keyserve_kit_address[];
extern const ev_application keyserve_kit_application;
extern keyserve_kit_state keyserve_kit_book;
extern keyserve keyserve_kit_driver;
extern evhost keyserve_kit_host;
extern secrets keyserve_kit_store;
extern simfs_t keyserve_kit_key_disk;
extern simfs_t keyserve_kit_log_disk;
extern keyserve_kit_client keyserve_kit_clients[KEYSERVE_KIT_CLIENTS];
extern bool keyserve_kit_wall_known;
extern bool keyserve_kit_ana_is_owner;
extern bool keyserve_kit_events_fit;
extern bool keyserve_kit_event_bent;
extern bool keyserve_kit_host_stops;
extern bool keyserve_kit_screen_refuses;
extern size_t keyserve_kit_screen_fill;
extern uint32_t keyserve_kit_screen_calls;
extern size_t keyserve_kit_screen_seen_len;
extern unsigned char keyserve_kit_screen_seen[KEYSERVE_KIT_LINES];

__attribute__((warn_unused_result)) bool keyserve_kit_screen_write(const void *context, const keyserve_view *view, core_buf_t *text);
void keyserve_kit_screen_reset(void);

__attribute__((warn_unused_result)) signin_store *keyserve_kit_keys(void);
__attribute__((warn_unused_result)) webhead_site keyserve_kit_site(void);

__attribute__((warn_unused_result)) uint32_t keyserve_kit_write_changed(const keyserve_news *news, unsigned char *bytes, uint32_t capacity);
__attribute__((warn_unused_result)) bool keyserve_kit_valid(uint16_t kind, const unsigned char *bytes, uint32_t len);
__attribute__((warn_unused_result)) uint32_t keyserve_kit_write_page(core_str_t address, unsigned char *bytes, uint32_t capacity);

__attribute__((warn_unused_result)) keyserve_config keyserve_kit_config(void);
__attribute__((warn_unused_result)) bool keyserve_kit_boot(void);
__attribute__((warn_unused_result)) bool keyserve_kit_reboot(void);
__attribute__((warn_unused_result)) bool keyserve_kit_start(void);
__attribute__((warn_unused_result)) bool keyserve_kit_restart(void);
void keyserve_kit_turn_as(bool low_space, uint32_t away_ms);
void keyserve_kit_turn(void);
__attribute__((warn_unused_result)) bool keyserve_kit_run(void);
__attribute__((warn_unused_result)) bool keyserve_kit_settle(uint32_t rounds);
void keyserve_kit_wait(uint64_t millis);
__attribute__((warn_unused_result)) bool keyserve_kit_push_page(void);
__attribute__((warn_unused_result)) bool keyserve_kit_key_fault(simfs_fault_kind_t kind, uint64_t step);
__attribute__((warn_unused_result)) bool keyserve_kit_log_fault(simfs_fault_kind_t kind, uint64_t step);
__attribute__((warn_unused_result)) bool keyserve_kit_lose_book(void);
__attribute__((warn_unused_result)) bool keyserve_kit_damage_book(void);
__attribute__((warn_unused_result)) bool keyserve_kit_lose_log(void);
void keyserve_kit_say(void *context, bool error, core_str_t line);

__attribute__((warn_unused_result)) const plis_sys_t *keyserve_kit_net(void);
void keyserve_kit_net_reset(void);
__attribute__((warn_unused_result)) keyserve_kit_client *keyserve_kit_connect(const void *bytes, size_t len);
__attribute__((warn_unused_result)) bool keyserve_kit_feed(keyserve_kit_client *client, const void *bytes, size_t len);

__attribute__((warn_unused_result)) keyserve_kit_ask keyserve_kit_get(const char *target);
__attribute__((warn_unused_result)) keyserve_kit_ask keyserve_kit_put(const char *target, const char *value);
__attribute__((warn_unused_result)) keyserve_kit_ask keyserve_kit_post(const char *target);
__attribute__((warn_unused_result)) size_t keyserve_kit_write_ask(const keyserve_kit_ask *ask, char *out, size_t capacity);
__attribute__((warn_unused_result)) keyserve_kit_client *keyserve_kit_send(const keyserve_kit_ask *ask);
__attribute__((warn_unused_result)) uint32_t keyserve_kit_status(const keyserve_kit_client *client);
__attribute__((warn_unused_result)) uint32_t keyserve_kit_told(const keyserve_kit_ask *ask);
__attribute__((warn_unused_result)) core_str_t keyserve_kit_body(const keyserve_kit_client *client);
__attribute__((warn_unused_result)) bool keyserve_kit_says(const keyserve_kit_client *client, const char *text);

__attribute__((warn_unused_result)) core_str_t keyserve_kit_value(uint32_t number);
__attribute__((warn_unused_result)) bool keyserve_kit_holds(uint32_t number, const char *value);
__attribute__((warn_unused_result)) uint64_t keyserve_kit_change(uint32_t number);
__attribute__((warn_unused_result)) size_t keyserve_kit_runs(const void *bytes, size_t len, core_str_t value);
__attribute__((warn_unused_result)) size_t keyserve_kit_disk_runs(core_str_t value);
__attribute__((warn_unused_result)) const char *keyserve_kit_lines(void);
void keyserve_kit_lines_reset(void);
__attribute__((warn_unused_result)) size_t keyserve_kit_leaks(const char *value);
__attribute__((warn_unused_result)) size_t keyserve_kit_stored(const char *value);
__attribute__((warn_unused_result)) bool keyserve_kit_slots_clean(void);

#endif
