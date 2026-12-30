#include "apps/factory/panels/decision/src/decision_internal.h"

#include <string.h>

typedef struct answers_spec {
    const char *words;
    const char *follows;
    decision_action action;
    answerbar_kind kind;
    bool lasts;
} answers_spec;

static bool answers_format(char room[DECISION_FOLLOWS_ROOM], const char *before, uint64_t run, const char *after) {
    core_buf_t line;
    if (!core_buf_init(&line, room, DECISION_FOLLOWS_ROOM)) return false;
    decision_put(&line, before);
    core_buf_put_u64(&line, run);
    decision_put(&line, after);
    return !core_buf_overflow(&line);
}

static void answers_push(answerbar_decision *decision, const answers_spec *spec) {
    answerbar_answer *slot = &decision->answers[decision->count];
    *slot = (answerbar_answer){.words = core_str_from_cstr(spec->words),
                               .follows = core_str_from_cstr(spec->follows),
                               .action = spec->action,
                               .kind = spec->kind,
                               .lasts = spec->lasts,
                               .touch = false};
    decision->count++;
}

static uint32_t answers_unchecked(const decision_facts *facts) {
    if ((facts->has & PANEL_HAS_POINTS) == 0) return 1;
    return facts->not_checked > ANSWERBAR_COUNT_MAX ? ANSWERBAR_COUNT_MAX : facts->not_checked;
}

static bool answers_fill_first(const decision_facts *facts, decision_words *room, answerbar_decision *decision) {
    if ((facts->can & PANEL_CAN_PUBLISH) != 0 && decision_all_opened(facts)) {
        answers_spec spec = {"Publish", room->publish, DECISION_PUBLISH, ANSWERBAR_YES, false};
        if (!answers_format(room->publish, "Publishes the patch of run ", facts->run, " as a pull request.")) return false;
        answers_push(decision, &spec);
    }
    if ((facts->can & PANEL_CAN_RETRY) != 0 && facts->kind == PANEL_ENTRY_FAILED) {
        answers_spec spec = {"Try again", room->retry, DECISION_RETRY, ANSWERBAR_YES, false};
        if (!answers_format(room->retry, "Starts a new try of run ", facts->run, " from scratch, without a note.")) return false;
        answers_push(decision, &spec);
    }
    return true;
}

static bool answers_fill_last(const decision_facts *facts, decision_words *room, answerbar_decision *decision) {
    if ((facts->can & PANEL_CAN_SEND_BACK) != 0) {
        answers_spec spec = {"Send back with a note", room->send_back, DECISION_SEND_BACK, ANSWERBAR_BACK, false};
        if (!answers_format(room->send_back, "Starts a new try from the patch of run ", facts->run, " with your note.")) return false;
        answers_push(decision, &spec);
    }
    if ((facts->can & PANEL_CAN_DISCARD) != 0) {
        answers_spec spec = {"Discard", room->discard, DECISION_DISCARD, ANSWERBAR_YES, true};
        if (!answers_format(room->discard, "Discards run ", facts->run, ".")) return false;
        answers_push(decision, &spec);
        decision->about |= ANSWERBAR_ABOUT_DELETION;
    }
    return true;
}

bool decision_answers(const decision_facts *facts, decision_words *room, answerbar_decision *decision) {
    if (facts == NULL || room == NULL || decision == NULL) return false;
    memset(room, 0, sizeof *room);
    memset(decision, 0, sizeof *decision);
    if (!decision_sound(facts)) return false;
    decision->work = facts->run;
    memcpy(decision->shown, facts->change.digest, PANEL_DIGEST_BYTES);
    decision->unchecked = answers_unchecked(facts);
    decision->silence = core_str_from_cstr("it waits for you.");
    if (!answers_fill_first(facts, room, decision) || !answers_fill_last(facts, room, decision) || decision->count == 0) {
        memset(decision, 0, sizeof *decision);
        return false;
    }
    return true;
}
