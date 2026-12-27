#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

enum { LOOPWORK_CHECK_SAID = 200, LOOPWORK_CHECK_BOXES = 2, LOOPWORK_CHECK_MORE = 10, LOOPWORK_CHECK_MINUTE_MS = 60000 };

static loopbox *loopwork_box(loopwork *work, int64_t run) {
    loopbox_open(&work->box, work->world, &work->conf);
    work->box.base = work->view.base;
    work->box.run = run;
    return &work->box;
}

static bool loopwork_boxed(loopwork *work, bool good) {
    return good || loopwork_fail(work, work->box.trouble, (core_str_t){NULL, 0});
}

static bool loopwork_in_time(loopwork *work, const loopbook_ticket *ticket) {
    const int64_t minutes = LOOPWORK_CHECK_BOXES * work->conf.check_minutes + LOOPWORK_CHECK_MORE;
    return loopwork_since_end(work, ticket) < minutes * LOOPWORK_CHECK_MINUTE_MS
           || loopwork_fail(work, "the checks before the reading do not come to an end", (core_str_t){NULL, 0});
}

static bool loopwork_checks_say_no(loopwork *work, const loopbook_ticket *ticket) {
    loopevent *event = loopwork_event(work, LOOPEVENT_NO, ticket);
    event->text[LOOPEVENT_BY] = core_str_from_cstr("the checks");
    event->text[LOOPEVENT_NOTE] = core_str_from_cstr(work->box.said);
    return loopwork_tell(work);
}

static bool loopwork_checks_broke(loopwork *work, const loopbook_ticket *ticket, const char *why) {
    if (!loopwork_aside(work, ticket, core_str_from_cstr(why), false)) return false;
    loopwork_begin_ask(work, "PERSON", ticket);
    looptext_put(&work->asks, " run ");
    core_buf_put_u64(&work->asks, (uint64_t)ticket->run);
    looptext_put(&work->asks, ": ");
    looptext_put(&work->asks, why);
    looptext_put(&work->asks, "; the last words: ");
    core_buf_put_str(&work->asks, looptext_cut(loopbox_last_line(core_str_from_cstr(work->box.said)), LOOPWORK_CHECK_SAID));
    looptext_put(&work->asks, "; see whether main or the box is at fault, then `retry ");
    core_buf_put_u64(&work->asks, (uint64_t)ticket->issue);
    looptext_put(&work->asks, "` starts it anew without this patch");
    return loopwork_ask(work);
}

static bool loopwork_after_red(loopwork *work, const loopbook_ticket *ticket) {
    loopbox *box = &work->box;
    loopbox_state state = LOOPBOX_NONE;
    if (!loopwork_boxed(work, loopbox_look(box, LOOPBOX_BASE, &state))) return false;
    if (state == LOOPBOX_NONE) return loopwork_boxed(work, loopbox_start(box, LOOPBOX_BASE)) && loopwork_in_time(work, ticket);
    if (state == LOOPBOX_WORKS) return loopwork_in_time(work, ticket);
    if (state != LOOPBOX_GREEN) return loopwork_checks_broke(work, ticket, "the checks are not green on the base alone, the patch is not judged");
    if (!loopwork_boxed(work, loopbox_look(box, LOOPBOX_PATCH, &state))) return false;
    return state == LOOPBOX_RED ? loopwork_checks_say_no(work, ticket) : loopwork_fail(work, "the box of the checks changed", (core_str_t){NULL, 0});
}

static bool loopwork_before_check(loopwork *work, loopbook_ticket *ticket) {
    bool has = false;
    if (!loopwork_boxed(work, loopbox_base_has_check(&work->box, &has))) return false;
    if (!has) return loopwork_ask_reading(work, ticket);
    return loopwork_boxed(work, loopbox_start(&work->box, LOOPBOX_PATCH)) && loopwork_in_time(work, ticket);
}

bool loopwork_check(loopwork *work, loopbook_ticket *ticket) {
    loopbox *box = loopwork_box(work, ticket->run);
    loopbox_state state = LOOPBOX_NONE;
    if (!loopbox_is_on(&work->conf)) return loopwork_ask_reading(work, ticket);
    if (!loopwork_boxed(work, loopbox_look(box, LOOPBOX_PATCH, &state))) return false;
    switch (state) {
        case LOOPBOX_NONE: return loopwork_before_check(work, ticket);
        case LOOPBOX_WORKS: return loopwork_in_time(work, ticket);
        case LOOPBOX_GREEN: return loopwork_ask_reading(work, ticket);
        case LOOPBOX_RED: return loopwork_after_red(work, ticket);
        default: return loopwork_checks_broke(work, ticket, "the checks before the reading did not come to an end");
    }
}

bool loopwork_drop_check(loopwork *work, int64_t run) {
    return !loopbox_is_on(&work->conf) || loopwork_boxed(work, loopbox_drop(loopwork_box(work, run)));
}
