#include "apps/factory/loop/issue/loopissue.h"
#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

enum { LOOPWORK_STEPS_NOTE = 2000, LOOPWORK_STEPS_WISH = 700, LOOPWORK_STEPS_CAUSE = 150 };

static void loopwork_put_wish(const loopbook_ticket *ticket, core_buf_t *note) {
    if (ticket->wish[0] == '\0') return;
    looptext_put(note, "It had been asked to do this, and nobody knows whether it is done:\n");
    loopissue_put_quoted(core_str_from_cstr(ticket->wish), LOOPWORK_STEPS_WISH, note);
    looptext_put(note, "Do that first, as far as it is not done. ");
}

bool loopwork_steps_note(loopwork *work, const loopbook_ticket *ticket, core_buf_t *note) {
    if (!loopwork_read_issue(work, ticket->issue)) return false;
    loopwork_answered(work, ticket);
    (void)core_buf_init(note, work->patch, sizeof work->patch);
    looptext_put(note, "The last run was stopped before it was finished: ");
    core_buf_put_str(note, looptext_cut(work->view.cause, LOOPWORK_STEPS_CAUSE));
    looptext_put(note, ". Its patch is in the tree. Nobody has judged the patch as it is now, and nobody knows which points of the issue it meets. ");
    loopwork_put_wish(ticket, note);
    looptext_put(note, "Go through the points below: for each, look in the tree whether it is met and which test proves it. ");
    looptext_put(note, "Then do what is missing, and keep what is right. Leave enough steps for the checks and the report.\n");
    loopissue_put_done(work->issue.body, LOOPWORK_STEPS_NOTE - core_buf_len(note), note);
    return true;
}
