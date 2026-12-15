#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_store/tests/knowhow_store_bench.h"

enum { STORIES = 60, STEPS = 10, ARTICLES = 3, RUN_MOST = 32, BYTE_SHIFT = 56 };

static uint32_t articles[ARTICLES];
static uint32_t article_count;
static uint64_t random_state;

static uint8_t next_byte(void) {
    random_state = random_state * 6364136223846793005u + 1442695040888963407u;
    return (random_state >> BYTE_SHIFT) & UINT8_MAX;
}

static void save(uint8_t byte) {
    char arguments[96];
    if (article_count < ARTICLES && (byte & 1u) != 0u) {
        (void)snprintf(arguments, sizeof arguments, "{\"title\":\"Article %u\"}", byte);
        (void)store_bench_ask(KNOWHOW_TOOL_CREATE, arguments);
        articles[article_count++] = store_bench_open_write()->article;
        return;
    }
    if (article_count == 0u) return;
    (void)snprintf(arguments, sizeof arguments, "{\"article\":%u,\"body\":\"Text %u\"}", articles[byte % article_count], byte);
    (void)store_bench_ask(KNOWHOW_TOOL_UPDATE, arguments);
}

static bool invented_answer(void) {
    io_blob_stored answer = {.bytes = next_byte() % 24u, .system = 6, .source = 1u + next_byte() % 2u,
                             .outcome = next_byte() % (IO_STORED_EXPIRED + 1u)};
    uint32_t article = article_count == 0u ? next_byte() : articles[next_byte() % article_count];
    if (answer.source == IO_SOURCE_PARTS) answer.bytes += KNOWHOW_TEXT_MAX;
    answer.stream = ((uint64_t)article << 32) | (next_byte() % 6u);
    return store_bench_send(&answer);
}

static bool one(uint8_t byte) {
    switch (byte >> 5) {
    case 0: return store_bench_restart();
    case 1:
    case 2: return store_bench_open_write()->article == 0u || store_bench_answer(byte % (IO_STORED_EXPIRED + 1u));
    case 3: return invented_answer();
    default: save(byte); return true;
    }
}

static bool all_stored(void) {
    const knowhow_book *book = store_bench_book();
    for (uint32_t index = 0; index < knowhow_keep_count(book); index++) {
        const knowhow_keep_article *article = &book->articles[index];
        for (uint32_t place = 0; place < knowhow_keep_kept(article); place++) {
            if (article->versions[place].stored != KNOWHOW_KEEP_STORED) return false;
        }
    }
    return true;
}

static bool story(uint64_t seed) {
    random_state = seed;
    article_count = 0;
    if (!store_bench_reset()) return false;
    for (uint32_t step = 0; step < STEPS; step++) {
        if (!one(next_byte())) return false;
    }
    if (!store_bench_restart()) return false;
    for (uint32_t run = 0; run < RUN_MOST && store_bench_open_write()->article != 0u; run++) {
        if (!store_bench_answer(IO_STORED_OK)) return false;
    }
    return all_stored() && store_bench_refolds_same();
}

static void t_one_more_start_ends_every_story_with_all_versions_stored(ctest_t *test) {
    for (uint64_t seed = 1; seed <= STORIES; seed++) CHECK(test, story(seed));
}

CTEST_SUITE("knowhow_store_random",
            {"one_more_start_ends_every_story_with_all_versions_stored",
             t_one_more_start_ends_every_story_with_all_versions_stored})
