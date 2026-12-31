#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/d1_parse.h"
#include "systems/outside/icash/icash_parse_receipts/icash_parse_receipts.h"
#include "systems/outside/viva/viva_parse/viva_parse.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { OUTSIDE_NUMBER = CLUB_OUTSIDE + 1, VENUE_NUMBER = CLUB_VENUE + 1, OWNERS_SEEDED = 8212, OWNERS_BYTES = 264 };

enum { PICTURE_RUN_MS = 300000, PICTURE_BLOB_BYTES = 201326592, PICTURE_HELD_BYTES = 16777216 };

static const char venue[] =
    "ICASH_DOOR_REGISTERS=1,5\nICASH_BAR_REGISTERS=4\nICASH_CASH_PAY_TYPES=1\nICASH_CARD_PAY_TYPES=3,7\n"
    "ICASH_TIP_ITEMS=TIP-1,9001\nVIVA_TILL_TERMINALS=16000001,16000002\nVIVA_SALES_FROM=2025-01-01\n"
    "D1_BRAND_1=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n"
    "D1_BRAND_4=6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6 https://cafe.example/program Example Cafe\n";

static const char changed[] =
    "ICASH_DOOR_REGISTERS=1,5\nICASH_BAR_REGISTERS=4,6\nICASH_CASH_PAY_TYPES=1\nICASH_CARD_PAY_TYPES=3,7\n"
    "ICASH_TIP_ITEMS=TIP-1,9001\nVIVA_TILL_TERMINALS=16000001,16000002\nVIVA_SALES_FROM=2025-01-01\n"
    "D1_BRAND_1=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n"
    "D1_BRAND_4=6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6 https://cafe.example/program Example Cafe\n";

static const char refused[] = "ICASH_DOOR_REGISTERS=1,5\nICASH_BAR_REGISTERS=5\nICASH_CASH_PAY_TYPES=1\n"
                              "ICASH_CARD_PAY_TYPES=3\nICASH_TIP_ITEMS=T\n";

static const char imaged[] = "D1_IMAGE_BASE=https://media.example.test/events/\n";

static const char imaged_again[] = "D1_IMAGE_BASE=https://media.example.test/other/\n";

static const char pictured[] =
    "D1_BRAND_1=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n"
    "D1_ACCOUNT=acct01\nD1_ACCOUNT_HOSTS=api.cloudflare.com\n"
    "D1_DATABASE=db01\nD1_DATABASE_HOSTS=api.cloudflare.com\n"
    "D1_TOKEN=fake-d1-token-001\nD1_TOKEN_HOSTS=api.cloudflare.com\n"
    "D1_MANAGE_KEY=00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\n"
    "D1_MANAGE_KEY_HOSTS=api.cloudflare.com\n"
    "D1_IMAGE_BASE=https://media.example.test/events/\n";

static const char content_answer[] =
    "{\"success\":true,\"result\":[{\"success\":true,\"results\":["
    "{\"id\":\"11111111-2222-4333-8444-000000000001\","
    "\"images\":\"[{\\\"variant\\\":\\\"square\\\",\\\"storage_path\\\":\\\"a.webp\\\"}]\"}]}]}";

static const char empty_answer[] =
    "{\"success\":true,\"result\":[{\"success\":true,\"results\":[],\"meta\":{\"changes\":0}}]}";

typedef struct seen_pictures {
    uint32_t count;
    d1_content_image_row row;
} seen_pictures;

static https_outcome venue_start_serve(void *context, const https_exchange *call, https_reply *reply) {
    bool content = core_str_find(call->wire->body, core_str_from_cstr("default_djs")) != CORE_NPOS;
    const char *answer = content ? content_answer : empty_answer;
    size_t bytes = strlen(answer);
    (void)context;
    if (!core_str_eq(call->wire->host, core_str_from_cstr("api.cloudflare.com")) || bytes > call->capacity) {
        return HTTPS_UNREACHABLE;
    }
    memcpy(call->answer, answer, bytes);
    reply->exchanged = 1u;
    reply->status = 200u;
    reply->body_len = (uint32_t)bytes;
    return HTTPS_ANSWERED;
}

static bool venue_start_keep_picture(void *context, const rawfile_record *record) {
    seen_pictures *seen = context;
    if (record->system != VENUE_NUMBER || record->head.kind != CALENDAR_PUT_IMAGES) return true;
    seen->count++;
    if (record->head.len >= sizeof(calendar_put_images) + sizeof seen->row) {
        memcpy(&seen->row, record->payload + sizeof(calendar_put_images), sizeof seen->row);
    }
    return true;
}

static char file_text[2048];

static bool write_file(const char *keys) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(file_text, sizeof file_text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\nACCESS_MODE=enforce\n%s",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr, (int)reader.len, reader.ptr, keys);
    if (written <= 0 || (size_t)written >= sizeof file_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){file_text, (size_t)written}, 0600) == PORTS_KFS_OK;
}

static const hostsim_serve_ops venue_start_serve_ops = {.serve = venue_start_serve};

static bool venue_start_begin(const char *keys, const hostsim_serve_ops *serve) {
    static _Alignas(16) unsigned char pictures[PICTURE_BLOB_BYTES];
    uint32_t held = (uint32_t)hostsim_push_mark(club_sim_root(0)) + PICTURE_HELD_BYTES;
    hostsim_config given = {.root = club_sim_root(0), .serve = serve, .blobs = {pictures, sizeof pictures, held}};
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given) || !write_file(keys)) return false;
    return hostsim_serve_keys(&club_sim_host) == 1 && club_sim_again();
}

static bool first_start(const char *keys) { return venue_start_begin(keys, NULL); }

static bool restart(const char *keys) { return club_sim_stopped() && write_file(keys) && club_sim_again(); }

static uint32_t posted(uint16_t kind) {
    if (!club_sim_walk(&club_sim_walked)) return UINT32_MAX;
    return walk_kit_kinds(&club_sim_walked, OUTSIDE_NUMBER, kind);
}

static bool posted_are(uint32_t tills, uint32_t config, uint32_t brands) {
    return posted(ICASH_TILLS_SET) == tills && posted(VIVA_CONFIG_SET) == config && posted(D1_BRANDS_SET) == brands;
}

static const void *state_of(const char *name, uint32_t bytes) {
    uint32_t found = 0;
    const void *state = hostsim_state(&club_sim_host, CLUB_OUTSIDE, name, &found);
    return found == bytes ? state : NULL;
}

static void t_a_start_posts_each_configured_setting_once(ctest_t *test) {
    const icash_parse_receipts_tills *tills;
    const viva_parse_config *config;
    const d1_parse_brands *brands;
    CHECK(test, first_start(venue));
    tills = state_of("icash.tills", sizeof *tills);
    config = state_of("viva.config", sizeof *config);
    brands = state_of("d1.brands", sizeof *brands);
    CHECK(test, tills != NULL && config != NULL && brands != NULL);
    if (tills == NULL || config == NULL || brands == NULL) return;
    CHECK_EQ_U64(test, tills->door_count, 2);
    CHECK_EQ_U64(test, tills->card[1], 7);
    CHECK_EQ_U64(test, tills->tip_count, 2);
    CHECK_EQ_U64(test, config->terminal_count, 2);
    CHECK_EQ_I64(test, config->start_day, 20089);
    CHECK_EQ_U64(test, brands->count, 2);
    CHECK_EQ_U64(test, brands->brand[1].brand, 4);
    CHECK(test, club_sim_stopped());
    CHECK(test, posted_are(1, 1, 1));
}

static void t_the_log_of_a_configured_start_replays_the_same(ctest_t *test) {
    evreplay_report report = {0};
    CHECK(test, first_start(venue));
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, hostsim_replay(&club_sim_host, &report), EVREPLAY_SAME);
}

static void t_the_same_file_twice_posts_nothing(ctest_t *test) {
    CHECK(test, first_start(venue));
    CHECK(test, restart(venue));
    CHECK(test, restart(venue));
    CHECK(test, club_sim_stopped());
    CHECK(test, posted_are(1, 1, 1));
}

static void t_a_changed_value_posts_once(ctest_t *test) {
    const icash_parse_receipts_tills *tills;
    CHECK(test, first_start(venue));
    CHECK(test, restart(changed));
    tills = state_of("icash.tills", sizeof *tills);
    CHECK(test, tills != NULL && tills->bar_count == 2 && tills->bar[1] == 6);
    CHECK(test, restart(changed));
    CHECK(test, club_sim_stopped());
    CHECK(test, posted_are(2, 1, 1));
}

static void t_removed_keys_post_the_unconfigured_value_once(ctest_t *test) {
    static const d1_parse_brands none;
    const d1_parse_brands *brands;
    CHECK(test, first_start(venue));
    CHECK(test, restart(""));
    brands = state_of("d1.brands", sizeof *brands);
    CHECK(test, brands != NULL && memcmp(brands, &none, sizeof none) == 0);
    CHECK(test, restart(""));
    CHECK(test, club_sim_stopped());
    CHECK(test, posted_are(2, 2, 2));
}

static void t_a_file_without_venue_keys_posts_nothing(ctest_t *test) {
    CHECK(test, first_start(""));
    CHECK(test, restart(""));
    CHECK(test, club_sim_stopped());
    CHECK(test, posted_are(0, 0, 0));
    CHECK_EQ_U64(test, posted(D1_IMAGE_BASE_SET), 0);
}

static void t_an_invalid_value_stops_the_start_and_leaves_the_log(ctest_t *test) {
    uint32_t records;
    CHECK(test, first_start(venue));
    CHECK(test, club_sim_stopped());
    CHECK(test, club_sim_walk(&club_sim_walked));
    records = club_sim_walked.count;
    CHECK(test, write_file(refused));
    CHECK_EQ_I64(test, hostsim_start(&club_sim_host), ROOT_EXIT_FAILED);
    CHECK(test, hostsim_said(&club_sim_host,
                             "clubd: the configuration value is invalid: ICASH_BAR_REGISTERS shares an id with "
                             "ICASH_DOOR_REGISTERS") == 1);
    CHECK(test, club_sim_walk(&club_sim_walked));
    CHECK_EQ_U64(test, club_sim_walked.count, records);
}

static const char owners[] = "CLUB_OWNERS=boss@example.com,second@example.com\n";

static uint32_t owners_posted(void) {
    if (!club_sim_walk(&club_sim_walked)) return UINT32_MAX;
    return walk_kit_kinds(&club_sim_walked, VENUE_NUMBER, OWNERS_SEEDED);
}

static void t_valid_owners_are_posted_to_venue_once(ctest_t *test) {
    uint32_t found = 0;
    const unsigned char *state;
    CHECK(test, first_start(""));
    CHECK(test, restart(owners));
    CHECK(test, restart(owners));
    state = hostsim_state(&club_sim_host, CLUB_VENUE, "people.owners", &found);
    CHECK_EQ_U64(test, found, OWNERS_BYTES);
    CHECK(test, state != NULL && state[0] == 2 && state[1] == 16 && state[2] == 18);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, owners_posted(), 1);
}

static void t_invalid_owners_stop_the_start(ctest_t *test) {
    CHECK(test, first_start(owners));
    CHECK(test, club_sim_stopped());
    CHECK(test, write_file("CLUB_OWNERS=boss@example.com,BOSS@example.com\n"));
    CHECK_EQ_I64(test, hostsim_start(&club_sim_host), ROOT_EXIT_FAILED);
    CHECK(test, hostsim_said(&club_sim_host, "clubd: the configuration value is invalid: CLUB_OWNERS repeats an email "
                                             "(ASCII case ignored)") == 1);
    CHECK_EQ_U64(test, owners_posted(), 1);
}

static uint32_t held_image_bytes(void) {
    const d1_content_base *base = state_of("d1.image_base", sizeof *base);
    return base == NULL ? UINT32_MAX : base->url_len;
}

static void t_an_image_base_is_posted_once_and_folded(ctest_t *test) {
    evreplay_report report = {0};
    const d1_content_base *base;
    CHECK(test, first_start(imaged));
    base = state_of("d1.image_base", sizeof *base);
    CHECK(test, base != NULL && base->url_len == 34 && memcmp(base->url, "https://media.example.test/events/", 34) == 0);
    CHECK(test, restart(imaged));
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, posted(D1_IMAGE_BASE_SET), 1);
    CHECK_EQ_U64(test, hostsim_replay(&club_sim_host, &report), EVREPLAY_SAME);
}

static void t_a_changed_and_a_removed_image_base_post_once(ctest_t *test) {
    CHECK(test, first_start(imaged));
    CHECK(test, restart(imaged_again));
    CHECK(test, restart(imaged_again));
    CHECK(test, restart(""));
    CHECK_EQ_U64(test, held_image_bytes(), 0);
    CHECK(test, restart(""));
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, posted(D1_IMAGE_BASE_SET), 3);
}

static void t_an_invalid_image_base_stops_the_start(ctest_t *test) {
    CHECK(test, first_start(imaged));
    CHECK(test, club_sim_stopped());
    CHECK(test, write_file("D1_IMAGE_BASE=http://media.example.test/\n"));
    CHECK_EQ_I64(test, hostsim_start(&club_sim_host), ROOT_EXIT_FAILED);
    CHECK(test, hostsim_said(&club_sim_host, "clubd: the configuration value is invalid: D1_IMAGE_BASE is not an https:// "
                                             "address of 9 to 256 bytes 0x21 to 0x7E with a host and no ? or #") == 1);
    CHECK_EQ_U64(test, posted(D1_IMAGE_BASE_SET), 1);
}

static void t_a_content_row_with_an_image_path_puts_the_full_address(ctest_t *test) {
    static seen_pictures seen;
    memset(&seen, 0, sizeof seen);
    CHECK(test, venue_start_begin(pictured, &venue_start_serve_ops));
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, PICTURE_RUN_MS), HOSTSIM_RUNNING);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_records(&club_sim_host, venue_start_keep_picture, &seen), RAWFILE_OK);
    CHECK_EQ_U64(test, seen.count, 1);
    CHECK_EQ_U64(test, seen.row.url_len, 40);
    CHECK(test, memcmp(seen.row.url, "https://media.example.test/events/a.webp", 40) == 0);
}

CTEST_SUITE("club_venue_start",
            {"a_start_posts_each_configured_setting_once", t_a_start_posts_each_configured_setting_once},
            {"the_log_of_a_configured_start_replays_the_same", t_the_log_of_a_configured_start_replays_the_same},
            {"the_same_file_twice_posts_nothing", t_the_same_file_twice_posts_nothing},
            {"a_changed_value_posts_once", t_a_changed_value_posts_once},
            {"removed_keys_post_the_unconfigured_value_once", t_removed_keys_post_the_unconfigured_value_once},
            {"a_file_without_venue_keys_posts_nothing", t_a_file_without_venue_keys_posts_nothing},
            {"an_invalid_value_stops_the_start_and_leaves_the_log",
             t_an_invalid_value_stops_the_start_and_leaves_the_log},
            {"valid_owners_are_posted_to_venue_once", t_valid_owners_are_posted_to_venue_once},
            {"an_image_base_is_posted_once_and_folded", t_an_image_base_is_posted_once_and_folded},
            {"a_changed_and_a_removed_image_base_post_once", t_a_changed_and_a_removed_image_base_post_once},
            {"an_invalid_image_base_stops_the_start", t_an_invalid_image_base_stops_the_start},
            {"a_content_row_with_an_image_path_puts_the_full_address",
             t_a_content_row_with_an_image_path_puts_the_full_address},
            {"invalid_owners_stop_the_start", t_invalid_owners_stop_the_start})
