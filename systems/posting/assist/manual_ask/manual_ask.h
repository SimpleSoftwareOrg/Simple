#ifndef SYSTEMS_POSTING_ASSIST_MANUAL_ASK_MANUAL_ASK_H
#define SYSTEMS_POSTING_ASSIST_MANUAL_ASK_MANUAL_ASK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/assist/desk_setup/desk_setup.h"
#include "systems/posting/assist/manual/manual.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    MANUAL_ASK_EDITORS_CAP = 128,
    MANUAL_ASK_APPROVERS_CAP = 64,
    MANUAL_ASK_AUDIT_CAP = 64,
    MANUAL_ASK_SITE_NAME_MAX = 32,
    MANUAL_ASK_ARENA_BYTES = 16384,
    MANUAL_ASK_TEXT_BYTES = 4096,
    MANUAL_ASK_JSON_BYTES = 4096,
    MANUAL_ASK_LIST_LIMIT_MAX = 16,
    MANUAL_ASK_LIST_OFFSET_MAX = 6144,
    MANUAL_ASK_STATE_BYTES = 4256,
    MANUAL_ASK_TOOL_BASE = ASSIST_MANUAL_TOOL_FIRST,
    MANUAL_ASK_TOOL_COUNT = ASSIST_MANUAL_TOOLS
};

enum {
    MANUAL_ASK_REASON_OK = 0,
    MANUAL_ASK_REASON_NOT_ALLOWED = 1,
    MANUAL_ASK_REASON_BAD_ARGS = 2,
    MANUAL_ASK_REASON_NOT_FOUND = 3,
    MANUAL_ASK_REASON_CONFLICT = 4,
    MANUAL_ASK_REASON_BAD_CONTENT = 5,
    MANUAL_ASK_REASON_UNAVAILABLE = 6,
    MANUAL_ASK_REASON_BAD_URL = 7,
    MANUAL_ASK_REASON_CHECKLIST = 8,
    MANUAL_ASK_REASON_REPEAT_OK = 9
};

typedef struct manual_ask_editor {
    uint32_t person;
    uint8_t role;
    uint8_t used;
    uint8_t reserved[2];
} manual_ask_editor;

typedef struct manual_ask_approver {
    uint32_t person;
    uint8_t enabled;
    uint8_t used;
    uint8_t reserved[2];
} manual_ask_approver;

typedef struct manual_ask_site {
    uint8_t len;
    uint8_t used;
    uint16_t title_max_chars;
    uint32_t text_max_chars;
    char name[MANUAL_ASK_SITE_NAME_MAX];
} manual_ask_site;

typedef struct manual_ask_state {
    manual_ask_editor editors[MANUAL_ASK_EDITORS_CAP];
    manual_ask_approver approvers[MANUAL_ASK_APPROVERS_CAP];
    manual_ask_site sites[ASSIST_CHANNELS_MAX];
    assist_manual_audited audits[MANUAL_ASK_AUDIT_CAP];
    uint32_t editor_count;
    uint32_t approver_count;
    uint32_t audit_head;
    uint32_t audit_count;
    uint32_t audit_total;
    uint32_t unapplied;
    uint32_t reserved[2];
} manual_ask_state;

typedef struct manual_ask_scratch {
    _Alignas(16) unsigned char arena[MANUAL_ASK_ARENA_BYTES];
    char text[MANUAL_ASK_TEXT_BYTES];
    char json[MANUAL_ASK_JSON_BYTES];
    char url[ASSIST_URL_MAX];
    posting_content_view content;
    manual_pack_summary summaries[MANUAL_OPEN_CAP];
    manual_history_view history;
    manual_link_view link_view;
    manual_outcome outcome;
    uint8_t checklist[MANUAL_CHECK_MAX];
    uint8_t reserved[4];
} manual_ask_scratch;

_Static_assert(sizeof(manual_ask_editor) == 8, "manual_ask_editor is 8 bytes");
_Static_assert(sizeof(manual_ask_approver) == 8, "manual_ask_approver is 8 bytes");
_Static_assert(sizeof(manual_ask_site) == 40, "manual_ask_site is 40 bytes");
_Static_assert(sizeof(manual_ask_state) == MANUAL_ASK_STATE_BYTES, "manual_ask_state is 4256 bytes");
_Static_assert(MANUAL_ASK_STATE_BYTES <= EV_MAX_STATE_BYTES, "manual_ask_state fits EV_MAX_STATE_BYTES");

extern const ev_module manual_ask_module;

void manual_ask_init(manual_ask_state *state);
__attribute__((warn_unused_result)) bool manual_ask_fold(manual_ask_state *state, const ev_head *head, const void *payload);
__attribute__((warn_unused_result)) uint8_t manual_ask_role_of(const manual_ask_state *state, uint32_t person);
__attribute__((warn_unused_result)) bool manual_ask_is_approver(const manual_ask_state *state, uint32_t person);
__attribute__((warn_unused_result)) uint32_t manual_ask_audit_total(const manual_ask_state *state);
__attribute__((warn_unused_result)) const assist_manual_audited *manual_ask_audit_last(const manual_ask_state *state);
__attribute__((warn_unused_result)) uint32_t manual_ask_unapplied_count(const manual_ask_state *state);

#endif
