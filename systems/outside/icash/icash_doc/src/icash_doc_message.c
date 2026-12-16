#include <string.h>

#include "systems/outside/icash/icash_doc/icash_doc.h"
#include "systems/outside/icash/icash_text/icash_text.h"

static const char controls[] = {0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 16,
                                17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 127};

bool icash_doc_text_is(core_str_t text, const char *literal) {
    return core_str_eq(text, core_str_from_cstr(literal));
}

static bool text_starts(core_str_t text, const char *literal) {
    return core_str_starts_with(text, core_str_from_cstr(literal));
}

uint8_t icash_doc_message_class(core_str_t text) {
    if (icash_doc_text_is(text, "Session expired") || icash_doc_text_is(text, "Missing value for ses")) {
        return ICASH_DOC_MESSAGE_SESSION_LOST;
    }
    if (text_starts(text, "Access denied") || icash_doc_text_is(text, "Authentication Error")) {
        return ICASH_DOC_MESSAGE_ACCESS_DENIED;
    }
    if (icash_doc_text_is(text, "Bad signature or nonce")) return ICASH_DOC_MESSAGE_BAD_SIGNATURE;
    if (text_starts(text, "sort must be in list")) return ICASH_DOC_MESSAGE_SORT_REFUSED;
    if (icash_doc_text_is(text, "Wrong value for OperationID")) return ICASH_DOC_MESSAGE_NO_SUCH_OPERATION;
    return ICASH_DOC_MESSAGE_OTHER;
}

uint8_t icash_doc_reason(core_str_t text, char reason[ICASH_REASON_BYTES]) {
    size_t keep = icash_text_cut(text, ICASH_REASON_BYTES);
    uint8_t place = 0;
    memset(reason, 0, ICASH_REASON_BYTES);
    for (; place < keep; place++) {
        reason[place] = text.ptr[place];
        if (memchr(controls, reason[place], sizeof controls) != NULL) reason[place] = ' ';
    }
    return place;
}
