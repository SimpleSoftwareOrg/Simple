#include "systems/desk/work/club_ask/tests/club_ask_bench.h"

#include <stdio.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"

enum { ASK_AREA = 2097152, ASK_STEP = 65536, ASK_CONFIG_ROOM = 512, ASK_SECOND = 1000000, ASK_INNER_ROOM = 2048 };

const int64_t ask_now = 1704067200000000;
const char ask_key_value[] = "made-up-key-value-1234";

static _Alignas(8) unsigned char ask_area[ASK_AREA];
static _Alignas(8) unsigned char ask_journal[ASK_AREA];
static _Alignas(8) unsigned char ask_scratch[CLUB_ASK_SCRATCH_BYTES];
static char ask_body_text[ASK_BODY_ROOM];
static char ask_inner_text[ASK_INNER_ROOM];
static uint8_t ask_blob_hash[SHA256_BYTES];
static const char *ask_blob;
static bool ask_blob_other;
club_ask_state ask_storage;
evtest_kit ask_kit;

static const ev_bind ask_binds[] = {
    {0, WORK_CLOCK_TICK}, {1, WORK_CLOCK_WAKE}, {2, WORK_OUTCALL_WANT}, {3, WORK_OUTCALL_GO},
    {4, WORK_OUTCALL_RESULT}, {5, WORK_OUTCALL_DONE}, {6, WORK_OUTCALL_REQUEST_HEADERS}, {7, WORK_OUTCALL_ANSWERED_HEADERS}};
static const ev_instance ask_instances[] = {
    {.module = &club_ask_module, .state = &ask_storage, .state_bytes = sizeof ask_storage, .binds = ask_binds, .bind_count = 8}};
static const ev_subsystem ask_subsystem = {.name = "work", .catalog = &work_catalog, .instances = ask_instances, .instance_count = 1};
static const ev_kind_ref ask_inputs[] = {
    {WORK_CLUB_CONFIG_SET, &work_club_config_set_entry}, {WORK_CLUB_JOB_CONTENT, &work_club_job_content_entry},
    {WORK_CLUB_TERMS, &work_club_terms_entry}, {WORK_CLUB_QUESTION, &work_club_question_entry},
    {WORK_OUTCALL_GO, &outcall_go_entry}, {WORK_OUTCALL_DONE, &outcall_done_entry}, {WORK_CLOCK_TICK, &clock_tick_entry},
    {WORK_OUTCALL_ANSWERED_HEADERS, &outcall_answered_headers_entry}, {WORK_RUN_ENDED, &work_run_ended_entry}};

static const unsigned char *ask_find_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    if (ask_blob == NULL || memcmp(hash, ask_blob_hash, sizeof ask_blob_hash) != 0) return NULL;
    *bytes = (uint32_t)strlen(ask_blob) - (ask_blob_other ? 1u : 0u);
    return (const unsigned char *)ask_blob;
}

bool ask_send(uint16_t kind, const void *payload, uint32_t bytes, int64_t at_s) {
    const evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = ask_now + at_s * ASK_SECOND, .stored = true};
    return evtest_kit_step(&ask_kit, &event) == EVTEST_OK;
}

bool ask_open(void) {
    const evtest_config config = {.system_name = "desk", .subsystem = &ask_subsystem, .module = "work.club_ask", .area = ask_area,
                                  .area_bytes = sizeof ask_area, .scratch = ask_scratch, .scratch_bytes = sizeof ask_scratch,
                                  .system_number = 1};
    const evtest_kit_config extra = {.journal = ask_journal, .journal_bytes = sizeof ask_journal, .step_bytes = ASK_STEP,
                                     .inputs = ask_inputs, .input_count = sizeof ask_inputs / sizeof ask_inputs[0], .blobs = ask_find_blob};
    memset(&ask_storage, 0, sizeof ask_storage);
    ask_blob = NULL;
    return evtest_kit_open(&ask_kit, &config, &extra, NULL) == EVTEST_OK && evtest_kit_start(&ask_kit, 1u, ask_now) == EVTEST_OK;
}

bool ask_config(void) {
    static const char tail[] = "club.test.example/mcpTHE_KEYS_NAME";
    static unsigned char room[ASK_CONFIG_ROOM];
    const work_club_config_set config = {.lease_renew_s = 60u, .report_backoff_base_s = 5u, .report_backoff_max_s = 60u,
                                         .host_bytes = 17u, .path_bytes = 4u, .secret_name_bytes = 13u, .budget_ms = 5000u};
    memcpy(room, &config, sizeof config);
    memcpy(room + sizeof config, tail, sizeof tail - 1u);
    return ask_send(WORK_CLUB_CONFIG_SET, room, sizeof config + sizeof tail - 1u, 0);
}

work_club_job_content ask_job(void) {
    work_club_job_content job = {.lease_seq = ASK_LEASE, .text_bytes = 5u, .site_id = ASK_SITE, .has_text_blob = 1u, .committed = 1u};
    memset(job.job_id, 0x11, sizeof job.job_id);
    memset(job.pub_id, 0x22, sizeof job.pub_id);
    memset(job.playbook_hash, 0xaa, sizeof job.playbook_hash);
    memset(job.content_hash, 0xbb, sizeof job.content_hash);
    memset(job.text_blob_hash, 0xdd, sizeof job.text_blob_hash);
    return job;
}

bool ask_job_sent(const work_club_job_content *job) {
    return ask_send(WORK_CLUB_JOB_CONTENT, job, sizeof *job, 0);
}

bool ask_terms(const char *account) {
    work_club_terms terms = {.lease_seq = ASK_LEASE};
    memset(terms.job_id, 0x11, sizeof terms.job_id);
    memset(terms.text_hash, 0xcc, sizeof terms.text_hash);
    if (account != NULL && !sha256_of(account, strlen(account), terms.account_hash)) return false;
    return ask_send(WORK_CLUB_TERMS, &terms, sizeof terms, 0);
}

bool ask_ready(void) {
    const work_club_job_content job = ask_job();
    return ask_open() && ask_config() && ask_job_sent(&job) && ask_terms("test_user");
}

work_yes_wanted ask_question(uint64_t number, uint8_t before) {
    work_yes_wanted question = {.request_num = number, .run_id = ASK_RUN, .site_id = ASK_SITE, .before = before};
    memset(question.plan_hash, 0xaa, sizeof question.plan_hash);
    memset(question.site_hash, 0xee, sizeof question.site_hash);
    memset(question.text_hash, 0xbb, sizeof question.text_hash);
    return question;
}

bool ask_ask(const work_yes_wanted *question, int64_t at_s) {
    return ask_send(WORK_CLUB_QUESTION, question, sizeof *question, at_s);
}

bool ask_go(int64_t at_s) {
    const outcall_go event = {.starts = 1u, .start_by_us = ask_now + 60 * ASK_SECOND, .deadline_us = ask_now + 70 * ASK_SECOND,
                              .call = ask_storage.call, .service = CLUB_ASK_SERVICE, .operation = CLUB_ASK_OPERATION, .budget_ms = 5000u};
    return ask_send(WORK_OUTCALL_GO, &event, sizeof event, at_s);
}

bool ask_asked(uint64_t number, uint8_t before) {
    const work_yes_wanted question = ask_question(number, before);
    return ask_ready() && ask_ask(&question, 0) && ask_count(WORK_OUTCALL_WANT) == 1u && ask_go(1) &&
           ask_count(WORK_OUTCALL_REQUEST_HEADERS) == 1u;
}

bool ask_tick(uint32_t missed, int64_t at_s) {
    const clock_tick event = {.missed = missed, .at_s = (uint32_t)(ask_now / ASK_SECOND + at_s)};
    return ask_send(WORK_CLOCK_TICK, &event, sizeof event, at_s);
}

ask_words ask_words_of(uint64_t number, const char *before) {
    return (ask_words){
        .status = "go", .before = before, .job_id = "11111111111111111111111111111111", .more = "",
        .content = "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",
        .text = "cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc",
        .playbook = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", .account = "test_user",
        .lease_seq = ASK_LEASE, .question = number, .lease_end_s = ask_now / ASK_SECOND + 300, .site = ASK_SITE, .code = 1u};
}

const char *ask_go_body(const ask_words *words) {
    (void)snprintf(ask_inner_text, sizeof ask_inner_text,
                   "{\"status\":\"%s\",\"before\":\"%s\",\"job_id\":\"%s\",\"lease_seq\":%llu,\"question\":%llu,\"lease_end_utc\":%lld,"
                   "\"content_hash\":\"%s\",\"text_hash\":\"%s\",\"site_id\":%u,\"playbook_hash\":\"%s\",\"flags\":%u,\"account\":\"%s\"%s}",
                   words->status, words->before, words->job_id, (unsigned long long)words->lease_seq, (unsigned long long)words->question,
                   (long long)words->lease_end_s, words->content, words->text, words->site, words->playbook, words->flags, words->account,
                   words->more);
    return ask_body(ask_inner_text, false);
}

const char *ask_stop_body(const ask_words *words) {
    (void)snprintf(ask_inner_text, sizeof ask_inner_text,
                   "{\"status\":\"stop\",\"before\":\"%s\",\"job_id\":\"%s\",\"lease_seq\":%llu,\"question\":%llu,\"code\":%u,\"reason\":\"%s\"}",
                   words->before, words->job_id, (unsigned long long)words->lease_seq, (unsigned long long)words->question, words->code,
                   ask_key_value);
    return ask_body(ask_inner_text, false);
}

const char *ask_body(const char *inner, bool is_error) {
    static const char head[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"";
    size_t used = sizeof head - 1u;
    memcpy(ask_body_text, head, used);
    for (; *inner != '\0' && used + 64u < sizeof ask_body_text; inner++) {
        if (*inner == '"' || *inner == '\\') ask_body_text[used++] = '\\';
        ask_body_text[used++] = *inner;
    }
    (void)snprintf(ask_body_text + used, sizeof ask_body_text - used, "\"}],\"isError\":%s}}", is_error ? "true" : "false");
    return ask_body_text;
}

bool ask_mailed(const ask_mail *mail) {
    outcall_answered_headers event = {.go_seq = ask_storage.flight_seq, .status = mail->status, .outcome = mail->outcome, .exchanged = 1u};
    if (mail->body != NULL) {
        event.in_blob = 1u;
        if (!sha256_of(mail->body, strlen(mail->body), event.blob_hash)) return false;
    }
    ask_blob = mail->blob_fault == 1u ? NULL : mail->body;
    ask_blob_other = mail->blob_fault == 2u;
    memcpy(ask_blob_hash, event.blob_hash, sizeof ask_blob_hash);
    return ask_send(WORK_OUTCALL_ANSWERED_HEADERS, &event, sizeof event, mail->at_s);
}

static bool ask_output(uint32_t index, ev_head *head, const unsigned char **payload) {
    return evtest_output(&ask_kit.bench, index, head, payload);
}

uint32_t ask_count(uint16_t kind) {
    uint32_t found = 0u;
    for (uint32_t index = 0u; index < evtest_output_count(&ask_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (ask_output(index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

uint32_t ask_answers(work_yes_answered *answer) {
    uint32_t found = 0u;
    memset(answer, 0, sizeof *answer);
    for (uint32_t index = 0u; index < evtest_output_count(&ask_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!ask_output(index, &head, &payload) || head.kind != WORK_CLUB_ANSWER) continue;
        memcpy(answer, payload, sizeof *answer);
        found++;
    }
    return found;
}

static bool ask_holds(const unsigned char *bytes, uint32_t len, const char *text) {
    size_t size = strlen(text);
    for (size_t start = 0u; start + size <= len; start++) {
        if (memcmp(bytes + start, text, size) == 0) return true;
    }
    return false;
}

bool ask_outputs_hold(const char *text, uint16_t but_not_in) {
    for (uint32_t index = 0u; index < evtest_output_count(&ask_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (ask_output(index, &head, &payload) && head.kind != but_not_in && ask_holds(payload, head.len, text)) return true;
    }
    return false;
}
