#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_house.h"
#include "apps/club/app/tests/club_files.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"

enum { HOUSE_NUMBER = CLUB_HOUSE + 1, NOBODY = 2000000001, STAGE_TURNS = 20, SLOW_BYTES = 300 };

static uint32_t written(uint16_t kind) {
    return club_sim_walk(&club_sim_walked) ? walk_kit_kinds(&club_sim_walked, HOUSE_NUMBER, kind) : UINT32_MAX;
}

static uint32_t recorded(void) {
    const cases_media_book *book = club_files_book();
    return book == NULL ? UINT32_MAX : book->count;
}

static bool same_no(porter_client *one, porter_client *other) {
    if (porter_status(one) != MEDIA_STATUS_NOT_FOUND || one->out_len != other->out_len) return false;
    return memcmp(porter_out(one), porter_out(other), one->out_len) == 0;
}

static void t_a_photo_goes_up_and_down_and_is_erased(ctest_t *test) {
    evreplay_report report = {0};
    uint32_t media = 0;
    CHECK(test, club_files_ready());
    media = club_files_stored(CLUB_FILES_OWNER);
    CHECK(test, media != 0u);
    CHECK_EQ_U64(test, recorded(), 1);
    CHECK(test, club_files_whole(club_files_get(CLUB_FILES_OWNER, media)));
    CHECK(test, club_files_whole(club_files_get(CLUB_FILES_STAFF, media)));
    CHECK_EQ_U64(test, mediakit_count().finals, 1);
    CHECK(test, club_files_erase());
    CHECK(test, club_files_settled());
    CHECK_EQ_U64(test, mediakit_count().finals, 0);
    CHECK_EQ_U64(test, porter_status(club_files_get(CLUB_FILES_OWNER, media)), MEDIA_STATUS_NOT_FOUND);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, written(CASES_MEDIA_SET), 1);
    CHECK_EQ_U64(test, written(EV_KIND_STEP_REFUSED), 0);
    CHECK_EQ_I64(test, hostsim_replay(&club_sim_host, &report), EVREPLAY_SAME);
}

static void t_every_no_is_the_same_answer(ctest_t *test) {
    porter_client *unknown;
    uint32_t media = 0;
    CHECK(test, club_files_ready());
    media = club_files_stored(CLUB_FILES_OWNER);
    CHECK(test, media != 0u);
    unknown = club_files_get(CLUB_FILES_OWNER, NOBODY);
    CHECK(test, same_no(club_files_get(CLUB_FILES_STRANGER, media), unknown));
    CHECK(test, same_no(club_files_get(CLUB_FILES_STRANGER, NOBODY), unknown));
    unknown = club_files_get(CLUB_FILES_OWNER, NOBODY);
    CHECK(test, club_files_whole(club_files_get(CLUB_FILES_STAFF, media)));
    CHECK(test, club_files_case_tool("revoke", ",\"person\":2"));
    CHECK(test, same_no(club_files_get(CLUB_FILES_STAFF, media), unknown));
}

static void t_a_case_that_is_not_yours_takes_no_upload(ctest_t *test) {
    CHECK(test, club_files_ready());
    CHECK_EQ_U64(test, porter_status(club_files_open(CLUB_FILES_STRANGER, club_files_case)), MEDIA_STATUS_NOT_FOUND);
    CHECK_EQ_U64(test, porter_status(club_files_open(CLUB_FILES_OWNER, NOBODY)), MEDIA_STATUS_NOT_FOUND);
    CHECK_EQ_U64(test, recorded(), 0);
    CHECK_EQ_U64(test, mediakit_count().stagings + mediakit_count().finals, 0);
}

static void t_a_restart_ends_an_open_upload_on_both_sides(ctest_t *test) {
    uint32_t upload = 0;
    CHECK(test, club_files_ready());
    upload = porter_number(club_files_open(CLUB_FILES_OWNER, club_files_case), "\"upload\":");
    CHECK_EQ_U64(test, porter_status(club_files_part(CLUB_FILES_OWNER, upload)), MEDIA_STATUS_OK);
    CHECK_EQ_U64(test, mediakit_count().stagings, 1);
    CHECK(test, club_sim_stopped());
    CHECK(test, club_files_again());
    CHECK_EQ_U64(test, mediakit_count().stagings, 0);
    CHECK_EQ_U64(test, porter_status(club_files_done(CLUB_FILES_OWNER, upload)), MEDIA_STATUS_NOT_FOUND);
    CHECK_EQ_U64(test, recorded(), 0);
    CHECK(test, club_files_stored(CLUB_FILES_OWNER) != 0u);
    CHECK_EQ_U64(test, recorded(), 1);
}

static void t_switched_off_the_files_stay_and_the_log_opens(ctest_t *test) {
    uint32_t media = 0;
    uint32_t upload = 0;
    CHECK(test, club_files_ready());
    media = club_files_stored(CLUB_FILES_OWNER);
    upload = porter_number(club_files_open(CLUB_FILES_OWNER, club_files_case), "\"upload\":");
    CHECK_EQ_U64(test, porter_status(club_files_part(CLUB_FILES_OWNER, upload)), MEDIA_STATUS_OK);
    CHECK(test, club_sim_stopped());
    CHECK(test, club_files_switched_off());
    CHECK(test, club_files_case_tool("get", ""));
    CHECK(test, club_files_settled());
    CHECK_EQ_U64(test, recorded(), 1);
    CHECK_EQ_U64(test, mediakit_count().finals, 1);
    CHECK(test, club_sim_stopped());
    CHECK(test, club_files_switched_on());
    CHECK(test, club_files_whole(club_files_get(CLUB_FILES_OWNER, media)));
    CHECK_EQ_U64(test, mediakit_count().stagings, 0);
}

static void t_a_case_erased_while_switched_off_loses_its_files_later(ctest_t *test) {
    CHECK(test, club_files_ready());
    CHECK(test, club_files_stored(CLUB_FILES_OWNER) != 0u);
    CHECK(test, club_sim_stopped());
    CHECK(test, club_files_switched_off());
    CHECK(test, club_files_erase());
    CHECK(test, club_files_settled());
    CHECK_EQ_U64(test, mediakit_count().finals, 1);
    CHECK(test, club_sim_stopped());
    CHECK(test, club_files_switched_on());
    CHECK(test, club_files_settled());
    CHECK_EQ_U64(test, mediakit_count().finals, 0);
}

static void t_the_same_photo_twice_is_one_file_and_two_records(ctest_t *test) {
    uint32_t media = 0;
    CHECK(test, club_files_ready());
    CHECK(test, club_files_stored(CLUB_FILES_OWNER) != 0u);
    media = club_files_stored(CLUB_FILES_OWNER);
    CHECK(test, media != 0u);
    CHECK_EQ_U64(test, recorded(), 2);
    CHECK_EQ_U64(test, mediakit_count().finals, 1);
    CHECK(test, club_sim_stopped());
    CHECK(test, club_files_again());
    CHECK(test, club_files_whole(club_files_get(CLUB_FILES_OWNER, media)));
}

static uint32_t opened(void) {
    uint32_t upload = porter_number(club_files_open(CLUB_FILES_OWNER, club_files_case), "\"upload\":");
    return porter_status(club_files_part(CLUB_FILES_OWNER, upload)) == MEDIA_STATUS_OK ? upload : 0;
}

static uint32_t kept_files(void) {
    mediakit_census count = mediakit_count();
    return count.stagings + count.finals;
}

static void t_an_erased_case_without_files_keeps_nothing_after_done(ctest_t *test) {
    uint32_t upload = 0;
    CHECK(test, club_files_ready());
    upload = opened();
    CHECK(test, upload != 0u);
    CHECK_EQ_U64(test, kept_files(), 1);
    CHECK(test, club_files_erase());
    CHECK_EQ_U64(test, porter_status(club_files_done(CLUB_FILES_OWNER, upload)), MEDIA_STATUS_NOT_FOUND);
    CHECK_EQ_U64(test, kept_files(), 0);
    CHECK_EQ_U64(test, recorded(), 0);
}

static void t_an_erased_case_without_done_keeps_parts_an_hour_at_most(ctest_t *test) {
    CHECK(test, club_files_ready());
    CHECK(test, opened() != 0u);
    CHECK(test, club_files_erase());
    CHECK(test, club_files_settled());
    CHECK_EQ_U64(test, kept_files(), 1);
    hostsim_advance(&club_sim_host, MBOOK_UPLOAD_MS);
    CHECK(test, club_files_settled());
    CHECK_EQ_U64(test, kept_files(), 0);
    CHECK_EQ_U64(test, recorded(), 0);
}

static bool storing(void) {
    for (uint32_t turn = 0; turn < STAGE_TURNS; turn++) {
        if (mbook_upload_at(&club_sim_host.memory.media.server.uploads, MBOOK_STAGE_STORING) != MBOOK_NONE) return true;
        if (!club_files_turn()) return false;
    }
    return false;
}

static void t_a_photo_being_stored_again_goes_with_its_case(ctest_t *test) {
    porter_client *client;
    uint32_t upload = 0;
    CHECK(test, club_files_ready());
    CHECK(test, club_files_stored(CLUB_FILES_OWNER) != 0u);
    upload = opened();
    CHECK_EQ_U64(test, kept_files(), 2);
    client = club_files_done_begun(CLUB_FILES_OWNER, upload);
    CHECK(test, storing());
    CHECK(test, club_files_erase());
    CHECK(test, club_files_settled());
    CHECK_EQ_U64(test, porter_status(client), MEDIA_STATUS_NOT_FOUND);
    CHECK_EQ_U64(test, kept_files(), 0);
}

static porter_client *slow_ones(uint32_t media) {
    porter_client *first = NULL;
    for (uint32_t index = 0; index < MSERVE_PERSON_CONNECTIONS; index++) {
        porter_client *slow = club_files_get_begun(CLUB_FILES_OWNER, media);
        if (slow == NULL) return NULL;
        slow->window = SLOW_BYTES;
        first = first == NULL ? slow : first;
    }
    for (uint32_t turn = 0; turn < MSERVE_PERSON_CONNECTIONS; turn++) {
        if (!club_files_turn()) return NULL;
    }
    return first;
}

static uint32_t closed_of(const porter_client *first) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < MSERVE_PERSON_CONNECTIONS; index++) count += first[index].closed ? 1u : 0u;
    return count;
}

static void t_one_person_cannot_keep_the_others_out(ctest_t *test) {
    const porter_client *slow;
    uint32_t media = 0;
    CHECK(test, club_files_ready());
    media = club_files_stored(CLUB_FILES_OWNER);
    slow = slow_ones(media);
    CHECK(test, slow != NULL);
    CHECK_EQ_U64(test, porter_status(club_files_get(CLUB_FILES_OWNER, media)), MEDIA_STATUS_TRY_AGAIN);
    CHECK(test, club_files_whole(club_files_get(CLUB_FILES_STAFF, media)));
    CHECK_EQ_U64(test, closed_of(slow), 0);
    CHECK(test, club_files_settled());
    CHECK(test, club_files_settled());
    CHECK_EQ_U64(test, closed_of(slow), MSERVE_PERSON_CONNECTIONS);
}

CTEST_SUITE("club_files",
            {"one_person_cannot_keep_the_others_out", t_one_person_cannot_keep_the_others_out},
            {"an_erased_case_without_files_keeps_nothing_after_done", t_an_erased_case_without_files_keeps_nothing_after_done},
            {"an_erased_case_without_done_keeps_parts_an_hour_at_most", t_an_erased_case_without_done_keeps_parts_an_hour_at_most},
            {"a_photo_being_stored_again_goes_with_its_case", t_a_photo_being_stored_again_goes_with_its_case},
            {"a_photo_goes_up_and_down_and_is_erased", t_a_photo_goes_up_and_down_and_is_erased},
            {"every_no_is_the_same_answer", t_every_no_is_the_same_answer},
            {"a_case_that_is_not_yours_takes_no_upload", t_a_case_that_is_not_yours_takes_no_upload},
            {"a_restart_ends_an_open_upload_on_both_sides", t_a_restart_ends_an_open_upload_on_both_sides},
            {"switched_off_the_files_stay_and_the_log_opens", t_switched_off_the_files_stay_and_the_log_opens},
            {"a_case_erased_while_switched_off_loses_its_files_later", t_a_case_erased_while_switched_off_loses_its_files_later},
            {"the_same_photo_twice_is_one_file_and_two_records", t_the_same_photo_twice_is_one_file_and_two_records})
