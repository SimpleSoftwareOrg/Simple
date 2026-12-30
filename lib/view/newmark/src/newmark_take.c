#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/newmark/src/newmark_internal.h"

static newmark_told take_late(newmark_view *view, uint64_t question) {
    *view = (newmark_view){.late = question};
    return NEWMARK_ALREADY;
}

static newmark_told take_open(newmark_view *view, uint64_t question) {
    if (view->open != question) *view = (newmark_view){.open = question};
    view->late = 0;
    return NEWMARK_OPENED;
}

static newmark_told take_remark(newmark_view *view, const newmark_change *change, const newmark_press *press) {
    core_str_t text = core_str_trim((core_str_t){.ptr = press->typed, .len = press->typed_bytes});
    if (view->open != press->question || change->elsewhere.len > 0) return NEWMARK_NOTHING;
    view->too_long = text.len > NEWMARK_REMARK_MAX;
    if (view->too_long) return NEWMARK_TOO_LONG;
    if (text.len > 0) memcpy(view->remark, text.ptr, text.len);
    if (!core_narrow_u32(text.len, &view->remark_bytes)) return NEWMARK_TOO_LONG;
    return NEWMARK_KEPT;
}

static newmark_told take_close(newmark_view *view, uint64_t question) {
    if (view->open != question) return NEWMARK_NOTHING;
    *view = (newmark_view){0};
    return NEWMARK_CLOSED;
}

newmark_told newmark_take(newmark_view *view, const newmark_marks *marks, const newmark_press *press) {
    const newmark_change *change = newmark_find(marks, press->question);
    if (press->wish == NEWMARK_NO_PRESS || change == NULL) return NEWMARK_NOTHING;
    if (change->state != NEWMARK_WAITS) return take_late(view, press->question);
    if (press->wish == NEWMARK_CLOSE) return take_close(view, press->question);
    if (marks->busy) return NEWMARK_BUSY;
    return press->wish == NEWMARK_OPEN ? take_open(view, press->question) : take_remark(view, change, press);
}

static const newmark_change *take_here(const newmark_marks *marks, const newmark_view *view) {
    const newmark_change *change = newmark_find(marks, view->open);
    if (change == NULL || change->state != NEWMARK_WAITS || marks->busy) return NULL;
    return change->elsewhere.len == 0 ? change : NULL;
}

static void take_offer(newmark_asked *asked, const newmark_change *change) {
    answerbar_decision *decision = &asked->decision;
    core_buf_t line;
    if (newmark_reach_known(change) && core_buf_init(&line, asked->follows, sizeof asked->follows)) {
        newmark_put_reach(change, &line);
        decision->answers[decision->count] = (answerbar_answer){.words = core_str_from_cstr(newmark_more_words),
                                                                .follows = core_buf_str(&line),
                                                                .action = NEWMARK_MORE,
                                                                .kind = ANSWERBAR_YES,
                                                                .touch = change->touch};
        decision->count++;
    }
    decision->answers[decision->count] = (answerbar_answer){.words = core_str_from_cstr(newmark_back_words),
                                                            .follows = core_str_from_cstr(newmark_back_follows),
                                                            .action = NEWMARK_BACK,
                                                            .kind = ANSWERBAR_BACK};
    decision->count++;
}

bool newmark_decision(const newmark_marks *marks, const newmark_view *view, newmark_asked *asked) {
    const newmark_change *change = take_here(marks, view);
    *asked = (newmark_asked){0};
    if (change == NULL) return false;
    asked->decision.work = change->question;
    asked->decision.remarks = view->remark_bytes > 0 ? 1 : 0;
    asked->decision.silence = core_str_from_cstr("it stays on for you alone.");
    memcpy(asked->decision.shown, change->shown, sizeof asked->decision.shown);
    take_offer(asked, change);
    return true;
}

static bool take_belongs(const newmark_marks *marks, const newmark_change *change, const answerbar_given *given) {
    if (change == NULL || change->elsewhere.len > 0 || given->person != marks->person) return false;
    return given->action == NEWMARK_MORE || given->action == NEWMARK_BACK;
}

static core_str_t take_words(const newmark_view *view, const answerbar_given *given) {
    if (given->action != NEWMARK_BACK || view->open != given->work) return (core_str_t){0};
    return (core_str_t){.ptr = view->remark, .len = view->remark_bytes};
}

newmark_told newmark_answer(newmark_view *view, const newmark_marks *marks, const answerbar_given *given, newmark_record *record) {
    const newmark_change *change = newmark_find(marks, given->work);
    *record = (newmark_record){0};
    if (!take_belongs(marks, change, given)) return NEWMARK_NOTHING;
    if (change->state != NEWMARK_WAITS) return take_late(view, given->work);
    memcpy(record->shown, given->shown, sizeof record->shown);
    if (memcmp(record->shown, change->shown, sizeof record->shown) != 0) {
        *record = (newmark_record){0};
        return NEWMARK_CHANGED;
    }
    record->question = change->question;
    record->release = change->release;
    record->person = given->person;
    record->touched = given->touched;
    record->remark = take_words(view, given);
    record->answer = given->action == NEWMARK_MORE ? NEWMARK_MORE : NEWMARK_BACK;
    return NEWMARK_GIVEN;
}
