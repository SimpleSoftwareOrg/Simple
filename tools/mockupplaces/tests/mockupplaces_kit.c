#include "tools/mockupplaces/tests/mockupplaces_kit.h"

#include "tools/mockupplaces/basic_extensions_json.h"
#include "tools/mockupplaces/basic_json.h"
#include "tools/mockupplaces/chart_json.h"
#include "tools/mockupplaces/code_json.h"
#include "tools/mockupplaces/common_types_json.h"
#include "tools/mockupplaces/display_json.h"
#include "tools/mockupplaces/dock_json.h"
#include "tools/mockupplaces/edit_json.h"
#include "tools/mockupplaces/form_json.h"
#include "tools/mockupplaces/functions_json.h"
#include "tools/mockupplaces/log_json.h"
#include "tools/mockupplaces/mark_json.h"
#include "tools/mockupplaces/nav_json.h"
#include "tools/mockupplaces/overlay_json.h"
#include "tools/mockupplaces/pos_json.h"
#include "tools/mockupplaces/table_json.h"
#include "tools/mockupplaces/track_json.h"
#include "tools/mockupplaces/work_json.h"

enum { KIT_ARENA = 8388608, KIT_FAULT = 4096, KIT_CATALOG = 65536 };

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char kit_arena[KIT_ARENA];
static core_arena_t kit_blocks;
static char kit_source[MOCKUPPLACES_KIT_SOURCE];
static char kit_fault[KIT_FAULT];
static char kit_catalog[KIT_CATALOG];
static core_str_t kit_real[MOCKUPPLACES_KIT_REAL];
static core_str_t kit_single;

static core_str_t kit_text(const unsigned char *bytes) {
    return core_str_from_cstr((const char *)bytes);
}

mockupplaces_input mockupplaces_kit_real(void) {
    const unsigned char *const files[MOCKUPPLACES_KIT_REAL] = {
        mockupplaces_basic, mockupplaces_chart, mockupplaces_code, mockupplaces_display, mockupplaces_dock,
        mockupplaces_edit, mockupplaces_form, mockupplaces_log, mockupplaces_mark, mockupplaces_nav,
        mockupplaces_overlay, mockupplaces_pos, mockupplaces_table, mockupplaces_track, mockupplaces_work,
    };
    for (size_t index = 0; index < MOCKUPPLACES_KIT_REAL; index++) kit_real[index] = kit_text(files[index]);
    return (mockupplaces_input){
        .common = kit_text(mockupplaces_common_types),
        .extensions = kit_text(mockupplaces_basic_extensions),
        .functions = kit_text(mockupplaces_functions),
        .catalogs = kit_real,
        .arena = &kit_blocks,
        .catalog_count = MOCKUPPLACES_KIT_REAL,
    };
}

mockupplaces_input mockupplaces_kit_one(const char *catalog, const char *functions) {
    kit_single = core_str_from_cstr(catalog);
    return (mockupplaces_input){
        .common = kit_text(mockupplaces_common_types),
        .extensions = core_str_from_cstr("{}"),
        .functions = core_str_from_cstr(functions),
        .catalogs = &kit_single,
        .arena = &kit_blocks,
        .catalog_count = 1,
    };
}

const char *mockupplaces_kit_in_room(mockupplaces_input input, size_t source_room, size_t arena_room) {
    core_buf_t source;
    core_buf_t fault;
    if (source_room > sizeof kit_source || arena_room > sizeof kit_arena) return "no room";
    if (!core_arena_init(&kit_blocks, kit_arena, arena_room) || !core_buf_init(&source, kit_source, source_room)) return "no room";
    if (!core_buf_init(&fault, kit_fault, sizeof kit_fault)) return "no room";
    return mockupplaces_write(&input, &source, &fault) ? core_buf_cstr(&source) : core_buf_cstr(&fault);
}

const char *mockupplaces_kit_written(mockupplaces_input input) {
    return mockupplaces_kit_in_room(input, sizeof kit_source, sizeof kit_arena);
}

const char *mockupplaces_kit_prop(const char *schema, const char *more) {
    core_buf_t catalog;
    if (!core_buf_init(&catalog, kit_catalog, sizeof kit_catalog)) return "no room";
    core_buf_put_str(&catalog, core_str_from_cstr("{\"catalogId\":\"example.one\",\"components\":{\"One\":{\"type\":\"object\",\"properties\":{\"it\":"));
    core_buf_put_str(&catalog, core_str_from_cstr(schema));
    core_buf_put_str(&catalog, core_str_from_cstr("}}}"));
    core_buf_put_str(&catalog, core_str_from_cstr(more));
    core_buf_put_char(&catalog, '}');
    return core_buf_overflow(&catalog) ? "no room" : core_buf_cstr(&catalog);
}
