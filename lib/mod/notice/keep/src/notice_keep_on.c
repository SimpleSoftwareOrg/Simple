#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/notice/keep/src/keep_glue.h"
#include "lib/mod/notice/keep/src/notice_keep_inner.h"

static bool job_open(notice_keep_job *job, const ev_view *view, const ev_head *head, ev_out *out) {
    const notice_book *book = keep_read_book(view);
    uint32_t bytes = 0;
    memset(job, 0, sizeof *job);
    job->table = keep_read_table(view);
    job->book = ev_scratch(out, &bytes);
    job->head = *head;
    if (!core_narrow_u8(ev_view_system(view), &job->system)) return false;
    if (book == NULL || job->table == NULL || job->book == NULL || bytes < sizeof *book) return false;
    *job->book = *book;
    job->now_s = notice_keep_now(book, head);
    return true;
}

static void take_earlier(notice_keep_job *job, const notice_keep_request *request) {
    bool raises = request->what == NOTICE_REQUEST_RAISE;
    notice_keep_ask ask = {.raise = raises ? &request->raise : NULL, .over = raises ? NULL : &request->over,
                           .heard = request->heard};
    ask.tail.bytes = request->tail;
    ask.tail.len = (uint32_t)request->raise.title_bytes + request->raise.words_bytes + request->raise.choices_bytes;
    job->head.seq = request->seq;
    notice_keep_take(job, &ask);
}

static bool room_is_used(const notice_keep_heard *heard, const ev_head *head) {
    return heard->count - notice_keep_settled(heard, head) == NOTICE_KEEP_IN_ONE_STEP;
}

static void catch_up(notice_keep_job *job, const notice_keep_heard *heard, const ev_head *head) {
    for (uint32_t index = notice_keep_settled(heard, head); index < heard->count; index++) take_earlier(job, &heard->requests[index]);
    job->head = *head;
}

void keep_on_raise(const ev_view *view, const ev_head *head, const notice_raise *event, ev_out *out) {
    const notice_keep_heard *heard = keep_read_heard(view);
    notice_keep_ask ask = {.raise = event};
    notice_keep_job job;
    if (heard == NULL || !job_open(&job, view, head, out)) return;
    if (room_is_used(heard, head)) {
        job.out = out;
        notice_keep_refuse(&job, event, NOTICE_REASON_FULL);
        return;
    }
    catch_up(&job, heard, head);
    job.out = out;
    ask.tail.bytes = ev_view_tail(view, &ask.tail.len);
    ask.heard = notice_keep_judge_raise(heard, event);
    notice_keep_take(&job, &ask);
}

void keep_on_over(const ev_view *view, const ev_head *head, const notice_over *event, ev_out *out) {
    const notice_keep_heard *heard = keep_read_heard(view);
    notice_keep_ask ask = {.over = event};
    notice_keep_job job;
    if (heard == NULL || !job_open(&job, view, head, out)) return;
    if (room_is_used(heard, head) && notice_keep_ended_past_room(heard, event)) return;
    catch_up(&job, heard, head);
    job.out = out;
    ask.heard = notice_keep_judge_over(heard, event);
    notice_keep_take(&job, &ask);
}
