#include <string.h>

#include "lib/edge/doorsign/src/doorsign_internal.h"

enum { FIELD_FOR = 0, FIELD_ACT, FIELDS };

static const char for_sign_in[] = "signin";
static const char for_act[] = "act";

static bool setup_whole(const doorsign_setup *setup) {
    return setup != NULL && setup->address.len > 0 && setup->origin.len > 0 && setup->rights.members != NULL &&
           setup->rights.teams != NULL && setup->rights.keys != NULL && setup->sessions != NULL &&
           setup->acts != NULL && setup->words != NULL && setup->numbers != NULL;
}

bool doorsign_job_open(doorsign_job *job) {
    const doortalk_request *request = job->request;
    doortalk_start(&job->memory->result);
    return setup_whole(job->setup) && request != NULL && request->random != NULL && request->now_us >= 0;
}

static core_str_t why_not(acts_answer answer) {
    switch (answer) {
    case ACTS_NO_MEMBER:
        return core_str_from_cstr("You do not belong to this application any more.");
    case ACTS_NOT_THEIR_PASSKEY:
        return core_str_from_cstr("You have no passkey here.");
    case ACTS_NEEDS_A_SECOND:
        return core_str_from_cstr("An owner needs two passkeys before agreeing. Please add a second one first.");
    default:
        return core_str_from_cstr("Somebody else has to agree to this.");
    }
}

static void ask(doorsign_job *job, const doorsign_words *words) {
    const doortalk_request *request = job->request;
    doorsign_write_question(job, words);
    if (job->memory->result.status != DOORTALK_GOOD) {
        return;
    }
    memcpy(job->row.browser, request->browser, sizeof job->row.browser);
    job->row.until_us = doortalk_open_end(request->now_us);
    if (!doortalk_open_add(&job->memory->table, &job->row, request->now_us)) {
        doortalk_answer(&job->memory->result, DOORTALK_TOO_MANY);
    }
}

static void begin_sign_in(doorsign_job *job) {
    job->row.purpose = PASSKEYS_FOR_SIGN_IN;
    memcpy(job->row.challenge, job->request->random, sizeof job->row.challenge);
    ask(job, NULL);
}

static bool act_found(doorsign_job *job, uint64_t act) {
    job->act = acts_of(job->setup->acts, act);
    return job->act != NULL && job->act->person == 0u && !acts_over(job->act, job->request->now_us);
}

static void ask_for_act(doorsign_job *job) {
    doorsign_act act = doorsign_act_of(job->act);
    doorsign_words words = {0};
    if (!job->setup->words(job->setup->context, job->act, &words) ||
        !doorsign_challenge(&act, job->request->random, job->row.challenge)) {
        return;
    }
    job->row.purpose = PASSKEYS_FOR_ACT;
    job->row.act = job->act->act;
    job->row.number = job->request->person;
    memcpy(job->row.note, job->request->random, sizeof job->row.note);
    ask(job, &words);
}

static void begin_act(doorsign_job *job, uint64_t act) {
    doortalk_result *result = &job->memory->result;
    acts_answer answer;
    if (job->request->person == 0u) {
        doortalk_answer(result, DOORTALK_NOT_SIGNED_IN);
        return;
    }
    if (!act_found(job, act)) {
        doortalk_answer(result, DOORTALK_GONE);
        return;
    }
    answer = acts_may_agree(&job->setup->rights, job->act, job->request->person);
    if (answer != ACTS_COUNTS) {
        doortalk_answer_text(result, DOORTALK_MAY_NOT, why_not(answer));
        return;
    }
    ask_for_act(job);
}

void doorsign_begin(const doorsign_setup *setup, const doortalk_request *request, doorsign_memory *memory) {
    doorsign_job job = {.setup = setup, .request = request, .memory = memory};
    doortalk_field rows[FIELDS] = {{.name = core_str_from_cstr("for")},
                                   {.name = core_str_from_cstr("act"), .number = true}};
    doortalk_fields fields = {rows, FIELDS};
    uint64_t act = 0;
    if (!doorsign_job_open(&job) || request->browser == NULL) {
        return;
    }
    if (!doortalk_read(request->body, &fields, &memory->work)) {
        doortalk_answer(&memory->result, DOORTALK_NOT_ACCEPTED);
    } else if (core_str_eq(rows[FIELD_FOR].value, core_str_from_cstr(for_sign_in)) && !rows[FIELD_ACT].found) {
        begin_sign_in(&job);
    } else if (core_str_eq(rows[FIELD_FOR].value, core_str_from_cstr(for_act)) &&
               doortalk_number(rows[FIELD_ACT].value, &act)) {
        begin_act(&job, act);
    } else {
        doortalk_answer(&memory->result, DOORTALK_NOT_ACCEPTED);
    }
}
