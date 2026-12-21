#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/fixture.h"

static const char LOCAL_CREDENTIAL[] = "test-local-credential-0000000001";
static const char WRONG_CREDENTIAL[] = "test-local-credential-0000000009";
static const char SHORT_LOCAL_TOKEN[] = "test-local-credential-000000000";
static const char MIN_LOCAL_TOKEN[] = "test-local-credential-0000000000";
static const char LOCAL_CREDS[] =
    "ACCESS_MODE=local\nACCESS_LOCAL_TOKEN=test-local-credential-0000000001\n";
static const char SHORT_TOKEN_CREDS[] =
    "ACCESS_MODE=local\nACCESS_LOCAL_TOKEN=test-local-credential-000000000\n";
static const char MIN_TOKEN_CREDS[] =
    "ACCESS_MODE=local\nACCESS_LOCAL_TOKEN=test-local-credential-0000000000\n";
static const char CUSTOM_EMAIL_CREDS[] =
    "ACCESS_MODE=local\nACCESS_LOCAL_TOKEN=test-local-credential-0000000001\n"
    "ACCESS_LOCAL_EMAIL=worker@local\n";
static const char MISSING_TOKEN_CREDS[] = "ACCESS_MODE=local\n";
static const char LOCAL_WITH_ISSUER_CREDS[] =
    "ACCESS_MODE=local\nACCESS_LOCAL_TOKEN=test-local-credential-0000000001\n"
    "ACCESS_ISSUER=https://issuer.example\nACCESS_AUDIENCE=demo-audience\n";
static const char LOCAL_WITH_ISSUER_ONLY_CREDS[] =
    "ACCESS_MODE=local\nACCESS_LOCAL_TOKEN=test-local-credential-0000000001\n"
    "ACCESS_ISSUER=https://issuer.example\n";
static const char LOCAL_WITH_AUDIENCE_ONLY_CREDS[] =
    "ACCESS_MODE=local\nACCESS_LOCAL_TOKEN=test-local-credential-0000000001\n"
    "ACCESS_AUDIENCE=demo-audience\n";
static const char ISSUER_WITH_LOCAL_MODE_CREDS[] =
    "ACCESS_ISSUER=https://issuer.example\nACCESS_AUDIENCE=demo-audience\nACCESS_MODE=local\n";
static const char ISSUER_WITH_LOCAL_TOKEN_CREDS[] =
    "ACCESS_ISSUER=https://issuer.example\nACCESS_AUDIENCE=demo-audience\n"
    "ACCESS_LOCAL_TOKEN=test-local-credential-0000000001\n";

static root_config local_root;

static bool init_with_mode(bool allow_local, const char *credentials) {
    hostsim_config config;
    if (!fix_init()) return false;
    local_root = fix_root;
    local_root.local_access = allow_local;
    memset(&config, 0, sizeof config);
    config.root = &local_root;
    config.credentials = credentials;
    return hostsim_init(&fix_sim, &config);
}

static bool init_issuer_enforce_with_local(bool allow_local) {
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    static char credentials[1024];
    (void)snprintf(credentials, sizeof credentials,
                   "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                   "ACCESS_MODE=enforce\nACCESS_LOCAL_TOKEN=%s\nACCESS_LOCAL_EMAIL=local@localhost\n",
                   (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr, (int)reader.len, reader.ptr,
                   LOCAL_CREDENTIAL);
    return init_with_mode(allow_local, credentials);
}

static bool init_issuer_log_with_local(bool allow_local) {
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    static char credentials[1024];
    (void)snprintf(credentials, sizeof credentials,
                   "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                   "ACCESS_MODE=log\nACCESS_LOCAL_TOKEN=%s\nACCESS_LOCAL_EMAIL=local@localhost\n",
                   (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr, (int)reader.len, reader.ptr,
                   LOCAL_CREDENTIAL);
    return init_with_mode(allow_local, credentials);
}

static uint32_t post_token(const char *token) {
    hostsim_request request;
    memset(&request, 0, sizeof request);
    request.path = core_str_from_cstr("/mcp");
    request.body = core_str_from_cstr("{}");
    if (token != NULL) request.token = core_str_from_cstr(token);
    return hostsim_post(&fix_sim, hostsim_now(&fix_sim), &request);
}

static bool record_has_bytes(void *context, const rawfile_record *record) {
    const char *needle = context;
    size_t needle_len = strlen(needle);
    if (record->bytes == NULL || record->size < needle_len) return true;
    for (uint32_t offset = 0; offset + needle_len <= record->size; offset++) {
        if (memcmp(record->bytes + offset, needle, needle_len) == 0) return false;
    }
    return true;
}

static bool credential_absent_from_log_and_answers(uint32_t client_count) {
    char needle[sizeof LOCAL_CREDENTIAL];
    memcpy(needle, LOCAL_CREDENTIAL, sizeof LOCAL_CREDENTIAL);
    for (uint32_t index = 0; index < hostsim_line_count(&fix_sim); index++) {
        if (strstr(hostsim_line_at(&fix_sim, index)->text, LOCAL_CREDENTIAL) != NULL) return false;
    }
    for (uint32_t client = 1; client <= client_count; client++) {
        core_str_t answer = hostsim_answer_of(&fix_sim, client);
        if (core_str_find(answer, core_str_from_cstr(LOCAL_CREDENTIAL)) != CORE_NPOS) return false;
    }
    return hostsim_records(&fix_sim, record_has_bytes, needle) == RAWFILE_OK;
}

static void check_local_answers(ctest_t *test, uint32_t good_client, uint32_t missing_client, uint32_t wrong_client) {
    CHECK(test, hostsim_settled(&fix_sim, good_client));
    CHECK(test, hostsim_settled(&fix_sim, missing_client));
    CHECK(test, hostsim_settled(&fix_sim, wrong_client));
    CHECK(test, fix_answer_has(good_client, "HTTP/1.1 200 X\r\n"));
    CHECK(test, fix_answer_has(good_client, "present 1 verdict 00 email local@localhost"));
    CHECK(test, fix_answer_has(missing_client, "HTTP/1.1 403 "));
    CHECK(test, fix_answer_has(wrong_client, "HTTP/1.1 403 "));
}

static void t_local_app_starts_without_issuer_and_enforces_credential(ctest_t *test) {
    uint32_t good_client;
    uint32_t missing_client;
    uint32_t wrong_client;
    CHECK(test, init_with_mode(true, LOCAL_CREDS));
    CHECK_EQ_I64(test, hostsim_start(&fix_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_exchanges(&fix_sim), 0);
    good_client = post_token(LOCAL_CREDENTIAL);
    missing_client = post_token(NULL);
    wrong_client = post_token(WRONG_CREDENTIAL);
    CHECK(test, good_client != 0 && missing_client != 0 && wrong_client != 0);
    CHECK_EQ_I64(test, hostsim_settle(&fix_sim), HOSTSIM_RUNNING);
    check_local_answers(test, good_client, missing_client, wrong_client);
    CHECK_EQ_U64(test, fix_book_of()->received, 1);
    CHECK_EQ_U64(test, fix_book_of()->refused, 2);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, credential_absent_from_log_and_answers(3));
    CHECK(test, fix_replays_same());
}

static void t_local_app_uses_configured_email(ctest_t *test) {
    uint32_t client;
    CHECK(test, init_with_mode(true, CUSTOM_EMAIL_CREDS));
    CHECK_EQ_I64(test, hostsim_start(&fix_sim), HOSTSIM_RUNNING);
    client = post_token(LOCAL_CREDENTIAL);
    CHECK_EQ_I64(test, hostsim_settle(&fix_sim), HOSTSIM_RUNNING);
    CHECK(test, fix_answer_has(client, "HTTP/1.1 200 X\r\n"));
    CHECK(test, fix_answer_has(client, "present 1 verdict 00 email worker@local"));
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
}

static void t_non_opt_in_app_never_enables_local_mode(ctest_t *test) {
    uint32_t client;
    CHECK(test, init_with_mode(false, LOCAL_CREDS));
    CHECK_EQ_I64(test, hostsim_start(&fix_sim), ROOT_EXIT_FAILED);
    CHECK(test, hostsim_said(&fix_sim, "the credentials file lacks ACCESS_ISSUER") == 1);

    CHECK(test, init_with_mode(false, ISSUER_WITH_LOCAL_MODE_CREDS));
    CHECK_EQ_I64(test, hostsim_start(&fix_sim), ROOT_EXIT_FAILED);
    CHECK(test, hostsim_said(&fix_sim, "ACCESS_MODE must be log or enforce") == 1);

    CHECK(test, init_with_mode(false, ISSUER_WITH_LOCAL_TOKEN_CREDS));
    CHECK_EQ_I64(test, hostsim_start(&fix_sim), HOSTSIM_RUNNING);
    CHECK(test, fix_sim.memory.access.edge.local == NULL);
    client = post_token(LOCAL_CREDENTIAL);
    CHECK_EQ_I64(test, hostsim_settle(&fix_sim), HOSTSIM_RUNNING);
    CHECK(test, fix_answer_has(client, "HTTP/1.1 403 "));
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
}

static void t_invalid_local_configurations_are_refused(ctest_t *test) {
    CHECK(test, init_with_mode(true, MISSING_TOKEN_CREDS));
    CHECK_EQ_I64(test, hostsim_start(&fix_sim), ROOT_EXIT_FAILED);
    CHECK(test, hostsim_said(&fix_sim, "the credentials file lacks ACCESS_LOCAL_TOKEN") == 1);

    CHECK(test, init_with_mode(true, LOCAL_WITH_ISSUER_CREDS));
    CHECK_EQ_I64(test, hostsim_start(&fix_sim), ROOT_EXIT_FAILED);
    CHECK(test, hostsim_said(&fix_sim, "ACCESS_MODE=local cannot be combined with ACCESS_ISSUER or ACCESS_AUDIENCE") == 1);
}

static void t_local_mode_refuses_issuer_or_audience_alone(ctest_t *test) {
    CHECK(test, init_with_mode(true, LOCAL_WITH_ISSUER_ONLY_CREDS));
    CHECK_EQ_I64(test, hostsim_start(&fix_sim), ROOT_EXIT_FAILED);
    CHECK(test, hostsim_said(&fix_sim, "ACCESS_MODE=local cannot be combined with ACCESS_ISSUER or ACCESS_AUDIENCE") == 1);

    CHECK(test, init_with_mode(true, LOCAL_WITH_AUDIENCE_ONLY_CREDS));
    CHECK_EQ_I64(test, hostsim_start(&fix_sim), ROOT_EXIT_FAILED);
    CHECK(test, hostsim_said(&fix_sim, "ACCESS_MODE=local cannot be combined with ACCESS_ISSUER or ACCESS_AUDIENCE") == 1);
}

static void t_local_token_shorter_than_32_bytes_is_refused(ctest_t *test) {
    CHECK(test, init_with_mode(true, SHORT_TOKEN_CREDS));
    CHECK_EQ_I64(test, hostsim_start(&fix_sim), ROOT_EXIT_FAILED);
    CHECK(test, hostsim_said(&fix_sim, "ACCESS_LOCAL_TOKEN must be 32 to 128 printable ASCII characters") == 1);
    CHECK(test, hostsim_said(&fix_sim, SHORT_LOCAL_TOKEN) == 0);
}

static void t_local_token_of_32_bytes_is_accepted(ctest_t *test) {
    uint32_t client;
    CHECK(test, init_with_mode(true, MIN_TOKEN_CREDS));
    CHECK_EQ_I64(test, hostsim_start(&fix_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_exchanges(&fix_sim), 0);
    client = post_token(MIN_LOCAL_TOKEN);
    CHECK(test, client != 0);
    CHECK_EQ_I64(test, hostsim_settle(&fix_sim), HOSTSIM_RUNNING);
    CHECK(test, fix_answer_has(client, "HTTP/1.1 200 X\r\n"));
    CHECK(test, fix_answer_has(client, "present 1 verdict 00 email local@localhost"));
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
}

static void t_opted_in_app_with_issuer_enforce_ignores_local_mode(ctest_t *test) {
    uint32_t client;
    CHECK(test, init_issuer_enforce_with_local(true));
    CHECK_EQ_I64(test, hostsim_start(&fix_sim), HOSTSIM_RUNNING);
    CHECK(test, fix_sim.memory.access.edge.local == NULL);
    CHECK_EQ_U64(test, fix_sim.memory.access.edge.mode, ROOT_MODE_ENFORCE);
    client = post_token(LOCAL_CREDENTIAL);
    CHECK(test, client != 0);
    CHECK_EQ_I64(test, hostsim_settle(&fix_sim), HOSTSIM_RUNNING);
    CHECK(test, fix_answer_has(client, "HTTP/1.1 403 "));
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);

    CHECK(test, init_issuer_enforce_with_local(false));
    CHECK_EQ_I64(test, hostsim_start(&fix_sim), HOSTSIM_RUNNING);
    CHECK(test, fix_sim.memory.access.edge.local == NULL);
    CHECK_EQ_U64(test, fix_sim.memory.access.edge.mode, ROOT_MODE_ENFORCE);
    client = post_token(LOCAL_CREDENTIAL);
    CHECK(test, client != 0);
    CHECK_EQ_I64(test, hostsim_settle(&fix_sim), HOSTSIM_RUNNING);
    CHECK(test, fix_answer_has(client, "HTTP/1.1 403 "));
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
}

typedef struct log_answers {
    char text[3][1024];
    size_t len[3];
} log_answers;

static bool log_mode_state(void) {
    if (fix_sim.memory.access.edge.local != NULL) return false;
    return fix_sim.memory.access.edge.mode == ROOT_MODE_LOG;
}

static bool copy_log_answers(const uint32_t *clients, log_answers *answers) {
    for (uint32_t index = 0; index < 3; index++) {
        core_str_t answer = hostsim_answer_of(&fix_sim, clients[index]);
        if (answer.len == 0 || answer.len > sizeof answers->text[index]) return false;
        answers->len[index] = answer.len;
        memcpy(answers->text[index], answer.ptr, answer.len);
    }
    return true;
}

static bool collect_log_answers(bool allow_local, log_answers *answers) {
    static const char *const tokens[3] = {LOCAL_CREDENTIAL, WRONG_CREDENTIAL, NULL};
    uint32_t clients[3];
    memset(answers, 0, sizeof *answers);
    if (!init_issuer_log_with_local(allow_local)) return false;
    if (hostsim_start(&fix_sim) != HOSTSIM_RUNNING) return false;
    if (!log_mode_state()) return false;
    for (uint32_t index = 0; index < 3; index++) {
        clients[index] = post_token(tokens[index]);
        if (clients[index] == 0) return false;
    }
    if (hostsim_settle(&fix_sim) != HOSTSIM_RUNNING) return false;
    if (!copy_log_answers(clients, answers)) return false;
    return hostsim_stop(&fix_sim) == ROOT_EXIT_OK;
}

static void t_opted_in_app_with_issuer_log_behaves_like_not_opted_in(ctest_t *test) {
    static log_answers opted;
    static log_answers plain;
    CHECK(test, collect_log_answers(true, &opted));
    CHECK(test, collect_log_answers(false, &plain));
    for (uint32_t index = 0; index < 3; index++) {
        CHECK_EQ_U64(test, opted.len[index], plain.len[index]);
        CHECK(test, memcmp(opted.text[index], plain.text[index], opted.len[index]) == 0);
    }
}

CTEST_SUITE("hostsim_local",
            {"local_app_starts_without_issuer_and_enforces_credential",
             t_local_app_starts_without_issuer_and_enforces_credential},
            {"local_app_uses_configured_email", t_local_app_uses_configured_email},
            {"non_opt_in_app_never_enables_local_mode", t_non_opt_in_app_never_enables_local_mode},
            {"invalid_local_configurations_are_refused", t_invalid_local_configurations_are_refused},
            {"local_mode_refuses_issuer_or_audience_alone", t_local_mode_refuses_issuer_or_audience_alone},
            {"local_token_shorter_than_32_bytes_is_refused", t_local_token_shorter_than_32_bytes_is_refused},
            {"local_token_of_32_bytes_is_accepted", t_local_token_of_32_bytes_is_accepted},
            {"opted_in_app_with_issuer_enforce_ignores_local_mode",
             t_opted_in_app_with_issuer_enforce_ignores_local_mode},
            {"opted_in_app_with_issuer_log_behaves_like_not_opted_in",
             t_opted_in_app_with_issuer_log_behaves_like_not_opted_in})
