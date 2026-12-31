#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/posting/assist/desk_ask/desk_ask.h"

enum {
    CLUB_NWC_WHOLE_BYTES = 33554432,
    CLUB_NWC_TEXT_BYTES = 2048,
    CLUB_NWC_REPLY_BYTES = 8192,
    CLUB_NWC_CUTS = 64,
    CLUB_NWC_BLOBS_STORE = 201326592,
    CLUB_NWC_READER_NOW = 2
};

typedef enum { CLUB_NWC_NONE = 0, CLUB_NWC_IDENTITY, CLUB_NWC_TICKET, CLUB_NWC_AUDIT, CLUB_NWC_PLACES } club_nwc_place;

typedef struct club_nwc_rewrite {
    evplan plan;
    uint8_t value;
    uint32_t changed[CLUB_NWC_PLACES];
    uint64_t ends[CLUB_NWC_CUTS];
    uint32_t cuts;
    uint64_t group;
    uint64_t end;
    bool begun;
    bool broken;
} club_nwc_rewrite;

static const char club_nwc_name[] = "events.raw";
static const char club_nwc_owner[] = "caller01@example.org";
static club_nwc_rewrite club_nwc_work;
static size_t club_nwc_bytes;
static char club_nwc_text[CLUB_NWC_TEXT_BYTES];
static char club_nwc_reply[CLUB_NWC_REPLY_BYTES];
static _Alignas(16) unsigned char club_nwc_whole[CLUB_NWC_WHOLE_BYTES];
static _Alignas(16) unsigned char club_nwc_blobs[CLUB_NWC_BLOBS_STORE];

static https_outcome club_nwc_serve(void *context, const https_exchange *call, https_reply *reply) {
    (void)context;
    (void)call;
    (void)reply;
    return HTTPS_UNREACHABLE;
}

static const char club_nwc_desk_client_id[] = "5d2a8f1c7e3b94a60d1c2e8f7a3b5946.access";
static const char club_nwc_inbox_client_id[] =
    "ssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssss"
    "ssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssss";

static bool club_nwc_settings(void) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(club_nwc_text, sizeof club_nwc_text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                           "ACCESS_DESK_CLIENT_ID=%s\nACCESS_INBOX_CLIENT_ID=%s\n"
                           "ACCESS_MODE=enforce\nCLUB_OWNERS=%s\n",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr,
                           (int)reader.len, reader.ptr, club_nwc_desk_client_id, club_nwc_inbox_client_id,
                           club_nwc_owner);
    if (written <= 0 || (size_t)written >= sizeof club_nwc_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"),
                              club_nwc_text, (size_t)written, 0600) == PORTS_KFS_OK;
}

static const hostsim_serve_ops club_nwc_serve_ops = {.serve = club_nwc_serve};

static bool club_nwc_start(void) {
    const root_config *root = club_sim_root(0);
    uint64_t mark = hostsim_push_mark(root);
    uint32_t blob_bytes = (uint32_t)mark + 16777216u;
    hostsim_config given = {.root = root, .serve = &club_nwc_serve_ops,
                            .blobs = {club_nwc_blobs, sizeof club_nwc_blobs, blob_bytes}};
    if (mark == 0u || !club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given)) return false;
    return club_nwc_settings() && hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

static bool club_nwc_call(const char *token, const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token(token)};
    core_str_t answer;
    uint32_t client;
    size_t copy;
    int written = snprintf(club_nwc_text, sizeof club_nwc_text,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\","
                           "\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}", tool, arguments);
    club_nwc_reply[0] = '\0';
    if (written <= 0 || (size_t)written >= sizeof club_nwc_text) return false;
    request.body = (core_str_t){club_nwc_text, (size_t)written};
    club_sim_host.client_count = 0;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return false;
    answer = hostsim_answer_of(&club_sim_host, client);
    copy = answer.len < sizeof club_nwc_reply - 1u ? answer.len : sizeof club_nwc_reply - 1u;
    if (copy > 0u) memcpy(club_nwc_reply, answer.ptr + answer.len - copy, copy);
    club_nwc_reply[copy] = '\0';
    return club_sim_served(core_str_from_cstr(club_nwc_reply));
}

static void club_nwc_call_reader_cases(ctest_t *test) {
    static const char *const actions[3] = {"\"action\":\"list\"", "\"action\":\"status\"", "\"action\":\"bans\""};
    for (size_t index = 0; index < 3u; index++) {
        CHECK(test, !club_nwc_call("service_reader", "cases", actions[index]));
        CHECK(test, strstr(club_nwc_reply, "case files are for owners") != NULL);
    }
}

static void club_nwc_write_reader_log(ctest_t *test) {
    CHECK(test, club_nwc_start());
    CHECK(test, club_nwc_call("caller01", "people",
                              "\"action\":\"add\",\"name\":\"desk\",\"email\":\"invoice-reader@service.invalid\""));
    CHECK(test, club_nwc_call("caller01", "posting", "\"action\":\"desk_caller_set\",\"person\":2,\"enabled\":true"));
    CHECK(test, club_nwc_call("service_other", "posting", "\"action\":\"desk_claim\""));
    CHECK(test, strstr(club_nwc_reply, "none") != NULL);
    (void)club_nwc_call("service_other", "posting",
                        "\"action\":\"desk_blob\",\"job_id\":\"00000000000000000000000000000001\",\"lease_seq\":1,"
                        "\"hash\":\"abababababababababababababababababababababababababababababababab\"");
    (void)club_nwc_call("service_name_128", "inbox", "\"action\":\"known\"");
    (void)club_nwc_call("service_reader", "invoices", "\"action\":\"list_files\"");
    club_nwc_call_reader_cases(test);
}

static club_nwc_place club_nwc_place_of(const char *name) {
    size_t length = strlen(name);
    if (strcmp(name, "check.identity") == 0) return CLUB_NWC_IDENTITY;
    if (strcmp(name, "caller") == 0) return CLUB_NWC_AUDIT;
    if (length >= 13u && strcmp(name + length - 13u, "ticket.caller") == 0) return CLUB_NWC_TICKET;
    return CLUB_NWC_NONE;
}

static uint32_t club_nwc_change(club_nwc_rewrite *work, const ev_entry *entry, unsigned char *payload) {
    uint32_t changed = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        club_nwc_place place = club_nwc_place_of(field->name);
        if (place == CLUB_NWC_NONE || payload[field->offset] != CLUB_NWC_READER_NOW) continue;
        payload[field->offset] = work->value;
        work->changed[place]++;
        changed++;
    }
    return changed;
}

static void club_nwc_keep_end(club_nwc_rewrite *work, const rawfile_record *record) {
    if (work->begun && record->group != work->group && work->cuts < CLUB_NWC_CUTS) {
        work->ends[work->cuts] = work->end + RAWFILE_COMMIT_BYTES;
        work->cuts++;
    }
    work->group = record->group;
    work->end = record->offset + record->size;
}

static bool club_nwc_visit(void *context, const rawfile_record *record) {
    club_nwc_rewrite *work = context;
    const evplan_kind *kind;
    unsigned char *place = club_nwc_whole + record->offset;
    uint32_t head_at = record->type == RAWFILE_RECEIVED ? RAWFILE_RECEIVED_HEAD_AT : RAWFILE_EVENT_HEAD_AT;
    club_nwc_keep_end(work, record);
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return true;
    kind = evplan_kind_of(&work->plan, (uint16_t)(record->system - 1u), record->head.kind);
    if (kind == NULL || kind->entry == NULL) {
        work->broken = true;
        return true;
    }
    if (club_nwc_change(work, kind->entry, place + head_at + EV_HEAD_BYTES) == 0u) return true;
    work->begun = true;
    if (!rawfile_seal(place, record->size)) work->broken = true;
    return true;
}

static bool club_nwc_put(uint64_t bytes) {
    ports_kfs_t files = club_sim_host.config.data;
    return files.ops->replace(files.ctx, core_str_from_cstr(club_nwc_name), club_nwc_whole, (size_t)bytes,
                              RAWFILE_FILE_MODE) == PORTS_KFS_OK;
}

static bool club_nwc_rewrite_log(uint8_t value) {
    ports_kfs_t files = club_sim_host.config.data;
    memset(&club_nwc_work, 0, sizeof club_nwc_work);
    club_nwc_work.plan = club_sim_host.memory.host.plan;
    club_nwc_work.value = value;
    if (!club_sim_stopped()) return false;
    if (files.ops->read_all(files.ctx, core_str_from_cstr(club_nwc_name), club_nwc_whole, sizeof club_nwc_whole,
                            &club_nwc_bytes) != PORTS_KFS_OK) return false;
    if (hostsim_records(&club_sim_host, club_nwc_visit, &club_nwc_work) != RAWFILE_OK) return false;
    return !club_nwc_work.broken && club_nwc_put(club_nwc_bytes);
}

static uint32_t club_nwc_desk_number(const char *which) {
    uint32_t bytes = 0;
    const desk_ask_state *state = hostsim_state(&club_sim_host, CLUB_POSTING, "assist.desk_ask", &bytes);
    if (state == NULL || bytes != sizeof *state) return UINT32_MAX;
    return which[0] == 'a' ? state->audit_total : state->unapplied;
}

static void club_nwc_check_serves(ctest_t *test) {
    CHECK(test, hostsim_running(&club_sim_host));
    CHECK(test, club_nwc_call("caller01", "people", "\"action\":\"list\""));
    CHECK(test, club_nwc_call("service_other", "posting", "\"action\":\"desk_claim\""));
}

static void club_nwc_whole_log(ctest_t *test, uint8_t value) {
    club_nwc_write_reader_log(test);
    CHECK_EQ_U64(test, club_nwc_desk_number("audits"), 1);
    CHECK(test, club_nwc_rewrite_log(value));
    CHECK(test, club_nwc_work.changed[CLUB_NWC_IDENTITY] >= 4u);
    CHECK(test, club_nwc_work.changed[CLUB_NWC_TICKET] >= 8u);
    CHECK(test, club_nwc_work.changed[CLUB_NWC_AUDIT] >= 2u);
    CHECK(test, club_sim_again());
    CHECK_EQ_U64(test, club_nwc_desk_number("audits"), 1);
    CHECK_EQ_U64(test, club_nwc_desk_number("unapplied"), 0);
    club_nwc_check_serves(test);
    CHECK_EQ_STR(test, club_sim_fold_differs(), "");
}

static void club_nwc_t_a_log_with_worker_four_starts_and_serves(ctest_t *test) {
    club_nwc_whole_log(test, 4);
}

static void club_nwc_t_a_log_with_worker_five_starts_and_serves(ctest_t *test) {
    club_nwc_whole_log(test, 5);
}

static void club_nwc_t_a_log_cut_after_any_group_starts_and_serves(ctest_t *test) {
    club_nwc_write_reader_log(test);
    CHECK(test, club_nwc_rewrite_log(4));
    CHECK(test, club_nwc_work.cuts >= 8u && club_nwc_work.cuts < CLUB_NWC_CUTS);
    for (uint32_t cut = 0; cut < club_nwc_work.cuts; cut++) {
        CHECK(test, club_nwc_put(club_nwc_work.ends[cut]));
        CHECK(test, club_sim_again());
        CHECK(test, club_nwc_call("caller01", "people", "\"action\":\"list\""));
        CHECK(test, club_sim_stopped());
    }
}

static void club_nwc_t_the_log_as_written_replays_the_same(ctest_t *test) {
    club_nwc_write_reader_log(test);
    CHECK(test, club_sim_stopped());
    CHECK(test, club_sim_replays_same());
}

CTEST_SUITE("club_newer_caller",
            {"a_log_with_worker_four_starts_and_serves", club_nwc_t_a_log_with_worker_four_starts_and_serves},
            {"a_log_with_worker_five_starts_and_serves", club_nwc_t_a_log_with_worker_five_starts_and_serves},
            {"a_log_cut_after_any_group_starts_and_serves", club_nwc_t_a_log_cut_after_any_group_starts_and_serves},
            {"the_log_as_written_replays_the_same", club_nwc_t_the_log_as_written_replays_the_same})
