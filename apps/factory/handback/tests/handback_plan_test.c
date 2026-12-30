#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/handback/handback.h"
#include "apps/factory/handback/tests/handback_older.h"
#include "ctest/ctest.h"
#include "lib/mod/project/catalog/project_book.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/factory_work/projects/catalog/projects_kinds.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"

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

static void skips_are_these(ctest_t *test) {
    static const uint16_t kinds[] = {PROJECTS_SET, PROJECTS_HELD, RUN_PATCH_GUARDED, RUN_GUARD_CHECK, RUN_LIST_ASKED, RUN_PROJECT_ISSUES,
                                     RUN_LIST_CHECK, SCREEN_UI_VIEWER};
    CHECK_EQ_U64(test, handback_today.skip_count, sizeof kinds / sizeof kinds[0]);
    for (size_t row = 0; row < sizeof kinds / sizeof kinds[0]; row++) {
        CHECK_EQ_U64(test, handback_today.skips[row].kind, kinds[row]);
        CHECK_EQ_U64(test, handback_today.skips[row].system, FACTORY_TASK);
    }
}

static void older_is_whole(ctest_t *test) {
    static handback_plan older;
    evwire_report report = {0};
    evwire_args args = {.mode = EVWIRE_STRICT};
    handback_older_make(&older);
    args.application = older.host->application;
    CHECK_EQ_I64(test, evwire_check(&args, &report), EVWIRE_OK);
    CHECK(test, strcmp(handback_kind_name(args.application, FACTORY_TASK, RUN_PATCH_GUARDED), "run.patch.guarded") != 0);
    CHECK(test, strcmp(handback_kind_name(args.application, FACTORY_TASK, PROJECTS_HELD), "project.held") != 0);
    CHECK(test, strcmp(handback_kind_name(args.application, FACTORY_TASK, SCREEN_UI_VIEWER), "ui.viewer") != 0);
}

static void hold_is_lifted(ctest_t *test) {
    static project_book book;
    project_set set;
    project_held held;
    uint32_t holds = 0;
    memset(&book, 0, sizeof book);
    for (uint32_t index = 0; index < handback_today.input_count; index++) {
        const evhost_input *input = &handback_today.inputs[index];
        const unsigned char *bytes = input->payload;
        if (input->kind == PROJECTS_SET) {
            memcpy(&set, bytes, sizeof set);
            project_book_on_set(&book, &(ev_head){.seq = 1}, &set, (ev_bytes){.bytes = bytes + sizeof set, .len = input->len - sizeof set});
        }
        if (input->kind != PROJECTS_HELD) continue;
        memcpy(&held, bytes, sizeof held);
        CHECK_EQ_I64(test, project_may_hold(&book, &held), PROJECT_TAKEN);
        project_book_on_held(&book, &(ev_head){.seq = 2}, &held, (ev_bytes){.bytes = bytes + sizeof held, .len = 0});
        holds++;
        CHECK_EQ_I64(test, project_may_start(&book.rows[0]), held.act == PROJECT_LIFTS);
    }
    CHECK_EQ_U64(test, holds, 2);
    CHECK(test, book.count == 1 && project_may_start(&book.rows[0]));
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
    CHECK(test, may_be_skipped(PROJECTS_SET) && !may_be_skipped(RUN_PROJECT_ASKED) && !may_be_skipped(RUN_PROJECT_SET));
}

CTEST_SUITE("handback_plan",
           {"the_project_of_the_check_is_taken_by_the_book", project_is_taken},
    {"the_hold_among_the_inputs_is_taken_and_lifted", hold_is_lifted},
           {"every_input_of_the_check_is_an_input_of_the_factory", inputs_fit},
           {"the_pretended_older_program_is_wired_and_lacks_the_kinds", older_is_whole},
           {"only_these_kinds_may_be_skipped", skips_are_these},
           {"every_kind_that_may_be_skipped_is_in_a_catalog", skips_exist})
