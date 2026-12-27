#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landproof/landproof.h"
#include "lib/mod/landing/hands/tests/hands_kit.h"

static landorder order_text;

static const landorder_move *move_read(void) {
    static const landorder_move none = {.agreements = 99};
    bool fine = landorder_read(&order_text, LANDORDER_FORM_MOVE, hands_kit_text()).fault == LANDORDER_FINE;
    return fine ? &order_text.content.move : &none;
}

static landing_said said_now(void) {
    landing_said event;
    (void)hands_kit_out(HANDS_BIND_SAID, 0, &event, sizeof event);
    return event;
}

static bool is_not_done(uint64_t order) {
    bool quiet = order != 0 && hands_kit_count(HANDS_BIND_BLOB_CLOSE) == 0 && hands_kit_count(HANDS_BIND_SAID) == 0;
    if (!quiet || !hands_kit_tick(1)) return false;
    landing_said said = said_now();
    return said.order == order && said.result == LANDING_SAID_NOT_DONE && said.try == 1 && said.attempt == 3 && hands_kit_order(order) == NULL;
}

static void t_the_order_of_a_move(ctest_t *test) {
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_ready_to_move(), true);
    CHECK_EQ_U64(test, hands_kit_two_open() != 0, true);
    const landorder_move *move = move_read();
    CHECK_EQ_U64(test, core_str_eq(move->repository, core_str_from_cstr("/homes/kite.git")), true);
    CHECK_EQ_U64(test, move->moves, LANDORDER_MOVES_LATEST);
    CHECK_EQ_U64(test, core_str_eq(move->old, core_str_from_cstr("7017000007070707070707070707070707070707")), true);
    CHECK_EQ_U64(test, core_str_eq(move->new, core_str_from_cstr("7117000007070707070707070707070707070707")), true);
    CHECK_EQ_U64(test, move->writer, 1);
    CHECK_EQ_U64(test, move->reds, 0);
    CHECK_EQ_U64(test, core_str_eq(move->answer, hands_kit_answer()), true);
    const hands_question *asked = &hands_kit_book()->questions[0];
    CHECK_EQ_U64(test, asked->build, 7);
    CHECK_EQ_U64(test, core_str_eq(move->question, (core_str_t){asked->text, asked->text_bytes}), true);
}

static void t_the_yes_of_a_reader(ctest_t *test) {
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_ready_to_move(), true);
    CHECK_EQ_U64(test, hands_kit_two_open() != 0, true);
    const landorder_move *move = move_read();
    CHECK_EQ_U64(test, move->agreements, 2);
    for (uint32_t index = 0; index < 2; index++) {
        const landorder_agreement *yes = &move->agreement[index];
        CHECK_EQ_U64(test, yes->agreement.change, index + 1);
        CHECK_EQ_U64(test, yes->agreement.version, 1);
        CHECK_EQ_U64(test, yes->kind, LANDORDER_KIND_READER);
        CHECK_EQ_U64(test, yes->run, HANDS_KIT_READER);
        CHECK_EQ_U64(test, yes->run_cluster, 1);
        CHECK_EQ_U64(test, yes->run_epoch, 1);
        CHECK_EQ_U64(test, yes->who, 0);
        CHECK_EQ_U64(test, yes->settled, 0);
        CHECK_EQ_U64(test, yes->class, LANDORDER_CLASS_NONE);
        CHECK_EQ_U64(test, yes->commit.len, LANDORDER_ID_BYTES);
    }
    CHECK_EQ_U64(test, core_str_eq(move->agreement[1].commit, core_str_from_cstr("c900000007070707070707070707070707070707")), true);
}

static const char written_order[] =
    "build order 2\nworkspace 1\nedit 9\ntable 0000000000000000000000000000000000000000000000000000000000000000\navoid 4\nended 0\n"
    "build question 2\nproject kite\n"
    "tree 8913000007070707070707070707070707070707000000000000000000000000\n"
    "against 8813000007070707070707070707070707070707000000000000000000000000\n"
    "kind parents\nuse land\nmodes release+san\ntargets \npart 1 of 1\n"
    "required 0900000000000000000000000000000000000000000000000000000000000000\n"
    "engine 0300000000000000000000000000000000000000000000000000000000000000\n"
    "image 0200000000000000000000000000000000000000000000000000000000000000\n"
    "policy 0100000000000000000000000000000000000000000000000000000000000000\n"
    "wall 600000\nmemory 8000000000\nstore none\nasker ";

static void t_the_build_order_in_a_move(ctest_t *test) {
    static landquestion asked;
    static buildask_order build;
    hands_kit_open_row open = {.first = 1, .count = 2, .build = 9, .project = 1};
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_ready_to_move() && hands_kit_ask_fresh(1, 9) && hands_kit_opens(&open) != 0, true);
    const landorder_move *move = move_read();
    CHECK_EQ_U64(test, core_str_starts_with(move->order, core_str_from_cstr(written_order)), true);
    CHECK_EQ_U64(test, landquestion_read(move->question, &asked), LANDQUESTION_FINE);
    CHECK_EQ_U64(test, buildask_order_read(move->order, &build), true);
    CHECK_EQ_U64(test, landproof_same(&build, &asked), true);
}

static void t_a_build_that_was_not_fresh(ctest_t *test) {
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_ready_to_move() && hands_kit_two_open() != 0, true);
    core_str_t before;
    core_str_t behind;
    CHECK_EQ_U64(test, core_str_split_once(move_read()->order, core_str_from_cstr("\nstore any\n"), &before, &behind), true);
}

static void t_the_class_of_a_yes(ctest_t *test) {
    hands_kit_yes_row yes = {.change = 1, .run = HANDS_KIT_READER, .kind = LANDING_AGREES_READ, .result = LANDING_RESULT_TAKEN,
                             .class = LANDING_CLASS_PRODUCTION};
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_ready_to_move() && hands_kit_yes(&yes) && hands_kit_two_open() != 0, true);
    CHECK_EQ_U64(test, move_read()->agreements, 2);
    CHECK_EQ_U64(test, move_read()->agreement[0].class, LANDORDER_CLASS_REPAIR_PRODUCTION);
}

static void t_the_line_that_moves(ctest_t *test) {
    hands_kit_open_row open = {.first = 1, .count = 2, .build = 7, .project = 1, .good = 1};
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_ready_to_move() && hands_kit_opens(&open) != 0, true);
    CHECK_EQ_U64(test, move_read()->moves, LANDORDER_MOVES_GOOD);
}

static void t_an_owner_agrees_too(ctest_t *test) {
    hands_kit_yes_row owner = {.change = 1, .person = HANDS_KIT_OWNER, .kind = LANDING_AGREES_PROTECTED, .result = LANDING_RESULT_TAKEN};
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_ready_to_move(), true);
    CHECK_EQ_U64(test, hands_kit_yes(&owner), true);
    CHECK_EQ_U64(test, hands_kit_two_open() != 0, true);
    const landorder_move *move = move_read();
    CHECK_EQ_U64(test, move->agreements, 3);
    const landorder_agreement *yes = &move->agreement[1];
    CHECK_EQ_U64(test, yes->agreement.change, 1);
    CHECK_EQ_U64(test, yes->kind, LANDORDER_KIND_PROTECTED_FILE);
    CHECK_EQ_U64(test, yes->who, HANDS_KIT_OWNER);
    CHECK_EQ_U64(test, yes->settled, HANDS_KIT_SETTLED);
    CHECK_EQ_U64(test, yes->cluster, 1);
    CHECK_EQ_U64(test, yes->epoch, 1);
    CHECK_EQ_U64(test, yes->run, 0);
}

static void t_only_what_was_taken_counts(ctest_t *test) {
    static const hands_kit_yes_row yeses[] = {
        {.change = 1, .run = 77, .kind = LANDING_AGREES_READ, .result = 0},
        {.change = 1, .run = 78, .kind = LANDING_AGREES_READ, .result = LANDING_RESULT_REFUSED},
        {.change = 1, .run = 79, .kind = LANDING_AGREES_READ_AFTER, .result = LANDING_RESULT_TAKEN},
    };
    for (uint32_t index = 0; index < sizeof yeses / sizeof yeses[0]; index++) {
        CHECK(test, hands_kit_open() && hands_kit_ready_to_move() && hands_kit_yes(&yeses[index]) && hands_kit_two_open() != 0);
        CHECK_EQ_U64(test, move_read()->agreements, 2);
    }
}

static void t_a_new_version_has_no_yes(ctest_t *test) {
    CHECK(test, hands_kit_open() && hands_kit_ready_to_move() && hands_kit_offer_of(1, 2, 1) && hands_kit_two_open() != 0);
    const landorder_move *move = move_read();
    CHECK(test, move->agreements == 1 && move->agreement[0].agreement.change == 2);
}

static void t_five_yeses_keep_the_owner(ctest_t *test) {
    hands_kit_yes_row yes = {.change = 1, .person = HANDS_KIT_OWNER, .kind = LANDING_AGREES_PROTECTED, .result = LANDING_RESULT_TAKEN};
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_ready_to_move(), true);
    CHECK_EQ_U64(test, hands_kit_yes(&yes), true);
    yes = (hands_kit_yes_row){.change = 1, .kind = LANDING_AGREES_READ, .result = LANDING_RESULT_TAKEN};
    for (yes.run = 50; yes.run < 55; yes.run++) CHECK(test, hands_kit_yes(&yes));
    CHECK_EQ_U64(test, hands_kit_two_open() != 0, true);
    const landorder_move *move = move_read();
    uint32_t owners = 0;
    uint64_t newest = 0;
    for (uint32_t index = 0; index < move->agreements && index < LANDORDER_AGREEMENTS; index++) {
        if (move->agreement[index].kind == LANDORDER_KIND_PROTECTED_FILE) owners++;
        if (move->agreement[index].run == 54) newest++;
    }
    CHECK_EQ_U64(test, move->agreements, 5);
    CHECK_EQ_U64(test, owners, 1);
    CHECK_EQ_U64(test, newest, 1);
}

static void t_a_yes_that_is_not_taken_pushes_nobody_out(ctest_t *test) {
    hands_kit_yes_row yes = {.change = 1, .person = HANDS_KIT_OWNER, .kind = LANDING_AGREES_PROTECTED, .result = LANDING_RESULT_TAKEN};
    uint32_t readers = 0;
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_ready_to_move() && hands_kit_yes(&yes) && hands_kit_yes(&yes), true);
    yes = (hands_kit_yes_row){.change = 1, .run = HANDS_KIT_READER + 1, .kind = LANDING_AGREES_READ, .result = LANDING_RESULT_TAKEN};
    CHECK_EQ_U64(test, hands_kit_yes(&yes), true);
    yes.result = LANDING_RESULT_REFUSED;
    for (yes.run = 50; yes.run < 56; yes.run++) CHECK_EQ_U64(test, hands_kit_yes(&yes), true);
    yes.result = 0;
    for (yes.run = 60; yes.run < 66; yes.run++) CHECK_EQ_U64(test, hands_kit_yes(&yes), true);
    CHECK_EQ_U64(test, hands_kit_two_open() != 0, true);
    const landorder_move *move = move_read();
    CHECK_EQ_U64(test, move->agreements, 4);
    for (uint32_t index = 0; index < move->agreements && index < LANDORDER_AGREEMENTS; index++) {
        if (move->agreement[index].agreement.change == 1 && move->agreement[index].run > 900) readers++;
    }
    CHECK_EQ_U64(test, readers, 2);
}

static void t_a_move_starts_the_program(ctest_t *test) {
    proc_start_wanted event;
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_ready_to_move(), true);
    uint64_t order = hands_kit_two_open();
    CHECK_EQ_U64(test, hands_kit_store(order, IO_STORED_OK), true);
    CHECK_EQ_U64(test, hands_kit_out(HANDS_BIND_START_WANTED, 0, &event, sizeof event), true);
    ev_bytes tail = hands_kit_tail(HANDS_BIND_START_WANTED, 0, sizeof event);
    CHECK_EQ_U64(test, event.corr_id, order);
    CHECK_EQ_U64(test, event.arg_count, 1);
    CHECK_EQ_U64(test, event.wall_limit_ms, HANDS_MOVE_MOST_MS);
    CHECK_EQ_U64(test, event.program_bytes, 12);
    CHECK_EQ_U64(test, event.args_bytes, HANDS_NAME_BYTES);
    CHECK_EQ_U64(test, tail.len, 12 + event.args_bytes);
    CHECK_EQ_U64(test, memcmp(tail.bytes, "landing-move", 12), 0);
}

static void check_what_landed(ctest_t *test, const landing_said *said) {
    CHECK_EQ_U64(test, said->result, LANDING_SAID_DONE);
    CHECK_EQ_U64(test, said->newest_landing, 2);
    CHECK_EQ_U64(test, said->attempt, 3);
    CHECK_EQ_U64(test, said->project, 1);
    CHECK_EQ_U64(test, said->commit[0], 0x71);
    CHECK_EQ_U64(test, said->tree[0], 0x89);
    CHECK_EQ_U64(test, said->refusal, 0);
    CHECK_EQ_U64(test, said->change, 0);
}

static void t_a_move_that_lands(ctest_t *test) {
    uint64_t order = 0;
    landing_run_over over;
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_move_runs(&order), true);
    CHECK_EQ_U64(test, hands_kit_answers(order, hands_kit_lands(order)), true);
    CHECK_EQ_U64(test, hands_kit_out(HANDS_BIND_RUN_OVER, 0, &over, sizeof over), true);
    CHECK_EQ_U64(test, over.order, order);
    CHECK_EQ_U64(test, over.how, LANDING_RUN_ENDED);
    CHECK_EQ_U64(test, over.cut, 0);
    CHECK_EQ_U64(test, over.try, 1);
    CHECK_EQ_U64(test, over.ran_ms, 42);
    landing_said said = said_now();
    CHECK_EQ_U64(test, said.order, order);
    check_what_landed(test, &said);
    CHECK_EQ_U64(test, hands_kit_order(order) == NULL, true);
    CHECK_EQ_U64(test, hands_change_of(hands_kit_book(), 1) == NULL, true);
    CHECK_EQ_U64(test, hands_kit_folds_again(), true);
}

static void t_a_change_nobody_knows(ctest_t *test) {
    CHECK(test, hands_kit_open() && hands_kit_ready_to_move());
    CHECK(test, is_not_done(hands_kit_opens(&(hands_kit_open_row){.first = 2, .count = 2, .build = 7, .project = 1})));
}

static void t_a_commit_nobody_offered(ctest_t *test) {
    hands_kit_open_row open = {.first = 1, .count = 2, .build = 7, .project = 1, .another_commit = 1};
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_ready_to_move(), true);
    CHECK_EQ_U64(test, is_not_done(hands_kit_opens(&open)), true);
}

static void t_a_landing_that_takes_back(ctest_t *test) {
    hands_kit_open_row open = {.first = 1, .count = 2, .build = 7, .project = 1, .takes_back = 1};
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_ready_to_move(), true);
    CHECK_EQ_U64(test, is_not_done(hands_kit_opens(&open)), true);
}

static void t_ids_of_another_length(ctest_t *test) {
    hands_kit_open_row open = {.first = 1, .count = 2, .build = 7, .project = 1, .id_bytes = LANDING_DIGEST_BYTES};
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_ready_to_move(), true);
    CHECK_EQ_U64(test, is_not_done(hands_kit_opens(&open)), true);
}

static void t_a_question_nobody_asked(ctest_t *test) {
    CHECK(test, hands_kit_open() && hands_kit_ready_to_move());
    CHECK(test, is_not_done(hands_kit_opens(&(hands_kit_open_row){.first = 1, .count = 2, .build = 8, .project = 1})));
}

static void t_a_build_of_another_question(ctest_t *test) {
    hands_kit_open_row open = {.first = 1, .count = 2, .build = 7, .project = 1, .another_question = 1};
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_ready_to_move(), true);
    CHECK_EQ_U64(test, is_not_done(hands_kit_opens(&open)), true);
}

static void t_the_question_of_another_project(ctest_t *test) {
    CHECK(test, hands_kit_open() && hands_kit_ready_to_move() && hands_kit_ask(2, 9));
    CHECK(test, is_not_done(hands_kit_opens(&(hands_kit_open_row){.first = 1, .count = 2, .build = 9, .project = 1})));
}

static void t_a_question_with_another_key(ctest_t *test) {
    CHECK(test, hands_kit_open() && hands_kit_ready_to_move() && hands_kit_ask_another_key(1, 9));
    CHECK(test, is_not_done(hands_kit_opens(&(hands_kit_open_row){.first = 1, .count = 2, .build = 9, .project = 1})));
}

static void t_an_answer_that_is_not_there(ctest_t *test) {
    static const uint8_t other[LANDING_DIGEST_BYTES] = {1};
    CHECK(test, hands_kit_open() && hands_kit_ready_to_move());
    for (uint32_t index = 0; index < 6; index++) hands_kit_keep(other, core_str_from_cstr("something else"));
    CHECK(test, is_not_done(hands_kit_two_open()));
}

CTEST_SUITE("hands_move", {"the_order_of_a_move", t_the_order_of_a_move}, {"the_yes_of_a_reader", t_the_yes_of_a_reader},
            {"the_build_order_in_a_move_has_the_key_that_was_asked", t_the_build_order_in_a_move},
            {"an_owner_agrees_too", t_an_owner_agrees_too}, {"only_what_was_taken_counts", t_only_what_was_taken_counts},
            {"a_new_version_has_no_yes", t_a_new_version_has_no_yes}, {"five_yeses_keep_the_owner", t_five_yeses_keep_the_owner},
            {"a_yes_that_is_not_taken_pushes_nobody_out", t_a_yes_that_is_not_taken_pushes_nobody_out},
            {"a_move_starts_the_program", t_a_move_starts_the_program}, {"a_move_that_lands", t_a_move_that_lands},
            {"a_change_nobody_knows", t_a_change_nobody_knows}, {"a_commit_nobody_offered", t_a_commit_nobody_offered},
            {"a_question_nobody_asked", t_a_question_nobody_asked},
            {"a_build_that_was_not_fresh", t_a_build_that_was_not_fresh}, {"the_class_of_a_yes", t_the_class_of_a_yes},
            {"the_line_that_moves", t_the_line_that_moves}, {"a_landing_that_takes_back", t_a_landing_that_takes_back},
            {"ids_of_another_length", t_ids_of_another_length},
            {"a_build_of_another_question", t_a_build_of_another_question},
            {"the_question_of_another_project", t_the_question_of_another_project},
            {"a_question_with_another_key", t_a_question_with_another_key}, {"an_answer_that_is_not_there", t_an_answer_that_is_not_there})
