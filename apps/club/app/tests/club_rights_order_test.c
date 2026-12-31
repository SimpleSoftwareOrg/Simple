#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "lib/base/core/str.h"

enum {
    CLUB_RIGHTS_TEXT_BYTES = 4096,
    CLUB_RIGHTS_REPLY_BYTES = 8192,
    CLUB_RIGHTS_NOW_UTC = 1800000000,
    CLUB_RIGHTS_AHEAD_UTC = 1990000000,
    CLUB_RIGHTS_LATER_S = 100
};

static const char club_rights_one_owner[] = "caller01@example.org";
static const char club_rights_two_owners[] = "caller01@example.org,caller04@example.org";

static char club_rights_text[CLUB_RIGHTS_TEXT_BYTES];
static char club_rights_reply[CLUB_RIGHTS_REPLY_BYTES];

static void club_rights_written_at(int64_t utc_seconds) {
    hostsim_wall_set(&club_sim_host, utc_seconds);
}

static bool club_rights_write_creds(const char *owners) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(club_rights_text, sizeof club_rights_text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                           "ACCESS_MODE=enforce\nCLUB_OWNERS=%s\n",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr, (int)reader.len, reader.ptr, owners);
    if (written <= 0 || (size_t)written >= sizeof club_rights_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){club_rights_text, (size_t)written}, 0600) ==
           PORTS_KFS_OK;
}

static bool club_rights_start(const char *owners) {
    hostsim_config given = {.root = club_sim_root(0)};
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given)) return false;
    if (!club_rights_write_creds(owners)) return false;
    return hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

static void club_rights_call(const char *token_name, const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token(token_name)};
    int written = snprintf(club_rights_text, sizeof club_rights_text,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\","
                           "\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}", tool, arguments);
    club_rights_reply[0] = '\0';
    if (written <= 0 || (size_t)written >= sizeof club_rights_text) return;
    request.body = (core_str_t){club_rights_text, (size_t)written};
    club_sim_host.client_count = 0;
    uint32_t client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return;
    core_str_t answer = hostsim_answer_of(&club_sim_host, client);
    size_t copy = answer.len < sizeof club_rights_reply - 1u ? answer.len : sizeof club_rights_reply - 1u;
    if (copy > 0u) memcpy(club_rights_reply, answer.ptr + answer.len - copy, copy);
    club_rights_reply[copy] = '\0';
}

static bool club_rights_answered(const char *token_name, const char *tool, const char *arguments) {
    club_rights_call(token_name, tool, arguments);
    return club_rights_reply[0] != '\0' && strstr(club_rights_reply, "\"isError\":true") == NULL;
}

static bool club_rights_refused(const char *token_name, const char *tool, const char *arguments) {
    club_rights_call(token_name, tool, arguments);
    return strstr(club_rights_reply, "\"isError\":true") != NULL;
}

static void club_rights_t_far_future_add_then_removal_is_refused(ctest_t *test) {
    CHECK(test, club_rights_start(club_rights_one_owner));
    club_rights_written_at(CLUB_RIGHTS_AHEAD_UTC);
    CHECK(test, club_rights_answered("caller01", "people",
                                     "\"action\":\"add\",\"name\":\"gone\",\"email\":\"caller02@example.org\""));
    club_rights_written_at(CLUB_RIGHTS_NOW_UTC + CLUB_RIGHTS_LATER_S);
    CHECK(test, club_rights_answered("caller01", "people",
                                     "\"action\":\"add\",\"name\":\"stays\",\"email\":\"caller03@example.org\""));
    CHECK(test, club_rights_answered("caller02", "cases", "\"action\":\"list\""));
    CHECK(test, club_rights_answered("caller01", "people", "\"action\":\"remove\",\"person\":2"));
    CHECK(test, club_rights_refused("caller02", "cases", "\"action\":\"list\""));
    CHECK(test, strstr(club_rights_reply, "you are not on the people list") != NULL);
    CHECK(test, club_rights_answered("caller03", "cases", "\"action\":\"list\""));
    CHECK(test, club_sim_stopped());
}

static void club_rights_t_moved_email_leaves_the_owner_role_behind(ctest_t *test) {
    CHECK(test, club_rights_start(club_rights_two_owners));
    CHECK(test, club_rights_answered("caller01", "people",
                                     "\"action\":\"add\",\"name\":\"staff\",\"email\":\"caller02@example.org\""));
    club_rights_written_at(CLUB_RIGHTS_AHEAD_UTC);
    CHECK(test, club_rights_answered("caller01", "people",
                                     "\"action\":\"update\",\"person\":2,\"email\":\"caller04@example.org\""));
    club_rights_written_at(CLUB_RIGHTS_NOW_UTC + CLUB_RIGHTS_LATER_S);
    CHECK(test, club_rights_answered("caller01", "people",
                                     "\"action\":\"update\",\"person\":2,\"email\":\"caller02@example.org\""));
    CHECK(test, club_rights_answered("caller02", "cases", "\"action\":\"list\""));
    CHECK(test, club_rights_refused("caller02", "cases", "\"action\":\"open\",\"title\":\"Test\",\"place\":\"outside\""));
    CHECK(test, strstr(club_rights_reply, "only owners can open a case") != NULL);
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_rights_order",
            {"far_future_add_then_removal_is_refused", club_rights_t_far_future_add_then_removal_is_refused},
            {"moved_email_leaves_the_owner_role_behind", club_rights_t_moved_email_leaves_the_owner_role_behind})
