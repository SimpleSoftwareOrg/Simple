#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

enum {
    LOOPWORK_CHECK_BOXES = 2,
    LOOPWORK_CHECK_MORE = 10,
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
    loopevent *event;
    if (loopwork_is_asked(work, ticket) && !loopwork_hear_beside(work, ticket)) return false;
    if (ticket->state == LOOPBOOK_NO) return true;
    event = loopwork_event(work, LOOPEVENT_NO, ticket);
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

static bool loopwork_wait_for_checks(loopwork *work, loopbook_ticket *ticket) {
    if (!loopwork_beside(work, ticket)) return false;
    return ticket->state != LOOPBOOK_WORKS || loopwork_in_time(work, ticket);
}

static bool loopwork_wait_for_room(loopwork *work, loopbook_ticket *ticket) {
    work->unchecked++;
    loopwork_wait_on(work, ticket);
    return loopwork_beside(work, ticket);
}

static bool loopwork_after_step(loopwork *work, loopbook_ticket *ticket, loopbox_next next) {
    switch (next) {
        case LOOPBOX_STEP_WAITS: return loopwork_wait_for_checks(work, ticket);
        case LOOPBOX_STEP_NO_ROOM: return loopwork_wait_for_room(work, ticket);
        case LOOPBOX_STEP_READ: return loopwork_ask_reading(work, ticket);
        case LOOPBOX_STEP_SAYS_NO: return loopwork_checks_say_no(work, ticket);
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

static void loopwork_say_stays(loopwork *work) {
    if (work->box.stays == 0 || work->box.stays == work->said_stays) return;
    loopwork_begin_plain(work, "CLEAN");
    loopbox_put_stays(&work->box, &work->asks);
    if (loopwork_ask(work)) work->said_stays = work->box.stays;
}

bool loopwork_drop_checks(loopwork *work) {
    if (!loopbox_sweep(loopwork_box(work, 0), loopwork_is_checked, work)) {
        loopwork_say_stays(work);
        return loopwork_fail(work, work->box.trouble, (core_str_t){NULL, 0});
    }
    work->said_stays = 0;
    return true;
}
