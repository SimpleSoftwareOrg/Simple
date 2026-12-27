#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/handback/handback.h"
#include "ctest/ctest.h"
#include "lib/mod/project/catalog/project_book.h"
#include "systems/factory_work/projects/catalog/projects_kinds.h"

static bool is_input(const evhost_input *input) {
    const ev_system *system = factory_application.systems[input->system];
    for (uint16_t row = 0; row < system->input_count; row++) {
        if (system->inputs[row].kind == input->kind) return true;
    }
    return false;
}

static void inputs_fit(ctest_t *test) {
    CHECK(test, handback_today.again_count > 0 && handback_today.again_count <= handback_today.input_count);
    for (uint32_t index = 0; index < handback_today.input_count; index++) CHECK(test, is_input(&handback_today.inputs[index]));
}

static void skips_exist(ctest_t *test) {
    for (uint16_t row = 0; row < handback_today.skip_count; row++) {
        const char *name = handback_kind_name(&factory_application, handback_today.skips[row].system, handback_today.skips[row].kind);
        CHECK(test, strcmp(name, handback_kind_name(&factory_application, 0, EV_NO_KIND)) != 0);
    }
    CHECK(test, handback_today.skip_count <= EVHOST_MAX_SKIPPED_KINDS);
}

static bool may_be_skipped(uint16_t kind) {
    for (uint16_t row = 0; row < handback_today.skip_count; row++) {
        if (handback_today.skips[row].kind == kind) return true;
    }
    return false;
}

static void project_is_taken(ctest_t *test) {
    static project_book book;
    project_set event;
    uint32_t found = 0;
    memset(&book, 0, sizeof book);
    for (uint32_t index = 0; index < handback_today.input_count; index++) {
        const evhost_input *input = &handback_today.inputs[index];
        const unsigned char *bytes = input->payload;
        if (input->kind != PROJECTS_SET) continue;
        found++;
        memcpy(&event, bytes, sizeof event);
        CHECK_EQ_I64(test, project_may_set(&book, &event, (ev_bytes){.bytes = bytes + sizeof event, .len = input->len - sizeof event}),
                     PROJECT_TAKEN);
    }
    CHECK_EQ_U64(test, found, 1);
    CHECK(test, may_be_skipped(PROJECTS_SET) && !may_be_skipped(PROJECTS_HELD));
}

CTEST_SUITE("handback_plan",
           {"the_project_of_the_check_is_taken_by_the_book", project_is_taken},
           {"every_input_of_the_check_is_an_input_of_the_factory", inputs_fit},
           {"every_kind_that_may_be_skipped_is_in_a_catalog", skips_exist})
