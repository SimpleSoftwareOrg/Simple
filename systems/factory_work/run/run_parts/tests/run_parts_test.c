#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_parts/run_parts.h"

enum { PARTS_LEAST = 80, CHILDREN_LEAST = 40, LABEL_BYTES = 64 };

static bool is_part(const char *name, size_t len) {
    for (uint32_t index = 0; run_screen_part_at(index) != NULL; index++) {
        const char *known = run_screen_part_at(index)->name;
        if (strlen(known) == len && memcmp(known, name, len) == 0) return true;
    }
    return false;
}

static uint32_t check_names(ctest_t *test, const char *json) {
    uint32_t seen = 0;
    const char *open = strchr(json, '"');
    while (open != NULL) {
        const char *close = strchr(open + 1, '"');
        CHECK(test, close != NULL);
        if (close == NULL) return seen;
        CHECK(test, is_part(open + 1, (size_t)(close - open) - 1u));
        seen++;
        open = strchr(close + 1, '"');
    }
    return seen;
}

static uint32_t check_children(ctest_t *test, const run_screen_part *part) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < part->count; index++) {
        const run_screen_prop *prop = &part->props[index];
        CHECK(test, prop->key != NULL && prop->json != NULL);
        if (strcmp(prop->key, "child") != 0 && strcmp(prop->key, "children") != 0) continue;
        if (prop->json[0] != '{') seen += check_names(test, prop->json);
    }
    return seen;
}

static void t_a_name_is_given_once(ctest_t *test) {
    uint32_t count = 0;
    for (const run_screen_part *part = run_screen_part_at(0); part != NULL; part = run_screen_part_at(count)) {
        CHECK(test, part->type != NULL && part->type[0] != '\0');
        for (uint32_t other = 0; other < count; other++) {
            CHECK(test, strcmp(part->name, run_screen_part_at(other)->name) != 0);
        }
        count++;
    }
    CHECK(test, count >= PARTS_LEAST);
    CHECK(test, run_screen_part_at(UINT32_MAX) == NULL);
}

static void t_a_named_child_is_a_part(ctest_t *test) {
    uint32_t seen = 0;
    for (uint32_t index = 0; run_screen_part_at(index) != NULL; index++) seen += check_children(test, run_screen_part_at(index));
    CHECK(test, seen >= CHILDREN_LEAST);
}

static bool labelled(const char *name, const char *before, uint32_t number) {
    char want[LABEL_BYTES];
    (void)snprintf(want, sizeof want, "\"%s (empty: %u)\"", before, number);
    for (uint32_t index = 0; run_screen_part_at(index) != NULL; index++) {
        const run_screen_part *part = run_screen_part_at(index);
        if (strcmp(part->name, name) == 0) return strcmp(part->props[0].key, "label") == 0 && strcmp(part->props[0].json, want) == 0;
    }
    return false;
}

static void t_the_form_names_the_real_defaults(ctest_t *test) {
    CHECK(test, labelled("run_minutes", "Minutes", RUN_ASKED_WALL_DEFAULT_MS / RUN_MINUTE_MS));
    CHECK(test, labelled("run_steps", "Steps", RUN_STEPS_DEFAULT));
}

CTEST_SUITE("run_parts",
            {"a_name_is_given_once", t_a_name_is_given_once},
            {"a_named_child_is_a_part", t_a_named_child_is_a_part},
            {"the_form_names_the_real_defaults", t_the_form_names_the_real_defaults})
