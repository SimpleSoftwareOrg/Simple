#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/relclass/relclass.h"
#include "lib/ds/relclass/src/relclass_internal.h"

static const relclass_digest g_not_known = {.bytes = {0}};

static bool is_known(const relclass_digest *digest) {
    return memcmp(digest, &g_not_known, sizeof *digest) != 0;
}

static uint32_t reasons_of_folders(const relclass_folders *folders) {
    bool whole = folders->known && folders->count == folders->changed;
    uint32_t reasons = whole ? 0u : RELCLASS_FOLDERS_NOT_KNOWN;
    for (uint32_t index = 0; index < folders->count; index++) {
        const relclass_folder *folder = &folders->rows[index];
        reasons |= folder->marks & RELCLASS_MARKS_ALL;
        if (!folder->known || folder->marks > RELCLASS_MARKS_ALL) reasons |= RELCLASS_FOLDERS_NOT_KNOWN;
    }
    return reasons;
}

static uint32_t reasons_of_handler(const relclass_handler *handler) {
    if (!handler->known) return RELCLASS_HANDLERS_NOT_KNOWN;
    if (handler->same != handler->ran) return RELCLASS_ANSWERS_CHANGE;
    return handler->ran == 0 ? RELCLASS_NEVER_RAN : 0u;
}

static uint32_t reasons_of_handlers(const relclass_handlers *handlers) {
    bool complete = handlers->known && handlers->count == handlers->changed;
    uint32_t reasons = complete ? 0u : RELCLASS_HANDLERS_NOT_KNOWN;
    if (handlers->known && handlers->changed == 0) reasons |= RELCLASS_NO_HANDLER;
    for (uint32_t index = 0; index < handlers->count; index++) reasons |= reasons_of_handler(&handlers->rows[index]);
    return reasons;
}

static uint32_t reasons_of_kinds(const relclass_kinds *kinds) {
    uint32_t reasons = kinds->known ? 0u : RELCLASS_KINDS_NOT_KNOWN;
    if (kinds->written > 0) reasons |= RELCLASS_KIND_NEW;
    if (kinds->unread > 0) reasons |= RELCLASS_KIND_UNREAD;
    return reasons;
}

static uint32_t reasons_of_result(relclass_result result) {
    switch (result) {
        case RELCLASS_RESULT_MAY_GO: return 0;
        case RELCLASS_RESULT_NOT_PROVEN: return RELCLASS_CHECK_NOT_PROVEN;
        case RELCLASS_RESULT_MAY_NOT_GO: return RELCLASS_CHECK_SAYS_NO;
        case RELCLASS_RESULT_NO_WAY_BACK: return RELCLASS_NO_WAY_BACK;
        case RELCLASS_RESULT_NONE: break;
    }
    return RELCLASS_CHECK_NOT_KNOWN;
}

static uint32_t reasons_of_state(relclass_state state) {
    switch (state) {
        case RELCLASS_STATE_PROVEN: return RELCLASS_SWITCH_CLOSED;
        case RELCLASS_STATE_CLOSED: return RELCLASS_SWITCH_NOT_PROVEN;
        case RELCLASS_STATE_NO_SWITCH: return 0;
        case RELCLASS_STATE_NOT_KNOWN: break;
    }
    return RELCLASS_SWITCH_NOT_KNOWN;
}

uint32_t relclass_reasons_of(const relclass_facts *facts) {
    bool known = is_known(&facts->before) && is_known(&facts->after);
    uint32_t reasons = reasons_of_folders(&facts->folders);
    if (known && memcmp(&facts->before, &facts->after, sizeof facts->before) == 0) return reasons | RELCLASS_SAME_PROGRAM;
    if (!known) reasons |= RELCLASS_PROGRAM_NOT_KNOWN;
    if (facts->folders.changed == 0) reasons |= RELCLASS_FOLDERS_NOT_KNOWN;
    reasons |= reasons_of_handlers(&facts->handlers);
    reasons |= reasons_of_kinds(&facts->kinds);
    reasons |= reasons_of_result(facts->result);
    return reasons == 0 ? RELCLASS_ALL_EQUAL : reasons | reasons_of_state(facts->state);
}
