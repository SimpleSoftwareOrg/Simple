#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_parts/run_parts.h"
#include "systems/factory_work/run/run_parts/src/run_parts_disk.h"

static const run_screen_prop run_head_props[] = {
    {"align", "\"center\""},
};
static const run_screen_prop run_free_props[] = {
    {"@catalogId", "\"io.github.simplesoftwareorg.jui.display.v1\""},
    {"children", "[\"run_free_line\"]"},
    {"weight", "1"},
};
static const run_screen_prop run_free_line_props[] = {
    {"@catalogId", "\"io.github.simplesoftwareorg.jui.display.v1\""},
    {"title", "{\"@path\":\"/free\"}"},
};
static const run_screen_prop run_disks_props[] = {
    {"child", "\"run_disks_label\""},
    {"action", "{\"event\":{\"name\":\"disks\"}}"},
};
static const run_screen_prop run_disks_label_props[] = {
    {"text", "\"Disks\""},
};
static const run_screen_prop disk_card_props[] = {
    {"child", "\"disk_page\""},
    {"weight", "1"},
};
static const run_screen_prop disk_head_props[] = {
    {"align", "\"center\""},
    {"children", "[\"disk_title\",\"disk_close\"]"},
};
static const run_screen_prop disk_title_props[] = {
    {"@catalogId", "\"io.github.simplesoftwareorg.jui.table.v1\""},
    {"title", "\"Disks\""},
    {"children", "[]"},
    {"weight", "1"},
};
static const run_screen_prop disk_close_props[] = {
    {"child", "\"disk_close_label\""},
    {"action", "{\"event\":{\"name\":\"log\"}}"},
};
static const run_screen_prop disk_close_label_props[] = {
    {"text", "\"Close\""},
};
static const run_screen_prop disk_state_props[] = {
    {"text", "{\"@path\":\"/disk/state\"}"},
};
static const run_screen_prop disk_places_props[] = {
    {"children", "{\"path\":\"/disk/places\",\"componentId\":\"disk_place\"}"},
};
static const run_screen_prop disk_place_props[] = {
    {"children", "[\"disk_place_text\",\"disk_place_rest\"]"},
};
static const run_screen_prop disk_place_text_props[] = {
    {"text", "{\"@path\":\"t\"}"},
};
static const run_screen_prop disk_place_rest_props[] = {
    {"text", "{\"@path\":\"u\"}"},
    {"variant", "\"caption\""},
};
static const run_screen_prop disk_note_props[] = {
    {"text", "{\"@path\":\"/disk/note\"}"},
};
static const run_screen_prop disk_largest_title_props[] = {
    {"text", "\"Largest folders\""},
    {"variant", "\"caption\""},
};
static const run_screen_prop disk_largest_props[] = {
    {"children", "{\"path\":\"/disk/largest\",\"componentId\":\"disk_row\"}"},
    {"weight", "2"},
};
static const run_screen_prop disk_garbage_props[] = {
    {"text", "{\"@path\":\"/disk/garbage\"}"},
};
static const run_screen_prop disk_rows_props[] = {
    {"children", "{\"path\":\"/disk/rows\",\"componentId\":\"disk_row\"}"},
    {"weight", "1"},
};
static const run_screen_prop disk_row_props[] = {
    {"children", "[\"disk_size\",\"disk_name\",\"disk_where\"]"},
};
static const run_screen_prop disk_size_props[] = {
    {"text", "{\"@path\":\"s\"}"},
    {"weight", "2"},
};
static const run_screen_prop disk_name_props[] = {
    {"text", "{\"@path\":\"n\"}"},
    {"weight", "3"},
    {"juiVerbatim", "true"},
};
static const run_screen_prop disk_where_props[] = {
    {"text", "{\"@path\":\"w\"}"},
    {"weight", "5"},
};

static const run_screen_part disk_parts[] = {
    {"run_head", "Row", run_head_props, sizeof run_head_props / sizeof run_head_props[0], RUN_SCREEN_LIVE_HEAD},
    {"run_free", "Timeline", run_free_props, sizeof run_free_props / sizeof run_free_props[0], RUN_SCREEN_FIXED},
    {"run_free_line", "TimelineItem", run_free_line_props, sizeof run_free_line_props / sizeof run_free_line_props[0], RUN_SCREEN_LIVE_FREE},
    {"run_disks", "Button", run_disks_props, sizeof run_disks_props / sizeof run_disks_props[0], RUN_SCREEN_FIXED},
    {"run_disks_label", "Text", run_disks_label_props, sizeof run_disks_label_props / sizeof run_disks_label_props[0], RUN_SCREEN_FIXED},
    {"disk_card", "Card", disk_card_props, sizeof disk_card_props / sizeof disk_card_props[0], RUN_SCREEN_FIXED},
    {"disk_page", "Column", NULL, 0, RUN_SCREEN_LIVE_DISK},
    {"disk_head", "Row", disk_head_props, sizeof disk_head_props / sizeof disk_head_props[0], RUN_SCREEN_FIXED},
    {"disk_title", "Descriptions", disk_title_props, sizeof disk_title_props / sizeof disk_title_props[0], RUN_SCREEN_FIXED},
    {"disk_close", "Button", disk_close_props, sizeof disk_close_props / sizeof disk_close_props[0], RUN_SCREEN_FIXED},
    {"disk_close_label", "Text", disk_close_label_props, sizeof disk_close_label_props / sizeof disk_close_label_props[0], RUN_SCREEN_FIXED},
    {"disk_state", "Text", disk_state_props, sizeof disk_state_props / sizeof disk_state_props[0], RUN_SCREEN_FIXED},
    {"disk_places", "Column", disk_places_props, sizeof disk_places_props / sizeof disk_places_props[0], RUN_SCREEN_FIXED},
    {"disk_place", "Column", disk_place_props, sizeof disk_place_props / sizeof disk_place_props[0], RUN_SCREEN_FIXED},
    {"disk_place_text", "Text", disk_place_text_props, sizeof disk_place_text_props / sizeof disk_place_text_props[0], RUN_SCREEN_FIXED},
    {"disk_place_rest", "Text", disk_place_rest_props, sizeof disk_place_rest_props / sizeof disk_place_rest_props[0], RUN_SCREEN_FIXED},
    {"disk_note", "Text", disk_note_props, sizeof disk_note_props / sizeof disk_note_props[0], RUN_SCREEN_FIXED},
    {"disk_largest_title", "Text", disk_largest_title_props, sizeof disk_largest_title_props / sizeof disk_largest_title_props[0], RUN_SCREEN_FIXED},
    {"disk_largest", "List", disk_largest_props, sizeof disk_largest_props / sizeof disk_largest_props[0], RUN_SCREEN_FIXED},
    {"disk_garbage", "Text", disk_garbage_props, sizeof disk_garbage_props / sizeof disk_garbage_props[0], RUN_SCREEN_FIXED},
    {"disk_rows", "List", disk_rows_props, sizeof disk_rows_props / sizeof disk_rows_props[0], RUN_SCREEN_FIXED},
    {"disk_row", "Row", disk_row_props, sizeof disk_row_props / sizeof disk_row_props[0], RUN_SCREEN_FIXED},
    {"disk_size", "Text", disk_size_props, sizeof disk_size_props / sizeof disk_size_props[0], RUN_SCREEN_FIXED},
    {"disk_name", "Text", disk_name_props, sizeof disk_name_props / sizeof disk_name_props[0], RUN_SCREEN_FIXED},
    {"disk_where", "Text", disk_where_props, sizeof disk_where_props / sizeof disk_where_props[0], RUN_SCREEN_FIXED},
};

const run_screen_part *run_screen_disk_part_at(uint32_t index) {
    return index < sizeof disk_parts / sizeof disk_parts[0] ? &disk_parts[index] : NULL;
}
