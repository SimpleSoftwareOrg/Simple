#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/projects/catalog/projects_kinds.h"
#include "systems/factory_work/projects/projects_keep/projects_keep.h"
#include "systems/factory_work/shared/factory_projects/factory_projects.h"

enum { KEEP_AREA = 65536, KEEP_JOURNAL = 8192, KEEP_PAYLOAD = 512 };

static evtest_kit kit;
static project_book book;
static projects_keep_state keep;
static _Alignas(8) unsigned char area[KEEP_AREA];
static _Alignas(8) unsigned char journal[KEEP_JOURNAL];
static _Alignas(8) unsigned char payload[KEEP_PAYLOAD];

static const ev_instance keep_instances[] = {{.module = &projects_keep_module, .state = &keep, .state_bytes = sizeof keep}};
static const ev_instance keep_shared[] = {{.module = &factory_projects_module, .state = &book, .state_bytes = sizeof book}};
static const ev_subsystem keep_subsystem = {
    .name = "projects", .catalog = &factory_projects_catalog, .instances = keep_instances, .instance_count = 1};
static const ev_kind_ref keep_inputs[] = {{PROJECTS_SET, &project_set_entry}, {PROJECTS_HELD, &project_held_entry}};

static bool open_kit(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &keep_subsystem, .module = "projects.keep", .shared = keep_shared,
                            .shared_count = 1, .area = area, .area_bytes = sizeof area};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = 1024, .inputs = keep_inputs,
                               .input_count = 2};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static uint16_t put_text(uint32_t *used, const char *text) {
    size_t len = strlen(text);
    memcpy(payload + *used, text, len);
    *used += len & UINT16_MAX;
    return len & UINT16_MAX;
}

static bool set_project(uint32_t project, uint32_t version, const char *name, const char *repository) {
    project_set event = {.project = project, .version = version, .digest_form = PROJECT_DIGEST_FORM, .state = PROJECT_OPEN,
                         .starts = PROJECT_STARTS_NOBODY, .release = PROJECT_RELEASE_NONE, .forge = PROJECT_FORGE_GITHUB};
    uint32_t used = sizeof event;
    event.name_bytes = put_text(&used, name);
    event.repository_bytes = put_text(&used, repository);
    event.branch_bytes = put_text(&used, "main");
    event.label_bytes = put_text(&used, "factory");
    memcpy(payload, &event, sizeof event);
    return evtest_kit_fold(&kit, &(evtest_event){.kind = PROJECTS_SET, .len = used, .payload = payload, .time_us = 5000}) == EVTEST_OK;
}

static bool hold_project(uint32_t project) {
    project_held event = {.project = project, .act = PROJECT_HOLDS, .holder = PROJECT_BY_PERSON, .runs = PROJECT_RUNS_GO_ON};
    return evtest_kit_fold(&kit, &(evtest_event){.kind = PROJECTS_HELD, .len = sizeof event, .payload = &event, .time_us = 6000}) ==
           EVTEST_OK;
}

static void t_both_events_go_into_the_book(ctest_t *test) {
    CHECK(test, open_kit());
    CHECK(test, set_project(1, 1, "First", "someone/first"));
    CHECK(test, set_project(2, 1, "Second", "someone/second"));
    CHECK_EQ_U64(test, book.count, 2);
    CHECK_EQ_U64(test, book.refused, 0);
    CHECK(test, project_may_start(project_find(&book, 2)));
    CHECK(test, hold_project(2));
    CHECK_EQ_MEM(test, &book, sizeof book, &keep.book, sizeof keep.book);
    CHECK(test, !project_may_start(project_find(&book, 2)) && project_may_start(project_find(&book, 1)));
}

static void t_a_number_with_another_repository_is_refused(ctest_t *test) {
    CHECK(test, open_kit());
    CHECK(test, set_project(2, 1, "Second", "someone/second"));
    CHECK(test, set_project(2, 2, "Second", "someone/other"));
    CHECK_EQ_U64(test, book.refused, 1);
    CHECK_EQ_U64(test, project_find(&book, 2)->facts.version, 1);
}

CTEST_SUITE("factory_projects", {"both_events_go_into_the_book", t_both_events_go_into_the_book},
            {"a_number_with_another_repository_is_refused", t_a_number_with_another_repository_is_refused})
