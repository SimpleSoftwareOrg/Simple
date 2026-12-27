#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

enum {
    LOOPWORK_CHECK_BOXES = 2,
    LOOPWORK_CHECK_MORE = 10,
    LOOPWORK_CHECK_SWEPT = 8,
    LOOPWORK_CHECK_MINUTE_MS = 60000
};

static loopbox *loopwork_box(loopwork *work, int64_t run) {
    loopbox_open(&work->box, work->world, &work->conf);
    work->box.base = work->view.base;
    work->box.run = run;
    work->box.patch = core_str_from_cstr(work->digest);
    return &work->box;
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

static bool loopwork_checks_broke(loopwork *work, const loopbook_ticket *ticket, loopbox_next next) {
    if (!loopwork_aside(work, ticket, core_str_from_cstr(loopbox_why(next)), false)) return false;
    loopwork_begin_ask(work, "PERSON", ticket);
    loopbox_put_person(&work->box, next, ticket->issue, &work->asks);
    return loopwork_ask(work);
}

static bool loopwork_end_checks(loopwork *work, const loopbook_ticket *ticket) {
    const bool told = loopwork_checks_broke(work, ticket, LOOPBOX_STEP_ENDED);
    (void)loopbox_drop(&work->box);
    return told || loopwork_checks_broke(work, ticket, LOOPBOX_STEP_ENDED);
}

static bool loopwork_mark_anew(loopwork *work, const loopbook_ticket *ticket, size_t place) {
    loopwork_begin_ask(work, "AGAIN", ticket);
    loopbox_put_again(&work->box, &work->asks);
    if (!loopwork_ask(work)) return false;
    work->anew[place] = ticket->run;
    work->dropping[place] = ticket->run;
    return true;
}

static bool loopwork_check_anew(loopwork *work, const loopbook_ticket *ticket) {
    const size_t place = (size_t)(ticket - work->book.ticket);
    if (work->dropping[place] != ticket->run) {
        if (work->anew[place] == ticket->run) return loopwork_checks_broke(work, ticket, LOOPBOX_STEP_CUT);
        if (!loopwork_mark_anew(work, ticket, place)) return false;
    }
    if (!loopbox_drop_cut(&work->box)) return loopwork_fail(work, work->box.trouble, (core_str_t){NULL, 0});
    work->dropping[place] = 0;
    work->ended[place].run = 0;
    return true;
}

static bool loopwork_wait_for_room(loopwork *work, const loopbook_ticket *ticket) {
    work->unchecked++;
    loopwork_wait_on(work, ticket);
    return true;
}

static bool loopwork_after_step(loopwork *work, loopbook_ticket *ticket, loopbox_next next) {
    if (next != LOOPBOX_STEP_CUT && next != LOOPBOX_STEP_FAILED) work->dropping[ticket - work->book.ticket] = 0;
    switch (next) {
        case LOOPBOX_STEP_WAITS: return loopwork_in_time(work, ticket);
        case LOOPBOX_STEP_NO_ROOM: return loopwork_wait_for_room(work, ticket);
        case LOOPBOX_STEP_READ: return loopwork_ask_reading(work, ticket);
        case LOOPBOX_STEP_SAYS_NO: return loopwork_checks_say_no(work, ticket);
        case LOOPBOX_STEP_ENDED: return loopwork_end_checks(work, ticket);
        case LOOPBOX_STEP_CUT: return loopwork_check_anew(work, ticket);
        case LOOPBOX_STEP_FAILED: return loopwork_fail(work, work->box.trouble, (core_str_t){NULL, 0});
        default: return loopwork_checks_broke(work, ticket, next);
    }
}

bool loopwork_check(loopwork *work, loopbook_ticket *ticket) {
    const loopbox_space space = {work->state.disk_gb, work->state.memory_gb, work->state.hold.len > 0 || work->book.halt[0] != '\0'};
    if (!loopbox_is_on(&work->conf)) return loopwork_ask_reading(work, ticket);
    if (!loopwork_find_patch(work)) return false;
    if (work->digest[0] == '\0') return loopwork_fail(work, "the stored patch is not there", work->view.patch);
    return loopwork_after_step(work, ticket, loopbox_step(loopwork_box(work, ticket->run), &space));
}

static bool loopwork_is_checked(const void *context, int64_t run) {
    const loopwork *work = context;
    for (uint32_t index = 0; index < work->book.tickets; index++) {
        if (work->book.ticket[index].run == run && work->book.ticket[index].state == LOOPBOOK_WORKS) return true;
    }
    return false;
}

static bool loopwork_has_said_stays(const loopwork *work, int64_t run) {
    for (uint32_t index = 0; index < LOOPWORK_STAYS; index++) {
        if (work->said_stays[index] == run) return true;
    }
    return false;
}

static void loopwork_say_stays(loopwork *work) {
    if (loopwork_has_said_stays(work, work->box.run)) return;
    loopwork_begin_plain(work, "CLEAN");
    loopbox_put_stays(&work->box, &work->asks);
    if (!loopwork_ask(work)) return;
    work->said_stays[work->stays % LOOPWORK_STAYS] = work->box.run;
    work->stays++;
}

bool loopwork_drop_checks(loopwork *work) {
    loopbox_swept swept = LOOPBOX_SWEEP_GONE;
    bool clean = true;
    if (!loopbox_is_on(&work->conf)) return true;
    (void)loopwork_box(work, 0);
    for (uint32_t count = 0; count < LOOPWORK_CHECK_SWEPT && swept != LOOPBOX_SWEEP_NONE; count++) {
        swept = loopbox_sweep(&work->box, loopwork_is_checked, work);
        clean = clean && swept != LOOPBOX_SWEEP_STAYS;
        if (swept == LOOPBOX_SWEEP_STAYS) loopwork_say_stays(work);
        if (swept == LOOPBOX_SWEEP_FAILED) return loopwork_fail(work, work->box.trouble, (core_str_t){NULL, 0});
    }
    return clean || loopwork_fail(work, work->box.trouble, (core_str_t){NULL, 0});
}
