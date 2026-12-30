#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256_steps.h"

enum { TEXT_BYTES = 300 };

static uint8_t text[TEXT_BYTES];

static void t_a_text_in_steps_has_the_digest_of_the_whole(ctest_t *test) {
    uint8_t whole[SHA256_BYTES];
    for (size_t index = 0; index < TEXT_BYTES; index++) text[index] = (uint8_t)(index % UINT8_MAX);
    CHECK(test, sha256_of(text, TEXT_BYTES, whole));
    for (size_t step = 1; step <= TEXT_BYTES; step++) {
        sha256_steps steps;
        uint8_t digest[SHA256_BYTES] = {0};
        sha256_steps_begin(&steps);
        for (size_t place = 0; place < TEXT_BYTES; place += step) {
            const size_t left = TEXT_BYTES - place;
            sha256_steps_add(&steps, text + place, left < step ? left : step);
        }
        CHECK(test, sha256_steps_end(&steps, digest));
        CHECK(test, memcmp(digest, whole, sizeof digest) == 0);
    }
}

static void t_no_step_gives_the_digest_of_nothing(ctest_t *test) {
    sha256_steps steps;
    uint8_t digest[SHA256_BYTES] = {0};
    uint8_t empty[SHA256_BYTES];
    CHECK(test, sha256_of(NULL, 0, empty));
    sha256_steps_begin(&steps);
    sha256_steps_add(&steps, NULL, 0);
    CHECK(test, sha256_steps_end(&steps, digest));
    CHECK(test, memcmp(digest, empty, sizeof digest) == 0);
}

static void t_a_refused_step_leaves_no_digest(ctest_t *test) {
    sha256_steps steps;
    uint8_t digest[SHA256_BYTES] = {0};
    sha256_steps_begin(&steps);
    sha256_steps_add(&steps, NULL, 1);
    sha256_steps_add(&steps, text, 1);
    CHECK(test, !sha256_steps_end(&steps, digest));
    sha256_steps_begin(&steps);
    CHECK(test, !sha256_steps_end(&steps, NULL));
}

CTEST_SUITE("sha256_steps",
            {"a_text_in_steps_has_the_digest_of_the_whole", t_a_text_in_steps_has_the_digest_of_the_whole},
            {"no_step_gives_the_digest_of_nothing", t_no_step_gives_the_digest_of_nothing},
            {"a_refused_step_leaves_no_digest", t_a_refused_step_leaves_no_digest})
