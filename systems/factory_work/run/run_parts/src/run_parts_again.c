#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_parts/src/run_parts_again.h"
#include "systems/factory_work/run/run_parts/src/run_parts_disk.h"

static const run_screen_prop run_side_props[] = {
    {"children", "[\"run_files\"]"},
    {"weight", "2"},
};
static const run_screen_prop run_files_props[] = {
    {"children", "{\"path\":\"/files\",\"componentId\":\"file_row\"}"},
    {"weight", "1"},
};
static const run_screen_prop file_row_props[] = {
    {"text", "{\"@path\":\"t\"}"},
    {"variant", "\"caption\""},
};
static const run_screen_prop patch_top_props[] = {
    {"@catalogId", "\"io.github.simplesoftwareorg.jui.nav.v1\""},
    {"route", "{\"@path\":\"/nav/route\"}"},
    {"stack", "{\"@path\":\"/nav/stack\"}"},
    {"children", "[\"patch_lines\",\"patch_again\"]"},
};
static const run_screen_prop patch_low_props[] = {
    {"@catalogId", "\"io.github.simplesoftwareorg.jui.nav.v1\""},
    {"route", "{\"@path\":\"/nav/route\"}"},
    {"stack", "{\"@path\":\"/nav/stack\"}"},
    {"children", "[\"patch_end\",\"patch_empty\"]"},
};
static const run_screen_prop patch_empty_props[] = {
    {"children", "[]"},
};
static const run_screen_prop patch_chain_props[] = {
    {"text", "{\"@path\":\"/patch/chain\"}"},
};
static const run_screen_prop patch_open_props[] = {
    {"child", "\"patch_open_label\""},
};
static const run_screen_prop patch_open_label_props[] = {
    {"text", "\"Try again with a note\""},
};
static const run_screen_prop patch_field_props[] = {
    {"label", "\"What should the agent change? (up to 500 letters)\""},
    {"variant", "\"longText\""},
    {"maxLength", "500"},
};
static const run_screen_prop patch_refused_props[] = {
    {"text", "{\"@path\":\"/answer\"}"},
};
static const run_screen_prop patch_held_props[] = {
    {"text", "{\"@path\":\"/patch/held\"}"},
};
static const run_screen_prop patch_warn_props[] = {
    {"text", "\"The agent gets this note and may repeat parts of it in its public report. Never write a key or a "
             "password: the note stays in the factory's log.\""},
    {"variant", "\"caption\""},
};
static const run_screen_prop patch_does_props[] = {
    {"children", "[\"patch_go\",\"patch_read\"]"},
};
static const run_screen_prop patch_go_props[] = {
    {"child", "\"patch_go_label\""},
    {"variant", "\"primary\""},
};
static const run_screen_prop patch_go_label_props[] = {
    {"text", "\"Start again with this note\""},
};
static const run_screen_prop patch_read_props[] = {
    {"child", "\"patch_read_label\""},
    {"action", "{\"functionCall\":{\"@call\":\"navigate\",\"catalogId\":\"io.github.simplesoftwareorg.jui.nav.v1\","
             "\"args\":{\"route\":\"read\",\"replace\":true}}}"},
};
static const run_screen_prop patch_read_label_props[] = {
    {"text", "\"Back\""},
};

static const run_screen_prop run_memo_props[] = {
    {"child", "\"run_memo_label\""},
    {"action", "{\"event\":{\"name\":\"patch\",\"context\":{\"run\":{\"@path\":\"id\"},\"what\":5}}}"},
};
static const run_screen_prop run_memo_label_props[] = {
    {"text", "\"Note\""},
};
static const run_screen_prop patch_memo_props[] = {
    {"child", "\"patch_memo_label\""},
    {"action", "{\"event\":{\"name\":\"patch\",\"context\":{\"run\":{\"@path\":\"/patch/run\"},\"what\":5}}}"},
};
static const run_screen_prop patch_memo_label_props[] = {
    {"text", "\"Note\""},
};
static const run_screen_part again_parts[] = {
    {"run_side", "Column", run_side_props, sizeof run_side_props / sizeof run_side_props[0], RUN_SCREEN_FIXED},
    {"run_files", "List", run_files_props, sizeof run_files_props / sizeof run_files_props[0], RUN_SCREEN_FIXED},
    {"file_row", "Text", file_row_props, sizeof file_row_props / sizeof file_row_props[0], RUN_SCREEN_FIXED},
    {"patch_lines", "Column", NULL, 0, RUN_SCREEN_LIVE_LINES},
    {"patch_top", "NavHost", patch_top_props, sizeof patch_top_props / sizeof patch_top_props[0], RUN_SCREEN_LIVE_SWITCH},
    {"patch_low", "NavHost", patch_low_props, sizeof patch_low_props / sizeof patch_low_props[0], RUN_SCREEN_LIVE_SWITCH},
    {"patch_empty", "Column", patch_empty_props, sizeof patch_empty_props / sizeof patch_empty_props[0], RUN_SCREEN_FIXED},
    {"patch_chain", "Text", patch_chain_props, sizeof patch_chain_props / sizeof patch_chain_props[0], RUN_SCREEN_FIXED},
    {"patch_open", "Button", patch_open_props, sizeof patch_open_props / sizeof patch_open_props[0], RUN_SCREEN_LIVE_OPEN},
    {"patch_open_label", "Text", patch_open_label_props, sizeof patch_open_label_props / sizeof patch_open_label_props[0], RUN_SCREEN_FIXED},
    {"patch_again", "Column", NULL, 0, RUN_SCREEN_LIVE_NOTE},
    {"patch_field", "TextField", patch_field_props, sizeof patch_field_props / sizeof patch_field_props[0], RUN_SCREEN_LIVE_FIELD},
    {"patch_refused", "Text", patch_refused_props, sizeof patch_refused_props / sizeof patch_refused_props[0], RUN_SCREEN_FIXED},
    {"patch_held", "Text", patch_held_props, sizeof patch_held_props / sizeof patch_held_props[0], RUN_SCREEN_FIXED},
    {"patch_warn", "Text", patch_warn_props, sizeof patch_warn_props / sizeof patch_warn_props[0], RUN_SCREEN_FIXED},
    {"patch_does", "Row", patch_does_props, sizeof patch_does_props / sizeof patch_does_props[0], RUN_SCREEN_FIXED},
    {"patch_go", "Button", patch_go_props, sizeof patch_go_props / sizeof patch_go_props[0], RUN_SCREEN_LIVE_AGAIN},
    {"patch_go_label", "Text", patch_go_label_props, sizeof patch_go_label_props / sizeof patch_go_label_props[0], RUN_SCREEN_FIXED},
    {"patch_read", "Button", patch_read_props, sizeof patch_read_props / sizeof patch_read_props[0], RUN_SCREEN_FIXED},
    {"patch_read_label", "Text", patch_read_label_props, sizeof patch_read_label_props / sizeof patch_read_label_props[0], RUN_SCREEN_FIXED},
    {"run_memo", "Button", run_memo_props, sizeof run_memo_props / sizeof run_memo_props[0], RUN_SCREEN_FIXED},
    {"run_memo_label", "Text", run_memo_label_props, sizeof run_memo_label_props / sizeof run_memo_label_props[0],
     RUN_SCREEN_FIXED},
    {"patch_memo", "Button", patch_memo_props, sizeof patch_memo_props / sizeof patch_memo_props[0], RUN_SCREEN_FIXED},
    {"patch_memo_label", "Text", patch_memo_label_props, sizeof patch_memo_label_props / sizeof patch_memo_label_props[0],
     RUN_SCREEN_FIXED},
};

const run_screen_part *run_screen_again_part_at(uint32_t index) {
    const uint32_t count = sizeof again_parts / sizeof again_parts[0];
    return index < count ? &again_parts[index] : run_screen_disk_part_at(index - count);
}
