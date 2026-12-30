#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_house.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/front/system/front_table.h"
#include "systems/house/cases/cases_audit/cases_audit.h"
#include "systems/house/cases/cases_file/cases_file.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/cases/catalog/cases_catalog.h"

enum {
    CLUB_SRF_TEXT_BYTES = 2048,
    CLUB_SRF_ARGS_BYTES = 512,
    CLUB_SRF_NUMBER_BYTES = 12,
    CLUB_SRF_REPLY_BYTES = 8192,
    CLUB_SRF_SERVICES = 3,
    CLUB_SRF_MARKERS = 9,
    CLUB_SRF_FORMATS = 19
};

typedef enum {
    CLUB_SRF_FMT_NONE = 0,
    CLUB_SRF_FMT_CASE,
    CLUB_SRF_FMT_CASE_OTHER,
    CLUB_SRF_FMT_PROFILE,
    CLUB_SRF_FMT_CASE_PROFILE,
    CLUB_SRF_FMT_ERASE
} club_srf_fmt_kind;

typedef struct club_srf_arg_row {
    const char *tool;
    const char *pattern;
    club_srf_fmt_kind kind;
} club_srf_arg_row;

typedef struct club_srf_service {
    const char *token;
    uint8_t caller;
} club_srf_service;

typedef struct club_srf_observation {
    uint64_t allowed_before;
    uint64_t allowed_after;
    uint64_t refused_before;
    uint64_t refused_after;
    uint8_t row_outcome;
    uint8_t row_caller;
    uint8_t expected_caller;
    bool error_flag;
    bool has_outsider_text;
    bool has_marker;
    bool state_unchanged;
} club_srf_observation;

typedef struct club_srf_target {
    const char *family;
    const char *action;
    bool standalone;
} club_srf_target;

static const char club_srf_owner[] = "caller01@example.org";
static const char club_srf_desk_client_id[] = "5d2a8f1c7e3b94a60d1c2e8f7a3b5946.access";
static const char club_srf_inbox_client_id[] =
    "ssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssss"
    "ssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssss";
static const char club_srf_outsider[] =
    "Refused: case files are for owners and the people they grant, signed in as a person; nothing was shown or changed.";

static const club_srf_service club_srf_services[CLUB_SRF_SERVICES] = {
    {"service_reader", CALL_CALLER_READER},
    {"service_other", CALL_CALLER_DESK},
    {"service_name_128", CALL_CALLER_INBOX},
};

static const char *const club_srf_markers[CLUB_SRF_MARKERS] = {
    "Refusal check alpha", "Refusal check beta", "Secret case alpha", "Secret case beta", "guest-ref",
    "Secret coat",         "ref@example.invalid", "Secret entry line", "Secret follow up",
};

static const club_srf_arg_row club_srf_formats[CLUB_SRF_FORMATS] = {
    {"open_case", "\"action\":\"open\",\"title\":\"Attempt\",\"place\":\"inside\"", CLUB_SRF_FMT_NONE},
    {"get_case", "\"action\":\"get\",\"case\":%u", CLUB_SRF_FMT_CASE},
    {"list_cases", "\"action\":\"list\"", CLUB_SRF_FMT_NONE},
    {"grant_case_access", "\"action\":\"grant\",\"case\":%u,\"person\":2,\"level\":\"view\"", CLUB_SRF_FMT_CASE},
    {"revoke_case_access", "\"action\":\"revoke\",\"case\":%u,\"person\":2", CLUB_SRF_FMT_CASE},
    {"get_cases_status", "\"action\":\"status\"", CLUB_SRF_FMT_NONE},
    {"set_case_person", "\"action\":\"set_person\",\"alias\":\"guest-z\"", CLUB_SRF_FMT_NONE},
    {"get_case_person", "\"action\":\"person\",\"profile\":%u", CLUB_SRF_FMT_PROFILE},
    {"list_case_people", "\"action\":\"people\"", CLUB_SRF_FMT_NONE},
    {"set_case_role", "\"action\":\"role\",\"case\":%u,\"profile\":%u,\"role\":\"witness\"", CLUB_SRF_FMT_CASE_PROFILE},
    {"relate_cases", "\"action\":\"relate\",\"case\":%u,\"other\":%u", CLUB_SRF_FMT_CASE_OTHER},
    {"add_case_entry", "\"action\":\"entry\",\"case\":%u,\"text\":\"Intrusion\"", CLUB_SRF_FMT_CASE},
    {"list_case_entries", "\"action\":\"entries\",\"case\":%u", CLUB_SRF_FMT_CASE},
    {"set_case_action", "\"action\":\"action\",\"case\":%u,\"what\":\"Call\"", CLUB_SRF_FMT_CASE},
    {"complete_case_action", "\"action\":\"done\",\"case\":%u,\"number\":1,\"result\":\"Done\"", CLUB_SRF_FMT_CASE},
    {"set_case_outcome", "\"action\":\"outcome\",\"case\":%u,\"profile\":%u,\"outcome\":\"warned\"", CLUB_SRF_FMT_CASE_PROFILE},
    {"list_case_bans", "\"action\":\"bans\"", CLUB_SRF_FMT_NONE},
    {"get_case_audit", "\"action\":\"audit\"", CLUB_SRF_FMT_NONE},
    {"erase_case_data", "\"action\":\"erase\",\"profile\":%u,\"reason\":\"test\",\"confirm\":\"erase profile %u\"",
     CLUB_SRF_FMT_ERASE},
};

static char club_srf_text[CLUB_SRF_TEXT_BYTES];
static char club_srf_args[CLUB_SRF_ARGS_BYTES];
static char club_srf_reply[CLUB_SRF_REPLY_BYTES];
static cases_book club_srf_book_snap;
static cases_text club_srf_text_snap;
static cases_people club_srf_people_snap;
static cases_entries club_srf_entries_snap;
static cases_actions club_srf_actions_snap;
static uint32_t club_srf_case_alpha;
static uint32_t club_srf_case_beta;
static uint32_t club_srf_profile;

static bool club_srf_settings(void) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(club_srf_text, sizeof club_srf_text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                           "ACCESS_DESK_CLIENT_ID=%s\nACCESS_INBOX_CLIENT_ID=%s\n"
                           "ACCESS_MODE=enforce\nCLUB_OWNERS=%s\n",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr,
                           (int)reader.len, reader.ptr, club_srf_desk_client_id, club_srf_inbox_client_id,
                           club_srf_owner);
    if (written <= 0 || (size_t)written >= sizeof club_srf_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"),
                              club_srf_text, (size_t)written, 0600) == PORTS_KFS_OK;
}

static bool club_srf_start(void) {
    const root_config *root = club_sim_root(0);
    hostsim_config given = {.root = root};
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given)) return false;
    return club_srf_settings() && hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

static bool club_srf_call(const char *token, const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token(token)};
    core_str_t body;
    uint32_t client;
    size_t copy;
    int written = snprintf(club_srf_text, sizeof club_srf_text,
                           "{\"jsonrpc\":\"2.0\",\"id\":12,\"method\":\"tools/call\","
                           "\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}",
                           tool, arguments);
    club_srf_reply[0] = '\0';
    if (written <= 0 || (size_t)written >= sizeof club_srf_text) return false;
    request.body = (core_str_t){club_srf_text, (size_t)written};
    club_sim_host.client_count = 0;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return false;
    body = hostsim_body_of(&club_sim_host, client);
    copy = body.len < sizeof club_srf_reply - 1u ? body.len : sizeof club_srf_reply - 1u;
    if (copy > 0u) memcpy(club_srf_reply, body.ptr, copy);
    club_srf_reply[copy] = '\0';
    return true;
}

static const void *club_srf_state(const char *selector, uint32_t bytes) {
    uint32_t found = 0;
    const void *state = hostsim_state(&club_sim_host, CLUB_HOUSE, selector, &found);
    return found == bytes ? state : NULL;
}

static bool club_srf_owner_ok(const char *tool, const char *arguments) {
    return club_srf_call("caller01", tool, arguments) && club_sim_served(core_str_from_cstr(club_srf_reply));
}

static bool club_srf_seed_profile(void) {
    const cases_people *people;
    if (!club_srf_owner_ok("cases", "\"action\":\"set_person\",\"alias\":\"guest-ref\","
                                    "\"description\":\"Secret coat\",\"contacts\":\"ref@example.invalid\"")) return false;
    people = club_srf_state("cases.people", sizeof *people);
    if (people == NULL || people->count < 1u) return false;
    club_srf_profile = people->profiles[people->count - 1u].profile;
    return true;
}

static bool club_srf_seed_cases(void) {
    const cases_book *book;
    if (!club_srf_owner_ok("people", "\"action\":\"add\",\"name\":\"service\",\"email\":\"invoice-reader@service.invalid\"")) {
        return false;
    }
    if (!club_srf_owner_ok("cases", "\"action\":\"open\",\"title\":\"Refusal check alpha\",\"place\":\"inside\","
                                    "\"description\":\"Secret case alpha\"")) return false;
    book = club_srf_state("cases.book", sizeof *book);
    if (book == NULL || book->count < 1u) return false;
    club_srf_case_alpha = book->cases[book->count - 1u].case_id;
    if (!club_srf_owner_ok("cases", "\"action\":\"open\",\"title\":\"Refusal check beta\",\"place\":\"outside\","
                                    "\"description\":\"Secret case beta\"")) return false;
    book = club_srf_state("cases.book", sizeof *book);
    if (book == NULL || book->count < 2u) return false;
    club_srf_case_beta = book->cases[book->count - 1u].case_id;
    return club_srf_seed_profile();
}

static bool club_srf_seed_details(void) {
    int written = snprintf(club_srf_args, sizeof club_srf_args,
                           "\"action\":\"grant\",\"case\":%u,\"person\":2,\"level\":\"view\"",
                           (unsigned)club_srf_case_alpha);
    if (written <= 0 || !club_srf_owner_ok("cases", club_srf_args)) return false;
    written = snprintf(club_srf_args, sizeof club_srf_args,
                       "\"action\":\"role\",\"case\":%u,\"profile\":%u,\"role\":\"subject\"",
                       (unsigned)club_srf_case_alpha, (unsigned)club_srf_profile);
    if (written <= 0 || !club_srf_owner_ok("cases", club_srf_args)) return false;
    written = snprintf(club_srf_args, sizeof club_srf_args,
                       "\"action\":\"entry\",\"case\":%u,\"text\":\"Secret entry line\"",
                       (unsigned)club_srf_case_alpha);
    if (written <= 0 || !club_srf_owner_ok("cases", club_srf_args)) return false;
    written = snprintf(club_srf_args, sizeof club_srf_args,
                       "\"action\":\"action\",\"case\":%u,\"what\":\"Secret follow up\"",
                       (unsigned)club_srf_case_alpha);
    if (written <= 0 || !club_srf_owner_ok("cases", club_srf_args)) return false;
    written = snprintf(club_srf_args, sizeof club_srf_args,
                       "\"action\":\"outcome\",\"case\":%u,\"profile\":%u,\"outcome\":\"banned\","
                       "\"from\":\"2025-01-01\",\"until\":\"2099-12-31\"",
                       (unsigned)club_srf_case_alpha, (unsigned)club_srf_profile);
    return written > 0 && club_srf_owner_ok("cases", club_srf_args);
}

static bool club_srf_snapshot(void) {
    const cases_book *book = club_srf_state("cases.book", sizeof *book);
    const cases_text *text = club_srf_state("cases.text", sizeof *text);
    const cases_people *people = club_srf_state("cases.people", sizeof *people);
    const cases_entries *entries = club_srf_state("cases.entries", sizeof *entries);
    const cases_actions *actions = club_srf_state("cases.actions", sizeof *actions);
    if (book == NULL || text == NULL || people == NULL || entries == NULL || actions == NULL) return false;
    memcpy(&club_srf_book_snap, book, sizeof club_srf_book_snap);
    memcpy(&club_srf_text_snap, text, sizeof club_srf_text_snap);
    memcpy(&club_srf_people_snap, people, sizeof club_srf_people_snap);
    memcpy(&club_srf_entries_snap, entries, sizeof club_srf_entries_snap);
    memcpy(&club_srf_actions_snap, actions, sizeof club_srf_actions_snap);
    return true;
}

static bool club_srf_unchanged(void) {
    const cases_book *book = club_srf_state("cases.book", sizeof *book);
    const cases_text *text = club_srf_state("cases.text", sizeof *text);
    const cases_people *people = club_srf_state("cases.people", sizeof *people);
    const cases_entries *entries = club_srf_state("cases.entries", sizeof *entries);
    const cases_actions *actions = club_srf_state("cases.actions", sizeof *actions);
    if (book == NULL || text == NULL || people == NULL || entries == NULL || actions == NULL) return false;
    if (memcmp(&club_srf_book_snap, book, sizeof club_srf_book_snap) != 0) return false;
    if (memcmp(&club_srf_text_snap, text, sizeof club_srf_text_snap) != 0) return false;
    if (memcmp(&club_srf_people_snap, people, sizeof club_srf_people_snap) != 0) return false;
    if (memcmp(&club_srf_entries_snap, entries, sizeof club_srf_entries_snap) != 0) return false;
    return memcmp(&club_srf_actions_snap, actions, sizeof club_srf_actions_snap) == 0;
}

static bool club_srf_target_of(const char *tool, club_srf_target *target) {
    for (uint16_t index = 0; index < front_table.action_count; index++) {
        if (strcmp(front_actions[index].tool, tool) != 0) continue;
        *target = (club_srf_target){front_actions[index].family, front_actions[index].name, false};
        return true;
    }
    for (uint16_t index = 0; index < front_table.tool_count; index++) {
        if (strcmp(front_tools[index].name, tool) != 0) continue;
        *target = (club_srf_target){front_tools[index].name, "", true};
        return true;
    }
    return false;
}

static uint32_t club_srf_number(club_srf_fmt_kind kind, uint32_t place) {
    if (kind == CLUB_SRF_FMT_PROFILE || kind == CLUB_SRF_FMT_ERASE) return club_srf_profile;
    if (place == 0u) return club_srf_case_alpha;
    return kind == CLUB_SRF_FMT_CASE_OTHER ? club_srf_case_beta : club_srf_profile;
}

static bool club_srf_put(size_t *used, const char *text, size_t len) {
    if (len >= sizeof club_srf_args - *used) return false;
    memcpy(club_srf_args + *used, text, len);
    *used += len;
    club_srf_args[*used] = '\0';
    return true;
}

static bool club_srf_format_row(const club_srf_arg_row *row) {
    const char *rest = row->pattern;
    size_t used = 0;
    for (uint32_t place = 0;; place++) {
        const char *mark = strstr(rest, "%u");
        char number[CLUB_SRF_NUMBER_BYTES];
        if (mark == NULL) return club_srf_put(&used, rest, strlen(rest)) && used > 0u;
        snprintf(number, sizeof number, "%u", (unsigned)club_srf_number(row->kind, place));
        if (!club_srf_put(&used, rest, (size_t)(mark - rest)) || !club_srf_put(&used, number, strlen(number))) return false;
        rest = mark + 2;
    }
}

static bool club_srf_build_args(const char *tool, const club_srf_target *target) {
    int written = -1;
    for (size_t index = 0; index < CLUB_SRF_FORMATS; index++) {
        if (strcmp(club_srf_formats[index].tool, tool) == 0) {
            return club_srf_format_row(&club_srf_formats[index]);
        }
    }
    written = target->standalone ? snprintf(club_srf_args, sizeof club_srf_args, "%s", "")
                                 : snprintf(club_srf_args, sizeof club_srf_args, "\"action\":\"%s\"", target->action);
    return written >= 0 && (size_t)written < sizeof club_srf_args;
}

static bool club_srf_reply_has_marker(const char *reply) {
    for (size_t index = 0; index < CLUB_SRF_MARKERS; index++) {
        if (strstr(reply, club_srf_markers[index]) != NULL) return true;
    }
    return false;
}

static bool club_srf_refusal_ok(const club_srf_observation *seen) {
    if (!seen->error_flag || !seen->has_outsider_text || seen->has_marker) return false;
    if (seen->allowed_after != seen->allowed_before || seen->refused_after != seen->refused_before + 1u) return false;
    if (!seen->state_unchanged) return false;
    return seen->row_outcome == CASES_SEEN_REFUSED && seen->row_caller == seen->expected_caller;
}

static bool club_srf_observe(const club_srf_service *service, const club_srf_target *target,
                             club_srf_observation *seen) {
    const cases_audit_state *audit = club_srf_state("cases.audit", sizeof *audit);
    const cases_audit_row *row;
    if (audit == NULL) return false;
    memset(seen, 0, sizeof *seen);
    seen->allowed_before = audit->book.allowed;
    seen->refused_before = audit->book.refused;
    seen->expected_caller = service->caller;
    if (!club_srf_call(service->token, target->family, club_srf_args)) return false;
    audit = club_srf_state("cases.audit", sizeof *audit);
    if (audit == NULL) return false;
    seen->allowed_after = audit->book.allowed;
    seen->refused_after = audit->book.refused;
    row = cases_audit_newest(&audit->book, true, 0);
    if (row != NULL) {
        seen->row_outcome = row->outcome;
        seen->row_caller = row->caller;
    }
    seen->error_flag = strstr(club_srf_reply, "\"isError\":true") != NULL ||
                       strstr(club_srf_reply, "\"isError\": true") != NULL;
    seen->has_outsider_text = strstr(club_srf_reply, club_srf_outsider) != NULL;
    seen->has_marker = club_srf_reply_has_marker(club_srf_reply);
    seen->state_unchanged = club_srf_unchanged();
    return true;
}

static void club_srf_check_tool(ctest_t *test, const char *tool) {
    club_srf_target target;
    CHECK(test, club_srf_target_of(tool, &target));
    CHECK(test, club_srf_build_args(tool, &target));
    for (size_t service = 0; service < CLUB_SRF_SERVICES; service++) {
        club_srf_observation seen;
        CHECK(test, club_srf_observe(&club_srf_services[service], &target, &seen));
        CHECK(test, club_srf_refusal_ok(&seen));
    }
}

static void t_every_listed_tool_refuses_and_audits_each_service(ctest_t *test) {
    CHECK(test, club_srf_start());
    CHECK(test, club_srf_seed_cases());
    CHECK(test, club_srf_seed_details());
    CHECK(test, club_srf_snapshot());
    CHECK(test, front_server.audited_refusal_tool_count > 0u);
    for (uint8_t index = 0; index < front_server.audited_refusal_tool_count; index++) {
        club_srf_check_tool(test, front_server.audited_refusal_tools[index]);
    }
}

static void t_every_cases_action_is_in_the_audited_refusal_list(ctest_t *test) {
    uint32_t seen = 0;
    for (uint16_t index = 0; index < front_table.action_count; index++) {
        bool found = false;
        if (strcmp(front_actions[index].family, "cases") != 0) continue;
        seen++;
        for (uint8_t row = 0; row < front_server.audited_refusal_tool_count; row++) {
            if (strcmp(front_server.audited_refusal_tools[row], front_actions[index].tool) == 0) found = true;
        }
        CHECK(test, found);
    }
    CHECK_EQ_U64(test, seen, CASES_TOOLS);
    CHECK_EQ_U64(test, front_server.audited_refusal_tool_count, seen);
}

static void t_a_non_refusing_tool_is_caught_by_the_check(ctest_t *test) {
    club_srf_observation good = {.allowed_before = 8, .allowed_after = 8, .refused_before = 1, .refused_after = 2,
                                 .row_outcome = CASES_SEEN_REFUSED, .row_caller = CALL_CALLER_DESK,
                                 .expected_caller = CALL_CALLER_DESK, .error_flag = true,
                                 .has_outsider_text = true, .has_marker = false, .state_unchanged = true};
    club_srf_observation bad;
    CHECK(test, club_srf_refusal_ok(&good));
    bad = good; bad.error_flag = false;
    CHECK(test, !club_srf_refusal_ok(&bad));
    bad = good; bad.has_outsider_text = false;
    CHECK(test, !club_srf_refusal_ok(&bad));
    bad = good; bad.has_marker = true;
    CHECK(test, !club_srf_refusal_ok(&bad));
    bad = good; bad.allowed_after = 9;
    CHECK(test, !club_srf_refusal_ok(&bad));
    bad = good; bad.refused_after = 1;
    CHECK(test, !club_srf_refusal_ok(&bad));
    bad = good; bad.state_unchanged = false;
    CHECK(test, !club_srf_refusal_ok(&bad));
    bad = good; bad.row_outcome = CASES_SEEN_ALLOWED;
    CHECK(test, !club_srf_refusal_ok(&bad));
    bad = good; bad.row_caller = CALL_CALLER_READER;
    CHECK(test, !club_srf_refusal_ok(&bad));
}

CTEST_SUITE("club_service_refusal",
            {"every_listed_tool_refuses_and_audits_each_service",
             t_every_listed_tool_refuses_and_audits_each_service},
            {"every_cases_action_is_in_the_audited_refusal_list",
             t_every_cases_action_is_in_the_audited_refusal_list},
            {"a_non_refusing_tool_is_caught_by_the_check", t_a_non_refusing_tool_is_caught_by_the_check})
