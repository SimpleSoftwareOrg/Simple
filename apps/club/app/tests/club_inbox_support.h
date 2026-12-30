#ifndef APPS_CLUB_APP_TESTS_CLUB_INBOX_SUPPORT_H
#define APPS_CLUB_APP_TESTS_CLUB_INBOX_SUPPORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_inbox.h"
#include "apps/club/app/tests/club_sim.h"
#include "lib/base/core/str.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/declare/declare.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/viva/catalog/viva_catalog.h"
#include "systems/posting/system/posting_system.h"

enum {
    CLUB_INBOX_TEST_TEXT_BYTES = 2048,
    CLUB_INBOX_TEST_BODY_BYTES = 8192,
    CLUB_INBOX_TEST_REPLY_BYTES = 16384,
    CLUB_INBOX_TEST_EVENT_BYTES = 4096,
    CLUB_INBOX_TEST_RECS = 8192,
    CLUB_INBOX_TEST_KEEP_BYTES = 4194304,
    CLUB_INBOX_TEST_BLOBS_STORE = 201326592,
    CLUB_INBOX_TEST_DAY_MS = 86400000,
    CLUB_INBOX_TEST_WAIT_MS = 5000,
    CLUB_INBOX_TEST_SETTLE_MS = 2000,
    CLUB_INBOX_TEST_SEVEN_ROUTES = CLUB_ROUTES - 12,
    CLUB_INBOX_TEST_SEVEN_BINDINGS = CLUB_BINDINGS - 29
};

typedef struct club_inbox_test_seen {
    uint32_t calls;
    size_t body_len;
    char path[128];
    char method[16];
    char type[32];
    char body[1024];
} club_inbox_test_seen;

typedef struct club_inbox_test_capture {
    club_inbox_test_seen poll;
    club_inbox_test_seen send;
    uint32_t reviews_calls;
    uint32_t other_calls;
    uint32_t outside_calls;
} club_inbox_test_capture;

typedef struct club_inbox_test_rec {
    uint16_t system;
    uint16_t kind;
    rawfile_type type;
    uint16_t reserved;
    uint32_t offset;
    uint32_t len;
} club_inbox_test_rec;

typedef struct club_inbox_test_snap {
    uint32_t count;
    uint32_t used;
    club_inbox_test_rec recs[CLUB_INBOX_TEST_RECS];
    unsigned char bytes[CLUB_INBOX_TEST_KEEP_BYTES];
} club_inbox_test_snap;

typedef struct club_inbox_test_seven {
    evhost_config host;
    root_config root;
    ev_application application;
    const ev_system *systems[CLUB_SYSTEMS];
    ev_route routes[CLUB_ROUTES];
    root_binding bindings[CLUB_BINDINGS];
    ev_system front;
    ev_subsystem parts[2];
    ev_instance instances[FRONT_INSTANCES];
    ev_bind binds[11];
    declare_state declared;
    declare_family families[FRONT_FAMILIES];
    declare_action actions[FRONT_ACTIONS];
    ev_system posting;
    ev_subsystem posting_parts[3];
    ev_instance posting_instances[POSTING_EDITORIAL_INSTANCES];
    ev_module nofold_view;
    ev_selector nofold_selector;
} club_inbox_test_seven;

typedef struct club_inbox_test_scan {
    const char *needle;
    size_t len;
    bool found;
} club_inbox_test_scan;

extern const char club_inbox_test_owner[];
extern const char club_inbox_test_creds_extra[];
extern const char club_inbox_test_chat_digits[];
extern const char club_inbox_test_chat_preimage[];
extern const char club_inbox_test_inbound[];
extern const char club_inbox_test_reply_text[];
extern const char club_inbox_test_poll_path[];
extern const char club_inbox_test_send_path[];
extern const char club_inbox_test_poll_body[];
extern const char club_inbox_test_send_body[];
extern const char club_inbox_test_poll_answer[];
extern const char club_inbox_test_send_answer[];
extern const char club_inbox_test_missing_thread[];
extern const char club_inbox_test_nonce[];
extern const char club_inbox_test_page_secret[];
extern const char club_inbox_test_page_token[];
extern const char club_inbox_test_instagram_secret[];
extern const char club_inbox_test_instagram_token[];

extern club_inbox_test_capture club_inbox_test_net;
extern club_inbox_test_snap club_inbox_test_snap_seven;
extern club_inbox_test_snap club_inbox_test_snap_full;
extern club_inbox_test_seven club_inbox_test_seven_env;
extern char club_inbox_test_text[CLUB_INBOX_TEST_TEXT_BYTES];
extern char club_inbox_test_reply[CLUB_INBOX_TEST_REPLY_BYTES];
extern char club_inbox_test_first_reply[CLUB_INBOX_TEST_REPLY_BYTES];
extern char club_inbox_test_args[512];
extern char club_inbox_test_thread[33];
extern char club_inbox_test_reply_id[33];
extern char club_inbox_test_reply_hash[65];
extern char club_inbox_test_chat_hash[65];

bool club_inbox_test_hash_text(const char *text, char *dest);
bool club_inbox_test_start_with(const root_config *root);
bool club_inbox_test_start(void);
bool club_inbox_test_start_hooks(void);
bool club_inbox_test_restart_hooks(void);
bool club_inbox_test_run_for(uint64_t millis);
bool club_inbox_test_ok(const char *token_name, const char *tool, const char *arguments);
bool club_inbox_test_refused(const char *token_name, const char *tool, const char *arguments);
bool club_inbox_test_after_hex(const char *marker, char *dest, uint32_t digits);

#endif
