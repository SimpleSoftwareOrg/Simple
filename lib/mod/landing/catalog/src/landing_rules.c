#include "lib/mod/landing/catalog/src/landing_rules.h"

#include <stddef.h>
#include <string.h>

typedef struct place {
    const ev_entry *entry;
    size_t offset;
} place;

typedef struct code {
    const ev_entry *entry;
    size_t offset;
    uint8_t most;
} code;

static const place keys[] = {
    {&landing_brought_entry, offsetof(landing_brought, item)}, {&landing_brought_entry, offsetof(landing_brought, run)},
    {&landing_offered_entry, offsetof(landing_offered, item)}, {&landing_offered_entry, offsetof(landing_offered, run)},
    {&landing_agreed_entry, offsetof(landing_agreed, run)}, {&landing_agreed_entry, offsetof(landing_agreed, settled)},
    {&landing_not_agreed_entry, offsetof(landing_not_agreed, run)}, {&landing_not_agreed_entry, offsetof(landing_not_agreed, settled)},
    {&landing_wished_entry, offsetof(landing_wished, act)}, {&landing_left_entry, offsetof(landing_left, item)},
    {&landing_owed_entry, offsetof(landing_owed, item)}, {&landing_task_wanted_entry, offsetof(landing_task_wanted, item)},
};

static const place ids_set[] = {
    {&landing_brought_entry, offsetof(landing_brought, commit)}, {&landing_offered_entry, offsetof(landing_offered, commit)},
    {&landing_agreed_entry, offsetof(landing_agreed, commit)}, {&landing_not_agreed_entry, offsetof(landing_not_agreed, commit)},
    {&landing_fit_wanted_entry, offsetof(landing_fit_wanted, on_commit)}, {&landing_asked_entry, offsetof(landing_asked, tree)},
    {&landing_asked_entry, offsetof(landing_asked, ahead)}, {&landing_listed_entry, offsetof(landing_listed, tree)},
    {&landing_opened_entry, offsetof(landing_opened, to_commit)}, {&landing_opened_entry, offsetof(landing_opened, to_tree)},
    {&landing_landed_entry, offsetof(landing_landed, commit)}, {&landing_landed_entry, offsetof(landing_landed, tree)},
    {&landing_moved_outside_entry, offsetof(landing_moved_outside, commit)}, {&landing_good_entry, offsetof(landing_good, commit)},
    {&landing_good_entry, offsetof(landing_good, tree)}, {&landing_copy_wanted_entry, offsetof(landing_copy_wanted, commit)},
};

static const place ids[] = {
    {&landing_brought_entry, offsetof(landing_brought, tree)}, {&landing_offered_entry, offsetof(landing_offered, tree)},
    {&landing_left_entry, offsetof(landing_left, tree)}, {&landing_fitted_entry, offsetof(landing_fitted, tree)},
    {&landing_fitted_entry, offsetof(landing_fitted, commit)}, {&landing_opened_entry, offsetof(landing_opened, from_commit)},
    {&landing_opened_entry, offsetof(landing_opened, from_tree)}, {&landing_said_entry, offsetof(landing_said, commit)},
    {&landing_said_entry, offsetof(landing_said, tree)}, {&landing_moved_outside_entry, offsetof(landing_moved_outside, tree)},
    {&landing_copy_wanted_entry, offsetof(landing_copy_wanted, from_commit)}, {&landing_copied_entry, offsetof(landing_copied, commit)},
};

static const place digests_set[] = {
    {&landing_run_over_entry, offsetof(landing_run_over, order_digest)}, {&landing_asked_entry, offsetof(landing_asked, key)},
    {&landing_answer_came_entry, offsetof(landing_answer_came, key)}, {&landing_answer_came_entry, offsetof(landing_answer_came, answer)},
    {&landing_withdrawn_entry, offsetof(landing_withdrawn, question)}, {&landing_opened_entry, offsetof(landing_opened, question)},
    {&landing_opened_entry, offsetof(landing_opened, answer)}, {&landing_good_entry, offsetof(landing_good, question)},
};

static const code codes[] = {
    {&landing_brought_entry, offsetof(landing_brought, word_kind), LANDING_WORD_PUSH},
    {&landing_brought_entry, offsetof(landing_brought, source), LANDING_SOURCE_RULE},
    {&landing_brought_entry, offsetof(landing_brought, tree_kind), LANDING_TREE_GIT},
    {&landing_offered_entry, offsetof(landing_offered, word_kind), LANDING_WORD_PUSH},
    {&landing_offered_entry, offsetof(landing_offered, class), LANDING_CLASS_PRODUCTION},
    {&landing_offered_entry, offsetof(landing_offered, source), LANDING_SOURCE_RULE},
    {&landing_offered_entry, offsetof(landing_offered, tree_kind), LANDING_TREE_GIT},
    {&landing_agreed_entry, offsetof(landing_agreed, kind), LANDING_AGREES_READ_AFTER},
    {&landing_agreed_entry, offsetof(landing_agreed, role), LANDING_ROLE_RULE},
    {&landing_agreed_entry, offsetof(landing_agreed, class), LANDING_CLASS_PRODUCTION},
    {&landing_not_agreed_entry, offsetof(landing_not_agreed, why), LANDING_SAYS_NO_STOPPED},
    {&landing_wished_entry, offsetof(landing_wished, what), LANDING_WISH_OPEN},
    {&landing_wished_entry, offsetof(landing_wished, reason), LANDING_REASON_NOT_TOLD},
    {&landing_answered_entry, offsetof(landing_answered, result), LANDING_RESULT_TAKEN_FOR_LATER},
    {&landing_answered_entry, offsetof(landing_answered, why), LANDING_REFUSED_OTHER_PERSON},
    {&landing_joined_entry, offsetof(landing_joined, class), LANDING_CLASS_PRODUCTION},
    {&landing_held_entry, offsetof(landing_held, why), LANDING_HELD_OWNER}, {&landing_left_entry, offsetof(landing_left, why), LANDING_LEFT_NOT_HERE},
    {&landing_left_entry, offsetof(landing_left, refusal), LANDING_WONT_NOT_HERE},
    {&landing_fit_wanted_entry, offsetof(landing_fit_wanted, what), LANDING_FIT_UNDO},
    {&landing_run_over_entry, offsetof(landing_run_over, how), LANDING_RUN_NOT_KNOWN},
    {&landing_fitted_entry, offsetof(landing_fitted, result), LANDING_FITTED_NOT_HERE},
    {&landing_fitted_entry, offsetof(landing_fitted, built_on), LANDING_BUILT_ON_USERS},
    {&landing_fitted_entry, offsetof(landing_fitted, layout), LANDING_LAYOUT_CHANGED},
    {&landing_fitted_entry, offsetof(landing_fitted, protected), LANDING_GUARD_JUDGE},
    {&landing_fitted_entry, offsetof(landing_fitted, tree_kind), LANDING_TREE_GIT},
    {&landing_asked_entry, offsetof(landing_asked, form), LANDING_FORM_LIST}, {&landing_asked_entry, offsetof(landing_asked, use), LANDING_USE_CHECK},
    {&landing_asked_entry, offsetof(landing_asked, why), LANDING_ASKS_REPAIRS},
    {&landing_asked_entry, offsetof(landing_asked, tree_kind), LANDING_TREE_GIT},
    {&landing_answer_came_entry, offsetof(landing_answer_came, what), LANDING_CAME_NOT_READABLE},
    {&landing_listed_entry, offsetof(landing_listed, tree_kind), LANDING_TREE_GIT},
    {&landing_told_entry, offsetof(landing_told, verdict), LANDING_VERDICT_LOWER_LEVEL},
    {&landing_told_entry, offsetof(landing_told, level), LANDING_LEVEL_CLEAN_MACHINE},
    {&landing_dropped_entry, offsetof(landing_dropped, why), LANDING_DROPPED_NEWER_QUESTION},
    {&landing_cleared_entry, offsetof(landing_cleared, why), LANDING_CLEARED_AGREED},
    {&landing_withdrawn_entry, offsetof(landing_withdrawn, line), LANDING_LINE_GOOD},
    {&landing_withdrawn_entry, offsetof(landing_withdrawn, why), LANDING_WITHDRAWN_LATE_RED},
    {&landing_machine_doubted_entry, offsetof(landing_machine_doubted, state), LANDING_MACHINE_TRUSTED},
    {&landing_opened_entry, offsetof(landing_opened, line), LANDING_LINE_GOOD},
    {&landing_opened_entry, offsetof(landing_opened, tree_kind), LANDING_TREE_GIT},
    {&landing_said_entry, offsetof(landing_said, program), LANDING_PROGRAM_COPY},
    {&landing_said_entry, offsetof(landing_said, result), LANDING_SAID_NOT_KNOWN},
    {&landing_said_entry, offsetof(landing_said, refusal), LANDING_WONT_NOT_HERE},
    {&landing_landed_entry, offsetof(landing_landed, tree_kind), LANDING_TREE_GIT},
    {&landing_moved_outside_entry, offsetof(landing_moved_outside, line), LANDING_LINE_GOOD},
    {&landing_moved_outside_entry, offsetof(landing_moved_outside, tree_kind), LANDING_TREE_GIT},
    {&landing_marked_entry, offsetof(landing_marked, line), LANDING_LINE_GOOD},
    {&landing_marked_entry, offsetof(landing_marked, state), LANDING_MARK_GREEN_AGAIN},
    {&landing_marked_entry, offsetof(landing_marked, fault), LANDING_FAULT_NOT_SEARCHED},
    {&landing_owed_entry, offsetof(landing_owed, state), LANDING_OWES_ITEM_KNOWN},
    {&landing_good_entry, offsetof(landing_good, state), LANDING_GOOD_DOUBTED}, {&landing_good_entry, offsetof(landing_good, tree_kind), LANDING_TREE_GIT},
    {&landing_door_entry, offsetof(landing_door, reason), LANDING_REASON_NOT_TOLD}, {&landing_door_entry, offsetof(landing_door, state), LANDING_DOOR_ENDS},
    {&landing_door_entry, offsetof(landing_door, way), LANDING_WAY_SHUT},
    {&landing_copy_wanted_entry, offsetof(landing_copy_wanted, sort), LANDING_SORT_PUBLIC},
    {&landing_copy_wanted_entry, offsetof(landing_copy_wanted, line), LANDING_LINE_RELEASE_MARK},
    {&landing_copied_entry, offsetof(landing_copied, sort), LANDING_SORT_PUBLIC},
    {&landing_copied_entry, offsetof(landing_copied, line), LANDING_LINE_RELEASE_MARK},
    {&landing_copied_entry, offsetof(landing_copied, result), LANDING_COPIED_NOT_KNOWN},
    {&landing_task_wanted_entry, offsetof(landing_task_wanted, why), LANDING_TASK_GOOD_STUCK},
};

bool landing_together(uint64_t one, uint64_t other) {
    return (one != 0) == (other != 0);
}

static bool any_set(const uint8_t *bytes, uint32_t count) {
    uint32_t together = 0;
    for (uint32_t index = 0; index < count; index++) together |= bytes[index];
    return together != 0;
}

bool landing_digest_set(const uint8_t digest[LANDING_DIGEST_BYTES]) {
    return any_set(digest, LANDING_DIGEST_BYTES);
}

bool landing_stored(const uint8_t digest[LANDING_DIGEST_BYTES], uint32_t bytes) {
    return landing_digest_set(digest) == (bytes != 0);
}

ev_bytes landing_behind(ev_bytes payload, uint32_t fixed) {
    return (ev_bytes){.bytes = payload.bytes + fixed, .len = payload.len - fixed};
}

bool landing_id_fits(const uint8_t name[LANDING_DIGEST_BYTES], uint32_t id_bytes) {
    if (id_bytes == LANDING_DIGEST_BYTES) return true;
    return id_bytes == LANDING_ID_BYTES_LEAST && !any_set(name + id_bytes, LANDING_DIGEST_BYTES - id_bytes);
}

bool landing_key_fits(const landing_key *key) {
    return landing_together(key->seq, key->cluster) && landing_together(key->seq, key->epoch);
}

bool landing_list_fits(ev_bytes text, uint32_t start, uint32_t bytes, uint32_t *count) {
    *count = 0;
    if (start > text.len || bytes > text.len - start) return false;
    for (uint32_t index = 0; index < bytes; index++) {
        if (text.bytes[start + index] == 0) ++*count;
    }
    return bytes == 0 || text.bytes[start + bytes - 1] == 0;
}

static uint32_t id_bytes_of(const ev_entry *entry, const unsigned char *event) {
    for (uint32_t index = 0; index < entry->field_count; index++) {
        if (strcmp(entry->fields[index].name, "id_bytes") == 0) return event[entry->fields[index].offset];
    }
    return LANDING_DIGEST_BYTES;
}

typedef bool (*holds)(const unsigned char *field, uint32_t id_bytes);

static bool key_holds(const unsigned char *field, uint32_t id_bytes) {
    landing_key key;
    (void)id_bytes;
    memcpy(&key, field, sizeof key);
    return landing_key_fits(&key);
}

static bool id_holds(const unsigned char *field, uint32_t id_bytes) {
    return landing_digest_set(field) && landing_id_fits(field, id_bytes);
}

static bool digest_holds(const unsigned char *field, uint32_t id_bytes) {
    (void)id_bytes;
    return landing_digest_set(field);
}

typedef struct rule {
    const place *places;
    size_t count;
    holds check;
} rule;

static const rule rules[] = {
    {keys, sizeof keys / sizeof keys[0], key_holds},
    {ids_set, sizeof ids_set / sizeof ids_set[0], id_holds},
    {ids, sizeof ids / sizeof ids[0], landing_id_fits},
    {digests_set, sizeof digests_set / sizeof digests_set[0], digest_holds},
};

static bool rule_holds(const rule *one, const ev_entry *entry, const unsigned char *event) {
    uint32_t id_bytes = id_bytes_of(entry, event);
    for (size_t index = 0; index < one->count; index++) {
        if (one->places[index].entry == entry && !one->check(event + one->places[index].offset, id_bytes)) return false;
    }
    return true;
}

bool landing_rules_hold(const ev_entry *entry, const unsigned char *event) {
    for (size_t index = 0; index < sizeof codes / sizeof codes[0]; index++) {
        if (codes[index].entry == entry && event[codes[index].offset] > codes[index].most) return false;
    }
    for (size_t index = 0; index < sizeof rules / sizeof rules[0]; index++) {
        if (!rule_holds(&rules[index], entry, event)) return false;
    }
    return true;
}
