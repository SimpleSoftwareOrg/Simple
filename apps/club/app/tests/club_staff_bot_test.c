#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/tests/club_life_kit.h"
#include "ctest/ctest.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"

enum { CLUB_STAFF_KEPT = 4, CLUB_STAFF_BODY = 1536, CLUB_STAFF_FILE = 4096, CLUB_STAFF_WAIT_S = 600, CLUB_STAFF_LONG_S = 7200 };

typedef struct club_staff_far {
    const hostsim_serve_ops *channel;
    void *channel_context;
    const char *answer;
    uint32_t sends;
    char bodies[CLUB_STAFF_KEPT][CLUB_STAFF_BODY];
} club_staff_far;

static const char club_staff_twin[] = "TELEGRAM_STAFF_BOT_TOKEN=1000001:fake-test-token\n";
static const char club_staff_key[] = "TELEGRAM_STAFF_BOT_TOKEN=2000002:fake-staff-token\n";
static const char club_staff_hosts[] = "TELEGRAM_STAFF_BOT_TOKEN_HOSTS=api.telegram.org\n";
static const char club_staff_path[] = "/bot2000002:fake-staff-token/sendMessage";
static const char club_staff_on[] = "\"action\":\"rule_set\",\"kind\":\"notices\",\"chat\":\"-1001234567890\",\"enabled\":true";
static const char club_staff_look[] = "\"action\":\"rule_set\",\"kind\":\"notices\"";
static const char club_staff_group[] =
    "{\"ok\":true,\"result\":{\"message_id\":5,\"chat\":{\"id\":-1001234567890,\"type\":\"supergroup\"}}}";
static const char club_staff_channel[] =
    "{\"ok\":true,\"result\":{\"message_id\":5,\"chat\":{\"id\":-1001234567890,\"type\":\"channel\"}}}";

static club_staff_far club_staff_side;

static https_outcome club_staff_serve(void *context, const https_exchange *call, https_reply *reply) {
    club_staff_far *far = context;
    size_t length = strlen(far->answer);
    core_str_t body;
    if (call == NULL || call->wire == NULL || !core_str_eq(call->wire->path, core_str_from_cstr(club_staff_path))) {
        return far->channel->serve(far->channel_context, call, reply);
    }
    body = call->wire->body;
    if (far->sends < CLUB_STAFF_KEPT && body.len < CLUB_STAFF_BODY) memcpy(far->bodies[far->sends], body.ptr, body.len);
    far->sends += 1u;
    if (length > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, far->answer, length);
    reply->exchanged = 1u;
    reply->status = 200u;
    reply->body_len = length;
    return HTTPS_ANSWERED;
}

static const keybook_rule *club_staff_rules(size_t *count) {
    *count = POSTING_KEYS_ROWS;
    return posting_keys_rules;
}

static const root_key_page club_staff_page = {.rules = club_staff_rules};

static void club_staff_know_the_rules(void) {
    static root_config root;
    root = *club_sim_host.config.root;
    root.key_page = &club_staff_page;
    club_sim_host.config.root = &root;
    club_sim_host.job.config = &root;
}

static bool club_staff_credentials(const char *key, const char *hosts) {
    static char text[CLUB_STAFF_FILE];
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t name = core_str_from_cstr("credentials");
    size_t used = 0;
    size_t first = strlen(key);
    size_t more = strlen(hosts);
    if (files.ops->read_all(files.ctx, name, (ports_room_t){text, sizeof text}, &used) != PORTS_KFS_OK) return false;
    if (used + first + more >= sizeof text) return false;
    memcpy(text + used, key, first);
    used += first;
    memcpy(text + used, hosts, more);
    return files.ops->replace(files.ctx, name, (ports_bytes_t){text, used + more}, 0600) == PORTS_KFS_OK;
}

static const hostsim_serve_ops club_staff_serve_ops = {.serve = club_staff_serve};

static void club_staff_open(ctest_t *test, const char *key, const char *hosts, const char *answer) {
    char post[CLUB_LIFE_POST_CHARS];
    CHECK(test, club_life_start(CLUB_LIFE_HAS_KEY));
    for (uint32_t number = 0; number < CLUB_LIFE_SETUP_CALLS; number++) CHECK(test, club_life_setup(number));
    memset(&club_staff_side, 0, sizeof club_staff_side);
    club_staff_side.answer = answer;
    club_staff_side.channel = club_sim_host.config.serve;
    club_staff_side.channel_context = club_sim_host.config.serve_context;
    club_sim_host.config.serve = &club_staff_serve_ops;
    club_sim_host.config.serve_context = &club_staff_side;
    club_staff_know_the_rules();
    CHECK(test, club_staff_credentials(key, hosts) && club_sim_stopped() && club_sim_again());
    CHECK(test, club_life_compose("staff-test", CLUB_LIFE_DAY_S, post));
    CHECK(test, club_life_told(club_staff_on, "Messages about alerts are on."));
}

static void club_staff_t_the_staff_bot_writes_to_the_staff_group_only(ctest_t *test) {
    club_staff_open(test, club_staff_key, club_staff_hosts, club_staff_group);
    CHECK(test, club_life_pass(CLUB_STAFF_WAIT_S));
    CHECK_EQ_U64(test, club_staff_side.sends, 1u);
    CHECK_EQ_STR(test, club_staff_side.bodies[0],
                 "{\"chat_id\":-1001234567890,\"text\":\"Simple will write here from now on. If this is not your staff group, "
                 "switch it off.\",\"link_preview_options\":{\"is_disabled\":true}}");
    CHECK(test, club_life_pass(CLUB_STAFF_LONG_S));
    CHECK_EQ_U64(test, club_staff_side.sends, 2u);
    CHECK(test, strstr(club_staff_side.bodies[1], "waiting for approval") != NULL);
    CHECK(test, strstr(club_staff_side.bodies[1], "Open in all: 1.") != NULL);
    CHECK(test, club_life_told(club_staff_look, "It arrived."));
    CHECK_EQ_U64(test, club_life_telegram.sends, 0u);
    CHECK(test, club_sim_stopped());
}

static void club_staff_t_a_channel_as_staff_group_stops_at_once(ctest_t *test) {
    club_staff_open(test, club_staff_key, club_staff_hosts, club_staff_channel);
    CHECK(test, club_life_pass(CLUB_STAFF_LONG_S));
    CHECK_EQ_U64(test, club_staff_side.sends, 1u);
    CHECK(test, club_life_told("\"action\":\"alerts\"", "the staff bot is switched off"));
    CHECK(test, club_life_told(club_staff_look, "Messages about alerts are off"));
    CHECK_EQ_U64(test, club_life_telegram.sends, 0u);
    CHECK(test, club_sim_stopped());
}

static void club_staff_t_a_key_without_its_host_never_leaves(ctest_t *test) {
    club_staff_open(test, club_staff_key, "", club_staff_group);
    CHECK(test, club_life_pass(CLUB_STAFF_LONG_S));
    CHECK_EQ_U64(test, club_staff_side.sends, 0u);
    CHECK_EQ_U64(test, club_life_telegram.sends + club_life_telegram.others, 0u);
    CHECK(test, club_life_told(club_staff_look, "the key of the bot for the staff chat is missing"));
    CHECK(test, club_sim_stopped());
}

static void club_staff_t_the_key_of_the_posting_bot_is_not_used(ctest_t *test) {
    club_staff_open(test, club_staff_twin, club_staff_hosts, club_staff_group);
    CHECK(test, club_life_pass(CLUB_STAFF_LONG_S));
    CHECK_EQ_U64(test, club_staff_side.sends, 0u);
    CHECK_EQ_U64(test, club_life_telegram.sends + club_life_telegram.others, 0u);
    CHECK(test, club_life_told("\"action\":\"alerts\"", "or it is the key of the bot that posts"));
    CHECK(test, !club_life_told("\"action\":\"alerts\"", "1000001"));
    CHECK(test, club_life_told(club_staff_look, "Messages about alerts are off"));
    CHECK(test, club_life_told(club_staff_look, "or it is the key of the bot that posts. The staff group needs a bot of its own"));
    CHECK(test, !club_life_told(club_staff_look, "1000001"));
    CHECK_EQ_U64(test, hostsim_said(&club_sim_host, "1000001"), 0u);
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_staff_bot",
            {"writes_to_the_staff_group_only", club_staff_t_the_staff_bot_writes_to_the_staff_group_only},
            {"a_channel_as_staff_group_stops_at_once", club_staff_t_a_channel_as_staff_group_stops_at_once},
            {"a_key_without_its_host_never_leaves", club_staff_t_a_key_without_its_host_never_leaves},
            {"the_key_of_the_posting_bot_is_not_used", club_staff_t_the_key_of_the_posting_bot_is_not_used})
