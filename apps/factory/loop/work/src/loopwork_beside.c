#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"
#include "lib/fmt/jw/jw.h"

static const char loopwork_running[] = ",\"check\":\"still running\"}";

bool loopwork_is_asked(const loopwork *work, const loopbook_ticket *ticket) {
    return loopbook_is_open(ticket) && strcmp(ticket->digest, work->digest) == 0;
}

bool loopwork_checks_first(const loopwork *work, const loopbook_ticket *ticket) {
    return work->conf.read_beside_check || loopbook_is_open(ticket);
}

bool loopwork_beside(loopwork *work, loopbook_ticket *ticket) {
    if (loopwork_is_asked(work, ticket)) return loopwork_hear_beside(work, ticket);
    if (!work->conf.read_beside_check || work->box.said[0] != '\0') return true;
    return loopwork_ask_beside(work, ticket);
}

static bool loopwork_is_red(const loopbook_ticket *ticket) {
    return loopbook_is_open(ticket) && ticket->state == LOOPBOOK_NO;
}

static void loopwork_put_member(core_buf_t *into, const char *name, const char *text) {
    json_writer_t writer;
    looptext_put(into, name);
    (void)json_w_init(&writer, into);
    json_w_string(&writer, core_str_from_cstr(text));
}

static bool loopwork_close_request(loopwork *work, const loopbook_ticket *ticket, core_str_t request, const ports_kfs_t *files) {
    core_buf_t into;
    (void)core_buf_init(&into, work->patch, sizeof work->patch);
    core_buf_put_str(&into, looptext_head(request, request.len - strlen(loopwork_running)));
    loopwork_put_member(&into, ",\"check\":", loopwork_is_red(ticket) ? "red" : "ended without a green answer");
    if (loopwork_is_red(ticket)) loopwork_put_member(&into, ",\"checks\":", ticket->note);
    looptext_put(&into, ",\"taken_back\":true}");
    if (core_buf_overflow(&into)) return loopwork_fail(work, "the request cannot be written", (core_str_t){NULL, 0});
    return loopwork_put_file(work, files, "request.json", core_buf_str(&into));
}

static bool loopwork_still_runs(core_str_t request) {
    const size_t length = strlen(loopwork_running);
    return request.len > length && looptext_is(looptext_rest(request, request.len - length), loopwork_running);
}

static bool loopwork_mark_request(loopwork *work, const loopbook_ticket *ticket) {
    ports_kfs_t files;
    core_str_t request;
    (void)loopwork_arena(work, LOOPWORK_SMALL);
    if (!loopwork_open_reading(work, ticket->open_run, &files) || !loopwork_file(work, &files, "request.json", &request)) return false;
    return !loopwork_still_runs(request) || loopwork_close_request(work, ticket, request, &files);
}

bool loopwork_withdraw(loopwork *work, const loopbook_ticket *ticket) {
    const int64_t run = ticket->open_run;
    if (run == 0 || (ticket->state == LOOPBOOK_WORKS && ticket->run == run)) return true;
    if (!loopwork_mark_request(work, ticket)) return false;
    loopwork_begin_ask(work, "BACK", ticket);
    looptext_put(&work->asks, " run ");
    core_buf_put_u64(&work->asks, (uint64_t)run);
    looptext_put(&work->asks, loopwork_is_red(ticket) ? ": its checks are red" : ": its checks gave no green answer");
    looptext_put(&work->asks, ", the question is taken back; a yes for it is void");
    if (!loopwork_ask(work)) return false;
    loopwork_event(work, LOOPEVENT_TAKEN_BACK, ticket)->number[LOOPEVENT_RUN] = run;
    return loopwork_tell(work);
}
