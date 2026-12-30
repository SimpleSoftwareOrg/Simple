#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/inbox/sources/sources_setup/src/sources_setup_internal.h"

typedef struct sources_setup_number {
    uint8_t *digits;
    uint8_t *bytes;
} sources_setup_number;

bool sources_setup_names_target(const sources_setup_run *run) {
    return args_value(run->reader, "account_id") != NULL || args_value(run->reader, "location_id") != NULL;
}

static void sources_setup_put_number(core_str_t text, const sources_setup_number *number) {
    if (!reviews_shared_number_ok(text)) return;
    memset(number->digits, 0, SOURCES_REVIEWS_TARGET_MAX_BYTES);
    memcpy(number->digits, text.ptr, text.len);
    *number->bytes = core_at_most_u8(text.len, SOURCES_REVIEWS_TARGET_MAX_BYTES);
}

static bool sources_setup_read_number(sources_setup_run *run, const char *name, const sources_setup_number *number) {
    args_field field = {.name = name, .missing = NULL, .wrong = "bad"};
    core_str_t text = {NULL, 0};
    args_rc given = args_string(run->reader, &field, &text);
    if (given == ARGS_ABSENT) return true;
    if (given == ARGS_GIVEN && reviews_shared_number_ok(text)) {
        sources_setup_put_number(text, number);
        return true;
    }
    sources_setup_reply(run, "Refused: account_id and location_id are 1 to 32 digits.\n", 1U,
                        SOURCES_SETUP_AUDIT_INVALID);
    return false;
}

bool sources_setup_read_target(sources_setup_run *run, sources_reviews_target *target) {
    sources_setup_number account = {target->account, &target->account_bytes};
    sources_setup_number location = {target->location, &target->location_bytes};
    reviews_shared_target held;
    if (reviews_in_target(run->reviews, &held)) {
        sources_setup_put_number(held.account, &account);
        sources_setup_put_number(held.location, &location);
    }
    if (!sources_setup_read_number(run, "account_id", &account)) return false;
    if (!sources_setup_read_number(run, "location_id", &location)) return false;
    if (target->account_bytes > 0U && target->location_bytes > 0U) return true;
    sources_setup_reply(run, "Refused: account_id and location_id are needed together.\n", 1U,
                        SOURCES_SETUP_AUDIT_INVALID);
    return false;
}
