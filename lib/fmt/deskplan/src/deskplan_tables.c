#include <string.h>

#include "lib/fmt/deskplan/src/deskplan_internal.h"

static const char *const deskplan_job_names[DESKPLAN_JOB_COUNT] = {
    "create",
    "change",
    "delete",
    "check_live",
    "check_signed_in",
    "prepare",
    "submit",
};

static const char *const deskplan_scheme_names[DESKPLAN_SCHEME_COUNT] = {
    "https://",
    "http://",
};

static const char *const deskplan_ctrl_kind_names[DESKPLAN_CTRL_KIND_COUNT] = {
    "entry",
    "combo",
    "button",
    "link",
    "checkbox",
    "radio",
    "text",
};

static const char *const deskplan_step_names[DESKPLAN_STEP_KIND_COUNT] = {
    "open",
    "click",
    "type",
    "select",
    "check",
    "upload",
    "key",
    "scroll",
    "wait",
};

static const char *const deskplan_field_names[DESKPLAN_FIELD_KIND_COUNT] = {
    "title",
    "short_text",
    "body_text",
    "event_date",
    "event_time",
    "lineup",
    "dress_code",
    "ticket_note",
    "event_url",
};

static const char *const deskplan_media_names[DESKPLAN_MEDIA_SLOT_COUNT] = {
    "image_1",
    "image_2",
    "image_3",
    "image_4",
};

static const char *const deskplan_key_names[DESKPLAN_KEY_KIND_COUNT] = {
    "Tab",
    "Shift+Tab",
    "Escape",
    "Backspace",
    "ArrowDown",
    "ArrowUp",
};

static bool deskplan_lookup_name(const char *const *table, uint8_t count, deskplan_span_t span, uint8_t *out) {
    for (uint8_t idx = 0; idx < count; idx++) {
        if (deskplan_span_eq(span, table[idx])) {
            *out = idx;
            return true;
        }
    }
    return false;
}

bool deskplan_lookup_job(deskplan_span_t span, uint8_t *out) {
    return deskplan_lookup_name(deskplan_job_names, DESKPLAN_JOB_COUNT, span, out);
}

bool deskplan_lookup_ctrl_kind(deskplan_span_t span, uint8_t *out) {
    return deskplan_lookup_name(deskplan_ctrl_kind_names, DESKPLAN_CTRL_KIND_COUNT, span, out);
}

bool deskplan_lookup_step_kind(deskplan_span_t span, uint8_t *out) {
    return deskplan_lookup_name(deskplan_step_names, DESKPLAN_STEP_KIND_COUNT, span, out);
}

bool deskplan_lookup_field(deskplan_span_t span, uint8_t *out) {
    return deskplan_lookup_name(deskplan_field_names, DESKPLAN_FIELD_KIND_COUNT, span, out);
}

bool deskplan_lookup_media(deskplan_span_t span, uint8_t *out) {
    return deskplan_lookup_name(deskplan_media_names, DESKPLAN_MEDIA_SLOT_COUNT, span, out);
}

bool deskplan_lookup_key(deskplan_span_t span, uint8_t *out) {
    return deskplan_lookup_name(deskplan_key_names, DESKPLAN_KEY_KIND_COUNT, span, out);
}

const char *deskplan_job_name(uint8_t kind) {
    return kind < DESKPLAN_JOB_COUNT ? deskplan_job_names[kind] : NULL;
}

const char *deskplan_scheme_name(uint8_t scheme) {
    return scheme < DESKPLAN_SCHEME_COUNT ? deskplan_scheme_names[scheme] : NULL;
}

const char *deskplan_ctrl_kind_name(uint8_t kind) {
    return kind < DESKPLAN_CTRL_KIND_COUNT ? deskplan_ctrl_kind_names[kind] : NULL;
}

const char *deskplan_step_name(uint8_t kind) {
    return kind < DESKPLAN_STEP_KIND_COUNT ? deskplan_step_names[kind] : NULL;
}

const char *deskplan_field_name(uint8_t kind) {
    return kind < DESKPLAN_FIELD_KIND_COUNT ? deskplan_field_names[kind] : NULL;
}

const char *deskplan_media_name(uint8_t kind) {
    return kind < DESKPLAN_MEDIA_SLOT_COUNT ? deskplan_media_names[kind] : NULL;
}

const char *deskplan_key_name(uint8_t kind) {
    return kind < DESKPLAN_KEY_KIND_COUNT ? deskplan_key_names[kind] : NULL;
}

bool deskplan_is_check_job(uint8_t job) {
    return job == DESKPLAN_JOB_CHECK_LIVE || job == DESKPLAN_JOB_CHECK_SIGNED_IN;
}

bool deskplan_is_money_job(uint8_t job) {
    return job == DESKPLAN_JOB_PREPARE || job == DESKPLAN_JOB_SUBMIT;
}

bool deskplan_job_needs_gate(uint8_t job) {
    return !deskplan_is_check_job(job) && job != DESKPLAN_JOB_PREPARE;
}

bool deskplan_job_needs_readback(uint8_t job) {
    return job != DESKPLAN_JOB_CHECK_SIGNED_IN && job != DESKPLAN_JOB_PREPARE;
}

bool deskplan_is_clickable_ctrl(uint8_t kind) {
    uint32_t mask = (1u << DESKPLAN_CTRL_BUTTON) | (1u << DESKPLAN_CTRL_LINK) |
                    (1u << DESKPLAN_CTRL_CHECKBOX) | (1u << DESKPLAN_CTRL_RADIO) |
                    (1u << DESKPLAN_CTRL_COMBO);
    return kind < DESKPLAN_CTRL_KIND_COUNT && (mask & (1u << kind)) != 0u;
}

bool deskplan_step_has_ctrl(uint8_t kind) {
    return kind != DESKPLAN_STEP_OPEN && kind != DESKPLAN_STEP_KEY && kind != DESKPLAN_STEP_WAIT;
}
