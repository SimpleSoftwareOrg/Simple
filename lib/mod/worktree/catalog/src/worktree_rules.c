#include <string.h>

#include "lib/mod/worktree/catalog/src/worktree_rules.h"

enum { BITS_OF_A_BYTE = 8, MICROSECONDS_OF_A_MILLISECOND = 1000 };

typedef bool (*rule_fn)(const unsigned char *payload, const worktree_texts *texts);

typedef struct entry_rule {
    const ev_entry *entry;
    rule_fn holds;
} entry_rule;

static bool is_empty(const uint8_t *bytes, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

bool worktree_is_there(const uint8_t digest[WORKTREE_DIGEST_BYTES]) {
    return !is_empty(digest, WORKTREE_DIGEST_BYTES);
}

static bool id_holds(const uint8_t bytes[WORKTREE_DIGEST_BYTES], uint8_t id_bytes) {
    if (id_bytes == WORKTREE_ID_BYTES_LONG) return true;
    return id_bytes == WORKTREE_ID_BYTES_SHORT && is_empty(bytes + id_bytes, WORKTREE_DIGEST_BYTES - WORKTREE_ID_BYTES_SHORT);
}

static bool version_read_holds(const unsigned char *payload, const worktree_texts *texts) {
    worktree_version_read version;
    memcpy(&version, payload, sizeof version);
    (void)texts;
    return id_holds(version.commit, version.id_bytes) && id_holds(version.tree, version.id_bytes) &&
           worktree_is_there(version.tree) && worktree_is_there(version.digest);
}

static bool item_holds(const worktree_item *item) {
    if (item->seq == 0) return item->cluster == 0 && item->epoch == 0;
    return item->cluster != 0 && item->epoch != 0;
}

static bool run_holds(const worktree_opened *opened) {
    return (opened->run == 0) == (opened->run_from == WORKTREE_RUN_NONE) &&
           (opened->run_epoch != 0) == (opened->run_from == WORKTREE_RUN_OF_CREW);
}

static bool opened_holds(const unsigned char *payload, const worktree_texts *texts) {
    worktree_opened opened;
    memcpy(&opened, payload, sizeof opened);
    if (!item_holds(&opened.item) || !run_holds(&opened)) return false;
    if (opened.before != 0 && opened.may_wait == 0) return false;
    if (opened.limit_form == WORKTREE_LIMIT_NOT_SAID && opened.limits != 0) return false;
    return worktree_paths_hold(texts->parts[WORKTREE_OPENED_FOLDERS], opened.folders) &&
           worktree_paths_hold(texts->parts[WORKTREE_OPENED_LIMIT], opened.limits);
}

static bool scope_asked_holds(const unsigned char *payload, const worktree_texts *texts) {
    worktree_scope_asked asked;
    memcpy(&asked, payload, sizeof asked);
    bool about_folders = asked.what == WORKTREE_ASKS_FOR || asked.what == WORKTREE_ASKS_TO_GIVE_BACK;
    bool needs_person = asked.what == WORKTREE_ASKS_YES || asked.what == WORKTREE_ASKS_NO;
    if ((asked.request == 0) != about_folders || (asked.folders != 0) != about_folders) return false;
    if (needs_person && asked.person == 0) return false;
    return worktree_paths_hold(texts->parts[WORKTREE_SCOPE_FOLDERS], asked.folders);
}

static bool scope_changed_holds(const unsigned char *payload, const worktree_texts *texts) {
    worktree_scope_changed changed;
    memcpy(&changed, payload, sizeof changed);
    bool refused = changed.what == WORKTREE_SCOPE_REFUSED;
    bool needs_reason = refused || changed.what == WORKTREE_SCOPE_WAITS;
    if (needs_reason && changed.reason == 0) return false;
    if (changed.reason == WORKTREE_SCOPE_TOO_LATE && !refused) return false;
    if (changed.reason == WORKTREE_SCOPE_BAD_PATH && (!refused || changed.folders != 0)) return false;
    return changed.hinders <= changed.folders &&
           worktree_paths_hold(texts->parts[WORKTREE_SCOPE_FOLDERS], changed.folders);
}

bool worktree_command_is_cut(const worktree_called *called) {
    return called->command_bytes > WORKTREE_COMMAND_TEXT_MOST;
}

static uint32_t milliseconds_behind(const worktree_called *called) {
    uint32_t behind = 0;
    for (size_t index = sizeof called->spare; index > WORKTREE_CALLED_BEHIND_AT; index--) {
        behind = behind << BITS_OF_A_BYTE | called->spare[index - 1];
    }
    return behind;
}

bool worktree_call_began(const worktree_called *called, int64_t written_us, int64_t *began_us) {
    uint32_t behind = milliseconds_behind(called);
    int64_t behind_us = (int64_t)behind * MICROSECONDS_OF_A_MILLISECOND;
    if (behind == 0 || behind == UINT32_MAX || written_us < behind_us) return false;
    if (!is_empty(called->spare, WORKTREE_CALLED_BEHIND_AT)) return false;
    *began_us = written_us - behind_us;
    return true;
}

static bool text_of_command_holds(const worktree_called *called) {
    const uint32_t rest_of_a_character = 3;
    if (!worktree_command_is_cut(called)) return called->text_bytes == called->command_bytes;
    return called->text_bytes <= WORKTREE_COMMAND_TEXT_MOST && called->text_bytes + rest_of_a_character >= WORKTREE_COMMAND_TEXT_MOST;
}

static bool called_holds(const unsigned char *payload, const worktree_texts *texts) {
    worktree_called called;
    memcpy(&called, payload, sizeof called);
    (void)texts;
    return worktree_is_there(called.command_digest) && worktree_is_there(called.input_digest) == (called.input_bytes != 0) &&
           called.hidden <= called.command_bytes && is_empty(called.spare, WORKTREE_CALLED_BEHIND_AT) && text_of_command_holds(&called);
}

static bool answered_holds(const unsigned char *payload, const worktree_texts *texts) {
    worktree_answered answered;
    memcpy(&answered, payload, sizeof answered);
    bool left_edit = (answered.changed & WORKTREE_LEFT_EDIT) != 0;
    bool left_move = (answered.changed & WORKTREE_LEFT_MOVE) != 0;
    (void)texts;
    if ((answered.edit != 0) != left_edit || (left_move && !left_edit)) return false;
    if (answered.end == WORKTREE_CALL_REFUSED && answered.changed != 0) return false;
    return worktree_is_there(answered.digest) || (answered.bytes == 0 && answered.kept == 0);
}

static bool done_said_holds(const unsigned char *payload, const worktree_texts *texts) {
    worktree_done_said done;
    ev_bytes folders = texts->parts[WORKTREE_DONE_FOLDERS];
    memcpy(&done, payload, sizeof done);
    if (folders.len != 0 && memchr(folders.bytes, '\n', folders.len) != NULL) return false;
    return worktree_paths_hold(folders, done.folders);
}

static bool offered_holds(const unsigned char *payload, const worktree_texts *texts) {
    worktree_offered offered;
    ev_bytes reason = texts->parts[WORKTREE_OFFERED_REASON];
    memcpy(&offered, payload, sizeof offered);
    bool has_commit = worktree_is_there(offered.commit);
    if ((offered.id_bytes != 0) != has_commit || (offered.change != 0) != (offered.change_version != 0)) return false;
    if (has_commit && !id_holds(offered.commit, offered.id_bytes)) return false;
    if (offered.result == WORKTREE_OFFER_TAKEN && !has_commit) return false;
    return reason.len == 0 || memchr(reason.bytes, '\n', reason.len) == NULL;
}

static bool closed_holds(const unsigned char *payload, const worktree_texts *texts) {
    worktree_closed closed;
    memcpy(&closed, payload, sizeof closed);
    (void)texts;
    if (closed.landing != 0 && closed.how != WORKTREE_CLOSED_LANDED) return false;
    if (closed.how == WORKTREE_CLOSED_GOES_ON) return closed.other != 0;
    return closed.other == 0 || closed.how == WORKTREE_CLOSED_NOT_OPENED;
}

static const entry_rule rules[] = {
    {&worktree_version_read_entry, version_read_holds},
    {&worktree_opened_entry, opened_holds},
    {&worktree_scope_asked_entry, scope_asked_holds},
    {&worktree_scope_changed_entry, scope_changed_holds},
    {&worktree_edited_entry, worktree_edited_holds},
    {&worktree_row_said_entry, worktree_row_said_holds},
    {&worktree_moved_entry, worktree_moved_holds},
    {&worktree_edit_judged_entry, worktree_edit_judged_holds},
    {&worktree_fitted_entry, worktree_fitted_holds},
    {&worktree_called_entry, called_holds},
    {&worktree_answered_entry, answered_holds},
    {&worktree_done_said_entry, done_said_holds},
    {&worktree_offered_entry, offered_holds},
    {&worktree_line_seen_entry, NULL},
    {&worktree_closed_entry, closed_holds},
    {&worktree_quiet_entry, NULL},
    {&worktree_stopped_entry, NULL},
};

bool worktree_record_holds(const ev_entry *entry, const unsigned char *payload, uint32_t bytes) {
    worktree_texts texts;
    for (size_t index = 0; index < sizeof rules / sizeof rules[0]; index++) {
        if (rules[index].entry != entry) continue;
        if (!worktree_texts_read(entry, payload, bytes, &texts)) return false;
        return rules[index].holds == NULL || rules[index].holds(payload, &texts);
    }
    return false;
}
