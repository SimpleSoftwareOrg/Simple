#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "systems/factory_crew/work/marks/src/marks_glue.h"

enum { ROLE_JOB = 0, ROLE_WORK_CLASS, ROLE_RUNG, ROLE_PROGRAM, ROLE_EFFORT, ROLE_VENDOR, ROLE_BYTES };

static uint8_t byte_of(uint64_t value, uint32_t place) {
    return value >> (place * CORE_BITS_OF_BYTE) & UINT8_MAX;
}

static void unpack_role(uint64_t value, marks_role_spec *spec, const ev_bytes *text) {
    spec->job = byte_of(value, ROLE_JOB);
    spec->work_class = byte_of(value, ROLE_WORK_CLASS);
    spec->rung = byte_of(value, ROLE_RUNG);
    spec->program = byte_of(value, ROLE_PROGRAM);
    spec->effort = byte_of(value, ROLE_EFFORT);
    spec->vendor = byte_of(value, ROLE_VENDOR);
    spec->model = (const char *)text->bytes;
    spec->model_bytes = core_at_most_u16(text->len, CREW_TEXT_MOST);
}

static bool role_fields_ok(const marks_role_spec *spec) {
    if (spec->job < CREW_JOB_ANALYST || spec->job > CREW_JOB_ANSWERER) return false;
    if (spec->work_class < CREW_PLAIN || spec->work_class > CREW_HARD) return false;
    if (spec->rung > CREW_RUNG_MOST || spec->effort > CREW_EFFORT_MOST) return false;
    if (spec->program < CREW_CLAUDE_CODE || spec->program > CREW_OPENCODE_PROGRAM) return false;
    return spec->vendor >= CREW_ANTHROPIC && spec->vendor <= CREW_OPENCODE;
}

static bool role_spec_ok(const crew_asked *asked, const ev_bytes *text, const marks_role_spec *spec) {
    if ((asked->value >> (ROLE_BYTES * CORE_BITS_OF_BYTE)) != 0 || asked->second != 0 || asked->until_us != 0) return false;
    if (asked->text_seal != CREW_PLAIN_TEXT || asked->text_bytes != text->len) return false;
    return role_fields_ok(spec) && marks_model_name_ok(text->bytes, text->len);
}

static uint8_t check_role_authority(const marks_book *book, const crew_asked *asked, const marks_role_spec *spec) {
    if (!marks_owns_factory(book, asked->person)) return CREW_NOT_YOURS;
    if (asked->about == 0) return asked->caller == CREW_CALLER_PERSON ? CREW_DONE : CREW_NOT_AGREED;
    const marks_exam *exam = marks_find_exam(book, asked->about);
    if (exam == NULL) return CREW_NOT_FOUND;
    return marks_exam_matches_role(exam, spec) ? CREW_DONE : CREW_BAD_VALUE;
}

static bool has_role_slot(const marks_book *book, const marks_role_spec *spec) {
    for (uint32_t idx = 0; idx < MARKS_ROLES_MOST; idx++) {
        const marks_role *role = &book->roles[idx];
        if (role->used == 0) return true;
        if (role->job == spec->job && role->work_class == spec->work_class && role->rung == spec->rung) return true;
    }
    return false;
}

static bool has_model_room(const marks_book *book, const marks_role_spec *spec) {
    if (marks_find_model_num(book, spec->model, spec->model_bytes) != 0) return true;
    for (uint32_t idx = 0; idx < MARKS_MODELS_MOST; idx++) {
        if (book->models[idx].model_num == 0) return true;
    }
    return false;
}

static uint8_t emit_role(const marks_turn *turn, const crew_asked *asked, const marks_role_spec *spec) {
    crew_role_set role_set = {.person = asked->person, .exam = asked->about, .job = spec->job,
                              .work_class = spec->work_class, .rung = spec->rung, .program = spec->program,
                              .effort = spec->effort, .vendor = spec->vendor, .model_bytes = spec->model_bytes};
    unsigned char *tail = marks_emit_role_set(turn->out, &role_set, role_set.model_bytes);
    if (tail == NULL) return CREW_FULL;
    memcpy(tail, spec->model, role_set.model_bytes);
    ev_commit(turn->out);
    return CREW_DONE;
}

uint8_t marks_ask_role(const marks_turn *turn, const marks_request *request, uint64_t *made) {
    const crew_asked *asked = request->asked;
    marks_role_spec spec = {0};
    uint8_t check;
    unpack_role(asked->value, &spec, &request->text);
    if (!role_spec_ok(asked, &request->text, &spec)) return CREW_BAD_VALUE;
    check = check_role_authority(turn->before, asked, &spec);
    if (check != CREW_DONE) return check;
    if (!has_role_slot(turn->before, &spec) || !has_model_room(turn->before, &spec)) return CREW_FULL;
    check = emit_role(turn, asked, &spec);
    if (check == CREW_DONE) *made = turn->head->seq;
    return check;
}

static bool exam_head_ok(const crew_asked *asked, const ev_bytes *text) {
    if (asked->about != 0 || asked->second != 0 || asked->value != 0 || asked->until_us != 0) return false;
    return asked->text_seal == CREW_PLAIN_TEXT && asked->text_bytes == text->len;
}

static bool exam_has_free_slot(const marks_book *book) {
    for (uint32_t idx = 0; idx < MARKS_EXAMS_MOST; idx++) {
        if (book->exams[idx].number == 0) return true;
    }
    return false;
}

static uint8_t emit_exam(const marks_turn *turn, const marks_exam_parsed *parsed, uint64_t *made) {
    crew_exam_done done = {.tokens = parsed->tokens, .list_price = parsed->list_price, .seconds = parsed->seconds,
                           .right = parsed->right, .asked = parsed->asked, .job = parsed->job,
                           .program = parsed->program, .effort = parsed->effort, .vendor = parsed->vendor,
                           .model_bytes = parsed->model_bytes};
    unsigned char *tail = NULL;
    memcpy(done.exam_digest, parsed->digest, CREW_DIGEST_BYTES);
    tail = marks_emit_exam_done(turn->out, &done, done.model_bytes);
    if (tail == NULL) return CREW_FULL;
    memcpy(tail, parsed->model, done.model_bytes);
    ev_commit(turn->out);
    *made = turn->head->seq;
    return CREW_DONE;
}

static uint8_t store_exam(const marks_turn *turn, const marks_exam_parsed *parsed, uint64_t *made) {
    marks_exam_key key = {.digest = parsed->digest, .model = parsed->model, .model_bytes = parsed->model_bytes,
                          .job = parsed->job, .program = parsed->program};
    const marks_exam *existing = marks_find_exam_by_key(turn->before, &key);
    if (existing != NULL) {
        *made = existing->number;
        return CREW_DONE;
    }
    if (!exam_has_free_slot(turn->before)) return CREW_FULL;
    return emit_exam(turn, parsed, made);
}

uint8_t marks_ask_exam(const marks_turn *turn, const marks_request *request, uint64_t *made) {
    const crew_asked *asked = request->asked;
    marks_exam_parsed parsed;
    marks_exam_err err;
    if (!marks_owns_factory(turn->before, asked->person)) return CREW_NOT_YOURS;
    if (asked->caller != CREW_CALLER_PERSON) return CREW_NOT_AGREED;
    if (!exam_head_ok(asked, &request->text)) return CREW_BAD_VALUE;
    if (!marks_parse_exam(request->text.bytes, request->text.len, &parsed, &err)) return CREW_BAD_VALUE;
    return store_exam(turn, &parsed, made);
}
