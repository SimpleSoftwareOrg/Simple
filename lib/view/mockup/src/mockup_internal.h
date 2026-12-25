#ifndef LIB_VIEW_MOCKUP_SRC_MOCKUP_INTERNAL_H
#define LIB_VIEW_MOCKUP_SRC_MOCKUP_INTERNAL_H

#include "lib/view/mockup/mockup.h"
#include "lib/view/mockup/mockup_places.h"

typedef struct mockup_work {
    mockup_room *room;
    core_buf_t *fault;
    a2ui_view_surface_t *surface;
    a2ui_view_scratch_t *scratch;
    core_str_t file;
    core_str_t part;
    core_str_t screen;
    size_t bytes;
    uint32_t variant;
    uint32_t self;
    uint32_t depth;
    a2ui_view_rc_t told;
    bool links;
    uint8_t reserved[7];
} mockup_work;

core_str_t mockup_str(const char *text);
bool mockup_is(core_str_t text, const char *other);
bool mockup_sound(core_str_t name, size_t most);
bool mockup_refuse(mockup_work *work, core_str_t subject, const char *reason);
core_str_t mockup_member(const json_value_t *object, const char *key);

uint32_t mockup_component_row(core_str_t name);
uint32_t mockup_kind_at(uint32_t component, core_str_t place);
bool mockup_inside(uint32_t component, core_str_t place, const char *mark);
bool mockup_known_catalog(core_str_t name);
bool mockup_computes(core_str_t name);
bool mockup_acts(core_str_t name);

bool mockup_load(mockup_work *work, core_str_t text);
uint32_t mockup_find(const mockup_page *page, core_str_t name);
bool mockup_link(mockup_work *work);

bool mockup_put_property(mockup_work *work, core_str_t key, const json_value_t *value);
bool mockup_put_node(mockup_work *work, uint32_t index);
bool mockup_put_name(mockup_work *work, const json_value_t *value, bool listed);
bool mockup_put_names(mockup_work *work, const json_value_t *value);
bool mockup_put_action(mockup_work *work, const json_value_t *value);
bool mockup_put_bound(mockup_work *work, const json_value_t *value);
bool mockup_put_template(mockup_work *work, const json_value_t *value);
void mockup_put_label(const mockup_work *work, core_str_t name);

bool mockup_read_about(mockup_set *set, mockup_work *work, core_str_t text);
bool mockup_can_act(const mockup_node *node);

#endif
