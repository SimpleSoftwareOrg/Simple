#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_kit.h"
#include "ctest/ctest.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"

enum { CLUB_TBOT_FILE = 4096, CLUB_TBOT_ARGS = 256, CLUB_TBOT_WAIT_S = 1200, CLUB_TBOT_OTHER = 11, CLUB_TBOT_SETTINGS = 6 };

typedef struct club_tbot_far {
    const hostsim_serve_ops *channel;
    void *channel_context;
    uint32_t of_live;
    uint32_t of_test;
    uint32_t of_others;
} club_tbot_far;

static const char club_tbot_key[] = "TELEGRAM_BOT_TOKEN_TEST=2000002:fake-second-token\nTELEGRAM_BOT_TOKEN_TEST_HOSTS=api.telegram.org\n";
static const char club_tbot_twin[] = "TELEGRAM_BOT_TOKEN_TEST=1000001:fake-second-token\nTELEGRAM_BOT_TOKEN_TEST_HOSTS=api.telegram.org\n";
static const char club_tbot_missing[] = "do=put the key in place, then switch the channel on again"
                                        " (this channel posts with the test bot, key TELEGRAM_BOT_TOKEN_TEST)";
static const char club_tbot_on[] = "\"action\":\"rule_set\",\"kind\":\"test_account\",\"channel\":10,\"enabled\":true";
static const char *const club_tbot_settings[CLUB_TBOT_SETTINGS] = {
    "\"action\":\"channel_set\",\"channel\":11,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"telegram_real\"",
    "\"action\":\"channel_desc_set\",\"channel\":11,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
    "\"langs\":[\"en\"],\"name\":\"telegram_real\",\"flags\":3,\"text_max_chars\":4096,\"caption_max_chars\":1024,"
    "\"image_rule\":1,\"image_max\":1",
    "\"action\":\"route_set\",\"route_id\":11,\"channel\":11,\"brand\":0,\"kind_mask\":0,\"enabled\":true,\"lang\":\"en\"",
    "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":11,\"destinations\":[{\"kind\":1,\"value\":\"-1009998887776\"}]",
    "\"action\":\"switch_set\",\"channel\":11,\"enabled\":true,\"old_publisher_stopped\":true",
    club_tbot_on,
};

static club_tbot_far club_tbot_side;

static bool club_tbot_path_has(const https_exchange *call, const char *part) {
    return core_str_find(call->wire->path, core_str_from_cstr(part)) != CORE_NPOS;
}

static https_outcome club_tbot_serve(void *context, const https_exchange *call, https_reply *reply) {
    club_tbot_far *far = context;
    if (call != NULL && call->wire != NULL && club_tbot_path_has(call, "/sendMessage")) {
        if (club_tbot_path_has(call, "/bot1000001:fake-test-token/")) far->of_live += 1u;
        else if (club_tbot_path_has(call, "/bot2000002:fake-second-token/")) far->of_test += 1u;
        else far->of_others += 1u;
    }
    return far->channel->serve(far->channel_context, call, reply);
}

static const keybook_rule *club_tbot_rules(size_t *count) {
    *count = POSTING_KEYS_ROWS;
    return posting_keys_rules;
}

static const root_key_page club_tbot_page = {.rules = club_tbot_rules};

static const hostsim_serve_ops club_tbot_serve_ops = {.serve = club_tbot_serve};

static void club_tbot_listen(void) {
    static root_config root;
    memset(&club_tbot_side, 0, sizeof club_tbot_side);
    club_tbot_side.channel = club_sim_host.config.serve;
    club_tbot_side.channel_context = club_sim_host.config.serve_context;
    club_sim_host.config.serve = &club_tbot_serve_ops;
    club_sim_host.config.serve_context = &club_tbot_side;
    root = *club_sim_host.config.root;
    root.key_page = &club_tbot_page;
    club_sim_host.config.root = &root;
    club_sim_host.job.config = &root;
}

static bool club_tbot_credentials(const char *key) {
    static char text[CLUB_TBOT_FILE];
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t name = core_str_from_cstr("credentials");
    size_t used = 0;
    size_t more = strlen(key);
    if (files.ops->read_all(files.ctx, name, (ports_room_t){text, sizeof text}, &used) != PORTS_KFS_OK) return false;
    if (used + more >= sizeof text) return false;
    memcpy(text + used, key, more);
    return files.ops->replace(files.ctx, name, (ports_bytes_t){text, used + more}, 0600) == PORTS_KFS_OK;
}

static void club_tbot_start(ctest_t *test) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_KEY));
    for (uint32_t number = 0; number < CLUB_LIFE_SETUP_CALLS; number++) CHECK(test, club_life_setup(number));
}

static void club_tbot_open(ctest_t *test, const char *key) {
    club_tbot_start(test);
    club_tbot_listen();
    CHECK(test, club_tbot_credentials(key) && club_sim_stopped() && club_sim_again());
    CHECK(test, club_life_switch(true));
    for (uint32_t number = 0; number < CLUB_TBOT_SETTINGS; number++) CHECK(test, club_life_call("posting", club_tbot_settings[number]));
    CHECK(test, strstr(club_life_reply(), "Channel 10 posts with the TEST bot (key TELEGRAM_BOT_TOKEN_TEST).") != NULL);
}

static bool club_tbot_compose_other(char post[CLUB_LIFE_POST_CHARS]) {
    char args[CLUB_TBOT_ARGS];
    const char *found;
    (void)snprintf(args, sizeof args, "\"action\":\"compose\",\"key\":\"real\",\"channel\":%u,\"lang\":\"en\",\"brand\":1,"
                   "\"start_utc\":%lld,\"text\":\"Words for the other bot\"", (unsigned)CLUB_TBOT_OTHER,
                   (long long)(club_life_wall() + CLUB_LIFE_DAY_S));
    if (!club_life_call("posting", args)) return false;
    found = strstr(club_life_reply(), "post: ");
    if (found == NULL || strlen(found) < strlen("post: ") + CLUB_LIFE_POST_CHARS - 1u) return false;
    memcpy(post, found + strlen("post: "), CLUB_LIFE_POST_CHARS - 1u);
    post[CLUB_LIFE_POST_CHARS - 1] = '\0';
    return true;
}

static void club_tbot_post_on_both(ctest_t *test) {
    char first[CLUB_LIFE_POST_CHARS];
    char other[CLUB_LIFE_POST_CHARS];
    CHECK(test, club_life_compose("trial", CLUB_LIFE_DAY_S, first) && club_tbot_compose_other(other));
    CHECK(test, club_life_approve(first) && strstr(club_life_reply(), ", with the TEST bot") != NULL);
    CHECK(test, club_life_approve(other) && strstr(club_life_reply(), "TEST") == NULL);
    CHECK(test, club_life_schedule(first, 60) && club_life_schedule(other, 60));
    CHECK(test, club_life_pass(CLUB_TBOT_WAIT_S));
}

static void club_tbot_t_two_channels_of_one_chat_each_use_their_own_bot(ctest_t *test) {
    club_tbot_open(test, club_tbot_key);
    club_tbot_post_on_both(test);
    CHECK_EQ_U64(test, club_tbot_side.of_test, 1u);
    CHECK_EQ_U64(test, club_tbot_side.of_live, 1u);
    CHECK_EQ_U64(test, club_tbot_side.of_others, 0u);
    CHECK(test, club_life_told("\"action\":\"setup_show\",\"section\":\"channels\"", " account=TEST"));
    CHECK(test, club_sim_stopped());
}

static void club_tbot_only_the_live_one_leaves(ctest_t *test, const char *key) {
    club_tbot_open(test, key);
    club_tbot_post_on_both(test);
    CHECK_EQ_U64(test, club_tbot_side.of_test + club_tbot_side.of_others, 0u);
    CHECK_EQ_U64(test, club_tbot_side.of_live, 1u);
    CHECK_EQ_U64(test, club_life_telegram_online("Test message trial"), 0u);
    CHECK(test, club_life_told("\"action\":\"alerts\"", club_tbot_missing) && strstr(club_life_reply(), "reason=not configured") != NULL);
    CHECK(test, club_life_told("\"action\":\"status\"", club_tbot_missing));
    CHECK(test, club_sim_stopped());
}

static void club_tbot_t_without_its_key_the_test_channel_sends_nothing(ctest_t *test) {
    club_tbot_only_the_live_one_leaves(test, "");
}

static void club_tbot_t_the_key_of_the_live_bot_is_none_for_the_test_channel(ctest_t *test) {
    club_tbot_only_the_live_one_leaves(test, club_tbot_twin);
}

CTEST_SUITE("club_test_bot",
            {"two_channels_of_one_chat_each_use_their_own_bot", club_tbot_t_two_channels_of_one_chat_each_use_their_own_bot},
            {"without_its_key_the_test_channel_sends_nothing", club_tbot_t_without_its_key_the_test_channel_sends_nothing},
            {"the_key_of_the_live_bot_is_none_for_the_test_channel", club_tbot_t_the_key_of_the_live_bot_is_none_for_the_test_channel})
