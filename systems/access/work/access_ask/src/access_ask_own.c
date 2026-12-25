#include <stdint.h>

#include "systems/access/work/access_ask/src/access_ask_glue.h"

uint8_t access_ask_do_list(const access_ask_run *run) {
    access_ask_answer(run, ACCESS_LIST, ACCESS_NOT_REFUSED, run->wish.number);
    return ACCESS_NOT_REFUSED;
}

uint8_t access_ask_do_invite(const access_ask_run *run) {
    access_ask_answer(run, ACCESS_PAGE, ACCESS_NOT_REFUSED, 0);
    return ACCESS_NOT_REFUSED;
}

uint8_t access_ask_do_passkey_remove(const access_ask_run *run) {
    passkeys_holder holder = {.person = run->asker.person, .owner = run->asker.owner};
    passkeys_answer answer = passkeys_may_remove(run->facts.keys, holder, run->wish.first);
    passkeys_removed removed = {
        .key = run->wish.first,
        .person = run->asker.person,
        .by_person = run->asker.person,
        .why = PASSKEYS_REMOVED_BY_HAND,
    };
    if (answer == PASSKEYS_NOT_THEIRS) return ACCESS_NOT_THERE;
    if (answer == PASSKEYS_IS_THE_LAST) return ACCESS_LAST_PASSKEY;
    if (answer == PASSKEYS_NEEDS_A_SECOND) return ACCESS_NEEDS_SECOND;
    if (answer != PASSKEYS_ALLOWED) return ACCESS_NOT_POSSIBLE;
    access_ask_answer(run, ACCESS_DONE, ACCESS_NOT_REFUSED, run->wish.number);
    (void)access_ask_emit_passkeys_removed(run->out, &removed);
    return ACCESS_NOT_REFUSED;
}

uint8_t access_ask_do_session_end(const access_ask_run *run) {
    passkeys_session_ended ended = {.session = run->wish.first, .how = PASSKEYS_ENDED_FROM_OTHER};
    if (passkeys_may_end(run->facts.sessions, run->asker.person, run->wish.first) != PASSKEYS_ALLOWED) {
        return ACCESS_NOT_THERE;
    }
    access_ask_answer(run, ACCESS_DONE, ACCESS_NOT_REFUSED, run->wish.number);
    (void)access_ask_emit_passkeys_session_ended(run->out, &ended);
    return ACCESS_NOT_REFUSED;
}

uint8_t access_ask_do_act_refuse(const access_ask_run *run) {
    const acts_open *act = acts_of(run->facts.waiting, run->wish.number);
    acts_ended ended = {0};
    if (act == NULL || acts_over(act, run->head->time_us)) return ACCESS_NOT_THERE;
    if (act->person != 0u) return ACCESS_AGREED_ALREADY;
    ended.act = act->act;
    ended.reference = act->reference;
    ended.by_person = run->asker.person;
    ended.how = ACTS_REFUSED;
    ended.asking_part = act->asking_part;
    access_ask_answer(run, ACCESS_DONE, ACCESS_NOT_REFUSED, run->wish.number);
    (void)access_ask_emit_acts_ended(run->out, &ended);
    return ACCESS_NOT_REFUSED;
}

uint8_t access_ask_do_content_open(const access_ask_run *run) {
    looks_asked asked = {
        .tap = 0,
        .event = run->wish.number,
        .person = run->asker.person,
        .system = run->wish.system,
        .kind = run->wish.kind,
        .why = run->wish.why,
        .asker_class = run->asker.kind == ACTS_ASKER_PERSON ? LOOKS_ASKER_PERSON : LOOKS_ASKER_AGENT,
    };
    access_ask_answer(run, ACCESS_WAITS, ACCESS_NOT_REFUSED, run->wish.number);
    (void)access_ask_emit_looks_asked(run->out, &asked);
    return ACCESS_NOT_REFUSED;
}
