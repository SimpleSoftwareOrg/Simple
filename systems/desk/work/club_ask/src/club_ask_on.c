#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/work/club_ask/src/club_ask_internal.h"

enum { CLUB_ASK_MS = 1000 };

static ev_bytes club_ask_bytes(const void *bytes, uint32_t len) {
    return (ev_bytes){.bytes = bytes, .len = len};
}

static void club_ask_say(const club_ask_state *state, const club_ask_verdict *verdict, ev_out *out) {
    work_yes_answered answer = {
        .request_num = state->question.request_num, .asked_time_us = state->asked_time_us, .run_id = state->question.run_id,
        .waited_s = state->waited_s, .before = state->question.before, .why = verdict->why, .code = verdict->code,
        .sender = WORK_SENT_BY_CLUB};
    if (verdict->why == WORK_YES_WHY_NONE) {
        answer.yes = 1u;
        answer.end_time_us = verdict->end_time_us;
    }
    (void)club_ask_emit(out, WORK_CLUB_ANSWER, club_ask_bytes(&answer, sizeof answer), (ev_bytes){0});
}

static void club_ask_say_no(const club_ask_state *state, uint8_t why, ev_out *out) {
    const club_ask_verdict verdict = {.why = why};
    club_ask_say(state, &verdict, out);
}

static uint32_t club_ask_budget_ms(const club_ask_state *state) {
    uint32_t most = (uint32_t)CLUB_ASK_ANSWER_S * CLUB_ASK_MS;
    return state->config.budget_ms != 0u && state->config.budget_ms < most ? state->config.budget_ms : most;
}

void club_ask_on_question(const ev_view *view, const ev_head *head, const work_yes_wanted *event, ev_out *out) {
    const club_ask_state *state = club_ask_read_state(view);
    if (state == NULL || event->request_num <= state->last_num) return;
    uint8_t why = club_ask_question_problem(state, head, event);
    if (why != WORK_YES_WHY_NONE) {
        const work_yes_answered answer = {.request_num = event->request_num, .asked_time_us = head->time_us, .run_id = event->run_id,
                                          .before = event->before, .why = why, .sender = WORK_SENT_BY_CLUB};
        (void)club_ask_emit(out, WORK_CLUB_ANSWER, club_ask_bytes(&answer, sizeof answer), (ev_bytes){0});
        return;
    }
    const outcall_want want = {.call = state->next_call == 0u ? 1u : state->next_call, .service = CLUB_ASK_SERVICE,
                               .operation = CLUB_ASK_OPERATION, .budget_ms = club_ask_budget_ms(state), .attempts_max = 1u};
    (void)club_ask_emit(out, CLUB_ASK_SLOT_WANT, club_ask_bytes(&want, sizeof want), (ev_bytes){0});
    (void)clockwake_after_step(out, CLUB_ASK_SLOT_WAKE, (clockwake_need){.seconds = 1u}, state->wake_s);
}

static void club_ask_write_args(json_writer_t *writer, const void *context) {
    static const char *const names[] = {"", "open", "change", "publish", "lease"};
    const club_ask_state *state = context;
    uint8_t before = state->question.before <= WORK_YES_BEFORE_MAX ? state->question.before : 0u;
    club_request_put_text(writer, "action", core_str_from_cstr("desk_renew"));
    club_request_put_hash(writer, "job_id", state->job.job_id, sizeof state->job.job_id);
    club_request_put_number(writer, "lease_seq", state->job.lease_seq);
    club_request_put_number(writer, "question", state->question.request_num);
    club_request_put_text(writer, "before", core_str_from_cstr(names[before]));
}

static uint32_t club_ask_build(const club_ask_state *state, const outcall_go *event, uint64_t go_seq, club_request_built *built) {
    const club_request_call call = {
        .host = {state->host, state->config.host_bytes}, .path = {state->path, state->config.path_bytes},
        .secret_name = {state->secret_name, state->config.secret_name_bytes}, .event = event, .go_seq = go_seq,
        .write_args = club_ask_write_args, .context = state, .json_most = CLUB_ASK_JSON_MAX, .tail_most = CLUB_ASK_TAIL_MAX, .to_blob = 1u};
    if (state->open == 0u || event->call != state->call) return OUTCALL_OUTCOME_REFUSED;
    return club_request_build(&call, built->tail + CLUB_ASK_TAIL_MAX, built);
}

void club_ask_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    const club_ask_state *state = club_ask_read_state(view);
    uint32_t room_bytes = 0u;
    unsigned char *room = ev_scratch(out, &room_bytes);
    if (state == NULL || event->service != CLUB_ASK_SERVICE || room == NULL || room_bytes < CLUB_ASK_REQUEST_BYTES) return;
    club_request_built built = {.tail = room, .tail_cap = CLUB_ASK_TAIL_MAX};
    uint32_t outcome = club_ask_build(state, event, head->seq, &built);
    if (outcome != OUTCALL_OUTCOME_OK) {
        const outcall_result refused = {.go_seq = head->seq, .outcome = club_calls_u8_of(outcome)};
        (void)club_ask_emit(out, CLUB_ASK_SLOT_RESULT, club_ask_bytes(&refused, sizeof refused), (ev_bytes){0});
        return;
    }
    (void)club_ask_emit(out, CLUB_ASK_SLOT_REQUEST, club_ask_bytes(&built.fixed, sizeof built.fixed), club_ask_bytes(built.tail, built.tail_bytes));
}

static core_str_t club_ask_body(const ev_view *view, const outcall_answered_headers *event) {
    uint32_t len = 0u;
    uint8_t digest[SHA256_BYTES];
    const unsigned char *bytes = event->in_blob == 0u ? NULL : ev_view_blob(view, event->blob_hash, &len);
    if (bytes == NULL || len > CLUB_ASK_BODY_MAX || !sha256_of(bytes, len, digest)) return (core_str_t){0};
    if (memcmp(digest, event->blob_hash, sizeof digest) != 0) return (core_str_t){0};
    return (core_str_t){(const char *)bytes, len};
}

static outcall_result club_ask_result(const outcall_answered_headers *event) {
    return (outcall_result){.go_seq = event->go_seq, .http_status = event->status <= OUTCALL_STATUS_MAX ? event->status : 0u,
                            .outcome = event->outcome <= OUTCALL_OUTCOME_NOT_CONFIGURED ? event->outcome : OUTCALL_OUTCOME_UNKNOWN,
                            .exchanged = event->exchanged != 0u ? 1u : 0u};
}

void club_ask_on_answered(const ev_view *view, const ev_head *head, const outcall_answered_headers *event, ev_out *out) {
    const club_ask_state *state = club_ask_read_state(view);
    uint32_t room_bytes = 0u;
    unsigned char *room = ev_scratch(out, &room_bytes);
    if (state == NULL || state->flight_seq == 0u || event->go_seq != state->flight_seq) return;
    const outcall_result result = club_ask_result(event);
    (void)club_ask_emit(out, CLUB_ASK_SLOT_RESULT, club_ask_bytes(&result, sizeof result), (ev_bytes){0});
    if (state->open == 0u || state->flight_call != state->call) return;
    if (room == NULL || room_bytes < CLUB_ASK_SCRATCH_BYTES) {
        club_ask_say_no(state, WORK_YES_WHY_UNUSABLE, out);
        return;
    }
    const club_ask_reply reply = {.event = event, .body = club_ask_body(view, event), .room = room, .time_us = head->time_us};
    const club_ask_verdict verdict = club_ask_judge(state, &reply);
    club_ask_say(state, &verdict, out);
}

void club_ask_on_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    const club_ask_state *state = club_ask_read_state(view);
    (void)head;
    if (state == NULL || state->open == 0u || event->service != CLUB_ASK_SERVICE || event->call != state->call) return;
    club_ask_say_no(state, WORK_YES_WHY_NO_ANSWER, out);
}

void club_ask_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const club_ask_state *state = club_ask_read_state(view);
    if (state == NULL || state->open == 0u) return;
    if (club_ask_over(state, club_ask_after_tick(state, event), head->time_us)) {
        club_ask_say_no(state, WORK_YES_WHY_NO_ANSWER, out);
        return;
    }
    (void)clockwake_after_tick(out, CLUB_ASK_SLOT_WAKE, (clockwake_need){.seconds = 1u}, event);
}

void club_ask_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const club_ask_state *state = club_ask_read_state(view);
    (void)head;
    (void)event;
    if (state != NULL && state->open != 0u) club_ask_say_no(state, WORK_YES_WHY_RESTART, out);
}
