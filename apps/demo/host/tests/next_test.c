#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/file/demo_b_so_bytes.h"
#include "apps/demo/file/demo_other_so_bytes.h"
#include "apps/demo/host/tests/next_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

enum { LOOK = ROOTLOAD_LOOK_MS, KEEP = ROOTPLAN_KEEP_MS };

static order_kit_file file_a(uint32_t number) {
    return (order_kit_file){.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = number};
}

static order_kit_file file_b(uint32_t number) {
    return (order_kit_file){.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = number};
}

static order_kit_file file_other(uint32_t number) {
    return (order_kit_file){.bytes = demo_other_so_bytes, .size = demo_other_so_bytes_len, .number = number};
}

static bool answer_is(rootanswer_state state, uint64_t number, uint64_t tries) {
    const rootanswer *answer = next_kit_answer();
    return answer->state == state && answer->number == number && answer->tries == tries;
}

static bool names(order_kit_file file) {
    return order_kit_give(file) && strcmp(next_kit_answer()->running, order_kit_hex) == 0;
}

static bool started_with_a(void) {
    return order_kit_give(file_a(1)) && strcmp(next_kit_start(), "started") == 0 && next_kit_look(LOOK) == ROOTSWAP_NOTHING;
}

static bool exchanged_for_b(void) {
    return started_with_a() && order_kit_give(file_b(2)) && next_kit_switch(2 * LOOK) && next_kit_look(3 * LOOK) == ROOTSWAP_NOTHING;
}

static void t_the_first_application_is_kept_at_once(ctest_t *test) {
    CHECK(test, started_with_a());
    CHECK(test, answer_is(ROOTANSWER_KEPT, 1, 0));
    CHECK(test, names(file_a(1)));
}

static bool looked_and(uint64_t now_ms, rootanswer_state state) {
    return next_kit_look(now_ms) == ROOTSWAP_NOTHING && answer_is(state, 2, 0);
}

static bool begun_and_ended(uint64_t now_ms, rootswap_ended how) {
    if (!next_kit_begin(now_ms) || !next_kit_settle(now_ms, &how)) return false;
    next_kit_end(how);
    return true;
}

static bool found_b(uint32_t number, uint64_t now_ms) {
    return order_kit_give(file_b(number)) && next_kit_look(now_ms) == ROOTSWAP_FOUND;
}

static bool place_is(uint64_t offset, order_kit_file file) {
    const rootanswer_place *place = &next_kit_answer()->place;
    return place->offset == offset && (offset == 0 || (order_kit_give(file) && strcmp(place->digest, order_kit_hex) == 0));
}

static bool switched(uint64_t now_ms) {
    if (!begun_and_ended(now_ms, (rootswap_ended){.end = ROOTSWAP_SWITCHED, .sentence = ""})) return false;
    return answer_is(ROOTANSWER_SERVING, 2, 0) && place_is(next_kit_place.offset, file_b(2));
}

static bool b_is_kept(void) {
    return names(file_b(2)) && place_is(next_kit_place.offset, file_b(2));
}

static void t_the_new_one_is_kept_after_sixty_seconds(ctest_t *test) {
    CHECK(test, started_with_a() && order_kit_give(file_b(2)));
    CHECK_EQ_I64(test, next_kit_look(2 * LOOK), ROOTSWAP_FOUND);
    CHECK(test, answer_is(ROOTANSWER_TRYING, 2, 0) && switched(2 * LOOK));
    CHECK(test, looked_and(3 * LOOK, ROOTANSWER_SERVING) && names(file_a(1)));
    CHECK(test, looked_and(2 * LOOK + KEEP, ROOTANSWER_SERVING));
    CHECK(test, looked_and(3 * LOOK + KEEP, ROOTANSWER_KEPT) && b_is_kept());
}

static void t_another_order_waits_sixty_seconds(ctest_t *test) {
    CHECK(test, exchanged_for_b() && order_kit_give(file_other(3)));
    CHECK_EQ_I64(test, next_kit_look(4 * LOOK), ROOTSWAP_NOTHING);
    CHECK(test, answer_is(ROOTANSWER_SERVING, 2, 0));
    CHECK_EQ_I64(test, next_kit_look(3 * LOOK + KEEP), ROOTSWAP_NOTHING);
    CHECK(test, answer_is(ROOTANSWER_REFUSED, 3, 0));
    CHECK_EQ_STR(test, next_kit_answer()->sentence, "the application is refused: it was built for the boundary 2, this program has 1");
    CHECK(test, names(file_b(2)) && next_kit_runs(file_b(2)));
}

static void t_the_way_back_does_not_wait(ctest_t *test) {
    CHECK(test, exchanged_for_b() && order_kit_give(file_a(3)));
    CHECK(test, next_kit_switch(4 * LOOK) && next_kit_look(5 * LOOK) == ROOTSWAP_NOTHING);
    CHECK(test, answer_is(ROOTANSWER_KEPT, 3, 0) && next_kit_runs(file_a(3)) && names(file_a(3)));
}

static bool settled_back(uint64_t now_ms) {
    const rootswap_ended how = {.end = ROOTSWAP_BACK, .wanted = true, .sentence = ""};
    if (!next_kit_settle(now_ms, &how)) return false;
    next_kit_end(how);
    return true;
}

static void t_the_way_back_ends_the_wait_for_ready(ctest_t *test) {
    CHECK(test, started_with_a() && order_kit_give(file_b(2)));
    CHECK_EQ_I64(test, next_kit_look(2 * LOOK), ROOTSWAP_FOUND);
    CHECK(test, next_kit_begin(2 * LOOK) && !next_kit_wants_back(3 * LOOK));
    CHECK(test, order_kit_give(file_a(3)) && next_kit_wants_back(4 * LOOK));
    CHECK(test, settled_back(4 * LOOK));
    CHECK(test, answer_is(ROOTANSWER_KEPT, 3, 0) && next_kit_runs(file_a(3)));
}

static bool another_file_comes_and_goes(void) {
    static rootload passing;
    const rootload_place place = {.folder = order_kit_folder, .own_allowed = true};
    return order_kit_give(file_a(3)) && rootload_ordered(&passing, &place) && rootload_close(&passing);
}

static void t_a_failed_one_is_answered_and_not_tried_again(ctest_t *test) {
    CHECK(test, started_with_a() && order_kit_give(file_b(2)));
    CHECK_EQ_I64(test, next_kit_look(2 * LOOK), ROOTSWAP_FOUND);
    CHECK(test, begun_and_ended(2 * LOOK, (rootswap_ended){.end = ROOTSWAP_BACK, .sentence = "it did not start"}));
    CHECK(test, answer_is(ROOTANSWER_REFUSED, 2, 0));
    CHECK_EQ_STR(test, next_kit_answer()->sentence, "it did not start");
    CHECK_EQ_I64(test, next_kit_look(4 * LOOK), ROOTSWAP_NOTHING);
    CHECK(test, another_file_comes_and_goes());
    CHECK(test, order_kit_give(file_b(3)) && next_kit_look(5 * LOOK) == ROOTSWAP_FOUND);
}

static bool starts_again_with(order_kit_file file) {
    return strcmp(next_kit_start_again(), "started") == 0 && next_kit_runs(file) && next_kit_counts();
}

static bool is_refused_after_two_ends(void) {
    if (!order_kit_give(file_b(2)) || next_kit_look(LOOK) != ROOTSWAP_NOTHING || !answer_is(ROOTANSWER_REFUSED, 2, 2)) return false;
    return strcmp(next_kit_answer()->sentence, "the program ended twice with this application") == 0;
}

static void t_after_two_ends_the_order_is_refused(ctest_t *test) {
    CHECK(test, exchanged_for_b());
    CHECK(test, starts_again_with(file_b(2)) && answer_is(ROOTANSWER_SERVING, 2, 1));
    CHECK(test, starts_again_with(file_a(1)) && is_refused_after_two_ends());
    CHECK(test, starts_again_with(file_a(1)) && is_refused_after_two_ends());
}

static bool found_b_and_ended(void) {
    return order_kit_give(file_b(2)) && next_kit_look(2 * LOOK) == ROOTSWAP_FOUND;
}

static void t_after_two_ends_before_it_served_the_order_is_refused(ctest_t *test) {
    CHECK(test, started_with_a() && found_b_and_ended());
    CHECK(test, starts_again_with(file_a(1)) && found_b_and_ended() && answer_is(ROOTANSWER_TRYING, 2, 1));
    CHECK(test, starts_again_with(file_a(1)) && is_refused_after_two_ends());
}

static bool stops_and_goes_on_with_b(void) {
    return next_kit_stop(3 * LOOK) && starts_again_with(file_b(2)) && answer_is(ROOTANSWER_SERVING, 2, 0);
}

static void t_a_stop_goes_on_with_the_new_one(ctest_t *test) {
    CHECK(test, exchanged_for_b() && stops_and_goes_on_with_b());
    CHECK(test, stops_and_goes_on_with_b() && stops_and_goes_on_with_b());
}

static void t_the_sixty_seconds_begin_anew_after_a_stop(ctest_t *test) {
    CHECK(test, exchanged_for_b() && stops_and_goes_on_with_b());
    CHECK(test, order_kit_give(file_b(2)) && looked_and(LOOK, ROOTANSWER_SERVING) && names(file_a(1)));
    CHECK(test, order_kit_give(file_b(2)) && looked_and(KEEP, ROOTANSWER_SERVING));
    CHECK(test, looked_and(LOOK + KEEP, ROOTANSWER_KEPT) && names(file_b(2)));
}

static void t_a_stop_goes_on_with_the_new_one_when_another_is_ordered(ctest_t *test) {
    CHECK(test, exchanged_for_b() && order_kit_give(file_other(3)) && next_kit_stop(3 * LOOK));
    CHECK(test, starts_again_with(file_b(2)) && order_kit_give(file_other(3)));
    CHECK(test, looked_and(LOOK, ROOTANSWER_SERVING));
    CHECK_EQ_I64(test, next_kit_look(LOOK + KEEP), ROOTSWAP_NOTHING);
    CHECK(test, answer_is(ROOTANSWER_REFUSED, 3, 0) && names(file_b(2)) && next_kit_runs(file_b(2)));
}

static void t_a_new_one_that_is_gone_gives_way_to_the_one_before(ctest_t *test) {
    CHECK(test, exchanged_for_b() && next_kit_stop(3 * LOOK) && order_kit_give_without_file(file_b(2)));
    CHECK_EQ_STR(test, next_kit_start_again(), "started");
    CHECK(test, next_kit_runs(file_a(1)));
}

static bool b_is(uint64_t now_ms, rootanswer_state state, uint64_t tries) {
    return order_kit_give(file_b(2)) && next_kit_look(now_ms) == ROOTSWAP_NOTHING && answer_is(state, 2, tries);
}

static bool b_goes_on(void) {
    return strcmp(next_kit_start_again(), "started") == 0 && next_kit_runs(file_b(2)) && next_kit_counts();
}

static void t_a_refused_way_back_goes_on_with_the_new_one(ctest_t *test) {
    CHECK(test, exchanged_for_b() && order_kit_give(file_a(3)));
    CHECK_EQ_I64(test, next_kit_look(4 * LOOK), ROOTSWAP_FOUND);
    next_kit_end((rootswap_ended){.end = ROOTSWAP_REFUSED, .sentence = "no quiet moment for the new application"});
    CHECK(test, next_kit_look(5 * LOOK) == ROOTSWAP_NOTHING && answer_is(ROOTANSWER_REFUSED, 3, 0));
    CHECK(test, next_kit_stop(6 * LOOK) && b_goes_on());
    CHECK(test, order_kit_give(file_a(3)) && next_kit_look(LOOK) == ROOTSWAP_NOTHING && answer_is(ROOTANSWER_REFUSED, 3, 0));
}

static bool b_serves_and_is_kept(void) {
    if (!b_is(LOOK, ROOTANSWER_SERVING, 0) || !names(file_a(1))) return false;
    return b_is(2 * LOOK + KEEP, ROOTANSWER_KEPT, 0) && names(file_b(2));
}

static void t_what_waits_for_a_start_is_taken_by_it(ctest_t *test) {
    CHECK(test, started_with_a() && found_b(2, 2 * LOOK));
    next_kit_end((rootswap_ended){.end = ROOTSWAP_AT_START, .sentence = "at a start"});
    CHECK(test, order_kit_give(file_b(2)) && looked_and(3 * LOOK, ROOTANSWER_WAITS) && next_kit_runs(file_a(1)));
    CHECK(test, next_kit_stop(4 * LOOK) && b_goes_on());
    CHECK(test, b_serves_and_is_kept());
}

static void t_a_way_back_that_is_killed_goes_on_with_the_new_one(ctest_t *test) {
    CHECK(test, exchanged_for_b() && order_kit_give(file_a(3)));
    CHECK_EQ_I64(test, next_kit_look(4 * LOOK), ROOTSWAP_FOUND);
    CHECK(test, answer_is(ROOTANSWER_TRYING, 3, 0) && b_goes_on());
}

static void t_a_way_back_without_its_file_goes_on_with_the_new_one(ctest_t *test) {
    CHECK(test, exchanged_for_b() && order_kit_give_without_file(file_a(3)));
    CHECK_EQ_I64(test, next_kit_look(4 * LOOK), ROOTSWAP_NOTHING);
    CHECK(test, answer_is(ROOTANSWER_REFUSED, 3, 0) && next_kit_stop(5 * LOOK) && b_goes_on());
}

static void t_a_start_that_cannot_be_counted_goes_on(ctest_t *test) {
    CHECK(test, exchanged_for_b() && next_kit_stop(3 * LOOK));
    CHECK_EQ_STR(test, next_kit_start_again(), "started");
    CHECK(test, next_kit_let_write(false) && !next_kit_counts());
    CHECK(test, next_kit_let_write(true) && starts_again_with(file_b(2)) && answer_is(ROOTANSWER_SERVING, 2, 0));
}

static void t_the_answer_says_how_many_records_are_skipped(ctest_t *test) {
    CHECK(test, started_with_a());
    next_kit_skipped = 12;
    CHECK(test, next_kit_look(2 * LOOK) == ROOTSWAP_NOTHING && next_kit_answer()->skipped == 12);
    next_kit_skipped = 0;
    CHECK(test, next_kit_look(3 * LOOK) == ROOTSWAP_NOTHING && next_kit_answer()->skipped == 0);
}

static void t_an_answer_that_cannot_be_written_stops_the_exchange(ctest_t *test) {
    CHECK(test, started_with_a() && order_kit_give(file_b(2)));
    CHECK(test, next_kit_let_write(false));
    CHECK_EQ_I64(test, next_kit_look(2 * LOOK), ROOTSWAP_NOTHING);
    CHECK_EQ_STR(test, next_kit.plan.answer.sentence, "its answer cannot be written into the data directory");
    CHECK(test, next_kit_let_write(true) && found_b(3, 3 * LOOK));
    CHECK(test, next_kit_let_write(false) && !next_kit_begin(3 * LOOK));
    CHECK(test, next_kit_let_write(true) && next_kit_begin(3 * LOOK));
}

static bool begun_is(uint64_t offset) {
    const rootswap_port port = rootload_next_port(&next_kit);
    evhost_left left = {.place = {.offset = 0}};
    bool begun = port.begun(port.context, &left);
    return begun == (offset > 0) && left.place.offset == offset && next_kit_answer()->begun.offset == offset;
}

static bool begun_with_b(void) {
    return started_with_a() && found_b(2, 2 * LOOK) && begun_is(0) && next_kit_begin(2 * LOOK) && begun_is(next_kit_place.offset);
}

static void t_the_place_stays_until_it_is_settled(ctest_t *test) {
    CHECK(test, begun_with_b());
    CHECK_EQ_STR(test, next_kit_start_again(), "started");
    CHECK(test, next_kit_runs(file_a(1)) && begun_is(next_kit_place.offset));
    CHECK(test, next_kit_let_write(false) && !next_kit_settle(LOOK, NULL));
    CHECK(test, next_kit_let_write(true) && begun_is(next_kit_place.offset));
    CHECK(test, next_kit_settle(LOOK, NULL) && begun_is(0));
}

static bool begun_by(order_kit_file file) {
    const rootswap_port port = rootload_next_port(&next_kit);
    evhost_left left;
    uint8_t digest[SHA256_BYTES];
    return port.begun(port.context, &left) && sha256_of(file.bytes, file.size, digest) && memcmp(left.digest, digest, sizeof digest) == 0;
}

static void t_the_place_names_the_new_application(ctest_t *test) {
    CHECK(test, begun_with_b() && begun_by(file_b(2)));
    CHECK_EQ_STR(test, next_kit_start_again(), "started");
    CHECK(test, begun_by(file_b(2)) && !begun_by(file_a(1)));
}

static bool is_marked(void) {
    static char path[ROOTLOAD_SENTENCE_BYTES * 4];
    struct stat found;
    (void)snprintf(path, sizeof path, "%s/application.try", order_kit_folder);
    return stat(path, &found) == 0;
}

static void t_a_stop_is_not_counted_as_a_try(ctest_t *test) {
    CHECK(test, exchanged_for_b() && is_marked() && next_kit_stop(3 * LOOK));
    CHECK(test, answer_is(ROOTANSWER_SERVING, 2, 0) && !is_marked() && next_kit_stop(3 * LOOK));
}

static void t_a_stop_in_an_exchange_keeps_the_place(ctest_t *test) {
    CHECK(test, begun_with_b() && next_kit_stop(2 * LOOK));
    CHECK(test, answer_is(ROOTANSWER_TRYING, 2, 0) && !is_marked() && begun_is(next_kit_place.offset));
}

static void t_a_stop_takes_back_only_its_own_try(ctest_t *test) {
    CHECK(test, exchanged_for_b());
    CHECK(test, starts_again_with(file_b(2)) && next_kit_stop(LOOK) && answer_is(ROOTANSWER_SERVING, 2, 1));
    CHECK(test, starts_again_with(file_b(2)) && !next_kit_instead() && next_kit_stop(LOOK) && answer_is(ROOTANSWER_SERVING, 2, 1));
}

static bool starts_not_because(const char *text, size_t length, const char *sentence) {
    return order_kit_put("application", text, length) && strstr(next_kit_start_again(), sentence) != NULL;
}

static void t_an_answer_file_that_is_not_whole_stops_the_start(ctest_t *test) {
    static const char LONG[ROOTANSWER_TEXT_BYTES * 2] = "application 1\n";
    static const char HALF[] = "application 1\nrunning none\nnumber 2\n";
    CHECK(test, started_with_a());
    CHECK(test, starts_not_because(HALF, sizeof HALF - 1u, "damaged") && starts_not_because("", 0, "damaged"));
    CHECK(test, starts_not_because(LONG, sizeof LONG, "damaged"));
}

static void t_an_answer_file_that_cannot_be_read_stops_the_start(ctest_t *test) {
    static char path[ROOTLOAD_SENTENCE_BYTES * 4];
    CHECK(test, started_with_a());
    (void)snprintf(path, sizeof path, "%s/application", order_kit_folder);
    CHECK(test, chmod(path, 0) == 0);
    CHECK_EQ_STR(test, next_kit_start_again(), "the file application in the data directory cannot be read");
    CHECK(test, chmod(path, S_IRUSR | S_IWUSR) == 0);
    CHECK_EQ_STR(test, next_kit_start_again(), "started");
}

static bool b_runs_instead(void) {
    return order_kit_give(file_b(2)) && next_kit_instead() && next_kit_runs(file_b(2));
}

static void t_the_ordered_one_runs_when_the_one_before_cannot(ctest_t *test) {
    CHECK(test, started_with_a() && found_b_and_ended());
    CHECK(test, starts_again_with(file_a(1)) && b_runs_instead());
    CHECK(test, b_is(LOOK, ROOTANSWER_SERVING, 1) && names(file_a(1)));
    CHECK(test, b_is(2 * LOOK + KEEP, ROOTANSWER_KEPT, 1) && names(file_b(2)));
}

static void t_nothing_else_runs_when_the_order_names_the_one_before(ctest_t *test) {
    CHECK(test, started_with_a());
    CHECK_EQ_STR(test, next_kit_start_again(), "started");
    CHECK(test, !next_kit_instead() && next_kit_runs(file_a(1)));
}

static void t_a_file_that_is_gone_gives_way_to_the_order(ctest_t *test) {
    static const char LOST[] = "application 1\nrunning 00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\n"
                               "served none\nnumber 1\ntries 0\nends 0\nbegun none\nplace none\nstate kept\nskipped 0\nsaid \n";
    CHECK(test, started_with_a() && order_kit_give(file_b(2)));
    CHECK(test, order_kit_put("application", LOST, sizeof LOST - 1u));
    CHECK_EQ_STR(test, next_kit_start_again(), "started");
    CHECK(test, next_kit_runs(file_b(2)));
    CHECK(test, next_kit_counts() && b_is(LOOK, ROOTANSWER_SERVING, 0) && b_is(2 * LOOK + KEEP, ROOTANSWER_KEPT, 0));
    CHECK(test, names(file_b(2)));
}

CTEST_SUITE("next",
            {"the_first_application_is_kept_at_once", t_the_first_application_is_kept_at_once},
            {"the_new_one_is_kept_after_sixty_seconds", t_the_new_one_is_kept_after_sixty_seconds},
            {"another_order_waits_sixty_seconds", t_another_order_waits_sixty_seconds},
            {"the_way_back_does_not_wait", t_the_way_back_does_not_wait},
            {"the_way_back_ends_the_wait_for_ready", t_the_way_back_ends_the_wait_for_ready},
            {"a_failed_one_is_answered_and_not_tried_again", t_a_failed_one_is_answered_and_not_tried_again},
            {"after_two_ends_the_order_is_refused", t_after_two_ends_the_order_is_refused},
            {"after_two_ends_before_it_served_the_order_is_refused", t_after_two_ends_before_it_served_the_order_is_refused},
            {"a_stop_goes_on_with_the_new_one", t_a_stop_goes_on_with_the_new_one},
            {"the_sixty_seconds_begin_anew_after_a_stop", t_the_sixty_seconds_begin_anew_after_a_stop},
            {"a_stop_goes_on_with_the_new_one_when_another_is_ordered", t_a_stop_goes_on_with_the_new_one_when_another_is_ordered},
            {"a_new_one_that_is_gone_gives_way_to_the_one_before", t_a_new_one_that_is_gone_gives_way_to_the_one_before},
            {"a_refused_way_back_goes_on_with_the_new_one", t_a_refused_way_back_goes_on_with_the_new_one},
            {"a_way_back_that_is_killed_goes_on_with_the_new_one", t_a_way_back_that_is_killed_goes_on_with_the_new_one},
            {"a_way_back_without_its_file_goes_on_with_the_new_one", t_a_way_back_without_its_file_goes_on_with_the_new_one},
            {"a_start_that_cannot_be_counted_goes_on", t_a_start_that_cannot_be_counted_goes_on},
            {"the_answer_says_how_many_records_are_skipped", t_the_answer_says_how_many_records_are_skipped},
            {"what_waits_for_a_start_is_taken_by_it", t_what_waits_for_a_start_is_taken_by_it},
            {"an_answer_that_cannot_be_written_stops_the_exchange", t_an_answer_that_cannot_be_written_stops_the_exchange},
            {"the_place_stays_until_it_is_settled", t_the_place_stays_until_it_is_settled},
            {"the_place_names_the_new_application", t_the_place_names_the_new_application},
            {"a_stop_is_not_counted_as_a_try", t_a_stop_is_not_counted_as_a_try},
            {"a_stop_in_an_exchange_keeps_the_place", t_a_stop_in_an_exchange_keeps_the_place},
            {"a_stop_takes_back_only_its_own_try", t_a_stop_takes_back_only_its_own_try},
            {"an_answer_file_that_is_not_whole_stops_the_start", t_an_answer_file_that_is_not_whole_stops_the_start},
            {"an_answer_file_that_cannot_be_read_stops_the_start", t_an_answer_file_that_cannot_be_read_stops_the_start},
            {"the_ordered_one_runs_when_the_one_before_cannot", t_the_ordered_one_runs_when_the_one_before_cannot},
            {"nothing_else_runs_when_the_order_names_the_one_before", t_nothing_else_runs_when_the_order_names_the_one_before},
            {"a_file_that_is_gone_gives_way_to_the_order", t_a_file_that_is_gone_gives_way_to_the_order})
