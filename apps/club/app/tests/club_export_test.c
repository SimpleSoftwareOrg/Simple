#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_house.h"
#include "apps/club/app/tests/club_files.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/house/cases/cases_export/cases_export.h"
#include "systems/house/cases/cases_file/cases_file.h"

enum { HOUSE_NUMBER = CLUB_HOUSE + 1, TEXT_BYTES = 8192, LOG_BYTES = 16777216, MARK_BYTES = 3, CONFLICT = 409, HOUR_MS = 3600000, HOURS = 24 };

static const char utf8_mark[] = "\xEF\xBB\xBF";
static char text[TEXT_BYTES];
static char log_bytes[LOG_BYTES];

static uint32_t written(uint16_t kind) {
    return club_sim_walk(&club_sim_walked) ? walk_kit_kinds(&club_sim_walked, HOUSE_NUMBER, kind) : UINT32_MAX;
}

static const cases_export_row *row(void) {
    uint32_t found = 0;
    const cases_export_book *book = hostsim_state(&club_sim_host, CLUB_HOUSE, "cases.exports", &found);
    return book == NULL || found != sizeof *book ? NULL : cases_export_of_case(book, club_files_case);
}

static bool made(void) {
    if (!club_files_case_tool("export", "") || !club_files_settled()) return false;
    return row() != NULL && row()->phase == CASES_EXPORT_READY;
}

static const char *body_of(const porter_client *client) {
    const unsigned char *body = NULL;
    size_t bytes = porter_status(client) == MEDIA_STATUS_OK ? porter_body(client, &body) : 0u;
    if (bytes == 0u || bytes >= sizeof text) return "";
    memcpy(text, body, bytes);
    text[bytes] = 0;
    return text;
}

static bool same_no(porter_client *one, porter_client *other) {
    if (porter_status(one) != MEDIA_STATUS_NOT_FOUND || one->out_len != other->out_len) return false;
    return memcmp(porter_out(one), porter_out(other), one->out_len) == 0;
}

static void check_text(ctest_t *test, const char *body) {
    CHECK(test, strncmp(body, utf8_mark, MARK_BYTES) == 0);
    CHECK(test, strncmp(body + MARK_BYTES, "CASE EXPORT", 11) == 0);
    CHECK(test, strstr(body, "| He pushed the guard.\n") != NULL);
    CHECK(test, strstr(body, "SHA-256") != NULL);
    CHECK(test, strstr(body, "END OF CASE EXPORT") != NULL);
    CHECK(test, strstr(body, "example.org") == NULL);
    CHECK(test, strstr(body, "staff-a") == NULL);
}

static void t_an_owner_makes_and_downloads_an_export(ctest_t *test) {
    evreplay_report report = {0};
    CHECK(test, club_files_ready());
    CHECK(test, club_files_case_tool("entry", ",\"text\":\"He pushed the guard.\",\"source\":\"staff\""));
    CHECK(test, club_files_stored(CLUB_FILES_OWNER) != 0u);
    CHECK_EQ_U64(test, porter_status(club_files_export(CLUB_FILES_OWNER, club_files_case)), CONFLICT);
    CHECK(test, made());
    CHECK_EQ_U64(test, club_files_exports_kept(), 1);
    check_text(test, body_of(club_files_export(CLUB_FILES_OWNER, club_files_case)));
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, written(CASES_EXPORT_WRITE), 1);
    CHECK_EQ_U64(test, written(CASES_EXPORT_WRITTEN), 1);
    CHECK_EQ_U64(test, written(CASES_EXPORTED), 1);
    CHECK_EQ_U64(test, written(EV_KIND_STEP_REFUSED), 0);
    CHECK_EQ_I64(test, hostsim_replay(&club_sim_host, &report), EVREPLAY_SAME);
}

static void t_staff_and_strangers_get_the_404_of_no_case(ctest_t *test) {
    porter_client *unknown;
    CHECK(test, club_files_ready());
    CHECK(test, made());
    unknown = club_files_export(CLUB_FILES_OWNER, club_files_case + 1u);
    CHECK(test, same_no(club_files_export(CLUB_FILES_STAFF, club_files_case), unknown));
    CHECK(test, same_no(club_files_export(CLUB_FILES_STRANGER, club_files_case), unknown));
    CHECK(test, same_no(club_files_export(CLUB_FILES_STAFF, club_files_case + 1u), unknown));
}

static void t_a_restart_asks_an_owner_to_make_it_again(ctest_t *test) {
    CHECK(test, club_files_ready());
    CHECK(test, made());
    CHECK(test, club_sim_stopped());
    CHECK(test, club_files_again());
    CHECK_EQ_U64(test, porter_status(club_files_export(CLUB_FILES_OWNER, club_files_case)), CONFLICT);
    CHECK_EQ_U64(test, porter_status(club_files_export(CLUB_FILES_STAFF, club_files_case)), MEDIA_STATUS_NOT_FOUND);
    CHECK(test, made());
    CHECK_EQ_U64(test, porter_status(club_files_export(CLUB_FILES_OWNER, club_files_case)), MEDIA_STATUS_OK);
}

static void t_erasing_the_case_removes_its_export(ctest_t *test) {
    CHECK(test, club_files_ready());
    CHECK(test, made());
    CHECK(test, club_files_erase());
    CHECK(test, club_files_settled());
    CHECK_EQ_U64(test, porter_status(club_files_export(CLUB_FILES_OWNER, club_files_case)), MEDIA_STATUS_NOT_FOUND);
    CHECK(test, row() == NULL);
    CHECK_EQ_U64(test, club_files_exports_kept(), 0);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, written(CASES_EXPORT_DROP), 1);
}

static void t_an_export_is_gone_within_a_day(ctest_t *test) {
    CHECK(test, club_files_ready());
    CHECK(test, made());
    for (uint32_t hour = 0; hour < HOURS; hour++) {
        hostsim_advance(&club_sim_host, HOUR_MS);
        CHECK_EQ_I64(test, hostsim_turn(&club_sim_host), HOSTSIM_RUNNING);
    }
    CHECK(test, row() == NULL);
    CHECK_EQ_U64(test, club_files_exports_kept(), 0);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, written(CASES_EXPORT_DROP), 1);
}

static size_t log_size(void) {
    ports_kfs_t files = hostsim_files(&club_sim_host, HOSTSIM_PLACE_DATA);
    size_t bytes = 0;
    if (files.ops->read_all(files.ctx, core_str_from_cstr("events.raw"), log_bytes, sizeof log_bytes, &bytes) != PORTS_KFS_OK) return 0;
    return bytes;
}

static bool log_has(size_t from, size_t end, const char *wanted) {
    size_t length = strlen(wanted);
    for (size_t place = from; place + length <= end; place++) {
        if (log_bytes[place] == wanted[0] && memcmp(log_bytes + place, wanted, length) == 0) return true;
    }
    return false;
}

static bool fill_guest(void) {
    static char rest[TEXT_BYTES];
    uint32_t bytes = 0;
    const cases_people *people = NULL;
    if (!club_files_tool("cases", "\"action\":\"set_person\",\"alias\":\"guest-a\",\"description\":\"red jacket\",\"contacts\":\"contact-7391\"")) {
        return false;
    }
    people = hostsim_state(&club_sim_host, CLUB_HOUSE, "cases.people", &bytes);
    if (people == NULL || bytes != sizeof *people || people->count != 1u) return false;
    (void)snprintf(rest, sizeof rest, ",\"profile\":%u,\"role\":\"subject\"", (unsigned)people->profiles[0].profile);
    return club_files_case_tool("role", rest);
}

enum { KNOWN = 3 };

static const char *const known[KNOWN] = {"contact-7391", "caller02@example.org", "staff-a"};

static uint32_t known_in_log(size_t from, size_t end) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < KNOWN; index++) found += log_has(from, end, known[index]) ? 1u : 0u;
    return found;
}

static void check_nothing_known(ctest_t *test, const char *body) {
    CHECK(test, strstr(body, "alias: guest-a\n") != NULL);
    CHECK(test, strstr(body, "Contacts: kept in the tools, left out here\n") != NULL);
    CHECK(test, strstr(body, "@") == NULL);
    for (uint32_t index = 0; index < KNOWN; index++) CHECK(test, strstr(body, known[index]) == NULL);
}

static void t_contacts_and_emails_are_in_no_export_and_no_new_record(ctest_t *test) {
    size_t before = 0;
    size_t after = 0;
    CHECK(test, club_files_ready());
    CHECK(test, fill_guest());
    before = log_size();
    CHECK_EQ_U64(test, known_in_log(0, before), KNOWN);
    CHECK(test, made());
    check_nothing_known(test, body_of(club_files_export(CLUB_FILES_OWNER, club_files_case)));
    CHECK(test, club_sim_stopped());
    after = log_size();
    CHECK(test, after > before);
    CHECK_EQ_U64(test, known_in_log(before, after), 0);
    CHECK(test, !log_has(0, after, "CASE EXPORT"));
    CHECK(test, !log_has(before, after, "red jacket"));
}

static void t_an_owner_lost_right_after_the_call_leaves_no_file(ctest_t *test) {
    static char arguments[TEXT_BYTES];
    CHECK(test, club_files_ready());
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"export\",\"case\":%u", (unsigned)club_files_case);
    CHECK(test, club_sim_tool("cases", arguments) != 0u);
    CHECK(test, club_sim_tool("people", "\"action\":\"update\",\"person\":1,\"email\":\"\"") != 0u);
    CHECK(test, club_files_settled());
    club_sim_host.client_count = 0;
    CHECK(test, row() == NULL);
    CHECK_EQ_U64(test, club_files_exports_kept(), 0);
    CHECK_EQ_U64(test, porter_status(club_files_export(CLUB_FILES_OWNER, club_files_case)), MEDIA_STATUS_NOT_FOUND);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, written(CASES_EXPORT_WRITTEN), 1);
    CHECK_EQ_U64(test, written(CASES_EXPORT_DROP), 1);
}

CTEST_SUITE("club_export", {"an_owner_makes_and_downloads_an_export", t_an_owner_makes_and_downloads_an_export},
            {"staff_and_strangers_get_the_404_of_no_case", t_staff_and_strangers_get_the_404_of_no_case},
            {"a_restart_asks_an_owner_to_make_it_again", t_a_restart_asks_an_owner_to_make_it_again},
            {"erasing_the_case_removes_its_export", t_erasing_the_case_removes_its_export},
            {"an_export_is_gone_within_a_day", t_an_export_is_gone_within_a_day},
            {"contacts_and_emails_are_in_no_export_and_no_new_record", t_contacts_and_emails_are_in_no_export_and_no_new_record},
            {"an_owner_lost_right_after_the_call_leaves_no_file", t_an_owner_lost_right_after_the_call_leaves_no_file})
