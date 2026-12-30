#include <string.h>

#include "lib/mod/acts/catalog/acts_rules.h"
#include "lib/mod/keyring/src/keyring_glue.h"
#include "lib/mod/keyring/src/keyring_inner.h"

typedef struct deed {
    const keyring_asked *asked;
    const keyring_opener *leaves;
    acts_asked question;
    uint8_t why;
} deed;

static bool digest_same(const uint8_t *one, const uint8_t *other) {
    return memcmp(one, other, ACTS_DIGEST_BYTES) == 0;
}

static bool find_out(const keyring_openers *openers, const acts_accepted *accepted, deed *found) {
    uint8_t *digest = found->question.subject_digest;
    keyring_present present = keyring_present_in(openers);
    for (uint32_t opener = 1; opener <= KEYRING_OPENERS_MOST; opener++) {
        if ((present.openers & keyring_bit(opener)) == 0u) continue;
        found->leaves = keyring_opener_of(openers, opener);
        for (uint8_t why = KEYRING_GONE; why <= KEYRING_STOLEN; why++) {
            found->why = why;
            if (!keyring_out_digest(found->leaves, why, digest)) return false;
            if (digest_same(digest, accepted->subject_digest)) return true;
        }
    }
    return false;
}

static bool find_in(const keyring_lists *lists, const acts_accepted *accepted, keyring_scratch *room, deed *found) {
    const keyring_asked *asked = keyring_asked_of(lists->waiting, accepted->reference, accepted->act);
    if (asked == NULL) return false;
    found->asked = asked;
    found->leaves = keyring_opener_of(lists->openers, asked->replaces);
    found->why = KEYRING_REPLACED;
    found->question.kind = keyring_act_kind(asked->kind);
    return keyring_question_digest(lists->openers, asked, room, found->question.subject_digest);
}

static bool find_deed(const keyring_lists *lists, const acts_accepted *accepted, keyring_scratch *room, deed *found) {
    *found = (deed){.question = {.reference = accepted->reference, .kind = ACTS_MACHINE_OUT, .asking_part = ACTS_PART_KEYS}};
    return accepted->kind == ACTS_MACHINE_OUT ? find_out(lists->openers, accepted, found) : find_in(lists, accepted, room, found);
}

static acts_use may_use(const deed *found, const keyring_yes *yes, const ev_head *head) {
    acts_own_clock clock = {.accepted_seq = yes->seq, .tick_seq = head->seq, .tick_time_us = head->time_us};
    return acts_may_use(&found->question, &yes->accepted, &clock);
}

static bool still_waits(acts_use use) {
    return use == ACTS_USE_OLD_CLOCK || use == ACTS_USE_NO_TIME || use == ACTS_USE_TOO_EARLY || use == ACTS_USE_TOO_LATE;
}

static bool say_added(const keyring_asked *asked, const acts_accepted *accepted, uint16_t opener, ev_out *out) {
    keyring_opener_added added = {.act = accepted->act, .person = accepted->person, .opener = opener, .machine = asked->machine,
                                  .kind = asked->kind, .name_held = asked->name_held, .seal_version = asked->seal_version,
                                  .public_bytes = asked->public_bytes, .name_bytes = asked->name_bytes, .seal_key = asked->seal_key};
    unsigned char *tail = keyring_emit_opener_added(out, &added, (uint32_t)asked->public_bytes + asked->name_bytes);
    if (tail == NULL) return false;
    memcpy(tail, asked->public_part, asked->public_bytes);
    memcpy(tail + asked->public_bytes, asked->name, asked->name_bytes);
    ev_commit(out);
    return true;
}

static bool let_in(const keyring_lists *lists, const deed *found, const acts_accepted *accepted, ev_out *out) {
    keyring_present after = keyring_present_in(lists->openers);
    keyring_opener_removed removed = {.act = accepted->act, .why = KEYRING_REPLACED};
    uint16_t opener = keyring_free_number(lists);
    if (opener == 0u || !keyring_may_add(lists->openers, found->asked) || !say_added(found->asked, accepted, opener, out)) return false;
    after.openers |= keyring_bit(opener);
    if (found->asked->kind == KEYRING_MACHINE) after.machines++;
    else after.papers = 1;
    if (found->leaves == NULL) {
        keyring_want_lock(lists, &after, KEYRING_LOCK_OPENER_IN, out);
        return true;
    }
    removed.opener = found->leaves->opener;
    after.openers &= ~keyring_bit(removed.opener);
    if (!keyring_emit_opener_removed(out, &removed)) return false;
    keyring_want_lock(lists, &after, KEYRING_LOCK_OPENER_REPLACED, out);
    return true;
}

static bool take_out(const keyring_lists *lists, const deed *found, const acts_accepted *accepted, ev_out *out) {
    const keyring_opener *row = found->leaves;
    keyring_present after = keyring_present_in(lists->openers);
    keyring_opener_removed removed = {.act = accepted->act, .opener = row->opener, .why = found->why};
    keyring_leaver leaver = {.since_seq = row->added_seq, .opener = row->opener, .why = found->why};
    if (!keyring_may_leave(lists->openers, row->opener, found->why)) return false;
    after.openers &= ~keyring_bit(row->opener);
    after.machines--;
    if (!keyring_emit_opener_removed(out, &removed) || !keyring_say_stale(lists->keys, &leaver, out)) return false;
    keyring_want_lock(lists, &after, KEYRING_LOCK_OPENER_OUT, out);
    return true;
}

void keyring_do_one(const keyring_lists *lists, keyring_scratch *room, const ev_head *head, ev_out *out) {
    for (uint32_t index = 0; index < keyring_agreed_held(&room->agreed); index++) {
        const acts_accepted *accepted = &room->agreed.rows[index].accepted;
        deed found;
        bool known = find_deed(lists, accepted, room, &found);
        acts_use use = known ? may_use(&found, &room->agreed.rows[index], head) : ACTS_USE_OTHER_ACT;
        acts_ended ended;
        bool done = false;
        if (still_waits(use)) continue;
        if (use == ACTS_USE_NOW) done = found.asked == NULL ? take_out(lists, &found, accepted, out) : let_in(lists, &found, accepted, out);
        ended = (acts_ended){.act = accepted->act, .reference = accepted->reference, .how = done ? ACTS_DONE : ACTS_FAILED,
                             .asking_part = accepted->asking_part};
        keyring_agreed_on_ended(&room->agreed, head, &ended);
        keyring_emit_act_ended(out, &ended);
        return;
    }
}
