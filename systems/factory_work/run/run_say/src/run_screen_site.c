#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_say/src/run_say_internal.h"
#include "systems/factory_work/run/run_tools_text/run_tools_text.h"
#include "systems/factory_work/run/viewlog/viewlog.h"

enum { SITE_ROOM = PROJECT_REPOSITORY_MOST + 1 };

static const char run_screen_site[] = ": https://github.com/";
static const char run_screen_first[] = "SimpleSoftwareOrg/jui";

static const project_row *known_of(const run_screen_sight *sight, uint32_t project) {
    return sight == NULL || sight->projects == NULL ? NULL : project_find(sight->projects, project);
}

static core_str_t repository_of(const run_screen_sight *sight, uint32_t project) {
    const project_row *known = known_of(sight, project);
    if (known != NULL) return project_texts_of(known).repository;
    return core_str_from_cstr(project == RUN_PROJECT_FIRST ? run_screen_first : "");
}

static void put_home(core_buf_t *into, const project_row *known) {
    char room[SITE_ROOM];
    core_buf_t named;
    core_str_t whole;
    size_t cut = RUN_SCREEN_HOME_MAX;
    if (!core_buf_init(&named, room, sizeof room)) return;
    run_tools_put_field(&named, project_texts_of(known).repository);
    whole = core_buf_str(&named);
    if (whole.len <= RUN_SCREEN_HOME_MAX) {
        core_buf_put_str(into, whole);
        return;
    }
    while (viewlog_inside(whole, cut)) cut--;
    core_buf_put_str(into, (core_str_t){whole.ptr, cut});
    run_words_put(into, "...");
}

static bool has_several(const run_screen_sight *sight) {
    return sight != NULL && sight->projects != NULL && sight->projects->count > 1u;
}

void run_screen_put_project(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row) {
    uint32_t project = row == NULL ? 0u : run_ledger_project(row);
    const project_row *known = known_of(sight, project);
    if (project == 0u || (project == RUN_PROJECT_FIRST && !has_several(sight))) return;
    run_words_count(into, " of project ", project, "");
    if (known == NULL) return;
    run_words_put(into, " (");
    put_home(into, known);
    run_words_put(into, ")");
}

void run_screen_put_home(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row) {
    const project_row *known = known_of(sight, run_ledger_project(row));
    if (known == NULL || run_ledger_project(row) == RUN_PROJECT_FIRST) return;
    run_words_put(into, " in ");
    put_home(into, known);
}

void run_screen_put_site(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row) {
    core_str_t repository = repository_of(sight, run_ledger_project(row));
    if (repository.len == 0u) return;
    run_words_put(into, run_screen_site);
    core_buf_put_str(into, repository);
    run_words_count(into, "/pull/", row->pull, "");
}
