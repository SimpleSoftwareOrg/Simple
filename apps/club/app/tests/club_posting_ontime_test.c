#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/publications/publications.h"

enum {
    CLUB_ONTIME_TEXT_BYTES = 2048,
    CLUB_ONTIME_REPLY_BYTES = 8192,
    CLUB_ONTIME_BLOBS_STORE = 201326592,
    CLUB_ONTIME_SETUP_CALLS = 9,
    CLUB_ONTIME_SENDS_MAX = 8,
    CLUB_ONTIME_LATE_MAX_MS = 5000,
    CLUB_ONTIME_SOON_S = 120,
    CLUB_ONTIME_HOUR_S = 3600,
    CLUB_ONTIME_DAY_S = 86400,
    CLUB_ONTIME_MONTH_S = 2592000,
    CLUB_ONTIME_SYSTEM = CLUB_POSTING + 1
};

typedef struct club_ontime_capture {
    uint32_t sends;
    int64_t sent_ms[CLUB_ONTIME_SENDS_MAX];
} club_ontime_capture;

typedef struct club_ontime_tally {
    uint32_t ticks;
    uint32_t missed;
} club_ontime_tally;

static const char club_ontime_owner[] = "caller01@example.org";
static const char club_ontime_token[] =
    "TELEGRAM_BOT_TOKEN=1000001:fake-test-token\nTELEGRAM_BOT_TOKEN_HOSTS=api.telegram.org\n";
static const char club_ontime_d1_empty[] =
    "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"changes\":0}}],"
    "\"errors\":[],\"messages\":[],\"success\":true}";
static const char club_ontime_sent_ok[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static const char *const club_ontime_setup[CLUB_ONTIME_SETUP_CALLS] = {
    "\"action\":\"limits_set\",\"missed_limit_s\":3600,\"planning_window_days\":42",
    ("\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,\"dst_start_month\":3,"
     "\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1"),
    "\"action\":\"editors_set\",\"person\":1,\"role\":2",
    "\"action\":\"approvers_set\",\"person\":1,\"enabled\":true",
    "\"action\":\"channel_set\",\"channel\":10,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"telegram_test\"",
    ("\"action\":\"channel_desc_set\",\"channel\":10,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
     "\"langs\":[\"en\"],\"name\":\"telegram_test\",\"flags\":3,\"text_max_chars\":4096,\"caption_max_chars\":1024,"
     "\"image_rule\":1,\"image_max\":1"),
    "\"action\":\"route_set\",\"route_id\":10,\"channel\":10,\"brand\":0,\"kind_mask\":0,\"enabled\":true,\"lang\":\"en\"",
    ("\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":10,"
     "\"destinations\":[{\"kind\":1,\"value\":\"-1009998887776\"}]"),
    "\"action\":\"switch_set\",\"channel\":10,\"enabled\":true,\"old_publisher_stopped\":true",
};

static club_ontime_capture club_ontime_net;
static char club_ontime_text[CLUB_ONTIME_TEXT_BYTES];
static char club_ontime_reply[CLUB_ONTIME_REPLY_BYTES];
static _Alignas(16) unsigned char club_ontime_blobs[CLUB_ONTIME_BLOBS_STORE];

static https_outcome club_ontime_give(const https_exchange *call, https_reply *reply, const char *body) {
    size_t length = strlen(body);
    if (length > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, body, length);
    reply->exchanged = 1u;
    reply->status = 200u;
    reply->body_len = length;
    return HTTPS_ANSWERED;
}

static bool club_ontime_path_has(core_str_t path, const char *part) {
    return core_str_find(path, core_str_from_cstr(part)) != CORE_NPOS;
}

static https_outcome club_ontime_telegram(club_ontime_capture *net, const https_exchange *call, https_reply *reply) {
    if (!club_ontime_path_has(call->wire->path, "/sendMessage")) return HTTPS_UNREACHABLE;
    if (net->sends < CLUB_ONTIME_SENDS_MAX) net->sent_ms[net->sends] = hostsim_wall_ms(&club_sim_host);
    net->sends++;
    return club_ontime_give(call, reply, club_ontime_sent_ok);
}

static https_outcome club_ontime_serve(void *context, const https_exchange *call, https_reply *reply) {
    if (call == NULL || call->wire == NULL || reply == NULL) return HTTPS_UNREACHABLE;
    if (core_str_eq(call->wire->host, core_str_from_cstr("api.cloudflare.com"))) {
        return club_ontime_give(call, reply, club_ontime_d1_empty);
    }
    if (core_str_eq(call->wire->host, core_str_from_cstr("api.telegram.org"))) {
        return club_ontime_telegram(context, call, reply);
    }
    return HTTPS_UNREACHABLE;
}

static bool club_ontime_credentials(void) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(club_ontime_text, sizeof club_ontime_text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                           "ACCESS_MODE=enforce\nCLUB_OWNERS=%s\n%s",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr,
                           (int)reader.len, reader.ptr, club_ontime_owner, club_ontime_token);
    if (written <= 0 || (size_t)written >= sizeof club_ontime_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"),
                              club_ontime_text, (size_t)written, 0600) == PORTS_KFS_OK;
}

static bool club_ontime_boot(void) {
    const root_config *root = club_sim_root(0);
    uint32_t blob_bytes = (uint32_t)hostsim_push_mark(root) + 16777216u;
    hostsim_config given = {.root = root, .serve = club_ontime_serve, .serve_context = &club_ontime_net,
                            .blobs = {club_ontime_blobs, sizeof club_ontime_blobs, blob_bytes}};
    memset(&club_ontime_net, 0, sizeof club_ontime_net);
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given)) return false;
    if (!club_ontime_credentials()) return false;
    return hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

static bool club_ontime_restart(void) {
    return club_sim_stopped() && club_sim_again();
}

static bool club_ontime_call(const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token("caller01")};
    uint32_t client;
    int written = snprintf(club_ontime_text, sizeof club_ontime_text,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\","
                           "\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}",
                           tool, arguments);
    club_ontime_reply[0] = '\0';
    if (written <= 0 || (size_t)written >= sizeof club_ontime_text) return false;
    request.body = (core_str_t){club_ontime_text, (size_t)written};
    club_sim_host.client_count = 0;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return false;
    core_str_t answer = hostsim_body_of(&club_sim_host, client);
    size_t copy = answer.len < sizeof club_ontime_reply - 1u ? answer.len : sizeof club_ontime_reply - 1u;
    if (copy > 0u) memcpy(club_ontime_reply, answer.ptr, copy);
    club_ontime_reply[copy] = '\0';
    return copy > 0u && strstr(club_ontime_reply, "\"isError\":true") == NULL;
}

static void club_ontime_open(ctest_t *test) {
    CHECK(test, club_ontime_boot());
    for (uint32_t index = 0; index < CLUB_ONTIME_SETUP_CALLS; index++) {
        CHECK(test, club_ontime_call("posting", club_ontime_setup[index]));
    }
}

static void club_ontime_pass(ctest_t *test, uint32_t seconds) {
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, (uint64_t)seconds * 1000u), HOSTSIM_RUNNING);
}

static void club_ontime_quiet(ctest_t *test, uint32_t seconds) {
    uint32_t run_s = seconds < CLUB_ONTIME_DAY_S ? seconds : CLUB_ONTIME_DAY_S;
    hostsim_advance(&club_sim_host, (uint64_t)(seconds - run_s) * 1000u);
    club_ontime_pass(test, run_s);
}

static bool club_ontime_hex_after(const char *marker, char *dest, uint32_t digits) {
    const char *found = strstr(club_ontime_reply, marker);
    if (found == NULL || strlen(found) < strlen(marker) + digits) return false;
    memcpy(dest, found + strlen(marker), digits);
    dest[digits] = '\0';
    return strspn(dest, "0123456789abcdef") == digits;
}

static void club_ontime_approved(ctest_t *test, const char *key, uint32_t start_s, char post[33]) {
    static char args[256];
    static char hash[65];
    (void)snprintf(args, sizeof args,
                   "\"action\":\"compose\",\"key\":\"%s\",\"channel\":10,\"lang\":\"en\",\"brand\":1,"
                   "\"start_utc\":%lld,\"text\":\"Test message %s\"",
                   key, (long long)(hostsim_wall_ms(&club_sim_host) / 1000 + start_s), key);
    CHECK(test, club_ontime_call("posting", args));
    CHECK(test, club_ontime_hex_after("post: ", post, 32u));
    (void)snprintf(args, sizeof args, "\"action\":\"show\",\"post_id\":\"%s\"", post);
    CHECK(test, club_ontime_call("posting", args));
    CHECK(test, club_ontime_hex_after("content_hash: ", hash, 64u));
    (void)snprintf(args, sizeof args, "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"", post, hash);
    CHECK(test, club_ontime_call("posting", args));
}

static void club_ontime_schedule(ctest_t *test, const char *post, uint32_t after_s) {
    static char args[128];
    (void)snprintf(args, sizeof args, "\"action\":\"schedule\",\"post_id\":\"%s\",\"due_utc\":%lld",
                   post, (long long)(hostsim_wall_ms(&club_sim_host) / 1000 + after_s));
    CHECK(test, club_ontime_call("posting", args));
}

static int64_t club_ontime_late_ms(uint32_t send) {
    uint32_t bytes = 0;
    const publications_book *book = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.publications", &bytes);
    if (book == NULL || send >= book->count || send >= club_ontime_net.sends) return INT64_MIN;
    return club_ontime_net.sent_ms[send] - book->records[send].due_utc * 1000;
}

static void club_ontime_check_sent(ctest_t *test, uint32_t sends) {
    int64_t late_ms = club_ontime_late_ms(sends - 1u);
    bool inside = late_ms >= 0 && late_ms <= CLUB_ONTIME_LATE_MAX_MS;
    CHECK_EQ_U64(test, club_ontime_net.sends, sends);
    CHECK_EQ_I64(test, inside ? 0 : late_ms, 0);
}

static void club_ontime_t_a_post_after_a_quiet_time_leaves_on_time(ctest_t *test) {
    static const uint32_t quiet_s[] = {CLUB_ONTIME_HOUR_S, CLUB_ONTIME_HOUR_S, CLUB_ONTIME_HOUR_S, CLUB_ONTIME_DAY_S,
                                       CLUB_ONTIME_MONTH_S};
    static const char *const keys[] = {"hour-one", "hour-two", "hour-three", "quiet-day", "quiet-month"};
    static char post[33];
    club_ontime_open(test);
    for (uint32_t index = 0; index < 5u; index++) {
        club_ontime_quiet(test, quiet_s[index]);
        club_ontime_approved(test, keys[index], CLUB_ONTIME_DAY_S, post);
        club_ontime_schedule(test, post, CLUB_ONTIME_SOON_S);
        club_ontime_pass(test, 2u * CLUB_ONTIME_SOON_S);
        club_ontime_check_sent(test, index + 1u);
    }
    CHECK(test, club_sim_stopped());
}

static void club_ontime_t_four_posts_in_a_row_leave_on_time(ctest_t *test) {
    static const char *const keys[] = {"row-one", "row-two", "row-three", "row-four"};
    static char post[33];
    club_ontime_open(test);
    for (uint32_t index = 0; index < 4u; index++) {
        club_ontime_approved(test, keys[index], CLUB_ONTIME_DAY_S, post);
        club_ontime_schedule(test, post, 600u);
        club_ontime_pass(test, 900u);
        club_ontime_check_sent(test, index + 1u);
    }
    CHECK(test, club_sim_stopped());
}

static void club_ontime_t_a_moved_post_and_a_restart_keep_the_time(ctest_t *test) {
    static char post[33];
    club_ontime_open(test);
    club_ontime_pass(test, CLUB_ONTIME_DAY_S);
    club_ontime_approved(test, "moved", CLUB_ONTIME_DAY_S, post);
    club_ontime_schedule(test, post, 3u * CLUB_ONTIME_HOUR_S);
    club_ontime_pass(test, CLUB_ONTIME_HOUR_S);
    club_ontime_schedule(test, post, CLUB_ONTIME_SOON_S);
    club_ontime_pass(test, 2u * CLUB_ONTIME_SOON_S);
    club_ontime_check_sent(test, 1u);
    club_ontime_approved(test, "restarted", CLUB_ONTIME_DAY_S, post);
    club_ontime_pass(test, CLUB_ONTIME_HOUR_S);
    club_ontime_schedule(test, post, CLUB_ONTIME_SOON_S);
    CHECK(test, club_ontime_restart());
    club_ontime_pass(test, 2u * CLUB_ONTIME_SOON_S);
    club_ontime_check_sent(test, 2u);
    club_ontime_approved(test, "after-restart", CLUB_ONTIME_DAY_S, post);
    club_ontime_pass(test, CLUB_ONTIME_HOUR_S);
    club_ontime_schedule(test, post, CLUB_ONTIME_SOON_S);
    club_ontime_pass(test, 2u * CLUB_ONTIME_SOON_S);
    club_ontime_check_sent(test, 3u);
    CHECK(test, club_sim_stopped());
}

static void club_ontime_t_a_weekly_batch_leaves_on_time(ctest_t *test) {
    static const char *const keys[] = {"batch-one", "batch-two"};
    static char post[33];
    club_ontime_open(test);
    CHECK(test, club_ontime_call("posting", "\"action\":\"rule_set\",\"kind\":\"cadence\",\"channel\":10,"
                                 "\"lead_s\":86400,\"min_gap_s\":0,\"max_per_day\":1,\"pref_hour\":12,"
                                 "\"pref_minute\":0,\"quiet_weekdays\":0,\"forbid_prices\":false,\"order_rank\":0"));
    CHECK(test, club_ontime_call("posting", "\"action\":\"rule_set\",\"kind\":\"week_batch_add\",\"channel\":10"));
    for (uint32_t index = 0; index < 2u; index++) {
        club_ontime_pass(test, CLUB_ONTIME_HOUR_S);
        club_ontime_approved(test, keys[index], 2u * CLUB_ONTIME_DAY_S, post);
        club_ontime_pass(test, 2u * CLUB_ONTIME_DAY_S);
        club_ontime_check_sent(test, index + 1u);
    }
    CHECK(test, club_sim_stopped());
}

static bool club_ontime_count(void *context, const rawfile_record *rec) {
    club_ontime_tally *tally = context;
    if (rec->system != CLUB_ONTIME_SYSTEM) return true;
    if (rec->head.kind == EDITORIAL_CLOCK_TICK) tally->ticks++;
    if (rec->head.kind == EDITORIAL_POST_MISSED) tally->missed++;
    return true;
}

static void club_ontime_t_an_idle_club_stays_idle(ctest_t *test) {
    static char post[33];
    club_ontime_tally idle = {0};
    club_ontime_tally waiting = {0};
    club_ontime_open(test);
    club_ontime_approved(test, "far", 4u * CLUB_ONTIME_DAY_S, post);
    club_ontime_pass(test, CLUB_ONTIME_DAY_S);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_ontime_count, &idle), RAWFILE_OK);
    CHECK(test, idle.ticks >= 24u && idle.ticks <= 24u + 4u);
    CHECK(test, club_sim_again());
    club_ontime_schedule(test, post, 2u * CLUB_ONTIME_DAY_S);
    club_ontime_pass(test, 3u * CLUB_ONTIME_DAY_S);
    club_ontime_check_sent(test, 1u);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_ontime_count, &waiting), RAWFILE_OK);
    CHECK(test, waiting.ticks <= idle.ticks + 109u);
    CHECK_EQ_U64(test, waiting.missed, 0u);
}

static void club_ontime_t_a_day_with_one_post_costs_few_ticks(ctest_t *test) {
    static char post[33];
    club_ontime_tally before = {0};
    club_ontime_tally after = {0};
    club_ontime_open(test);
    club_ontime_approved(test, "one-day", 2u * CLUB_ONTIME_DAY_S, post);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_ontime_count, &before), RAWFILE_OK);
    CHECK(test, club_sim_again());
    club_ontime_schedule(test, post, CLUB_ONTIME_DAY_S / 2u);
    club_ontime_pass(test, CLUB_ONTIME_DAY_S);
    club_ontime_check_sent(test, 1u);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, club_ontime_count, &after), RAWFILE_OK);
    CHECK(test, after.ticks - before.ticks >= 47u && after.ticks - before.ticks <= 74u);
}

CTEST_SUITE("club_posting_ontime",
            {"a_post_after_a_quiet_time_leaves_on_time", club_ontime_t_a_post_after_a_quiet_time_leaves_on_time},
            {"four_posts_in_a_row_leave_on_time", club_ontime_t_four_posts_in_a_row_leave_on_time},
            {"a_moved_post_and_a_restart_keep_the_time", club_ontime_t_a_moved_post_and_a_restart_keep_the_time},
            {"a_day_with_one_post_costs_few_ticks", club_ontime_t_a_day_with_one_post_costs_few_ticks},
            {"a_weekly_batch_leaves_on_time", club_ontime_t_a_weekly_batch_leaves_on_time},
            {"an_idle_club_stays_idle", club_ontime_t_an_idle_club_stays_idle})
