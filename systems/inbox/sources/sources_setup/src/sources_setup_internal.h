#ifndef SYSTEMS_INBOX_SOURCES_SOURCES_SETUP_SRC_SOURCES_SETUP_INTERNAL_H
#define SYSTEMS_INBOX_SOURCES_SOURCES_SETUP_SRC_SOURCES_SETUP_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/view/args/args.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/sources/hooks_in/hooks_in.h"
#include "systems/inbox/sources/reviews_in/reviews_in.h"
#include "systems/inbox/sources/sources_setup/sources_setup.h"
#include "systems/inbox/sources/submit_ask/submit_ask.h"
#include "systems/inbox/sources/telegram_in/telegram_in.h"

enum {
    SOURCES_SETUP_SRC_TELEGRAM = 1,
    SOURCES_SETUP_SRC_REVIEWS = 2,
    SOURCES_SETUP_SRC_HOOKS = 3,
    SOURCES_SETUP_SRC_SUBMIT = 4
};

typedef struct sources_setup_caller {
    uint32_t person;
    uint8_t caller_class;
    uint8_t role;
    bool active;
    uint8_t reserved;
} sources_setup_caller;

typedef struct sources_setup_writer {
    char *bytes;
    uint32_t cap;
    uint32_t used;
    bool overflow;
    uint8_t reserved[7];
} sources_setup_writer;

typedef struct sources_setup_run {
    const call_request *call;
    const telegram_in_poll *telegram;
    const reviews_in_poll *reviews;
    const hooks_in_book *hooks;
    const submit_ask_book *submit;
    const sources_setup_roles_book *roles;
    const sources_setup_audit_book *audit;
    const sources_setup_config_book *config;
    args_reader *reader;
    sources_setup_viewed *viewed;
    ev_out *out;
    sources_setup_caller caller;
    sources_setup_scratch *scratch;
    bool replied;
    uint8_t reserved[7];
} sources_setup_run;

void sources_setup_on_call_asked(const ev_view *view, const ev_head *head,
                                 const call_request *event, ev_out *out);

void sources_setup_roles_on_added(void *state, const ev_head *head, const people_added *event, ev_bytes tail);
void sources_setup_roles_on_named(void *state, const ev_head *head, const people_named *event, ev_bytes tail);
void sources_setup_roles_on_email_set(void *state, const ev_head *head, const people_email_set *event, ev_bytes tail);
void sources_setup_roles_on_removed(void *state, const ev_head *head, const people_removed *event);
void sources_setup_roles_on_owners(void *state, const ev_head *head, const people_owners_seeded *event,
                                   ev_bytes tail);
__attribute__((warn_unused_result)) sources_setup_caller sources_setup_caller_of(const sources_setup_roles_book *roles, const call_ticket *ticket);

void sources_setup_audit_on_viewed(void *state, const ev_head *head, const sources_setup_viewed *event);
void sources_setup_config_on_enabled(void *state, const ev_head *head, const sources_source_enabled_set *event);
void sources_setup_config_on_submit(void *state, const ev_head *head, const sources_submit_settings *event);

__attribute__((warn_unused_result)) const telegram_in_poll *sources_setup_read_telegram(const ev_view *view);
__attribute__((warn_unused_result)) const reviews_in_poll *sources_setup_read_reviews(const ev_view *view);
__attribute__((warn_unused_result)) const hooks_in_book *sources_setup_read_hooks(const ev_view *view);
__attribute__((warn_unused_result)) const submit_ask_book *sources_setup_read_submit(const ev_view *view);
__attribute__((warn_unused_result)) const sources_setup_roles_book *sources_setup_read_roles(const ev_view *view);
__attribute__((warn_unused_result)) const sources_setup_audit_book *sources_setup_read_audit(const ev_view *view);
__attribute__((warn_unused_result)) const sources_setup_config_book *sources_setup_read_config(const ev_view *view);

__attribute__((warn_unused_result)) bool sources_setup_emit_enabled_set(ev_out *out, const sources_source_enabled_set *event);
__attribute__((warn_unused_result)) bool sources_setup_emit_settings_set(ev_out *out, const sources_settings_set *event);
__attribute__((warn_unused_result)) bool sources_setup_emit_reviews_settings(ev_out *out, const sources_reviews_settings *event);
__attribute__((warn_unused_result)) bool sources_setup_emit_reviews_target(ev_out *out, const sources_reviews_target *event);
__attribute__((warn_unused_result)) unsigned char *sources_setup_emit_hook_settings(ev_out *out, const sources_hook_settings *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *sources_setup_emit_submit_settings(ev_out *out, const sources_submit_settings *event,
                                                                                      uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool sources_setup_emit_chat_added(ev_out *out, const sources_chat_change *event);
__attribute__((warn_unused_result)) bool sources_setup_emit_chat_removed(ev_out *out, const sources_chat_change *event);
__attribute__((warn_unused_result)) bool sources_setup_emit_viewed(ev_out *out, const sources_setup_viewed *event);
__attribute__((warn_unused_result)) bool sources_setup_emit_wake(ev_out *out, const clock_wake *event);
__attribute__((warn_unused_result)) unsigned char *sources_setup_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

__attribute__((warn_unused_result)) bool sources_setup_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) bool sources_setup_narrow_u8(uint64_t value, uint8_t *target);
__attribute__((warn_unused_result)) bool sources_setup_narrow_u16(uint64_t value, uint16_t *target);
__attribute__((warn_unused_result)) bool sources_setup_narrow_u32(uint64_t value, uint32_t *target);
__attribute__((warn_unused_result)) bool sources_setup_parse_hex(core_str_t text, uint8_t *target, size_t byte_count);
__attribute__((warn_unused_result)) bool sources_setup_read_hex_req(const sources_setup_run *run, const char *name, uint8_t *target, size_t count);
__attribute__((warn_unused_result)) bool sources_setup_read_u64_opt(const sources_setup_run *run, const char *name, uint64_t *target, bool *given);
__attribute__((warn_unused_result)) bool sources_setup_read_bool_opt(const sources_setup_run *run, const char *name, bool *value, bool *given);
__attribute__((warn_unused_result)) bool sources_setup_read_source(const sources_setup_run *run, uint8_t *source_id);
__attribute__((warn_unused_result)) bool sources_setup_names_target(const sources_setup_run *run);
__attribute__((warn_unused_result)) bool sources_setup_read_target(sources_setup_run *run, sources_reviews_target *target);
__attribute__((warn_unused_result)) bool sources_setup_site_valid(const uint8_t *name, size_t len);
__attribute__((warn_unused_result)) bool sources_setup_keys_ok(sources_setup_run *run, const char *const *names, uint8_t count);

void sources_setup_writer_init(sources_setup_writer *writer, char *buf, uint32_t cap);
void sources_setup_put_cstr(sources_setup_writer *writer, const char *text);
void sources_setup_put_u64(sources_setup_writer *writer, uint64_t value);
void sources_setup_reply(sources_setup_run *run, const char *text, uint8_t is_error, uint8_t audit_outcome);

__attribute__((warn_unused_result)) uint8_t sources_setup_channel_of(uint8_t source_id);
__attribute__((warn_unused_result)) bool sources_setup_send_submit(const sources_setup_run *run, const sources_submit_settings *head,
                                                                   const submit_ask_site_slot *sites, uint8_t site_count);
__attribute__((warn_unused_result)) bool sources_setup_send_hooks(const sources_setup_run *run, const sources_hook_settings *head,
                                                                  const hooks_in_account_slot *accounts, uint8_t account_count);

void sources_setup_handle_settings(sources_setup_run *run);
void sources_setup_handle_source_set(sources_setup_run *run);
void sources_setup_handle_caller(sources_setup_run *run, bool add);

#endif
