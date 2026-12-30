#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_bench.h"
#include "systems/house/knowhow/knowhow_keep/tests/knowhow_keep_kit.h"

static const char closing[] = "{\"title\":\"Closing the bar\",\"body\":\"Count the till.\",\"steps\":[\"Open\",\"Close\"],"
                              "\"tags\":[\"bar\",\"door\"],\"category\":3}";
static char asked[256];
static char expected[1024];

static const char *with_article(const char *format, uint32_t article) {
    (void)snprintf(asked, sizeof asked, "{\"article\":%u%s}", article, format);
    return asked;
}

static const char *text_for(const char *head, uint32_t article, const char *rest) {
    (void)snprintf(expected, sizeof expected, "%s%u%s", head, article, rest);
    return expected;
}

static uint32_t stored_update(uint32_t article, const char *more) {
    uint32_t version = bench_change(KNOWHOW_TOOL_UPDATE, with_article(more, article));
    if (version == 0u || bench_store(IO_STORED_OK) != EVTEST_OK || knowhow_ask_bench_fold_outputs() != EVTEST_OK) return 0;
    return version;
}

static void t_an_update_keeps_the_fields_not_given(ctest_t *test) {
    knowhow_keep_parts parts;
    uint32_t article;
    const knowhow_keep_article *kept;
    CHECK(test, knowhow_ask_bench_reset());
    article = bench_create(closing);
    CHECK_EQ_U64(test, stored_update(article, ",\"body\":\"Count the till twice.\",\"access\":\"owners\""), 2);
    kept = knowhow_keep_find(knowhow_ask_bench_book(), article);
    CHECK_EQ_U64(test, kept->latest, 2);
    CHECK_EQ_U64(test, kept->access, KNOWHOW_ACCESS_OWNERS);
    CHECK_EQ_U64(test, kept->category, 3);
    CHECK(test, knowhow_keep_text_of(bench_text(), article, knowhow_keep_latest(kept), &parts));
    CHECK(test, memcmp(parts.parts[0].ptr, "Closing the bar", 15) == 0);
    CHECK(test, memcmp(parts.parts[1].ptr, "Count the till twice.", 21) == 0);
    CHECK(test, memcmp(parts.parts[2].ptr, "Open\nClose", 10) == 0);
    CHECK_EQ_U64(test, knowhow_keep_version_of(kept, 2)->stored, KNOWHOW_KEEP_STORED);
    CHECK(test, knowhow_ask_bench_answer_is(KNOWHOW_TOOL_UPDATE, with_article(",\"steps\":[]", article),
                                text_for("Updated article ", article, ", version 3: Closing the bar\n")));
}

static void t_an_update_needs_a_change_and_known_arguments(ctest_t *test) {
    uint32_t article;
    CHECK(test, knowhow_ask_bench_reset());
    article = bench_create(closing);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_UPDATE, BENCH_OWNER, with_article("", article),
                                 "nothing to change: give title, body, steps, tags, category or access\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_UPDATE, BENCH_OWNER, with_article(",\"colour\":1", article),
                                 "unknown argument: colour.\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_UPDATE, BENCH_OWNER, "{}", "article is required\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_UPDATE, BENCH_OWNER, with_article(",\"category\":256", article),
                                 "category must be a number from 0 to 255\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_UPDATE, BENCH_OWNER, with_article(",\"access\":\"all\"", article),
                                 "access must be staff or owners\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_UPDATE, BENCH_OWNER, with_article(",\"tags\":[\"a,b\"]", article),
                                 "each tag must be 1 to 64 bytes of UTF-8 text without commas or control characters\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_UPDATE, BENCH_OWNER, with_article(",\"steps\":[\"\"]", article),
                                 "each step must be 1 to 1,000 bytes of UTF-8 text without control characters\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_UPDATE, BENCH_OWNER, with_article(",\"steps\":\"Open\"", article),
                                 "steps must be a list of at most 64 strings\n"));
}

static void t_staff_cannot_update_and_hidden_articles_are_not_found(ctest_t *test) {
    uint32_t article;
    uint32_t secret;
    CHECK(test, knowhow_ask_bench_reset());
    article = bench_create(closing);
    secret = bench_create("{\"title\":\"Safe code\",\"access\":\"owners\"}");
    CHECK(test, article != 0u && secret != 0u && article != secret);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_UPDATE, BENCH_STAFF, with_article(",\"body\":\"x\"", article),
                                 "Refused: only owners can update or restore know-how articles; nothing was changed.\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_UPDATE, BENCH_STAFF, with_article(",\"body\":\"x\"", secret),
                                 text_for("Not found: there is no know-how article ", secret, ".\n")));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_UPDATE, BENCH_STAFF, with_article(",\"body\":\"x\"", 4242),
                                 "Not found: there is no know-how article 4242.\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_UPDATE, BENCH_OWNER, with_article(",\"body\":\"x\"", 4242),
                                 "Not found: there is no know-how article 4242.\n"));
}

static void t_staff_do_not_see_owners_only_articles(ctest_t *test) {
    uint32_t secret;
    CHECK(test, knowhow_ask_bench_reset());
    secret = bench_create("{\"title\":\"Safe code\",\"access\":\"owners\"}");
    CHECK(test, secret != 0u);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_GET, BENCH_STAFF, with_article("", secret),
                                 text_for("Not found: there is no know-how article ", secret, ".\n")));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_HISTORY, BENCH_STAFF, with_article("", secret),
                                 text_for("Not found: there is no know-how article ", secret, ".\n")));
}

static bool restored_set_is(uint32_t article) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    knowhow_article_set set;
    if (knowhow_ask_bench_outputs() != 3u || !knowhow_ask_bench_output_payload(0, &payload, &bytes)) return false;
    memcpy(&set, payload, sizeof set);
    if (set.article != article || set.version != 3u || set.flags != KNOWHOW_FLAG_RESTORED || set.body_bytes != 15u) return false;
    return memcmp(payload + sizeof set, "Closing the barCount the till.", 30) == 0;
}

static bool restored_is(uint32_t article, const knowhow_keep_version *old) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    knowhow_body_stored stored;
    if (!restored_set_is(article)) return false;
    if (knowhow_ask_bench_output_kind(1) != KNOWHOW_BODY_STORED || !knowhow_ask_bench_output_payload(1, &payload, &bytes)) return false;
    memcpy(&stored, payload, sizeof stored);
    return stored.version == 3u && stored.bytes == 48u && memcmp(stored.hash, old->hash, sizeof stored.hash) == 0;
}

static void t_restore_reads_the_stored_text_and_makes_a_new_version(ctest_t *test) {
    uint32_t article;
    const knowhow_keep_article *kept;
    CHECK(test, knowhow_ask_bench_reset());
    article = bench_create(closing);
    CHECK_EQ_U64(test, stored_update(article, ",\"body\":\"Count it twice.\""), 2);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_RESTORE, with_article(",\"version\":1", article)), EVTEST_OK);
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 1);
    CHECK_EQ_U64(test, knowhow_ask_bench_output_kind(0), KNOWHOW_VERSION_WANTED);
    CHECK_EQ_I64(test, bench_wanted(), EVTEST_OK);
    kept = knowhow_keep_find(knowhow_ask_bench_book(), article);
    CHECK(test, restored_is(article, knowhow_keep_version_of(kept, 1)));
    CHECK_EQ_I64(test, knowhow_ask_bench_fold_outputs(), EVTEST_OK);
    CHECK_EQ_U64(test, kept->latest, 3);
    CHECK_EQ_U64(test, knowhow_keep_version_of(kept, 3)->stored, KNOWHOW_KEEP_STORED);
    CHECK_EQ_U64(test, knowhow_keep_version_of(kept, 3)->flags, KNOWHOW_FLAG_RESTORED);
}

static void t_restore_refuses_the_current_a_lost_or_an_unstored_version(ctest_t *test) {
    uint32_t article;
    CHECK(test, knowhow_ask_bench_reset());
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_CREATE, closing), EVTEST_OK);
    CHECK_EQ_I64(test, knowhow_ask_bench_fold_outputs(), EVTEST_OK);
    article = knowhow_ask_bench_book()->articles[0].article;
    CHECK_EQ_U64(test, stored_update(article, ",\"body\":\"Count it twice.\""), 2);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_RESTORE, BENCH_OWNER, with_article(",\"version\":2", article),
                                 "version 2 is already the current version; nothing was changed\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_RESTORE, BENCH_OWNER, with_article(",\"version\":1", article),
                                 "Refused: the text of that version was not stored, so it cannot be restored; nothing was changed.\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_RESTORE, BENCH_OWNER, with_article(",\"version\":9", article),
                                 text_for("Not found: article ", article,
                                          " does not keep that version; its history keeps the last 32 versions.\n")));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_RESTORE, BENCH_STAFF, with_article(",\"version\":1", article),
                                 "Refused: only owners can update or restore know-how articles; nothing was changed.\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_RESTORE, BENCH_OWNER, with_article("", article), "version is required\n"));
}

static void t_a_full_base_or_pool_refuses_a_new_article(ctest_t *test) {
    static knowhow_keep_state staged;
    static char body[60100];
    knowhow_kit_article spec = {.version = 1, .editor = 1, .access = KNOWHOW_ACCESS_STAFF, .texts = {"T", "", "", ""}};
    memset(&staged, 0, sizeof staged);
    for (uint32_t article = 1; article <= KNOWHOW_KEEP_ARTICLES; article++) {
        spec.article = article;
        knowhow_kit_set(&staged, &spec);
    }
    CHECK(test, knowhow_ask_bench_reset() && knowhow_ask_bench_preset(&staged));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, BENCH_OWNER, closing,
                                 "Refused: the know-how base is full: 512 articles; nothing was changed.\n"));
    memset(&staged, 0, sizeof staged);
    memset(body, 'b', 59990);
    spec.texts[1] = body;
    for (uint32_t article = 1; article <= 34; article++) {
        spec.article = article;
        knowhow_kit_set(&staged, &spec);
    }
    CHECK(test, knowhow_ask_bench_reset() && knowhow_ask_bench_preset(&staged));
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_CREATE, "{\"title\":\"Short\"}"), EVTEST_OK);
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 4);
    memset(body, 0, sizeof body);
    strcpy(body, "{\"title\":\"Longer\",\"body\":\"");
    memset(body + 26, 'x', 57400);
    strcpy(body + 26 + 57400, "\"}");
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, BENCH_OWNER, body,
                                 "Refused: the search text of the know-how base is full (2 MiB); nothing was changed.\n"));
}

CTEST_SUITE("knowhow_ask_change",
            {"an_update_keeps_the_fields_not_given", t_an_update_keeps_the_fields_not_given},
            {"an_update_needs_a_change_and_known_arguments", t_an_update_needs_a_change_and_known_arguments},
            {"staff_cannot_update_and_hidden_articles_are_not_found", t_staff_cannot_update_and_hidden_articles_are_not_found},
            {"staff_do_not_see_owners_only_articles", t_staff_do_not_see_owners_only_articles},
            {"restore_reads_the_stored_text_and_makes_a_new_version", t_restore_reads_the_stored_text_and_makes_a_new_version},
            {"restore_refuses_the_current_a_lost_or_an_unstored_version",
             t_restore_refuses_the_current_a_lost_or_an_unstored_version},
            {"a_full_base_or_pool_refuses_a_new_article", t_a_full_base_or_pool_refuses_a_new_article})
