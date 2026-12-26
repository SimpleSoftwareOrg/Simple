#include "lib/view/newmark/src/newmark_internal.h"

const char newmark_more_words[] = "To more people";
const char newmark_back_words[] = "Send back";
const char newmark_back_follows[] = "Off for you again, the others never had it.";

void newmark_put(core_buf_t *line, const char *words) {
    core_buf_put_str(line, core_str_from_cstr(words));
}

void newmark_put_reach(const newmark_change *change, core_buf_t *line) {
    newmark_put(line, "Then ");
    core_buf_put_u64(line, change->reach);
    newmark_put(line, " of ");
    core_buf_put_u64(line, change->reach_of);
    newmark_put(line, " people. Everybody after a day in which no figure got worse, or when somebody of the team says so with a passkey.");
}

void newmark_put_link(const newmark_change *change, newmark_answered answer, core_buf_t *line) {
    core_buf_put_str(line, change->elsewhere);
    newmark_put(line, "?open=");
    core_buf_put_u64(line, change->question);
    newmark_put(line, answer == NEWMARK_MORE ? "-more" : "-back");
}
