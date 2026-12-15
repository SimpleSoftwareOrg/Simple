#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_store/tests/knowhow_store_kit.h"

static knowhow_store_state state;

static void t_a_text_is_kept_until_its_version_is_stored(ctest_t *test) {
    memset(&state, 0, sizeof state);
    store_kit_set(&state, 7, 1, "one");
    store_kit_set(&state, 8, 1, "other");
    store_kit_set(&state, 7, 2, "two");
    CHECK_EQ_U64(test, state.texts.count, 3);
    CHECK(test, store_kit_holds(&state, 7, 1, "Tone") && store_kit_holds(&state, 8, 1, "Tother"));
    store_kit_stored(&state, 8, 1, 6);
    CHECK_EQ_U64(test, state.texts.count, 2);
    CHECK(test, store_kit_holds(&state, 7, 1, "Tone") && store_kit_holds(&state, 7, 2, "Ttwo"));
    CHECK(test, !store_kit_holds(&state, 8, 1, "Tother"));
    CHECK_EQ_U64(test, state.texts.used, 8);
    CHECK_EQ_U64(test, state.texts.pool[8], 0);
    CHECK(test, store_kit_sound(&state));
}

static void t_a_wrong_confirmation_or_a_repeated_version_changes_nothing(ctest_t *test) {
    memset(&state, 0, sizeof state);
    store_kit_set(&state, 7, 1, "one");
    store_kit_stored(&state, 7, 1, 5);
    store_kit_stored(&state, 7, 2, 4);
    store_kit_stored(&state, 9, 1, 4);
    store_kit_set(&state, 7, 1, "again");
    CHECK_EQ_U64(test, state.texts.count, 1);
    CHECK(test, store_kit_holds(&state, 7, 1, "Tone"));
    CHECK_EQ_U64(test, state.texts.dropped, 0);
}

static void t_the_oldest_text_goes_when_the_rows_are_full(ctest_t *test) {
    memset(&state, 0, sizeof state);
    for (uint32_t version = 1; version <= KNOWHOW_STORE_ROWS; version++) store_kit_set(&state, 7, version, "x");
    CHECK_EQ_U64(test, state.texts.count, KNOWHOW_STORE_ROWS);
    CHECK_EQ_U64(test, state.texts.dropped, 0);
    store_kit_set(&state, 7, KNOWHOW_STORE_ROWS + 1u, "y");
    CHECK_EQ_U64(test, state.texts.count, KNOWHOW_STORE_ROWS);
    CHECK_EQ_U64(test, state.texts.dropped, 1);
    CHECK(test, !store_kit_holds(&state, 7, 1, "Tx") && store_kit_holds(&state, 7, 2, "Tx"));
    CHECK(test, store_kit_holds(&state, 7, KNOWHOW_STORE_ROWS + 1u, "Ty") && store_kit_sound(&state));
}

static void t_the_oldest_texts_go_when_the_pool_is_full(ctest_t *test) {
    static char body[60000];
    memset(&state, 0, sizeof state);
    memset(body, 'b', sizeof body - 1u);
    for (uint32_t version = 1; version <= 8; version++) store_kit_set(&state, 7, version, body);
    CHECK_EQ_U64(test, state.texts.count, 8);
    CHECK_EQ_U64(test, state.texts.used, 480000);
    store_kit_set(&state, 7, 9, body);
    CHECK_EQ_U64(test, state.texts.count, 8);
    CHECK_EQ_U64(test, state.texts.dropped, 1);
    CHECK_EQ_U64(test, state.texts.rows[0].version, 2);
    CHECK(test, store_kit_sound(&state));
}

static void t_a_restored_version_needs_no_copy(ctest_t *test) {
    static _Alignas(8) unsigned char payload[128];
    knowhow_kit_article spec = {.article = 7, .version = 3, .editor = KIT_EDITOR, .access = KNOWHOW_ACCESS_STAFF,
                                .flags = KNOWHOW_FLAG_RESTORED, .texts = {"T", "one", "", ""}};
    memset(&state, 0, sizeof state);
    store_kit_fold(&state, KNOWHOW_ARTICLE_SET, payload, knowhow_kit_payload(&spec, payload, sizeof payload));
    CHECK_EQ_U64(test, state.texts.count, 0);
}

CTEST_SUITE("knowhow_store",
            {"a_text_is_kept_until_its_version_is_stored", t_a_text_is_kept_until_its_version_is_stored},
            {"a_wrong_confirmation_or_a_repeated_version_changes_nothing",
             t_a_wrong_confirmation_or_a_repeated_version_changes_nothing},
            {"the_oldest_text_goes_when_the_rows_are_full", t_the_oldest_text_goes_when_the_rows_are_full},
            {"the_oldest_texts_go_when_the_pool_is_full", t_the_oldest_texts_go_when_the_pool_is_full},
            {"a_restored_version_needs_no_copy", t_a_restored_version_needs_no_copy})
