#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/landing/order/tests/order_kit.h"

enum { ONE = 1, CHANGE = 7, LATER = 8, NAME_BYTES = 45, TEXT_BYTES = 8192, MANY_REDS = BUILDASK_REDS + 4 };

typedef struct words_case {
    const char *names;
    const char *ahead;
    uint32_t project;
    uint32_t count;
    uint32_t gone;
} words_case;

static const words_case cases[] = {
    {"//a:t //b:t", "//a:t //c:t", 1, 2, 1}, {"//a:t", "//a:t", 2, 1, 0}, {"//a:t //b:t //c:t", "//d:t //e:t", 4, 3, 2},
};

static struct {
    landquestion question;
    landask_tree trees[2];
    landask_tools tools;
    char names[2][NAME_BYTES];
    char text[2][TEXT_BYTES];
} room;

static const order_try *now_of(uint32_t project) {
    return &order_kit_line(project)->now;
}

static bool same(const uint8_t *one, const uint8_t *other) {
    return memcmp(one, other, LANDING_DIGEST_BYTES) == 0;
}

static bool digest_is(const uint8_t *digest, const char *text) {
    uint8_t known[LANDING_DIGEST_BYTES];
    return sha256_of(text, strlen(text), known) && same(known, digest);
}

static core_str_t name_of(char name[NAME_BYTES], const uint8_t *digest) {
    static const char digits[] = "0123456789abcdef";
    memcpy(name, "git:", 4);
    for (uint32_t index = 0; index < ORDER_KIT_ID_BYTES; index++) {
        name[4 + index * 2] = digits[digest[index] / 16];
        name[5 + index * 2] = digits[digest[index] % 16];
    }
    return (core_str_t){name, NAME_BYTES - 1};
}

static landask_table table_of(const landing_asked *asked, const uint8_t *engine) {
    room.question.tree = room.trees[0].name = name_of(room.names[0], asked->tree);
    room.question.tree_ahead = room.trees[1].name = name_of(room.names[1], asked->ahead);
    memcpy(room.trees[0].tree.bytes, asked->tree, sizeof asked->tree);
    memcpy(room.trees[1].tree.bytes, asked->ahead, sizeof asked->ahead);
    memcpy(room.tools.image.bytes, order_kit_project(asked->project)->image, sizeof room.tools.image.bytes);
    memcpy(room.tools.engine.bytes, engine, sizeof room.tools.engine.bytes);
    return (landask_table){.trees = room.trees, .tree_count = 2, .tools = &room.tools, .tool_count = 1};
}

static landask_case case_of(uint32_t project) {
    const hands_project *home = order_kit_home(project);
    return (landask_case){.question = &room.question, .project = core_str_from_cstr(home->build_name),
                          .wall_limit_ms = order_kit_project(project)->limit_ms, .memory_limit_bytes = home->memory_limit_bytes,
                          .modes = BUILDASK_RELEASE | BUILDASK_SANITIZER, .store = BUILDASK_STORE_NONE};
}

static void begin_question(const order_project *project) {
    room.question = (landquestion){.use = LANDQUESTION_LATEST, .required_checks_ahead = project->checks};
    memcpy(room.question.rules_ahead.bytes, project->rules, sizeof project->rules);
    memcpy(room.question.image_ahead.bytes, project->image, sizeof project->image);
    memcpy(room.question.program_ahead.bytes, project->look, sizeof project->look);
    memcpy(room.question.judge.bytes, project->judge, sizeof project->judge);
}

static bool is_key_of_lists(const landing_asked *asked) {
    static landask_lists lists;
    core_buf_t into[2];
    landask_list_bufs both = {&into[0], &into[1]};
    landask_case given = case_of(asked->project);
    begin_question(order_kit_project(asked->project));
    landask_table table = table_of(asked, order_kit_project(asked->project)->look);
    if (!core_buf_init(&into[0], room.text[0], TEXT_BYTES) || !core_buf_init(&into[1], room.text[1], TEXT_BYTES)) return false;
    return landask_ask_lists(&both, &given, &table, &lists) == LANDASK_FINE && same(lists.tree.key.bytes, asked->key);
}

static bool is_key_of_build(const landing_asked *asked) {
    static buildask_question build;
    core_buf_t into;
    landask_case given = case_of(asked->project);
    landquestion_digest digest = room.question.digest;
    landask_table table = table_of(asked, order_kit_project(asked->project)->program);
    room.question.digest = digest;
    if (!core_buf_init(&into, room.text[0], TEXT_BYTES)) return false;
    return landask_question(&into, &given, &table, &build) == LANDASK_FINE && same(build.key.bytes, asked->key);
}

static bool asks_lists(const words_case *one, landing_asked *asked) {
    bool ready = order_kit_open() && order_kit_latest(one->project, 4, 1) && order_kit_ready(CHANGE, one->project) && order_kit_tick(1);
    return ready && order_kit_out(ORDER_WORLD_ASKED, 0, asked, sizeof *asked);
}

static bool answers_lists(const words_case *one) {
    static char text[TEXT_BYTES];
    core_buf_t into;
    if (!core_buf_init(&into, text, sizeof text)) return false;
    core_buf_put_str(&into, core_str_from_cstr(one->names));
    core_buf_put_str(&into, core_str_from_cstr("\n"));
    core_buf_put_str(&into, core_str_from_cstr(one->ahead));
    core_buf_put_str(&into, core_str_from_cstr("\n"));
    if (core_buf_overflow(&into)) return false;
    text[core_buf_len(&into)] = '\0';
    return order_kit_answers(one->project, &(order_kit_reply){.lists = text});
}

static void t_the_list_program_makes_the_lists(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        landing_asked asked;
        CHECK_EQ_U64(test, asks_lists(&cases[index], &asked), true);
        CHECK_EQ_U64(test, asked.limit_ms, order_kit_project(cases[index].project)->limit_ms);
        CHECK_EQ_U64(test, asked.project * 10 + asked.build, cases[index].project * 10 + 1);
        CHECK_EQ_U64(test, is_key_of_lists(&asked), true);
    }
}

static bool digests_were_listed(const landing_listed *listed, const words_case *one) {
    const order_project *project = order_kit_project(one->project);
    if (!same(listed->rules, project->rules) || !same(listed->image, project->image)) return false;
    if (!same(listed->program, project->program) || !same(listed->judge, project->judge)) return false;
    return digest_is(listed->targets, one->names) && digest_is(listed->ahead_targets, one->ahead);
}

static void look_at_listed(ctest_t *test, const words_case *one) {
    static landing_listed listed;
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_LISTED, 0, &listed, sizeof listed), true);
    CHECK_EQ_U64(test, listed.build * 10 + listed.count, 10 + one->count);
    CHECK_EQ_U64(test, listed.checks * 10 + listed.checks_ahead, order_kit_project(one->project)->checks * 11);
    CHECK_EQ_U64(test, listed.id_bytes, ORDER_KIT_ID_BYTES);
    CHECK_EQ_U64(test, same(listed.tree, now_of(one->project)->tree), true);
    CHECK_EQ_U64(test, digests_were_listed(&listed, one), true);
}

static void t_what_was_listed_is_written_down(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        landing_asked asked;
        CHECK_EQ_U64(test, asks_lists(&cases[index], &asked) && answers_lists(&cases[index]), true);
        look_at_listed(test, &cases[index]);
    }
}

static bool reads_question(void) {
    ev_bytes tail = order_kit_tail(ORDER_WORLD_ASKED, 0, sizeof(landing_asked));
    return landquestion_read((core_str_t){(const char *)tail.bytes, tail.len}, &room.question) == LANDQUESTION_FINE;
}

static bool digests_are_of(const order_project *project) {
    const landquestion *question = &room.question;
    if (!same(question->rules_ahead.bytes, project->rules) || !same(question->image_ahead.bytes, project->image)) return false;
    return same(question->program_ahead.bytes, project->program) && same(question->judge.bytes, project->judge);
}

static void t_the_question_is_about_its_project(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const words_case *one = &cases[index];
        landing_asked asked;
        CHECK_EQ_U64(test, asks_lists(one, &asked) && answers_lists(one), true);
        CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_ASKED, 0, &asked, sizeof asked) && reads_question(), true);
        CHECK_EQ_U64(test, room.question.required_checks_ahead, order_kit_project(one->project)->checks);
        CHECK_EQ_U64(test, room.question.target_count * 10 + room.question.gone_count, one->count * 10 + one->gone);
        CHECK_EQ_U64(test, digest_is(room.question.targets.bytes, one->names), true);
        CHECK_EQ_U64(test, digests_are_of(order_kit_project(one->project)), true);
        CHECK_EQ_U64(test, same(room.question.digest.bytes, asked.question), true);
        CHECK_EQ_U64(test, is_key_of_build(&asked), true);
    }
}

static void t_the_hosted_run_is_about_the_commit(ctest_t *test) {
    static const char start[] = "hosted-1\nproject kite\ncommit ";
    char text[sizeof start + NAME_BYTES];
    uint8_t key[LANDING_DIGEST_BYTES];
    landing_asked asked;
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS) && order_kit_commits(ONE, LANDING_FITTED_FITS) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_ASKED, 0, &asked, sizeof asked) && asked.form == LANDING_FORM_HOSTED, true);
    memcpy(text, start, sizeof start);
    (void)name_of(text + sizeof start - 1, now_of(ONE)->commit);
    text[sizeof start + NAME_BYTES - 2] = '\n';
    CHECK_EQ_U64(test, sha256_of(text, sizeof start + NAME_BYTES - 1, key), true);
    CHECK_EQ_U64(test, memcmp(key, asked.key, sizeof key), 0);
}

static void t_a_question_counts_its_tries(ctest_t *test) {
    static const order_kit_reply gone = {.verdict = BUILDASK_GREEN, .level = BUILDASK_SHARED_MACHINE, .required = 4, .covered = 4,
                                         .what = LANDING_CAME_WITHDRAWN};
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_BUILDS), true);
    for (uint32_t count = 2; count <= ORDER_FAILURES_MOST; count++) {
        landing_asked asked;
        uint32_t before = now_of(ONE)->build;
        CHECK_EQ_U64(test, order_kit_answers(ONE, &gone) && order_kit_tick(ORDER_WAIT_MOST_S), true);
        CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_ASKED, 0, &asked, sizeof asked), true);
        CHECK_EQ_U64(test, asked.try, count);
        CHECK_EQ_U64(test, asked.about, before);
        CHECK_EQ_U64(test, asked.why, LANDING_ASKS_AGAIN);
    }
}

static order_kit_reply red_says(uint32_t reds) {
    return (order_kit_reply){.verdict = BUILDASK_RED, .red = reds, .level = BUILDASK_SHARED_MACHINE, .required = 4, .covered = 4};
}

static void t_who_goes_back_is_named_in_full(ctest_t *test) {
    order_kit_reply says = red_says(1);
    uint8_t tree[LANDING_DIGEST_BYTES];
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_BUILDS), true);
    memcpy(tree, now_of(ONE)->tree, sizeof tree);
    CHECK_EQ_U64(test, order_kit_answers(ONE, &says) && order_kit_count(ORDER_WORLD_LEFT) == 1, true);
    const landing_left *left = order_kit_last_left();
    CHECK_EQ_U64(test, left->change * 10 + left->version, CHANGE * 10 + 1);
    CHECK_EQ_U64(test, left->seat, CHANGE);
    CHECK_EQ_U64(test, left->item.seq, CHANGE);
    CHECK_EQ_U64(test, left->landing, 4);
    CHECK_EQ_U64(test, same(left->tree, tree), true);
}

static void t_what_is_opened_is_named_in_full(ctest_t *test) {
    landing_opened_row row;
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_MOVES), true);
    ev_bytes tail = order_kit_tail(ORDER_WORLD_OPENED, 0, sizeof(landing_opened));
    CHECK_EQ_U64(test, tail.len, sizeof row);
    if (tail.len != sizeof row) return;
    memcpy(&row, tail.bytes, sizeof row);
    CHECK_EQ_U64(test, row.item.seq, CHANGE);
    CHECK_EQ_U64(test, row.change * 10 + row.version, CHANGE * 10 + 1);
    CHECK_EQ_U64(test, same(row.commit, intake_find(order_kit_intake(), CHANGE)->offer.commit), true);
}

static void t_a_landing_names_its_attempt(ctest_t *test) {
    landing_landed landed;
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_MOVES) && order_kit_says_moved(ONE, LANDING_SAID_DONE), true);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_LANDED, 0, &landed, sizeof landed) && landed.attempt == 1, true);
    CHECK_EQ_U64(test, order_kit_ready(LATER, ONE) && order_kit_until(ONE, ORDER_MOVES), true);
    CHECK_EQ_U64(test, order_kit_says_moved(ONE, LANDING_SAID_DONE), true);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_LANDED, 0, &landed, sizeof landed) && landed.attempt == 2, true);
}

static void t_every_red_counts(ctest_t *test) {
    order_kit_reply says = red_says(MANY_REDS);
    says.with_log = true;
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_BUILDS) && order_kit_answers(ONE, &says), true);
    CHECK_EQ_U64(test, order_kit_last_told()->verdict, LANDING_VERDICT_RED);
    CHECK_EQ_U64(test, order_kit_last_told()->reds, MANY_REDS);
    CHECK_EQ_U64(test, order_kit_last_told()->log_bytes, strlen("what the build said"));
    CHECK_EQ_U64(test, digest_is(order_kit_last_told()->log, "what the build said"), true);
}

static void t_a_check_on_trial_is_no_red(ctest_t *test) {
    order_kit_reply says = red_says(1);
    says.red_checks = 1;
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_BUILDS) && order_kit_answers(ONE, &says), true);
    CHECK_EQ_U64(test, order_kit_last_told()->reds, 2);
    says.red_on_trial = true;
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_BUILDS) && order_kit_answers(ONE, &says), true);
    CHECK_EQ_U64(test, order_kit_last_told()->reds, 1);
}

CTEST_SUITE("order_words", {"the_list_program_makes_the_lists", t_the_list_program_makes_the_lists},
            {"what_was_listed_is_written_down", t_what_was_listed_is_written_down},
            {"the_question_is_about_its_project", t_the_question_is_about_its_project},
            {"the_hosted_run_is_about_the_commit", t_the_hosted_run_is_about_the_commit},
            {"a_question_counts_its_tries", t_a_question_counts_its_tries},
            {"who_goes_back_is_named_in_full", t_who_goes_back_is_named_in_full},
            {"what_is_opened_is_named_in_full", t_what_is_opened_is_named_in_full},
            {"a_landing_names_its_attempt", t_a_landing_names_its_attempt}, {"every_red_counts", t_every_red_counts},
            {"a_check_on_trial_is_no_red", t_a_check_on_trial_is_no_red})
