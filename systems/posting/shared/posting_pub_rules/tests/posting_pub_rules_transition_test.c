#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_pub_rules/posting_pub_rules.h"

struct pub_rules_test_case {
    uint8_t from_state;
    uint8_t to_state;
    uint8_t actor;
    uint8_t mode;
    uint8_t retryable;
    uint8_t confirmed;
    uint8_t reason;
    uint8_t expected;
};

static const struct pub_rules_test_case pub_rules_test_empty_cases[] = {
    {0u, 0u, 1u, 1u, 0u, 0u, 0u, 4u},
    {0u, 1u, 1u, 1u, 0u, 0u, 0u, 0u},
    {0u, 1u, 1u, 2u, 0u, 0u, 0u, 0u},
    {0u, 1u, 1u, 3u, 0u, 0u, 0u, 0u},
    {0u, 1u, 2u, 1u, 0u, 0u, 0u, 2u},
    {0u, 1u, 3u, 1u, 0u, 0u, 0u, 3u},
    {0u, 2u, 1u, 1u, 0u, 0u, 0u, 4u},
    {0u, 3u, 1u, 1u, 0u, 0u, 0u, 4u},
    {0u, 4u, 1u, 1u, 0u, 0u, 0u, 4u},
    {0u, 5u, 1u, 1u, 0u, 0u, 0u, 4u},
    {0u, 6u, 1u, 2u, 0u, 0u, 0u, 4u},
    {0u, 6u, 3u, 2u, 0u, 0u, 0u, 3u}
};

static const struct pub_rules_test_case pub_rules_test_due_cases[] = {
    {1u, 2u, 1u, 1u, 0u, 0u, 0u, 0u},
    {1u, 2u, 1u, 3u, 0u, 0u, 0u, 0u},
    {1u, 2u, 3u, 1u, 0u, 0u, 0u, 0u},
    {1u, 2u, 3u, 3u, 0u, 0u, 0u, 0u},
    {1u, 2u, 2u, 1u, 0u, 0u, 0u, 2u},
    {1u, 2u, 1u, 2u, 0u, 0u, 0u, 9u},
    {1u, 2u, 3u, 2u, 0u, 0u, 0u, 9u},
    {1u, 6u, 1u, 2u, 0u, 0u, 0u, 0u},
    {1u, 6u, 1u, 2u, 0u, 0u, 5u, 0u},
    {1u, 6u, 1u, 3u, 0u, 0u, 5u, 0u},
    {1u, 6u, 1u, 3u, 0u, 0u, 4u, 10u},
    {1u, 6u, 1u, 1u, 0u, 0u, 5u, 10u},
    {1u, 6u, 2u, 2u, 0u, 0u, 0u, 2u},
    {1u, 6u, 3u, 2u, 0u, 0u, 0u, 3u},
    {1u, 4u, 1u, 1u, 0u, 0u, 0u, 0u},
    {1u, 4u, 2u, 1u, 0u, 0u, 0u, 0u},
    {1u, 4u, 3u, 1u, 0u, 0u, 0u, 2u},
    {1u, 1u, 1u, 1u, 0u, 0u, 0u, 4u},
    {1u, 3u, 1u, 1u, 0u, 0u, 0u, 4u},
    {1u, 5u, 1u, 1u, 0u, 0u, 0u, 4u},
    {1u, 0u, 1u, 1u, 0u, 0u, 0u, 4u}
};

static const struct pub_rules_test_case pub_rules_test_flight_cases[] = {
    {2u, 3u, 1u, 1u, 0u, 0u, 0u, 0u},
    {2u, 3u, 3u, 1u, 0u, 0u, 0u, 0u},
    {2u, 3u, 2u, 1u, 0u, 0u, 0u, 2u},
    {2u, 4u, 1u, 1u, 0u, 0u, 0u, 0u},
    {2u, 4u, 3u, 1u, 0u, 0u, 0u, 0u},
    {2u, 4u, 2u, 1u, 0u, 0u, 0u, 2u},
    {2u, 5u, 1u, 1u, 0u, 0u, 0u, 0u},
    {2u, 5u, 3u, 1u, 0u, 0u, 0u, 0u},
    {2u, 5u, 2u, 1u, 0u, 0u, 0u, 2u},
    {2u, 6u, 1u, 3u, 0u, 0u, 0u, 0u},
    {2u, 6u, 1u, 1u, 0u, 0u, 0u, 4u},
    {2u, 6u, 1u, 2u, 0u, 0u, 0u, 4u},
    {2u, 6u, 2u, 3u, 0u, 0u, 0u, 2u},
    {2u, 6u, 3u, 3u, 0u, 0u, 0u, 3u},
    {2u, 1u, 1u, 1u, 0u, 0u, 0u, 4u},
    {2u, 1u, 3u, 1u, 0u, 0u, 0u, 3u},
    {2u, 2u, 1u, 1u, 0u, 0u, 0u, 4u},
    {2u, 0u, 1u, 1u, 0u, 0u, 0u, 4u},
    {2u, 7u, 1u, 1u, 0u, 0u, 0u, 4u}
};

static const struct pub_rules_test_case pub_rules_test_live_cases[] = {
    {3u, 3u, 1u, 1u, 0u, 1u, 0u, 0u},
    {3u, 3u, 2u, 1u, 0u, 0u, 0u, 0u},
    {3u, 3u, 2u, 1u, 0u, 1u, 0u, 0u},
    {3u, 3u, 1u, 1u, 0u, 0u, 0u, 8u},
    {3u, 3u, 1u, 1u, 0u, 2u, 0u, 8u},
    {3u, 3u, 3u, 1u, 0u, 1u, 0u, 2u},
    {3u, 1u, 1u, 1u, 0u, 0u, 0u, 6u},
    {3u, 1u, 2u, 1u, 0u, 0u, 0u, 6u},
    {3u, 1u, 3u, 1u, 0u, 0u, 0u, 3u},
    {3u, 2u, 1u, 1u, 0u, 0u, 0u, 6u},
    {3u, 2u, 3u, 1u, 0u, 0u, 0u, 6u},
    {3u, 4u, 1u, 1u, 0u, 0u, 0u, 6u},
    {3u, 5u, 1u, 1u, 0u, 0u, 0u, 6u},
    {3u, 6u, 1u, 1u, 0u, 0u, 0u, 6u},
    {3u, 6u, 3u, 1u, 0u, 0u, 0u, 3u},
    {3u, 0u, 1u, 1u, 0u, 0u, 0u, 6u},
    {3u, 7u, 1u, 1u, 0u, 0u, 0u, 6u}
};

static const struct pub_rules_test_case pub_rules_test_failed_cases[] = {
    {4u, 1u, 1u, 1u, 1u, 0u, 0u, 0u},
    {4u, 1u, 1u, 1u, 0u, 0u, 0u, 7u},
    {4u, 1u, 1u, 1u, 2u, 0u, 0u, 7u},
    {4u, 1u, 2u, 1u, 0u, 0u, 0u, 0u},
    {4u, 1u, 2u, 1u, 1u, 0u, 0u, 0u},
    {4u, 1u, 3u, 1u, 1u, 0u, 0u, 3u},
    {4u, 6u, 2u, 1u, 0u, 0u, 0u, 0u},
    {4u, 6u, 1u, 1u, 0u, 0u, 0u, 2u},
    {4u, 6u, 3u, 1u, 0u, 0u, 0u, 3u},
    {4u, 2u, 1u, 1u, 0u, 0u, 0u, 4u},
    {4u, 3u, 1u, 1u, 0u, 0u, 0u, 4u},
    {4u, 3u, 2u, 1u, 0u, 0u, 0u, 4u},
    {4u, 3u, 3u, 1u, 0u, 0u, 0u, 4u},
    {4u, 3u, 2u, 2u, 0u, 0u, 0u, 4u},
    {4u, 3u, 2u, 3u, 0u, 0u, 0u, 4u},
    {4u, 4u, 1u, 1u, 0u, 0u, 0u, 4u},
    {4u, 5u, 1u, 1u, 0u, 0u, 0u, 4u},
    {4u, 0u, 1u, 1u, 0u, 0u, 0u, 4u}
};

static const struct pub_rules_test_case pub_rules_test_unknown_cases[] = {
    {5u, 3u, 1u, 1u, 0u, 0u, 0u, 0u},
    {5u, 3u, 2u, 1u, 0u, 0u, 0u, 0u},
    {5u, 3u, 3u, 1u, 0u, 0u, 0u, 2u},
    {5u, 4u, 1u, 1u, 0u, 0u, 0u, 0u},
    {5u, 4u, 2u, 1u, 0u, 0u, 0u, 0u},
    {5u, 4u, 3u, 1u, 0u, 0u, 0u, 2u},
    {5u, 6u, 1u, 1u, 0u, 0u, 0u, 0u},
    {5u, 6u, 2u, 1u, 0u, 0u, 0u, 2u},
    {5u, 6u, 3u, 1u, 0u, 0u, 0u, 3u},
    {5u, 1u, 1u, 1u, 0u, 0u, 0u, 5u},
    {5u, 1u, 2u, 1u, 0u, 0u, 0u, 5u},
    {5u, 1u, 3u, 1u, 0u, 0u, 0u, 3u},
    {5u, 2u, 1u, 1u, 0u, 0u, 0u, 5u},
    {5u, 5u, 1u, 1u, 0u, 0u, 0u, 5u},
    {5u, 0u, 1u, 1u, 0u, 0u, 0u, 5u}
};

static const struct pub_rules_test_case pub_rules_test_wait_cases[] = {
    {6u, 3u, 2u, 1u, 0u, 0u, 0u, 0u},
    {6u, 4u, 2u, 1u, 0u, 0u, 0u, 0u},
    {6u, 1u, 2u, 1u, 0u, 0u, 0u, 0u},
    {6u, 3u, 1u, 1u, 0u, 0u, 0u, 2u},
    {6u, 3u, 3u, 1u, 0u, 0u, 0u, 2u},
    {6u, 4u, 1u, 1u, 0u, 0u, 0u, 2u},
    {6u, 4u, 3u, 1u, 0u, 0u, 0u, 2u},
    {6u, 1u, 1u, 1u, 0u, 0u, 0u, 2u},
    {6u, 1u, 3u, 1u, 0u, 0u, 0u, 3u},
    {6u, 2u, 2u, 1u, 0u, 0u, 0u, 4u},
    {6u, 5u, 2u, 1u, 0u, 0u, 0u, 4u},
    {6u, 6u, 2u, 1u, 0u, 0u, 0u, 4u},
    {6u, 0u, 2u, 1u, 0u, 0u, 0u, 4u}
};

static void pub_rules_test_run_cases(ctest_t *test, const struct pub_rules_test_case *cases, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        publications_transition move = {
            .from_state = cases[index].from_state,
            .to_state = cases[index].to_state,
            .actor = cases[index].actor,
            .mode = cases[index].mode,
            .retryable = cases[index].retryable,
            .confirmed = cases[index].confirmed,
            .reason = cases[index].reason
        };
        CHECK_EQ_U64(test, publications_check_transition(&move), cases[index].expected);
    }
}

static void t_pub_rules_empty_transitions(ctest_t *test) {
    pub_rules_test_run_cases(test, pub_rules_test_empty_cases, sizeof pub_rules_test_empty_cases / sizeof pub_rules_test_empty_cases[0]);
}

static void t_pub_rules_due_transitions(ctest_t *test) {
    pub_rules_test_run_cases(test, pub_rules_test_due_cases, sizeof pub_rules_test_due_cases / sizeof pub_rules_test_due_cases[0]);
}

static void t_pub_rules_flight_transitions(ctest_t *test) {
    pub_rules_test_run_cases(test, pub_rules_test_flight_cases, sizeof pub_rules_test_flight_cases / sizeof pub_rules_test_flight_cases[0]);
}

static void t_pub_rules_live_transitions(ctest_t *test) {
    pub_rules_test_run_cases(test, pub_rules_test_live_cases, sizeof pub_rules_test_live_cases / sizeof pub_rules_test_live_cases[0]);
}

static void t_pub_rules_failed_transitions(ctest_t *test) {
    pub_rules_test_run_cases(test, pub_rules_test_failed_cases, sizeof pub_rules_test_failed_cases / sizeof pub_rules_test_failed_cases[0]);
}

static void t_pub_rules_unknown_transitions(ctest_t *test) {
    pub_rules_test_run_cases(test, pub_rules_test_unknown_cases, sizeof pub_rules_test_unknown_cases / sizeof pub_rules_test_unknown_cases[0]);
}

static void t_pub_rules_wait_transitions(ctest_t *test) {
    pub_rules_test_run_cases(test, pub_rules_test_wait_cases, sizeof pub_rules_test_wait_cases / sizeof pub_rules_test_wait_cases[0]);
}

static void t_pub_rules_only_a_failed_change_becomes_live_by_a_person(ctest_t *test) {
    for (uint8_t mode = 1u; mode <= 3u; mode++) {
        for (uint8_t actor = 1u; actor <= 2u; actor++) {
            publications_transition step = {.from_state = 4u, .to_state = 3u, .actor = actor, .mode = mode};
            CHECK_EQ_U64(test, publications_check_transition(&step), 4);
            step.is_change = 1u;
            CHECK_EQ_U64(test, publications_check_transition(&step), mode == 1u && actor == 2u ? 0u : 4u);
        }
    }
}

static void t_pub_rules_only_an_unsent_post_becomes_live_by_a_person(ctest_t *test) {
    for (uint8_t mode = 1u; mode <= 3u; mode++) {
        for (uint8_t actor = 1u; actor <= 2u; actor++) {
            const publications_transition step = {.from_state = 4u, .to_state = 3u, .actor = actor, .mode = mode, .is_unsent = 1u};
            CHECK_EQ_U64(test, publications_check_transition(&step), mode == 1u && actor == 2u ? 0u : 4u);
        }
    }
}

static void t_pub_rules_null_and_invalid_actor_are_bad_actor(ctest_t *test) {
    publications_transition step = {.from_state = 1u, .to_state = 2u, .actor = 1u, .mode = 1u};
    CHECK_EQ_U64(test, publications_check_transition(NULL), 2);
    step.actor = 0u;
    CHECK_EQ_U64(test, publications_check_transition(&step), 2);
    step.actor = 4u;
    CHECK_EQ_U64(test, publications_check_transition(&step), 2);
    step.actor = 255u;
    CHECK_EQ_U64(test, publications_check_transition(&step), 2);
    step.actor = 1u;
    step.from_state = 3u;
    step.to_state = 3u;
    step.confirmed = 1u;
    CHECK_EQ_U64(test, publications_check_transition(&step), 0);
    step.actor = 0u;
    CHECK_EQ_U64(test, publications_check_transition(&step), 2);
}

static void t_pub_rules_worker_never_moves_to_due_or_waits(ctest_t *test) {
    static const uint8_t origins[9] = {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 255u};
    for (size_t index = 0u; index < 9u; index++) {
        publications_transition step = {.from_state = origins[index], .to_state = 1u, .actor = 3u, .mode = 1u};
        CHECK_EQ_U64(test, publications_check_transition(&step), 3);
        step.to_state = 6u;
        step.mode = 2u;
        CHECK_EQ_U64(test, publications_check_transition(&step), 3);
    }
}

static void t_pub_rules_unknown_origin_state_is_bad_transition(ctest_t *test) {
    static const uint8_t origins[2] = {7u, 255u};
    static const uint8_t actors[2] = {1u, 2u};
    for (size_t origin_index = 0u; origin_index < 2u; origin_index++) {
        for (size_t actor_index = 0u; actor_index < 2u; actor_index++) {
            for (uint8_t target = 0u; target <= 6u; target++) {
                publications_transition step = {.from_state = origins[origin_index], .to_state = target,
                                                .actor = actors[actor_index], .mode = 1u};
                CHECK_EQ_U64(test, publications_check_transition(&step), 4);
            }
        }
    }
}

CTEST_SUITE("posting_pub_rules_transition",
            {"empty_transitions", t_pub_rules_empty_transitions},
            {"due_transitions", t_pub_rules_due_transitions},
            {"flight_transitions", t_pub_rules_flight_transitions},
            {"live_transitions", t_pub_rules_live_transitions},
            {"failed_transitions", t_pub_rules_failed_transitions},
            {"only_a_failed_change_becomes_live_by_a_person", t_pub_rules_only_a_failed_change_becomes_live_by_a_person},
            {"only_an_unsent_post_becomes_live_by_a_person", t_pub_rules_only_an_unsent_post_becomes_live_by_a_person},
            {"unknown_transitions", t_pub_rules_unknown_transitions},
            {"wait_transitions", t_pub_rules_wait_transitions},
            {"null_and_invalid_actor_are_bad_actor", t_pub_rules_null_and_invalid_actor_are_bad_actor},
            {"worker_never_moves_to_due_or_waits", t_pub_rules_worker_never_moves_to_due_or_waits},
            {"unknown_origin_state_is_bad_transition", t_pub_rules_unknown_origin_state_is_bad_transition})
