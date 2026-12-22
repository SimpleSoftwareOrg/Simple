#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/proc/tests/kit.h"

enum { TAG_TEXT = 128 };

static char expected[TAG_TEXT];

static size_t tag_text(uint64_t run_id) {
    int len = snprintf(expected, sizeof expected, "SIMPLE_PROC_TAG=kitkey01:%u:%llu", (unsigned)KIT_OUT_START,
                       (unsigned long long)run_id);
    return (size_t)len + 1u;
}

static const simproc_child *first_child(void) {
    return simproc_child_of(&procd_kit.world, SIMPROC_FIRST_PID);
}

static void t_a_keyed_driver_puts_the_tag_first(ctest_t *test) {
    CHECK(test, procd_kit_ready_keyed());
    CHECK(test, procd_kit_started(7u, KIT_ECHO, KIT_WALL_MS));
    const simproc_child *child = first_child();
    CHECK(test, child != NULL);
    if (child == NULL) return;
    size_t len = tag_text(7u);
    memcpy(expected + len, "LANG=C", 7u);
    CHECK_EQ_U64(test, child->env_count, 2u);
    CHECK_EQ_MEM(test, child->env, child->env_len, expected, len + 7u);
}

static void t_a_driver_without_a_key_adds_no_tag(ctest_t *test) {
    CHECK(test, procd_kit_ready());
    CHECK(test, procd_kit_started(8u, KIT_ECHO, KIT_WALL_MS));
    const simproc_child *child = first_child();
    CHECK(test, child != NULL);
    if (child == NULL) return;
    CHECK_EQ_U64(test, child->env_count, 1u);
    CHECK_EQ_MEM(test, child->env, child->env_len, "LANG=C", 7u);
}

static void t_the_tag_holds_the_largest_run_id(ctest_t *test) {
    CHECK(test, procd_kit_ready_keyed());
    CHECK(test, procd_kit_started(UINT64_MAX, KIT_HANG, KIT_WALL_MS));
    const simproc_child *child = first_child();
    CHECK(test, child != NULL);
    if (child == NULL) return;
    size_t len = tag_text(UINT64_MAX);
    CHECK_EQ_U64(test, child->env_count, 1u);
    CHECK_EQ_MEM(test, child->env, child->env_len, expected, len);
    CHECK(test, strstr(expected, ":18446744073709551615") != NULL);
}

CTEST_SUITE("procd_tag",
            {"a_keyed_driver_puts_the_tag_first", t_a_keyed_driver_puts_the_tag_first},
            {"a_driver_without_a_key_adds_no_tag", t_a_driver_without_a_key_adds_no_tag},
            {"the_tag_holds_the_largest_run_id", t_the_tag_holds_the_largest_run_id})
