#ifndef APPS_CLUB_CLUBD_TESTS_KEYS_KIT_H
#define APPS_CLUB_CLUBD_TESTS_KEYS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/clubd/tests/kit.h"
#include "lib/drv/keyserve/keyserve.h"

enum { KEYS_KIT_REPLY_BYTES = 8192, KEYS_KIT_LIVE = 2 };

typedef enum keys_kit_outside { KEYS_KIT_NOWHERE = 0, KEYS_KIT_ONLINE = 1, KEYS_KIT_MAYBE = 2 } keys_kit_outside;

typedef struct keys_kit_net {
    const char *refused;
    const char *wrong;
    bool lost;
    uint32_t turned_away;
    uint32_t posts;
    uint32_t messages;
    keys_kit_outside outside;
    bool dies;
    uint32_t first_used;
    uint32_t second_used;
    uint32_t events;
    const char *const *nights;
    const char *const *days;
    const char *site_events;
    const char *site_contents;
    core_str_t (*till)(core_str_t path);
    core_str_t (*till_form)(core_str_t path, core_str_t form);
} keys_kit_net;

typedef struct keys_kit_ask {
    const char *start;
    const char *token_name;
    const char *origin;
    const char *type;
    const char *body;
} keys_kit_ask;

extern const char keys_kit_owner[];
extern const char keys_kit_first[];
extern const char keys_kit_second[];
extern const char keys_kit_lines[];
extern keys_kit_net keys_kit_sent;
extern char keys_kit_reply[KEYS_KIT_REPLY_BYTES];

__attribute__((warn_unused_result)) bool keys_kit_credentials(const char *owner, const char *lines);
__attribute__((warn_unused_result)) bool keys_kit_put(const char *name, const char *text);
__attribute__((warn_unused_result)) bool keys_kit_drop(const char *name);
extern const char *keys_kit_line_port;
extern uint32_t keys_kit_held;
extern const punix_sys_t *keys_kit_local;
extern void *keys_kit_local_context;

__attribute__((warn_unused_result)) bool keys_kit_start(void);
__attribute__((warn_unused_result)) bool keys_kit_start_with(const root_config *root, const char *lines);
__attribute__((warn_unused_result)) bool keys_kit_restart(void);
__attribute__((warn_unused_result)) bool keys_kit_start_after_a_stop(void);
__attribute__((warn_unused_result)) bool keys_kit_call(const char *token_name, const char *tool, const char *arguments);
__attribute__((warn_unused_result)) bool keys_kit_call_once(const char *token_name, const char *tool, const char *arguments);
__attribute__((warn_unused_result)) uint16_t keys_kit_ask_page(const keys_kit_ask *ask);
__attribute__((warn_unused_result)) uint16_t keys_kit_change_typed(const char *method, const char *tail, const char *type, const char *body);
__attribute__((warn_unused_result)) uint16_t keys_kit_change(const char *method, const char *tail, const char *body);
__attribute__((warn_unused_result)) bool keys_kit_channel_ready(void);
__attribute__((warn_unused_result)) bool keys_kit_schedule_due(uint32_t event);
__attribute__((warn_unused_result)) bool keys_kit_finish_due(void);
__attribute__((warn_unused_result)) bool keys_kit_post_due(uint32_t event);
__attribute__((warn_unused_result)) uint32_t keys_kit_found(const char *text);
__attribute__((warn_unused_result)) https_outcome keys_kit_serve(void *context, const https_exchange *call, https_reply *reply);

#endif
