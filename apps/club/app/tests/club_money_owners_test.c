#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/tests/club_life_kit.h"
#include "apps/club/app/tests/club_sim.h"
#include "apps/club/venue/club_venue.h"
#include "ctest/ctest.h"
#include "systems/money/money/catalog/money_catalog.h"

static const char two_owners[] = "CLUB_OWNERS=caller01@example.org,caller02@example.org\n";
static const char three_owners[] = "CLUB_OWNERS=caller01@example.org,caller02@example.org,caller03@example.org\n";
static const char one_owner[] = "CLUB_OWNERS=caller01@example.org\n";
static const char in_capitals[] = "CLUB_OWNERS=CALLER01@Example.ORG\n";
static const char no_key[] = "";
static const char repeated[] = "CLUB_OWNERS=caller01@example.org,caller01@example.org\n";

static const char income[] = "\"action\":\"set_income\",\"date\":\"2026-03-14\",\"bar\":700,\"door\":280";
static const char other_income[] = "\"action\":\"set_income\",\"date\":\"2026-03-14\",\"bar\":710,\"door\":280";
static const char refusal[] = "Refused: only an owner signed in as a person";

static root_config program;
static char credentials[1024];

static bool write_credentials(const char *owners) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(credentials, sizeof credentials,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\nACCESS_MODE=enforce\n%s",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr, (int)reader.len, reader.ptr, owners);
    if (written <= 0 || (size_t)written >= sizeof credentials) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){credentials, (size_t)written}, 0600) == PORTS_KFS_OK;
}

static bool first_start(uint16_t settings, const char *owners) {
    program = *club_sim_root(0);
    program.setting_count = settings;
    hostsim_config given = {.root = &program};
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given) || !write_credentials(owners)) return false;
    return hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

static bool count_owner_lists(void *context, const rawfile_record *rec) {
    uint32_t *count = context;
    if (rec->system == CLUB_MONEY + 1u && rec->head.kind == MONEY_OWNERS_SET) *count += 1u;
    return true;
}

static uint32_t lists_at_money(void) {
    uint32_t count = 0;
    if (hostsim_records(&club_sim_host, count_owner_lists, &count) != RAWFILE_OK) return UINT32_MAX;
    return count;
}

static bool restart_holding(uint32_t lists, const char *owners) {
    return club_sim_stopped() && lists_at_money() == lists && write_credentials(owners) && club_sim_again();
}

static bool said(const char *arguments, const char *words) {
    (void)club_life_call("money", arguments);
    return strstr(club_life_reply(), words) != NULL;
}

static void t_the_first_start_on_an_older_log_gives_money_the_list(ctest_t *test) {
    CHECK(test, first_start(CLUB_SETTINGS - 1u, two_owners));
    CHECK(test, said(income, refusal));
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, lists_at_money(), 0);
    program.setting_count = CLUB_SETTINGS;
    CHECK(test, club_sim_again());
    CHECK(test, said(income, "Set."));
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, lists_at_money(), 1);
}

static void t_money_gets_each_change_of_the_list_once(ctest_t *test) {
    CHECK(test, first_start(CLUB_SETTINGS, two_owners));
    CHECK(test, said(income, "Set."));
    CHECK(test, restart_holding(1, two_owners));
    CHECK(test, restart_holding(1, three_owners));
    CHECK(test, restart_holding(2, one_owner));
    CHECK(test, said(other_income, "Set; before it was bar "));
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, lists_at_money(), 3);
}

static void t_a_key_that_is_gone_leaves_one_empty_list(ctest_t *test) {
    CHECK(test, first_start(CLUB_SETTINGS, one_owner));
    CHECK(test, said(income, "Set."));
    CHECK(test, restart_holding(1, no_key));
    CHECK(test, said(other_income, refusal));
    CHECK(test, restart_holding(2, no_key));
    CHECK(test, restart_holding(2, no_key));
    CHECK(test, said(other_income, refusal));
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, lists_at_money(), 2);
}

static void t_an_address_in_capitals_is_the_same_owner(ctest_t *test) {
    CHECK(test, first_start(CLUB_SETTINGS, in_capitals));
    CHECK(test, said(income, "Set."));
    CHECK(test, restart_holding(1, in_capitals));
    CHECK(test, said(income, "Unchanged."));
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, lists_at_money(), 1);
}

static void t_a_list_that_cannot_be_read_stops_the_start(ctest_t *test) {
    CHECK(test, first_start(CLUB_SETTINGS, one_owner));
    CHECK(test, club_sim_stopped());
    CHECK(test, write_credentials(repeated));
    CHECK_EQ_I64(test, hostsim_start(&club_sim_host), ROOT_EXIT_FAILED);
    CHECK_EQ_U64(test, lists_at_money(), 1);
}

CTEST_SUITE("club_money_owners",
            {"the_first_start_on_an_older_log_gives_money_the_list", t_the_first_start_on_an_older_log_gives_money_the_list},
            {"money_gets_each_change_of_the_list_once", t_money_gets_each_change_of_the_list_once},
            {"a_key_that_is_gone_leaves_one_empty_list", t_a_key_that_is_gone_leaves_one_empty_list},
            {"an_address_in_capitals_is_the_same_owner", t_an_address_in_capitals_is_the_same_owner},
            {"a_list_that_cannot_be_read_stops_the_start", t_a_list_that_cannot_be_read_stops_the_start})
