#include <string.h>

#include "lib/fmt/playbook/src/playbook_internal.h"

static const char *const precond_names[PLAYBOOK_PRECOND_KIND_COUNT] = {
    "session_alive",
    "console_unlocked",
    "media_staged",
    "host_allowed",
};

static const char *const check_names[PLAYBOOK_CHECK_KIND_COUNT] = {
    "hash",
    "crop",
    "model",
};

static const char *const step_names[PLAYBOOK_STEP_KIND_COUNT] = {
    "move",
    "click",
    "type",
    "upload",
    "key",
    "wait",
};

static const char *const field_names[PLAYBOOK_FIELD_KIND_COUNT] = {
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

static const char *const media_names[PLAYBOOK_MEDIA_SLOT_COUNT] = {
    "image_1",
    "image_2",
    "image_3",
    "image_4",
};

static const char *const key_names[PLAYBOOK_KEY_KIND_COUNT] = {
    "Enter",
    "Tab",
    "Shift+Tab",
    "Escape",
    "Backspace",
    "ArrowDown",
    "ArrowUp",
    "Space",
};

static const char *const qid_names[PLAYBOOK_QID_COUNT] = {
    "none",
    "session_alive",
    "no_blocker",
    "screen_matches",
    "locate_control",
    "preview_matches",
    "submit_ready",
    "readback_outcome",
    "choose_next_step",
};

static bool lookup_name(const char *const *table, uint8_t count, playbook_span_t span, uint8_t *out) {
    for (uint8_t idx = 0; idx < count; idx++) {
        if (playbook_span_eq(span, table[idx])) {
            *out = idx;
            return true;
        }
    }
    return false;
}

bool playbook_lookup_precond(playbook_span_t span, uint8_t *out) {
    return lookup_name(precond_names, PLAYBOOK_PRECOND_KIND_COUNT, span, out);
}

bool playbook_lookup_check_kind(playbook_span_t span, uint8_t *out) {
    return lookup_name(check_names, PLAYBOOK_CHECK_KIND_COUNT, span, out);
}

bool playbook_lookup_step_kind(playbook_span_t span, uint8_t *out) {
    return lookup_name(step_names, PLAYBOOK_STEP_KIND_COUNT, span, out);
}

bool playbook_lookup_field(playbook_span_t span, uint8_t *out) {
    return lookup_name(field_names, PLAYBOOK_FIELD_KIND_COUNT, span, out);
}

bool playbook_lookup_media(playbook_span_t span, uint8_t *out) {
    return lookup_name(media_names, PLAYBOOK_MEDIA_SLOT_COUNT, span, out);
}

bool playbook_lookup_key(playbook_span_t span, uint8_t *out) {
    return lookup_name(key_names, PLAYBOOK_KEY_KIND_COUNT, span, out);
}

bool playbook_lookup_qid(playbook_span_t span, uint8_t *out) {
    if (lookup_name(qid_names, PLAYBOOK_QID_COUNT, span, out)) {
        return *out != PLAYBOOK_QID_NONE;
    }
    return false;
}

bool playbook_lookup_preview_item(playbook_span_t span, uint8_t *out) {
    uint8_t slot = 0;
    if (playbook_lookup_field(span, &slot)) {
        *out = slot;
        return true;
    }
    if (playbook_lookup_media(span, &slot)) {
        return playbook_store_u8((uint32_t)PLAYBOOK_FIELD_KIND_COUNT + slot, out);
    }
    return false;
}

const char *playbook_precond_name(uint8_t kind) {
    return kind < PLAYBOOK_PRECOND_KIND_COUNT ? precond_names[kind] : NULL;
}

const char *playbook_check_name(uint8_t kind) {
    return kind < PLAYBOOK_CHECK_KIND_COUNT ? check_names[kind] : NULL;
}

const char *playbook_step_name(uint8_t kind) {
    return kind < PLAYBOOK_STEP_KIND_COUNT ? step_names[kind] : NULL;
}

const char *playbook_field_name(uint8_t kind) {
    return kind < PLAYBOOK_FIELD_KIND_COUNT ? field_names[kind] : NULL;
}

const char *playbook_media_name(uint8_t kind) {
    return kind < PLAYBOOK_MEDIA_SLOT_COUNT ? media_names[kind] : NULL;
}

const char *playbook_key_name(uint8_t kind) {
    return kind < PLAYBOOK_KEY_KIND_COUNT ? key_names[kind] : NULL;
}

const char *playbook_qid_name(uint8_t qid) {
    return qid < PLAYBOOK_QID_COUNT ? qid_names[qid] : NULL;
}

const char *playbook_preview_item_name(uint8_t item) {
    if (item < PLAYBOOK_FIELD_KIND_COUNT) {
        return field_names[item];
    }
    if (item < PLAYBOOK_PREVIEW_ITEMS_COUNT) {
        return media_names[item - PLAYBOOK_FIELD_KIND_COUNT];
    }
    return NULL;
}
