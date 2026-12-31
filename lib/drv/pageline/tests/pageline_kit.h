#ifndef LIB_DRV_PAGELINE_TESTS_PAGELINE_KIT_H
#define LIB_DRV_PAGELINE_TESTS_PAGELINE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/pageline/pageline.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/sim/simfs/simfs.h"

enum {
    PAGELINE_KIT_NOW = 1800000000,
    PAGELINE_KIT_CLIENTS = 64,
    PAGELINE_KIT_GIVEN = 24576,
    PAGELINE_KIT_TAKEN = 32768,
    PAGELINE_KIT_PAGES = 32,
    PAGELINE_KIT_PERSONS = 32
};

typedef struct pageline_kit_client {
    unsigned char given[PAGELINE_KIT_GIVEN];
    size_t given_len;
    size_t taken;
    unsigned char output[PAGELINE_KIT_TAKEN];
    size_t out_len;
    size_t window;
    bool accepted;
    bool closed;
    bool gone;
    uint8_t reserved[5];
} pageline_kit_client;

typedef struct pageline_kit_ask {
    const char *method;
    const char *target;
    const char *host;
    const char *origin;
    const char *fetch_site;
    const char *token;
    const char *upgrade;
    const char *connection;
    const char *version;
    const char *key;
    const char *extra;
} pageline_kit_ask;

typedef struct pageline_kit_page_rule {
    char address[PAGELINE_ADDRESS_MAX];
    size_t address_len;
    uint64_t changed_at;
    uint32_t person_number;
    bool gone;
    bool used;
    uint8_t reserved[2];
} pageline_kit_page_rule;

typedef struct pageline_kit_world {
    uint64_t mark;
    uint32_t person_calls;
    uint32_t mark_calls;
    uint32_t state_calls;
    uint32_t state_calls_turn;
    uint32_t per_person_standing[PAGELINE_KIT_PERSONS];
    uint32_t default_standing;
    uint32_t forced_person;
    const char *signs;
    pageline_kit_page_rule rules[PAGELINE_KIT_PAGES];
    char last_email[EDGETOKEN_EMAIL_BYTES];
    uint16_t last_email_len;
    uint16_t reserved;
} pageline_kit_world;

typedef struct pageline_kit_frame {
    uint8_t opcode;
    bool has_close;
    uint16_t close_code;
    size_t payload_len;
    const unsigned char *payload;
    size_t consumed;
} pageline_kit_frame;

extern const char pageline_kit_origin[];
extern pageline pageline_kit_driver;
extern evhost pageline_kit_host;
extern signin_store pageline_kit_keys;
extern bool pageline_kit_wall_known;
extern pageline_kit_world pageline_kit_state;
extern pageline_kit_client pageline_kit_clients[PAGELINE_KIT_CLIENTS];

__attribute__((warn_unused_result)) bool pageline_kit_start(void);
__attribute__((warn_unused_result)) bool pageline_kit_start_capped(uint32_t max_lines);
__attribute__((warn_unused_result)) bool pageline_kit_restart(void);
void pageline_kit_turn(uint32_t away_ms);
void pageline_kit_turns(uint32_t rounds);
void pageline_kit_wait(uint64_t millis);
void pageline_kit_wall_set(int64_t seconds);
__attribute__((warn_unused_result)) uint32_t pageline_kit_idle(void);

__attribute__((warn_unused_result)) const plis_sys_t *pageline_kit_net(void);
void pageline_kit_net_reset(void);
__attribute__((warn_unused_result)) pageline_kit_client *pageline_kit_connect(const void *bytes, size_t len);
__attribute__((warn_unused_result)) bool pageline_kit_feed(pageline_kit_client *client, const void *bytes, size_t len);
__attribute__((warn_unused_result)) bool pageline_kit_feed_frame(pageline_kit_client *client, uint8_t opcode, const void *data, size_t len);
__attribute__((warn_unused_result)) bool pageline_kit_feed_text(pageline_kit_client *client, const char *text);
typedef struct pageline_kit_buf {
    unsigned char *data;
    size_t capacity;
} pageline_kit_buf;

__attribute__((warn_unused_result)) size_t pageline_kit_build_frame(uint8_t opcode, const void *data, size_t len,
                                                                    pageline_kit_buf out);

__attribute__((warn_unused_result)) const char *pageline_kit_token(const char *name);
__attribute__((warn_unused_result)) pageline_kit_ask pageline_kit_upgrade(const char *token_name);
__attribute__((warn_unused_result)) size_t pageline_kit_write_ask(const pageline_kit_ask *ask, char *out, size_t capacity);
__attribute__((warn_unused_result)) pageline_kit_client *pageline_kit_send(const pageline_kit_ask *ask);
__attribute__((warn_unused_result)) pageline_kit_client *pageline_kit_open(const char *token_name);
__attribute__((warn_unused_result)) pageline_kit_client *pageline_kit_greet(const char *token_name, const char *hello_json);
__attribute__((warn_unused_result)) uint32_t pageline_kit_status(const pageline_kit_client *client);
__attribute__((warn_unused_result)) size_t pageline_kit_ws_offset(const pageline_kit_client *client);
__attribute__((warn_unused_result)) bool pageline_kit_next_frame(const pageline_kit_client *client, size_t *offset,
                                                                 pageline_kit_frame *frame);
__attribute__((warn_unused_result)) uint16_t pageline_kit_last_close(const pageline_kit_client *client);
__attribute__((warn_unused_result)) uint32_t pageline_kit_open_slots(void);
__attribute__((warn_unused_result)) bool pageline_kit_slots_clean(void);
void pageline_kit_set_page(const char *address, uint64_t changed_at, bool gone);
void pageline_kit_set_person_page(uint32_t person_number, const char *address, uint64_t changed_at, bool gone);
__attribute__((warn_unused_result)) bool pageline_kit_frame_contains(const pageline_kit_frame *frame, const char *needle);
__attribute__((warn_unused_result)) bool pageline_kit_output_contains(const pageline_kit_client *client, const char *needle);

#endif
