#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/shared/club_calls_parse/club_go.h"
#include "systems/desk/work/club_ask/src/club_ask_internal.h"

enum { CLUB_ASK_USEC = 1000000 };

static bool club_ask_same(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, WORK_HASH_BYTES) == 0;
}

static uint8_t club_ask_facts_problem(const club_ask_state *state) {
    if (state->configured == 0u) return WORK_YES_WHY_SWITCHED_OFF;
    if (state->has_job == 0u) return WORK_YES_WHY_OTHER_JOB;
    if (state->has_terms == 0u || club_calls_all_zero(state->terms.account_hash, sizeof state->terms.account_hash)) {
        return WORK_YES_WHY_OTHER_ACCOUNT;
    }
    return WORK_YES_WHY_NONE;
}

static uint8_t club_ask_job_problem(const work_club_job_content *job, const work_yes_wanted *question) {
    if (!club_ask_same(job->playbook_hash, question->plan_hash)) return WORK_YES_WHY_OTHER_PLAYBOOK;
    if (!club_ask_same(job->content_hash, question->text_hash) || job->image_count != 0u) return WORK_YES_WHY_OTHER_CONTENT;
    if (job->site_id != question->site_id) return WORK_YES_WHY_OTHER_SITE;
    return question->before == WORK_YES_BEFORE_PUBLISH && job->flags != 0u ? WORK_YES_WHY_NOT_ALLOWED : WORK_YES_WHY_NONE;
}

uint8_t club_ask_question_problem(const club_ask_state *state, const ev_head *head, const work_yes_wanted *question) {
    uint8_t why = club_ask_facts_problem(state);
    if (why != WORK_YES_WHY_NONE) return why;
    if (state->open != 0u) return WORK_YES_WHY_OTHER_QUESTION;
    if (head->time_us <= 0) return WORK_YES_WHY_NO_ANSWER;
    return club_ask_job_problem(&state->job, question);
}

uint32_t club_ask_after_tick(const club_ask_state *state, const clock_tick *tick) {
    uint64_t sum = (uint64_t)state->waited_s + tick->missed + 1u;
    return sum > UINT32_MAX ? UINT32_MAX : club_calls_u32_of(sum);
}

bool club_ask_over(const club_ask_state *state, uint32_t waited_s, int64_t time_us) {
    return waited_s >= CLUB_ASK_ANSWER_S || time_us < state->asked_time_us ||
           time_us - state->asked_time_us >= (int64_t)CLUB_ASK_ANSWER_S * CLUB_ASK_USEC;
}

static bool club_ask_says(core_str_t text, core_str_t word) {
    for (size_t start = 0u; start + word.len <= text.len; start++) {
        if (memcmp(text.ptr + start, word.ptr, word.len) == 0) return true;
    }
    return false;
}

static uint8_t club_ask_refusal(const club_calls_outer_out *outer) {
    uint8_t verdict = outer->rpc_error != 0u ? outer->err_code : club_calls_classify_error(outer->text);
    if (verdict == CLUB_VERDICT_LEASE_LOST) return WORK_YES_WHY_LEASE_LOST;
    if (verdict == CLUB_VERDICT_JOB_UNKNOWN || verdict == CLUB_VERDICT_NOT_ALLOWED) return WORK_YES_WHY_NOT_ALLOWED;
    return outer->rpc_error == 0u && club_ask_says(outer->text, core_str_from_cstr("invalid_argument")) ? WORK_YES_WHY_OLD_CLUB
                                                                                                    : WORK_YES_WHY_UNUSABLE;
}

static club_go_answer club_ask_expected(const club_ask_state *state, const club_go_answer *answer) {
    club_go_answer want = {.lease_seq = state->job.lease_seq, .question = state->question.request_num, .site_id = state->job.site_id,
                           .flags = state->job.flags, .account_bytes = answer->account_bytes, .before = state->question.before};
    memcpy(want.job_id, state->job.job_id, sizeof want.job_id);
    memcpy(want.content_hash, state->job.content_hash, sizeof want.content_hash);
    memcpy(want.text_hash, state->terms.text_hash, sizeof want.text_hash);
    memcpy(want.playbook_hash, state->job.playbook_hash, sizeof want.playbook_hash);
    memcpy(want.account, answer->account, sizeof want.account);
    return want;
}

static uint8_t club_ask_difference(const club_ask_state *state, const club_go_answer *answer) {
    static const uint8_t reasons[] = {
        WORK_YES_WHY_NONE, WORK_YES_WHY_OTHER_QUESTION, WORK_YES_WHY_OTHER_JOB, WORK_YES_WHY_OTHER_CONTENT, WORK_YES_WHY_OTHER_TEXT,
        WORK_YES_WHY_OTHER_SITE, WORK_YES_WHY_OTHER_PLAYBOOK, WORK_YES_WHY_OTHER_FLAGS, WORK_YES_WHY_OTHER_ACCOUNT};
    const club_go_answer want = club_ask_expected(state, answer);
    uint8_t other = club_go_differs(answer, &want);
    uint8_t name_hash[SHA256_BYTES];
    if (other != CLUB_GO_SAME) return other < sizeof reasons ? reasons[other] : WORK_YES_WHY_UNUSABLE;
    if (answer->verdict == CLUB_GO_VERDICT_STOP) return WORK_YES_WHY_CLUB_STOPS;
    if (!sha256_of(answer->account, answer->account_bytes, name_hash)) return WORK_YES_WHY_OTHER_ACCOUNT;
    return club_ask_same(name_hash, state->terms.account_hash) ? WORK_YES_WHY_NONE : WORK_YES_WHY_OTHER_ACCOUNT;
}

static uint8_t club_ask_read(const club_ask_reply *reply, club_go_answer *answer) {
    club_calls_outer_out outer;
    if (reply->event->outcome != OUTCALL_OUTCOME_OK) return WORK_YES_WHY_NO_ANSWER;
    if (reply->event->status != 200u || reply->body.ptr == NULL || reply->body.len > CLUB_ASK_BODY_MAX ||
        !club_calls_json_parse_outer(reply->body, reply->room, CLUB_PARSE_TEXT_MAX, &outer)) return WORK_YES_WHY_UNUSABLE;
    if (outer.rpc_error != 0u || outer.is_error != 0u) return club_ask_refusal(&outer);
    const club_calls_inner_in inner = {.text = outer.text, .scratch = reply->room + CLUB_PARSE_TEXT_MAX, .scratch_cap = CLUB_ASK_READ_BYTES};
    return club_go_parse(&inner, answer) ? WORK_YES_WHY_NONE : WORK_YES_WHY_UNUSABLE;
}

static int64_t club_ask_end(const club_ask_state *state, uint64_t lease_end_s) {
    int64_t end_us = state->asked_time_us + (int64_t)CLUB_ASK_GOOD_S * CLUB_ASK_USEC;
    int64_t lease_s = lease_end_s > (uint64_t)(INT64_MAX / CLUB_ASK_USEC) ? INT64_MAX / CLUB_ASK_USEC : (int64_t)lease_end_s;
    return lease_s * CLUB_ASK_USEC < end_us ? lease_s * CLUB_ASK_USEC : end_us;
}

club_ask_verdict club_ask_judge(const club_ask_state *state, const club_ask_reply *reply) {
    club_go_answer answer = {0};
    club_ask_verdict verdict = {.why = WORK_YES_WHY_NO_ANSWER};
    if (club_ask_over(state, state->waited_s, reply->time_us)) return verdict;
    verdict.why = club_ask_read(reply, &answer);
    if (verdict.why == WORK_YES_WHY_NONE) verdict.why = club_ask_difference(state, &answer);
    if (verdict.why == WORK_YES_WHY_CLUB_STOPS) verdict.code = club_calls_u8_of(club_calls_u32_of(answer.code));
    if (verdict.why != WORK_YES_WHY_NONE) return verdict;
    verdict.end_time_us = club_ask_end(state, answer.lease_end_utc);
    if (verdict.end_time_us <= reply->time_us) return (club_ask_verdict){.why = WORK_YES_WHY_UNUSABLE};
    return verdict;
}
