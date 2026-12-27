#include "apps/factory/root/factory_projects.h"

#include <string.h>

static const char projects_long[] = "factory: projects.conf must have at most 8,192 bytes\n";
static const char projects_unread[] = "factory: projects.conf cannot be read\n";
static const char projects_image[] = "factory: FACTORY_AGENT_IMAGE is not the image of project 1 in projects.conf\n";
static const char projects_tools[] = "factory: FACTORY_TOOLCHAINS is not the folder of tools of project 1 in projects.conf\n";
static const char projects_label[] = "factory: FACTORY_ISSUE_LABEL is not the label of project 1 in projects.conf\n";

static const projects_row projects_alone = {.number = PROJECTS_FIRST, .state = PROJECT_OPEN, .starts = PROJECT_STARTS_NOBODY,
                                            .release = PROJECT_RELEASE_NONE, .name = "JUI",
                                            .repository = "SimpleSoftwareOrg/jui", .branch = "main"};

static bool projects_other(core_str_t setting, const char *value) {
    return setting.len > 0u && !core_str_eq(setting, core_str_from_cstr(value));
}

static const char *projects_against(const factory_projects *projects, const factory_projects_given *given) {
    const projects_row *first = factory_projects_first(projects);
    if (projects_other(given->image, first->image)) return projects_image;
    if (projects_other(given->toolchains, first->tools)) return projects_tools;
    return projects_other(given->label, first->label) ? projects_label : NULL;
}

const projects_row *factory_projects_first(const factory_projects *projects) {
    return projects_find(&projects->list, PROJECTS_FIRST);
}

bool factory_projects_tools(const factory_projects *projects) {
    for (uint32_t index = 0; index < projects->list.count; index++) {
        if (projects->list.rows[index].tools[0] != 0) return true;
    }
    return false;
}

const char *factory_projects_refusal(factory_projects *projects, ports_kfs_t data, const factory_projects_given *given) {
    core_buf_t why;
    size_t got = 0;
    ports_kfs_err_t said = data.ops->read_all(data.ctx, core_str_from_cstr(projects_file), projects->text, sizeof projects->text,
                                              &got);
    projects->filed = said != PORTS_KFS_E_NOT_FOUND;
    if (!projects->filed) {
        memset(&projects->list, 0, sizeof projects->list);
        projects->list.rows[0] = projects_alone;
        projects->list.count = 1;
        return NULL;
    }
    if (said == PORTS_KFS_E_TOO_BIG) return projects_long;
    if (said != PORTS_KFS_OK) return projects_unread;
    (void)core_buf_init(&why, projects->why, sizeof projects->why);
    if (!projects_read((core_str_t){projects->text, got}, &projects->list, &why)) return core_buf_cstr(&why);
    return projects_against(projects, given);
}
