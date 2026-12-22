#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_tools/run_tools_text.h"

static void say_taken(core_buf_t *text, const run_answered *answer) {
    static const char *const after[] = {"", " started for issue ", ": stop asked", ": publishing", ": discarding",
                                        " started for issue ", ""};
    uint8_t verb = answer->verb <= RUN_VERB_ISSUES ? answer->verb : 0;
    run_tools_put_number(text, "run ", answer->run_id, after[verb]);
    if (verb == RUN_VERB_START || verb == RUN_VERB_RETRY) core_buf_put_u64(text, answer->issue);
}

static void say_wrong_state(core_buf_t *text, const run_answered *answer, const run_ledger_row *row) {
    run_tools_put_number(text, "run ", answer->run_id, " is ");
    run_tools_put(text, row == NULL ? "gone" : run_tools_phase_word(row->phase));
    if (row != NULL && answer->verb == RUN_VERB_PUBLISH && row->phase == RUN_PHASE_READY && row->verdict != RUN_PATCH_GOOD) {
        run_tools_put(text, ", but its patch is refused (");
        run_tools_put(text, run_tools_verdict_word(row->verdict));
        run_tools_put(text, ")");
    }
    run_tools_put(text, ": this is not possible now");
}

void run_tools_say_answer(core_buf_t *text, const run_answered *answer, const run_ledger_row *row) {
    if (answer->answer == RUN_ANSWER_TAKEN) say_taken(text, answer);
    else if (answer->answer == RUN_ANSWER_BUSY) run_tools_put_number(text, "busy: run ", answer->run_id, " is working");
    else if (answer->answer == RUN_ANSWER_UNKNOWN_RUN) run_tools_put(text, "no such run");
    else if (answer->answer == RUN_ANSWER_WRONG_STATE) say_wrong_state(text, answer, row);
    else if (answer->answer == RUN_ANSWER_BAD_ISSUE) run_tools_put(text, "issue must be an integer from 1 to 99999999");
    else run_tools_put(text, "refused: a run takes at most 60 minutes");
}
