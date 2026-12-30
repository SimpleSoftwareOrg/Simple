#include <string.h>

#include "lib/view/answerbar/src/answerbar_internal.h"

enum { PAIR_CHOICE = 2 };

typedef struct words_pair {
    const char *words;
    const char *follows;
} words_pair;

static const char *const words_notices[] = {
    [ANSWERBAR_NO_NOTICE] = "",
    [ANSWERBAR_WORK_CHANGED] = "This changed while you looked at it. Please look again, then answer.",
    [ANSWERBAR_TOO_QUICK] = "That was very quick, so nothing was sent. Please wait two seconds and press once more.",
    [ANSWERBAR_TOO_LATE] = "This stood open for a long time, so nothing was sent. Please press once more.",
    [ANSWERBAR_NOT_TOUCHED] = "Your passkey was not touched in time, so nothing was sent. Please press once more.",
    [ANSWERBAR_NOT_STORED] = "Your answer was not stored. Please press once more.",
    [ANSWERBAR_REMARKS_CHANGED] = "The remarks changed, so nothing was sent. Please look again, then press once more.",
};

static const words_pair words_phases[] = {
    [ANSWERBAR_EMPTY] = {"No question waits here", "There is nothing to answer."},
    [ANSWERBAR_ASKING] = {"Choose first", "Then this button says all that follows."},
    [ANSWERBAR_TOUCHING] = {"Touch your passkey", "Nothing is sent before that."},
    [ANSWERBAR_STORING] = {"Your answer is being stored", "It does not count before that."},
    [ANSWERBAR_DONE] = {"Done: ", ""},
    [ANSWERBAR_STALE] = {"Wait for the newer version", "Your press did not count."},
};

static void words_put(core_buf_t *line, const char *words) {
    core_buf_put_str(line, core_str_from_cstr(words));
}

static void words_count(core_buf_t *line, uint32_t count, const char *one, const char *more) {
    if (count == 0) return;
    words_put(line, " with ");
    core_buf_put_u64(line, count);
    words_put(line, count == 1 ? one : more);
}

core_str_t answerbar_notice_words(answerbar_notice notice) {
    return core_str_from_cstr(words_notices[notice]);
}

void answerbar_put_words(const answerbar_bar *bar, const answerbar_decision *decision, uint32_t slot, core_buf_t *line) {
    core_buf_put_u64(line, slot);
    words_put(line, ". ");
    core_buf_put_str(line, decision->answers[slot - 1].words);
    if (slot == answerbar_choice(bar)) words_put(line, " (chosen)");
}

void answerbar_put_follows(const answerbar_answer *answer, core_buf_t *line) {
    char last = answer->follows.ptr[answer->follows.len - 1];
    core_buf_put_str(line, answer->follows);
    if (memchr(".!?", last, sizeof ".!?" - 1) == NULL) words_put(line, ".");
    if (answer->lasts) words_put(line, " This cannot be undone.");
    if (answer->touch) words_put(line, " It asks for your passkey.");
}

static void words_answer(const answerbar_bar *bar, const answerbar_decision *decision, uint32_t slot, core_buf_t *line) {
    const answerbar_answer *answer = &decision->answers[slot - 1];
    core_buf_put_str(line, answer->words);
    if (answer->kind == ANSWERBAR_BACK) words_count(line, bar->remarks, " remark", " remarks");
    if (answer->kind == ANSWERBAR_YES) words_count(line, decision->unchecked, " thing not checked", " things not checked");
}

static void words_choose(uint32_t count, core_buf_t *line) {
    words_put(line, "Choose 1");
    if (count > 1) {
        words_put(line, count == PAIR_CHOICE ? " or " : " to ");
        core_buf_put_u64(line, count);
    }
    words_put(line, " first");
}

void answerbar_put_main(const answerbar_bar *bar, const answerbar_decision *decision, core_buf_t *line) {
    uint32_t slot = answerbar_choice(bar);
    if (bar->phase == ANSWERBAR_ASKING && slot == 0) {
        words_choose(bar->count, line);
        return;
    }
    if (bar->phase != ANSWERBAR_ASKING) words_put(line, words_phases[bar->phase].words);
    if (bar->phase == ANSWERBAR_ASKING || bar->phase == ANSWERBAR_DONE) words_answer(bar, decision, slot, line);
}

void answerbar_put_main_follows(const answerbar_bar *bar, const answerbar_decision *decision, core_buf_t *line) {
    uint32_t slot = answerbar_choice(bar);
    bool answered = bar->phase == ANSWERBAR_ASKING || bar->phase == ANSWERBAR_DONE;
    if (answered && slot != 0) {
        answerbar_put_follows(&decision->answers[slot - 1], line);
        return;
    }
    words_put(line, words_phases[bar->phase].follows);
}

bool answerbar_waits(const answerbar_decision *decision) {
    bool waits = decision->about != 0 || decision->silence.len == 0;
    for (uint32_t index = 0; index < decision->count && index < ANSWERBAR_ANSWERS_MAX; index++) {
        if (decision->answers[index].lasts) waits = true;
    }
    return waits;
}

void answerbar_put_silence(const answerbar_bar *bar, const answerbar_decision *decision, core_buf_t *line) {
    if (bar->phase == ANSWERBAR_EMPTY) return;
    words_put(line, "If you say nothing: ");
    if (answerbar_waits(decision)) {
        words_put(line, "it waits for you.");
    } else {
        core_buf_put_str(line, decision->silence);
    }
}
