#include "apps/factory/root/factory_others.h"

#include <limits.h>
#include <string.h>

#include "lib/base/core/narrow.h"

_Static_assert(PROJECTS_MOST == FACTORY_PROJECTS_MORE + 1, "a room for every project after the first");

static const char others_bad_tools[] = " must be a plain absolute path outside the system's and the users' directories\n";
static const char others_no_tools[] = " must be an existing directory\n";

static bool others_path(char *into, const char *first, uint32_t number) {
    core_buf_t path;
    if (!core_buf_init(&path, into, ROOT_PATH_BYTES)) return false;
    core_buf_put_str(&path, core_str_from_cstr(first));
    core_buf_put_str(&path, core_str_from_cstr("-p"));
    core_buf_put_u64(&path, number);
    return core_buf_cstr(&path) != NULL && !core_buf_overflow(&path);
}

static bool others_code(factory_others_room *room, factory_project_spec *spec, const projects_row *row) {
    if (!others_path(room->mirror, spec->clone.mirror, row->number)) return false;
    spec->clone.mirror = room->mirror;
    if (row->gate_repository[0] == 0) {
        spec->clone.gate = NULL;
        return true;
    }
    if (!others_path(room->gate, spec->clone.gate, row->number)) return false;
    spec->clone.gate = room->gate;
    return true;
}

static void others_hub(factory_project_spec *spec, const projects_row *row) {
    spec->brief.repository = row->repository;
    spec->brief.people = row->people;
    spec->issues.repository = row->repository;
    spec->issues.label = row->label;
    spec->publish.repository = row->repository;
    spec->pull.repository = row->repository;
}

static void others_shared(factory_project_spec *spec, const factory_programs_spec *first) {
    spec->clone = first->clone;
    spec->brief = first->brief;
    spec->issues = first->issues;
    spec->publish = first->publish;
    spec->pull = first->pull;
}

static void others_box(factory_others_room *room, factory_project_spec *spec, const factory_agent *agent, const projects_row *row) {
    room->tools = agent->real && row->state != PROJECT_CLOSED ? row->tools : "";
    factory_agent_box_of(agent, row->image, row->tools, &room->box);
    spec->container = factory_agent_box_spec(agent, &room->box);
    for (uint32_t index = 0; index < CONTAINER_BESIDE; index++) {
        spec->beside[index] = factory_agent_box_beside(agent, &room->box, index);
    }
}

bool factory_others_specs(factory_others *others, const projects_list *list, const factory_agent *agent,
                          const factory_programs_spec *first) {
    memset(others, 0, sizeof *others);
    for (uint32_t index = 0; index < list->count; index++) {
        const projects_row *row = &list->rows[index];
        factory_others_room *room = &others->rooms[others->count];
        factory_project_spec *spec = &others->specs[others->count];
        if (row->number == PROJECTS_FIRST) continue;
        spec->number = row->number;
        others_shared(spec, first);
        others_box(room, spec, agent, row);
        others_hub(spec, row);
        if (!others_code(room, spec, row)) return false;
        others->count++;
    }
    return true;
}

static const char *others_refuse(factory_others *others, uint32_t number, const char *reason) {
    core_buf_t why;
    CORE_BUF_START(&why, others->why);
    core_buf_put_str(&why, core_str_from_cstr("factory: projects.conf: the tools of project "));
    core_buf_put_u64(&why, number);
    core_buf_put_str(&why, core_str_from_cstr(reason));
    return core_buf_cstr(&why);
}

const char *factory_others_refusal(factory_others *others, const factory_dirs *dirs) {
    static container_list list;
    for (uint32_t index = 0; index < others->count; index++) {
        const factory_project_spec *spec = &others->specs[index];
        const char *tools = others->rooms[index].tools;
        int64_t descriptor;
        if (tools[0] == 0) continue;
        if (!container_run_list(&spec->container, &list)) return others_refuse(others, spec->number, others_bad_tools);
        descriptor = dirs->sys->open_dir(dirs->sys_ctx, tools);
        if (descriptor < 0) return others_refuse(others, spec->number, others_no_tools);
        (void)dirs->sys->close(dirs->sys_ctx, core_clamp_i32(descriptor));
    }
    return NULL;
}
