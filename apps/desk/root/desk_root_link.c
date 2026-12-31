#include <string.h>

#include "apps/desk/root/desk_root.h"

typedef struct desk_root_link {
    desk_root_world *world;
    core_str_t folder;
    core_str_t config;
    char config_path[DESK_ROOT_PATH_MAX + 1u];
    desk_link_room room;
} desk_root_link;

static desk_root_link desk_root_link_state;

static desk_link_answer desk_root_link_write(void *context, const desk_pages_plan *loaded, const desk_link_pair *wanted) {
    desk_root_link *link = context;
    desk_root_world *world = link->world;
    desk_link_folders folders;
    if (!world->ops->open_place(world->context, DESK_ROOT_PLACE_GUEST, link->folder, &folders.run) ||
        !world->ops->open_place(world->context, DESK_ROOT_PLACE_GUEST_CONFIG, link->config, &folders.config)) {
        return DESK_LINK_CANNOT_WRITE;
    }
    return desk_link_write(&folders, &link->room, loaded, wanted);
}

desk_opening_port desk_root_link_port(desk_root_world *world, core_str_t guest_folder) {
    desk_root_link *link = &desk_root_link_state;
    core_buf_t config;
    if (guest_folder.len == 0u || !core_buf_init(&config, link->config_path, sizeof link->config_path)) {
        return (desk_opening_port){0};
    }
    core_buf_put_str(&config, guest_folder);
    core_buf_put_str(&config, core_str_from_cstr("/config"));
    if (core_buf_overflow(&config)) {
        return (desk_opening_port){0};
    }
    link->world = world;
    link->folder = guest_folder;
    link->config = core_buf_str(&config);
    return (desk_opening_port){.context = link, .write = desk_root_link_write};
}
