#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/venue/club_venue.h"
#include "ctest/ctest.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum { DISK_FILES = 4, DISK_DATA = 4 * CREDFILE_BYTES, WHY_BYTES = 1024 };

static secrets store;
static simfs_t disk;
static _Alignas(16) unsigned char disk_memory[DISK_FILES * 1024 + DISK_DATA];
static char why_memory[WHY_BYTES];
static _Alignas(8) unsigned char payload[ROOT_SETTING_BYTES];
static char problem[256];
static people_owners parsed;
static uint32_t posted_bytes;

enum { OWNERS_ROW = 5, MONEY_ROW = 7 };

static const char sixty_four[] = "owner.with.a.long.local.part.of.many.letters@example.example.com";
static const char sixty_five[] = "owner.with.a.long.local.part.of.many.letters@example.example.comx";

static secrets_rc owners_load(const char *text) {
    core_buf_t why;
    ports_kfs_t files;
    if (!simfs_init(&disk, (simfs_storage){disk_memory, sizeof disk_memory}, DISK_FILES, DISK_DATA)) return SECRETS_E_ARG;
    files = simfs_port(&disk);
    if (files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){text, strlen(text)}, 0600) != PORTS_KFS_OK) {
        return SECRETS_E_ARG;
    }
    if (!core_buf_init(&why, why_memory, sizeof why_memory)) return SECRETS_E_ARG;
    return secrets_load(&store, files, core_str_from_cstr("credentials"), &why);
}

static uint8_t row_run(uint32_t row, const char *file, const void *state) {
    root_setting_job job = {.store = &store, .state = state, .payload = payload, .problem = problem,
                            .capacity = sizeof payload, .problem_bytes = sizeof problem};
    memset(payload, 0, sizeof payload);
    memset(problem, 0, sizeof problem);
    if (owners_load(file) != SECRETS_OK) return UINT8_MAX;
    uint8_t verdict = club_settings[row].make(&job);
    posted_bytes = job.length;
    return verdict;
}

static uint8_t owners_run(const char *file, const void *state) {
    return row_run(OWNERS_ROW, file, state);
}

static club_venue_rule rule_of(const char *value) {
    return club_venue_owners(core_str_from_cstr(value), &parsed).rule;
}

static void t_the_owners_row_posts_people_owners_seeded_to_venue(ctest_t *test) {
    CHECK_EQ_STR(test, club_settings[OWNERS_ROW].selector, "people.owners");
    CHECK_EQ_U64(test, club_settings[OWNERS_ROW].system, 0);
    CHECK_EQ_U64(test, club_settings[OWNERS_ROW].kind, 8212);
    CHECK_EQ_U64(test, club_settings[OWNERS_ROW].state_bytes, 264);
    CHECK_EQ_STR(test, club_venue_key_name(15), "CLUB_OWNERS");
}

static void t_owners_are_parsed_by_value(ctest_t *test) {
    club_venue_refusal refusal = club_venue_owners(core_str_from_cstr("boss@example.com,Second@Example.org"), &parsed);
    CHECK_EQ_U64(test, refusal.rule, VENUE_OK);
    CHECK_EQ_U64(test, refusal.key, 15);
    CHECK_EQ_U64(test, parsed.count, 2);
    CHECK_EQ_U64(test, parsed.email_bytes[0], 16);
    CHECK_EQ_U64(test, parsed.email_bytes[1], 18);
    CHECK_EQ_U64(test, parsed.email_bytes[2], 0);
    CHECK_EQ_MEM(test, parsed.email[0], 16, "boss@example.com", 16);
    CHECK_EQ_MEM(test, parsed.email[1], 18, "Second@Example.org", 18);
    CHECK_EQ_U64(test, parsed.email[1][18], 0);
}

static void t_a_missing_or_empty_value_means_no_owners(ctest_t *test) {
    CHECK_EQ_U64(test, club_venue_owners((core_str_t){NULL, 0}, &parsed).rule, VENUE_OK);
    CHECK_EQ_U64(test, parsed.count, 0);
    CHECK_EQ_U64(test, rule_of(""), VENUE_OK);
    CHECK_EQ_U64(test, parsed.count, 0);
}

static void t_four_owners_are_taken_and_a_fifth_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, rule_of("a@example.com,b@example.com,c@example.com,d@example.com"), VENUE_OK);
    CHECK_EQ_U64(test, parsed.count, 4);
    CHECK_EQ_U64(test, rule_of("a@example.com,b@example.com,c@example.com,d@example.com,e@example.com"), 15);
    CHECK_EQ_U64(test, parsed.count, 0);
    CHECK_EQ_U64(test, rule_of("a@example.com,b@example.com,c@example.com,d@example.com,"), 15);
}

static void t_an_email_is_three_to_sixty_four_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, strlen(sixty_four), 64);
    CHECK_EQ_U64(test, rule_of(sixty_four), VENUE_OK);
    CHECK_EQ_U64(test, parsed.email_bytes[0], 64);
    CHECK_EQ_U64(test, rule_of(sixty_five), 14);
    CHECK_EQ_U64(test, rule_of("a@b"), VENUE_OK);
    CHECK_EQ_U64(test, parsed.email_bytes[0], 3);
    CHECK_EQ_U64(test, rule_of("a@"), 14);
    CHECK_EQ_U64(test, rule_of("@b"), 14);
}

static void t_an_email_has_one_at_sign_inside_and_printable_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, rule_of("@example.com"), 14);
    CHECK_EQ_U64(test, rule_of("boss@"), 14);
    CHECK_EQ_U64(test, rule_of("boss.example.com"), 14);
    CHECK_EQ_U64(test, rule_of("boss@one@example.com"), 14);
    CHECK_EQ_U64(test, rule_of("boss @example.com"), 14);
    CHECK_EQ_U64(test, rule_of("boss@example.com, b@example.com"), 14);
    CHECK_EQ_U64(test, rule_of("boss@exam\x7f" "ple.com"), 14);
    CHECK_EQ_U64(test, rule_of("~!#@example.com"), VENUE_OK);
}

static void t_an_empty_part_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, rule_of(","), 14);
    CHECK_EQ_U64(test, rule_of("a@example.com,"), 14);
    CHECK_EQ_U64(test, rule_of(",a@example.com"), 14);
    CHECK_EQ_U64(test, rule_of("a@example.com,,b@example.com"), 14);
}

static void t_a_repeated_email_is_refused_with_case_ignored(ctest_t *test) {
    CHECK_EQ_U64(test, rule_of("a@example.com,A@EXAMPLE.com"), 16);
    CHECK_EQ_U64(test, rule_of("a@example.com,b@example.com,a@example.com"), 16);
    CHECK_EQ_U64(test, rule_of("a@example.com,a@example.co"), VENUE_OK);
}

static void t_the_rule_texts_of_the_owners(ctest_t *test) {
    CHECK_EQ_STR(test, club_venue_rule_text(14),
                 "is not a comma list of emails of 3 to 64 bytes 0x21 to 0x7E with one @ neither first nor last");
    CHECK_EQ_STR(test, club_venue_rule_text(15), "lists more than 4 owners");
    CHECK_EQ_STR(test, club_venue_rule_text(16), "repeats an email (ASCII case ignored)");
    CHECK_EQ_STR(test, club_venue_rule_text(18), "breaks an unknown rule");
    CHECK_EQ_STR(test, club_venue_key_name(17), "an unknown key");
    CHECK_EQ_U64(test, VENUE_KEY_OWNERS, 15);
    CHECK_EQ_U64(test, VENUE_NOT_EMAILS, 14);
    CHECK_EQ_U64(test, VENUE_TOO_MANY_OWNERS, 15);
    CHECK_EQ_U64(test, VENUE_REPEATED_EMAIL, 16);
}

static void t_without_a_state_the_owners_are_posted(ctest_t *test) {
    people_owners_seeded fixed;
    CHECK_EQ_U64(test, owners_run("CLUB_OWNERS=boss@example.com,Second@Example.org\n", NULL), ROOT_SETTING_POST);
    CHECK_EQ_U64(test, posted_bytes, 8 + 16 + 18);
    memcpy(&fixed, payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.count, 2);
    CHECK_EQ_U64(test, fixed.email_1_bytes, 16);
    CHECK_EQ_U64(test, fixed.email_2_bytes, 18);
    CHECK_EQ_U64(test, fixed.email_3_bytes, 0);
    CHECK_EQ_U64(test, fixed.email_4_bytes, 0);
    CHECK_EQ_MEM(test, payload + 8, 34, "boss@example.comSecond@Example.org", 34);
}

static void t_an_equal_state_posts_nothing(ctest_t *test) {
    static people_owners state;
    CHECK_EQ_U64(test, club_venue_owners(core_str_from_cstr("boss@example.com"), &state).rule, VENUE_OK);
    CHECK_EQ_U64(test, owners_run("CLUB_OWNERS=boss@example.com\n", &state), ROOT_SETTING_SAME);
    CHECK_EQ_U64(test, owners_run("CLUB_OWNERS=Boss@example.com\n", &state), ROOT_SETTING_POST);
    CHECK_EQ_U64(test, owners_run("CLUB_OWNERS=boss@example.com,b@example.com\n", &state), ROOT_SETTING_POST);
}

static void t_a_fresh_log_without_the_key_posts_nothing(ctest_t *test) {
    static people_owners nobody;
    CHECK_EQ_U64(test, owners_run("VIVA_SALES_FROM=2025-01-01\n", &nobody), ROOT_SETTING_SAME);
    CHECK_EQ_U64(test, owners_run("VIVA_SALES_FROM=2025-01-01\n", NULL), ROOT_SETTING_POST);
    CHECK_EQ_U64(test, posted_bytes, 8);
}

static void t_a_removed_key_posts_the_empty_list(ctest_t *test) {
    static people_owners state;
    people_owners_seeded fixed;
    CHECK_EQ_U64(test, club_venue_owners(core_str_from_cstr("boss@example.com"), &state).rule, VENUE_OK);
    CHECK_EQ_U64(test, owners_run("VIVA_SALES_FROM=2025-01-01\n", &state), ROOT_SETTING_POST);
    CHECK_EQ_U64(test, posted_bytes, 8);
    memcpy(&fixed, payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.count, 0);
    CHECK_EQ_U64(test, fixed.email_1_bytes, 0);
}

static void t_a_refusal_names_the_key_and_the_rule_but_not_the_value(ctest_t *test) {
    CHECK_EQ_U64(test, owners_run("CLUB_OWNERS=a@example.com,a@example.com\n", NULL), ROOT_SETTING_REFUSED);
    CHECK_EQ_STR(test, problem, "CLUB_OWNERS repeats an email (ASCII case ignored)");
    CHECK_EQ_U64(test, owners_run("CLUB_OWNERS=secret-looking-value\n", NULL), ROOT_SETTING_REFUSED);
    CHECK(test, strstr(problem, "secret") == NULL);
    CHECK(test, strncmp(problem, "CLUB_OWNERS is not a comma list", 31) == 0);
}

static void t_an_owners_list_bound_to_a_host_is_not_a_local_value(ctest_t *test) {
    static people_owners nobody;
    CHECK_EQ_U64(test, owners_run("CLUB_OWNERS=boss@example.com\nCLUB_OWNERS_HOSTS=www.example.com\n", &nobody),
                 ROOT_SETTING_SAME);
}

static money_venue_venue money;

static void money_lists(const char *email, uint8_t held) {
    memset(&money, 0, sizeof money);
    money.owners.held = held;
    if (email == NULL) return;
    money.owners.count = 1;
    money.owners.length[0] = (uint8_t)strlen(email);
    memcpy(money.owners.email[0], email, strlen(email));
}

static void t_the_money_row_posts_money_owners_set_to_money(ctest_t *test) {
    money_owners_set fixed;
    CHECK_EQ_STR(test, club_settings[MONEY_ROW].selector, "money.venue");
    CHECK_EQ_U64(test, club_settings[MONEY_ROW].system, CLUB_MONEY);
    CHECK_EQ_U64(test, club_settings[MONEY_ROW].kind, MONEY_OWNERS_SET);
    CHECK_EQ_U64(test, club_settings[MONEY_ROW].state_bytes, sizeof(money_venue_venue));
    money_lists(NULL, 0);
    CHECK_EQ_U64(test, row_run(MONEY_ROW, "CLUB_OWNERS=boss@example.com\n", &money), ROOT_SETTING_POST);
    CHECK_EQ_U64(test, posted_bytes, 8 + 16);
    memcpy(&fixed, payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.count, 1);
    CHECK_EQ_U64(test, fixed.email_1_bytes, 16);
    CHECK_EQ_MEM(test, payload + 8, 16, "boss@example.com", 16);
}

static void t_the_money_row_compares_the_list_alone(ctest_t *test) {
    money_lists("boss@example.com", 1);
    CHECK_EQ_U64(test, row_run(MONEY_ROW, "CLUB_OWNERS=boss@example.com\n", &money), ROOT_SETTING_SAME);
    CHECK_EQ_U64(test, row_run(MONEY_ROW, "CLUB_OWNERS=Boss@example.com\n", &money), ROOT_SETTING_POST);
    CHECK_EQ_U64(test, row_run(MONEY_ROW, "VIVA_SALES_FROM=2025-01-01\n", &money), ROOT_SETTING_POST);
    CHECK_EQ_U64(test, posted_bytes, 8);
    money_lists(NULL, 0);
    CHECK_EQ_U64(test, row_run(MONEY_ROW, "VIVA_SALES_FROM=2025-01-01\n", &money), ROOT_SETTING_SAME);
    money_lists(NULL, 1);
    CHECK_EQ_U64(test, row_run(MONEY_ROW, "VIVA_SALES_FROM=2025-01-01\n", &money), ROOT_SETTING_SAME);
}

static void t_the_money_row_refuses_what_the_venue_row_refuses(ctest_t *test) {
    CHECK_EQ_U64(test, row_run(MONEY_ROW, "CLUB_OWNERS=a@example.com,a@example.com\n", NULL), ROOT_SETTING_REFUSED);
    CHECK_EQ_STR(test, problem, "CLUB_OWNERS repeats an email (ASCII case ignored)");
}

CTEST_SUITE("club_venue_owners",
            {"the_money_row_posts_money_owners_set_to_money", t_the_money_row_posts_money_owners_set_to_money},
            {"the_money_row_compares_the_list_alone", t_the_money_row_compares_the_list_alone},
            {"the_money_row_refuses_what_the_venue_row_refuses", t_the_money_row_refuses_what_the_venue_row_refuses},
            {"the_owners_row_posts_people_owners_seeded_to_venue", t_the_owners_row_posts_people_owners_seeded_to_venue},
            {"owners_are_parsed_by_value", t_owners_are_parsed_by_value},
            {"a_missing_or_empty_value_means_no_owners", t_a_missing_or_empty_value_means_no_owners},
            {"four_owners_are_taken_and_a_fifth_is_refused", t_four_owners_are_taken_and_a_fifth_is_refused},
            {"an_email_is_three_to_sixty_four_bytes", t_an_email_is_three_to_sixty_four_bytes},
            {"an_email_has_one_at_sign_inside_and_printable_bytes", t_an_email_has_one_at_sign_inside_and_printable_bytes},
            {"an_empty_part_is_refused", t_an_empty_part_is_refused},
            {"a_repeated_email_is_refused_with_case_ignored", t_a_repeated_email_is_refused_with_case_ignored},
            {"the_rule_texts_of_the_owners", t_the_rule_texts_of_the_owners},
            {"without_a_state_the_owners_are_posted", t_without_a_state_the_owners_are_posted},
            {"an_equal_state_posts_nothing", t_an_equal_state_posts_nothing},
            {"a_fresh_log_without_the_key_posts_nothing", t_a_fresh_log_without_the_key_posts_nothing},
            {"a_removed_key_posts_the_empty_list", t_a_removed_key_posts_the_empty_list},
            {"a_refusal_names_the_key_and_the_rule_but_not_the_value",
             t_a_refusal_names_the_key_and_the_rule_but_not_the_value},
            {"an_owners_list_bound_to_a_host_is_not_a_local_value", t_an_owners_list_bound_to_a_host_is_not_a_local_value})
