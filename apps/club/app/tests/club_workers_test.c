#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"

enum { CLUB_WRK_TEXT_BYTES = 2048, CLUB_WRK_REPLY_BYTES = 8192, CLUB_WRK_ACTIONS = 6 };

typedef struct club_wrk_action {
    const char *tool;
    const char *arguments;
} club_wrk_action;

static const club_wrk_action club_wrk_actions[CLUB_WRK_ACTIONS] = {
    {"posting", "\"action\":\"desk_claim\""},
    {"posting", "\"action\":\"desk_renew\",\"job_id\":\"00000000000000000000000000000001\",\"lease_seq\":1"},
    {"posting", "\"action\":\"desk_report\",\"job_id\":\"00000000000000000000000000000001\","
                "\"pub_id\":\"00000000000000000000000000000001\",\"lease_seq\":1,\"result\":\"stopped\","
                "\"stop_reason\":4,\"submitted\":false,\"evidence_hashes\":[]"},
    {"posting", "\"action\":\"desk_blob\",\"job_id\":\"00000000000000000000000000000001\",\"lease_seq\":1,"
                "\"hash\":\"abababababababababababababababababababababababababababababababab\""},
    {"inbox", "\"action\":\"submit\",\"site\":\"mail_alpha\""},
    {"inbox", "\"action\":\"known\",\"site\":\"mail_alpha\""}};
static const char club_wrk_off_list[] = "Refused: this service token may not use this action. Nothing changed.";
static const char club_wrk_not_known[] = "Refused: this service token is not allowed here.";
static char club_wrk_text[CLUB_WRK_TEXT_BYTES];
static char club_wrk_reply[CLUB_WRK_REPLY_BYTES];

static bool club_wrk_settings(const char *workers) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(club_wrk_text, sizeof club_wrk_text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                           "ACCESS_MODE=enforce\nCLUB_OWNERS=caller01@example.org\n%s",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr,
                           (int)reader.len, reader.ptr, workers);
    if (written <= 0 || (size_t)written >= sizeof club_wrk_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), club_wrk_text, (size_t)written, 0600) ==
           PORTS_KFS_OK;
}

static bool club_wrk_start(const char *workers) {
    hostsim_config given = {.root = club_sim_root(0)};
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given)) return false;
    return club_wrk_settings(workers) && hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

static const char *club_wrk_call(const char *token, const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token(token)};
    core_str_t answer;
    uint32_t client;
    size_t copy;
    int written = snprintf(club_wrk_text, sizeof club_wrk_text,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\","
                           "\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}", tool, arguments);
    club_wrk_reply[0] = '\0';
    if (written <= 0 || (size_t)written >= sizeof club_wrk_text) return club_wrk_reply;
    request.body = (core_str_t){club_wrk_text, (size_t)written};
    club_sim_host.client_count = 0;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return club_wrk_reply;
    answer = hostsim_answer_of(&club_sim_host, client);
    copy = answer.len < sizeof club_wrk_reply - 1u ? answer.len : sizeof club_wrk_reply - 1u;
    if (copy > 0u) memcpy(club_wrk_reply, answer.ptr + answer.len - copy, copy);
    club_wrk_reply[copy] = '\0';
    return club_wrk_reply;
}

static bool club_wrk_says(const char *token, uint32_t action, const char *text) {
    return strstr(club_wrk_call(token, club_wrk_actions[action].tool, club_wrk_actions[action].arguments), text) != NULL;
}

static void club_wrk_check_off_list(ctest_t *test, uint32_t first, uint32_t count) {
    for (uint32_t action = 0; action < CLUB_WRK_ACTIONS; action++) {
        bool own = action >= first && action < first + count;
        CHECK(test, club_wrk_says("service_other", action, club_wrk_off_list) != own);
    }
    CHECK(test, strstr(club_wrk_call("service_other", "invoices", "\"action\":\"list_files\""), club_wrk_off_list) != NULL);
    CHECK(test, strstr(club_wrk_call("service_other", "people", "\"action\":\"list\""), club_wrk_off_list) != NULL);
    CHECK(test, strstr(club_wrk_call("service_other", "posting", "\"action\":\"waiting\""), club_wrk_off_list) != NULL);
    CHECK(test, strstr(club_wrk_call("service_other", "inbox", "\"action\":\"waiting\""), club_wrk_off_list) != NULL);
}

static void club_wrk_allow_desk(ctest_t *test, const char *email) {
    static char fields[160];
    (void)snprintf(fields, sizeof fields, "\"action\":\"add\",\"name\":\"desk\",\"email\":\"%s\"", email);
    CHECK(test, club_sim_served(core_str_from_cstr(club_wrk_call("caller01", "people", fields))));
    CHECK(test, club_sim_served(core_str_from_cstr(club_wrk_call(
                    "caller01", "posting", "\"action\":\"desk_caller_set\",\"person\":2,\"enabled\":true"))));
}

static void club_wrk_t_the_desk_worker_does_its_four_actions_and_nothing_else(ctest_t *test) {
    CHECK(test, club_wrk_start("ACCESS_DESK_CLIENT_ID=5d2a8f1c7e3b94a60d1c2e8f7a3b5946.access\n"));
    club_wrk_allow_desk(test, "desk-worker@service.invalid");
    CHECK(test, club_sim_served(core_str_from_cstr(club_wrk_call("service_other", "posting", club_wrk_actions[0].arguments))));
    club_wrk_check_off_list(test, 0, 4);
}

static void club_wrk_t_the_inbox_worker_does_its_two_actions_and_nothing_else(ctest_t *test) {
    CHECK(test, club_wrk_start("ACCESS_INBOX_CLIENT_ID=5d2a8f1c7e3b94a60d1c2e8f7a3b5946.access\n"));
    club_wrk_check_off_list(test, 4, 2);
}

static void club_wrk_t_the_reader_and_a_person_are_refused_at_all_six(ctest_t *test) {
    static const char *const others[] = {"service_reader", "caller01"};
    CHECK(test, club_wrk_start("ACCESS_DESK_CLIENT_ID=5d2a8f1c7e3b94a60d1c2e8f7a3b5946.access\n"));
    club_wrk_allow_desk(test, "invoice-reader@service.invalid");
    for (uint32_t pair = 0; pair < 2u * CLUB_WRK_ACTIONS; pair++) {
        const club_wrk_action *action = &club_wrk_actions[pair % CLUB_WRK_ACTIONS];
        const char *reply = club_wrk_call(others[pair / CLUB_WRK_ACTIONS], action->tool, action->arguments);
        CHECK(test, strstr(reply, "HTTP/1.1 200 OK") != NULL && strstr(reply, "\"isError\":true") != NULL);
    }
    CHECK(test, club_sim_served(core_str_from_cstr(club_wrk_call("service_reader", "invoices", "\"action\":\"list_files\""))));
}

static void club_wrk_t_without_a_sound_setting_the_token_is_a_stranger(ctest_t *test) {
    static const char *const settings[] = {
        "", "ACCESS_DESK_CLIENT_ID=\n",
        "ACCESS_DESK_CLIENT_ID=5d2a8f1c7e3b94a60d1c2e8f7a3b5946.access\n"
        "ACCESS_INBOX_CLIENT_ID=5d2a8f1c7e3b94a60d1c2e8f7a3b5946.access\n"};
    for (uint32_t index = 0; index < 3u; index++) {
        CHECK(test, club_wrk_start(settings[index]));
        for (uint32_t action = 0; action < CLUB_WRK_ACTIONS; action++) {
            CHECK(test, club_wrk_says("service_other", action, club_wrk_not_known));
        }
        CHECK(test, club_sim_served(core_str_from_cstr(club_wrk_call("caller01", "people", "\"action\":\"list\""))));
    }
}

CTEST_SUITE("club_workers",
            {"the_desk_worker_does_its_four_actions_and_nothing_else",
             club_wrk_t_the_desk_worker_does_its_four_actions_and_nothing_else},
            {"the_inbox_worker_does_its_two_actions_and_nothing_else",
             club_wrk_t_the_inbox_worker_does_its_two_actions_and_nothing_else},
            {"the_reader_and_a_person_are_refused_at_all_six", club_wrk_t_the_reader_and_a_person_are_refused_at_all_six},
            {"without_a_sound_setting_the_token_is_a_stranger", club_wrk_t_without_a_sound_setting_the_token_is_a_stranger})
