#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/hash.h"

static uint32_t fnv_of(const char *text) {
    return core_fnv1a32((const unsigned char *)text, strlen(text));
}

static void fnv_gives_the_values_its_authors_publish(ctest_t *t) {
    CHECK_EQ_U64(t, fnv_of(""), 0x811C9DC5u);
    CHECK_EQ_U64(t, fnv_of("a"), 0xE40C292Cu);
    CHECK_EQ_U64(t, fnv_of("foobar"), 0xBF9CF968u);
}

static void fnv_takes_every_byte_as_it_is(ctest_t *t) {
    static const unsigned char bytes[] = {0x00, 0x80, 0xFF};
    uint32_t hash = 0x811C9DC5u;
    for (size_t place = 0; place < sizeof bytes; place++) hash = (hash ^ bytes[place]) * 0x01000193u;
    CHECK_EQ_U64(t, core_fnv1a32(bytes, sizeof bytes), hash);
    CHECK(t, core_fnv1a32(bytes, 1) != core_fnv1a32(bytes, 0));
}

static void the_mixing_step_gives_the_known_run_of_splitmix(ctest_t *t) {
    static const uint64_t known[] = {6457827717110365317u, 3203168211198807973u, 9817491932198370423u, 4593380528125082431u, 16408922859458223821u};
    uint64_t state = 1234567;
    for (size_t place = 0; place < sizeof known / sizeof known[0]; place++) {
        state += 0x9E3779B97F4A7C15u;
        CHECK_EQ_U64(t, core_mix64(state), known[place]);
    }
}

static void the_mixing_step_leaves_only_zero_at_zero(ctest_t *t) {
    CHECK_EQ_U64(t, core_mix64(0), 0);
    for (uint32_t bit = 0; bit < 64; bit++) CHECK(t, core_mix64(UINT64_C(1) << bit) != 0);
}

CTEST_SUITE("hash",
    {"fnv_gives_the_values_its_authors_publish", fnv_gives_the_values_its_authors_publish},
    {"fnv_takes_every_byte_as_it_is", fnv_takes_every_byte_as_it_is},
    {"the_mixing_step_gives_the_known_run_of_splitmix", the_mixing_step_gives_the_known_run_of_splitmix},
    {"the_mixing_step_leaves_only_zero_at_zero", the_mixing_step_leaves_only_zero_at_zero})
