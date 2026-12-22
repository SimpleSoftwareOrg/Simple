#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jw/jw.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"
#include "systems/factory_work/run/run_screen/src/run_screen_data.h"
#include "systems/factory_work/run/run_screen/src/run_screen_page.h"
#include "systems/factory_work/run/run_screen/src/run_screen_words.h"

typedef struct run_screen_prop {
    const char *key;
    const char *json;
} run_screen_prop;

typedef struct run_screen_part {
    const char *name;
    const char *type;
    const run_screen_prop *props;
    uint32_t count;
    run_screen_live live;
} run_screen_part;

static const char RUN_SCREEN_CATALOG[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";

static const run_screen_prop root_props[] = {
    {"child", "\"run_page\""},
};
static const run_screen_prop run_title_props[] = {
    {"@catalogId", "\"io.github.simplesoftwareorg.jui.table.v1\""},
    {"title", "\"Run an agent on an issue\""},
    {"children", "[]"},
};
static const run_screen_prop run_form_props[] = {
    {"align", "\"end\""},
    {"children", "[\"run_issue\",\"run_start\",\"run_reload\"]"},
};
static const run_screen_prop run_issue_props[] = {
    {"label", "\"Issue number\""},
    {"value", "{\"@path\":\"/issue\"}"},
    {"weight", "1"},
};
static const run_screen_prop run_start_props[] = {
    {"child", "\"run_start_label\""},
    {"action", "{\"event\":{\"name\":\"start\",\"context\":{\"issue\":{\"@path\":\"/issue\"}}}}"},
    {"@checks", "[{\"condition\":{\"@call\":\"not\",\"args\":{\"value\":{\"@path\":\"/active\"}}},\"message\":\"Another run is going\"}]"},
};
static const run_screen_prop run_start_label_props[] = {
    {"text", "\"Start\""},
};
static const run_screen_prop run_reload_props[] = {
    {"child", "\"run_reload_label\""},
    {"action", "{\"event\":{\"name\":\"issues\"}}"},
    {"juiBusy", "{\"@path\":\"/asking\"}"},
};
static const run_screen_prop run_reload_label_props[] = {
    {"text", "\"Reload issues\""},
};
static const run_screen_prop run_listing_props[] = {
    {"text", "{\"@path\":\"/listing\"}"},
    {"variant", "\"caption\""},
};
static const run_screen_prop run_lists_props[] = {
    {"align", "\"stretch\""},
    {"weight", "1"},
};
static const run_screen_prop run_issues_props[] = {
    {"children", "{\"path\":\"/issues\",\"componentId\":\"issue_row\"}"},
    {"weight", "1"},
};
static const run_screen_prop issue_row_props[] = {
    {"align", "\"center\""},
    {"children", "[\"issue_text\",\"issue_start\",\"issue_end\"]"},
};
static const run_screen_prop issue_text_props[] = {
    {"text", "{\"@call\":\"formatString\",\"args\":{\"value\":\"#${n} ${t}\"}}"},
    {"weight", "1"},
};
static const run_screen_prop issue_start_props[] = {
    {"child", "\"issue_start_label\""},
    {"accessibility", "{\"label\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Start ${n}\"}}}"},
    {"action", "{\"event\":{\"name\":\"start\",\"context\":{\"issue\":{\"@path\":\"n\"}}}}"},
};
static const run_screen_prop issue_start_label_props[] = {
    {"text", "\"Start\""},
};
static const run_screen_prop issue_end_props[] = {
    {"text", "\" \""},
};
static const run_screen_prop run_earlier_props[] = {
    {"children", "[\"earlier_title\",\"earlier_list\"]"},
    {"weight", "1"},
};
static const run_screen_prop earlier_title_props[] = {
    {"text", "\"Earlier runs\""},
    {"variant", "\"caption\""},
};
static const run_screen_prop earlier_list_props[] = {
    {"children", "{\"path\":\"/earlier\",\"componentId\":\"earlier_row\"}"},
    {"weight", "1"},
};
static const run_screen_prop earlier_row_props[] = {
    {"align", "\"center\""},
    {"children", "[\"earlier_text\",\"earlier_publishes\",\"earlier_discards\",\"earlier_retries\",\"issue_end\"]"},
};
static const run_screen_prop earlier_text_props[] = {
    {"text", "{\"@path\":\"t\"}"},
    {"weight", "1"},
};
static const run_screen_prop earlier_publishes_props[] = {
    {"children", "{\"path\":\"publish\",\"componentId\":\"earlier_publish\"}"},
};
static const run_screen_prop earlier_publish_props[] = {
    {"child", "\"earlier_publish_label\""},
    {"accessibility", "{\"label\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Publish ${run}\"}}}"},
    {"action", "{\"event\":{\"name\":\"patch\",\"context\":{\"run\":{\"@path\":\"run\"}}}}"},
};
static const run_screen_prop earlier_publish_label_props[] = {
    {"text", "\"Publish\xE2\x80\xA6\""},
};
static const run_screen_prop earlier_discards_props[] = {
    {"children", "{\"path\":\"discard\",\"componentId\":\"earlier_discard\"}"},
};
static const run_screen_prop earlier_discard_props[] = {
    {"child", "\"earlier_discard_label\""},
    {"accessibility", "{\"label\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Discard ${run}\"}}}"},
    {"action", "{\"event\":{\"name\":\"discard\",\"context\":{\"run\":{\"@path\":\"run\"}}}}"},
};
static const run_screen_prop earlier_discard_label_props[] = {
    {"text", "\"Discard\""},
};
static const run_screen_prop earlier_retries_props[] = {
    {"children", "{\"path\":\"retry\",\"componentId\":\"earlier_retry\"}"},
};
static const run_screen_prop earlier_retry_props[] = {
    {"child", "\"earlier_retry_label\""},
    {"accessibility", "{\"label\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Retry ${run}\"}}}"},
    {"action", "{\"event\":{\"name\":\"retry\",\"context\":{\"run\":{\"@path\":\"run\"}}}}"},
};
static const run_screen_prop earlier_retry_label_props[] = {
    {"text", "\"Retry\""},
};
static const run_screen_prop run_card_props[] = {
    {"child", "\"run_run\""},
    {"weight", "2"},
};
static const run_screen_prop run_status_props[] = {
    {"@catalogId", "\"io.github.simplesoftwareorg.jui.display.v1\""},
    {"children", "[\"run_phase\"]"},
};
static const run_screen_prop run_phase_props[] = {
    {"@catalogId", "\"io.github.simplesoftwareorg.jui.display.v1\""},
    {"title", "{\"@path\":\"/phase\"}"},
    {"time", "{\"@path\":\"/time\"}"},
    {"child", "\"run_facts\""},
};
static const run_screen_prop run_facts_props[] = {
    {"text", "{\"@path\":\"/facts\"}"},
};
static const run_screen_prop run_result_props[] = {
    {"text", "{\"@path\":\"/result\"}"},
};
static const run_screen_prop run_pull_props[] = {
    {"text", "{\"@path\":\"/pull\"}"},
};
static const run_screen_prop run_why_props[] = {
    {"text", "{\"@path\":\"/why\"}"},
};
static const run_screen_prop run_answer_props[] = {
    {"text", "{\"@path\":\"/answer\"}"},
};
static const run_screen_prop run_buttons_props[] = {
    {"children", "[\"run_stop\",\"run_publish\",\"run_discard\",\"run_retry\",\"run_show\",\"run_said\"]"},
};
static const run_screen_prop run_stop_props[] = {
    {"child", "\"run_stop_label\""},
    {"action", "{\"event\":{\"name\":\"stop\",\"context\":{\"run\":{\"@path\":\"/run\"}}}}"},
    {"juiBusy", "{\"@path\":\"/stopping\"}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/can/stop\"},\"message\":\"No run can be stopped now\"}]"},
};
static const run_screen_prop run_stop_label_props[] = {
    {"text", "\"Stop\""},
};
static const run_screen_prop run_publish_props[] = {
    {"child", "\"run_publish_label\""},
    {"action", "{\"event\":{\"name\":\"patch\",\"context\":{\"run\":{\"@path\":\"/run\"}}}}"},
    {"variant", "\"primary\""},
    {"@checks", "[{\"condition\":{\"@path\":\"/can/publish\"},\"message\":\"Only a ready run with a good patch can be published\"}]"},
};
static const run_screen_prop run_publish_label_props[] = {
    {"text", "\"Publish\xE2\x80\xA6\""},
};
static const run_screen_prop run_discard_props[] = {
    {"child", "\"run_discard_label\""},
    {"action", "{\"event\":{\"name\":\"discard\",\"context\":{\"run\":{\"@path\":\"/run\"}}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/can/discard\"},\"message\":\"Only a run that has ended can be discarded\"}]"},
};
static const run_screen_prop run_discard_label_props[] = {
    {"text", "\"Discard\""},
};
static const run_screen_prop run_retry_props[] = {
    {"child", "\"run_retry_label\""},
    {"action", "{\"event\":{\"name\":\"retry\",\"context\":{\"run\":{\"@path\":\"/run\"}}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/can/retry\"},\"message\":\"Only a run that has ended can be tried again\"}]"},
};
static const run_screen_prop run_retry_label_props[] = {
    {"text", "\"Retry\""},
};
static const run_screen_prop run_show_props[] = {
    {"child", "\"run_show_label\""},
    {"action", "{\"event\":{\"name\":\"patch\",\"context\":{\"run\":{\"@path\":\"/run\"}}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/can/patch\"},\"message\":\"This run has no patch\"}]"},
};
static const run_screen_prop run_show_label_props[] = {
    {"text", "\"Patch\""},
};
static const run_screen_prop run_said_props[] = {
    {"child", "\"run_said_label\""},
    {"action", "{\"event\":{\"name\":\"patch\",\"context\":{\"run\":{\"@path\":\"/run\"},\"what\":3}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/can/said\"},\"message\":\"Nothing the agent said is stored\"}]"},
};
static const run_screen_prop run_said_label_props[] = {
    {"text", "\"Agent says\""},
};
static const run_screen_prop run_body_props[] = {
    {"weight", "1"},
};
static const run_screen_prop patch_card_props[] = {
    {"child", "\"patch_page\""},
    {"weight", "1"},
};
static const run_screen_prop patch_title_props[] = {
    {"@catalogId", "\"io.github.simplesoftwareorg.jui.table.v1\""},
    {"title", "{\"@path\":\"/patch/title\"}"},
    {"children", "[]"},
};
static const run_screen_prop patch_name_props[] = {
    {"text", "{\"@path\":\"/patch/name\"}"},
};
static const run_screen_prop patch_facts_props[] = {
    {"text", "{\"@path\":\"/patch/facts\"}"},
};
static const run_screen_prop patch_note_props[] = {
    {"text", "{\"@path\":\"/patch/note\"}"},
};
static const run_screen_prop patch_words_props[] = {
    {"text", "{\"@path\":\"/patch/words\"}"},
};
static const run_screen_prop patch_publish_props[] = {
    {"child", "\"patch_publish_label\""},
    {"action", "{\"event\":{\"name\":\"publish\",\"context\":{\"run\":{\"@path\":\"/patch/run\"}}}}"},
    {"variant", "\"primary\""},
    {"@checks", "[{\"condition\":{\"@path\":\"/patch/publish\"},\"message\":\"Open all parts first; only a ready run with a good patch can be published\"}]"},
};
static const run_screen_prop patch_publish_label_props[] = {
    {"text", "\"Publish\""},
};
static const run_screen_prop patch_said_props[] = {
    {"child", "\"patch_said_label\""},
    {"action", "{\"event\":{\"name\":\"patch\",\"context\":{\"run\":{\"@path\":\"/patch/run\"},\"what\":3}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/patch/said\"},\"message\":\"Nothing the agent said is stored\"}]"},
};
static const run_screen_prop patch_said_label_props[] = {
    {"text", "\"Agent says\""},
};
static const run_screen_prop patch_show_props[] = {
    {"child", "\"patch_show_label\""},
    {"action", "{\"event\":{\"name\":\"patch\",\"context\":{\"run\":{\"@path\":\"/patch/run\"},\"what\":2}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/patch/patch\"},\"message\":\"This run has no patch\"}]"},
};
static const run_screen_prop patch_show_label_props[] = {
    {"text", "\"Patch\""},
};
static const run_screen_prop patch_back_props[] = {
    {"child", "\"patch_back_label\""},
    {"action", "{\"event\":{\"name\":\"patch\",\"context\":{\"run\":{\"@path\":\"/patch/run\"},\"part\":{\"@path\":\"/patch/back\"},"
               "\"what\":{\"@path\":\"/patch/what\"}}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/patch/earlier\"},\"message\":\"This is the first part\"}]"},
};
static const run_screen_prop patch_back_label_props[] = {
    {"text", "\"Previous part\""},
};
static const run_screen_prop patch_next_props[] = {
    {"child", "\"patch_next_label\""},
    {"action", "{\"event\":{\"name\":\"patch\",\"context\":{\"run\":{\"@path\":\"/patch/run\"},\"part\":{\"@path\":\"/patch/next\"},"
               "\"what\":{\"@path\":\"/patch/what\"}}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/patch/later\"},\"message\":\"This is the last part\"}]"},
};
static const run_screen_prop patch_next_label_props[] = {
    {"text", "\"Next part\""},
};
static const run_screen_prop patch_close_props[] = {
    {"child", "\"patch_close_label\""},
    {"action", "{\"event\":{\"name\":\"log\"}}"},
};
static const run_screen_prop patch_close_label_props[] = {
    {"text", "\"Close\""},
};
static const run_screen_prop run_log_area_props[] = {
    {"children", "[\"run_log_frame\"]"},
    {"weight", "3"},
};
static const run_screen_prop run_log_frame_props[] = {
    {"children", "[\"run_log_inner\"]"},
    {"weight", "1"},
};
static const run_screen_prop run_log_inner_props[] = {
    {"children", "[\"run_log\"]"},
    {"weight", "1"},
};
static const run_screen_prop run_log_props[] = {
    {"@catalogId", "\"io.github.simplesoftwareorg.jui.log.v1\""},
    {"label", "\"Output\""},
    {"weight", "1"},
};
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

static const run_screen_part run_screen_parts[] = {
    {"root", "Card", root_props, sizeof root_props / sizeof root_props[0], RUN_SCREEN_FIXED},
    {"run_page", "Column", NULL, 0, RUN_SCREEN_LIVE_PAGE},
    {"run_title", "Descriptions", run_title_props, sizeof run_title_props / sizeof run_title_props[0], RUN_SCREEN_FIXED},
    {"run_form", "Row", run_form_props, sizeof run_form_props / sizeof run_form_props[0], RUN_SCREEN_FIXED},
    {"run_issue", "TextField", run_issue_props, sizeof run_issue_props / sizeof run_issue_props[0], RUN_SCREEN_FIXED},
    {"run_start", "Button", run_start_props, sizeof run_start_props / sizeof run_start_props[0], RUN_SCREEN_LIVE_START},
    {"run_start_label", "Text", run_start_label_props, sizeof run_start_label_props / sizeof run_start_label_props[0], RUN_SCREEN_FIXED},
    {"run_reload", "Button", run_reload_props, sizeof run_reload_props / sizeof run_reload_props[0], RUN_SCREEN_FIXED},
    {"run_reload_label", "Text", run_reload_label_props, sizeof run_reload_label_props / sizeof run_reload_label_props[0], RUN_SCREEN_FIXED},
    {"run_listing", "Text", run_listing_props, sizeof run_listing_props / sizeof run_listing_props[0], RUN_SCREEN_FIXED},
    {"run_lists", "Row", run_lists_props, sizeof run_lists_props / sizeof run_lists_props[0], RUN_SCREEN_LIVE_LISTS},
    {"run_issues", "List", run_issues_props, sizeof run_issues_props / sizeof run_issues_props[0], RUN_SCREEN_FIXED},
    {"issue_row", "Row", issue_row_props, sizeof issue_row_props / sizeof issue_row_props[0], RUN_SCREEN_FIXED},
    {"issue_text", "Text", issue_text_props, sizeof issue_text_props / sizeof issue_text_props[0], RUN_SCREEN_FIXED},
    {"issue_start", "Button", issue_start_props, sizeof issue_start_props / sizeof issue_start_props[0], RUN_SCREEN_FIXED},
    {"issue_start_label", "Text", issue_start_label_props, sizeof issue_start_label_props / sizeof issue_start_label_props[0], RUN_SCREEN_FIXED},
    {"issue_end", "Text", issue_end_props, sizeof issue_end_props / sizeof issue_end_props[0], RUN_SCREEN_FIXED},
    {"run_earlier", "Column", run_earlier_props, sizeof run_earlier_props / sizeof run_earlier_props[0], RUN_SCREEN_FIXED},
    {"earlier_title", "Text", earlier_title_props, sizeof earlier_title_props / sizeof earlier_title_props[0], RUN_SCREEN_FIXED},
    {"earlier_list", "List", earlier_list_props, sizeof earlier_list_props / sizeof earlier_list_props[0], RUN_SCREEN_FIXED},
    {"earlier_row", "Row", earlier_row_props, sizeof earlier_row_props / sizeof earlier_row_props[0], RUN_SCREEN_FIXED},
    {"earlier_text", "Text", earlier_text_props, sizeof earlier_text_props / sizeof earlier_text_props[0], RUN_SCREEN_FIXED},
    {"earlier_publishes", "Row", earlier_publishes_props, sizeof earlier_publishes_props / sizeof earlier_publishes_props[0], RUN_SCREEN_FIXED},
    {"earlier_publish", "Button", earlier_publish_props, sizeof earlier_publish_props / sizeof earlier_publish_props[0], RUN_SCREEN_FIXED},
    {"earlier_publish_label", "Text", earlier_publish_label_props,
     sizeof earlier_publish_label_props / sizeof earlier_publish_label_props[0], RUN_SCREEN_FIXED},
    {"earlier_discards", "Row", earlier_discards_props, sizeof earlier_discards_props / sizeof earlier_discards_props[0], RUN_SCREEN_FIXED},
    {"earlier_discard", "Button", earlier_discard_props, sizeof earlier_discard_props / sizeof earlier_discard_props[0], RUN_SCREEN_FIXED},
    {"earlier_discard_label", "Text", earlier_discard_label_props,
     sizeof earlier_discard_label_props / sizeof earlier_discard_label_props[0], RUN_SCREEN_FIXED},
    {"earlier_retries", "Row", earlier_retries_props, sizeof earlier_retries_props / sizeof earlier_retries_props[0], RUN_SCREEN_FIXED},
    {"earlier_retry", "Button", earlier_retry_props, sizeof earlier_retry_props / sizeof earlier_retry_props[0], RUN_SCREEN_FIXED},
    {"earlier_retry_label", "Text", earlier_retry_label_props, sizeof earlier_retry_label_props / sizeof earlier_retry_label_props[0], RUN_SCREEN_FIXED},
    {"run_card", "Card", run_card_props, sizeof run_card_props / sizeof run_card_props[0], RUN_SCREEN_FIXED},
    {"run_run", "Column", NULL, 0, RUN_SCREEN_LIVE_RUN},
    {"run_status", "Timeline", run_status_props, sizeof run_status_props / sizeof run_status_props[0], RUN_SCREEN_FIXED},
    {"run_phase", "TimelineItem", run_phase_props, sizeof run_phase_props / sizeof run_phase_props[0], RUN_SCREEN_LIVE_TONE},
    {"run_facts", "Text", run_facts_props, sizeof run_facts_props / sizeof run_facts_props[0], RUN_SCREEN_FIXED},
    {"run_result", "Text", run_result_props, sizeof run_result_props / sizeof run_result_props[0], RUN_SCREEN_FIXED},
    {"run_pull", "Text", run_pull_props, sizeof run_pull_props / sizeof run_pull_props[0], RUN_SCREEN_FIXED},
    {"run_why", "Text", run_why_props, sizeof run_why_props / sizeof run_why_props[0], RUN_SCREEN_FIXED},
    {"run_answer", "Text", run_answer_props, sizeof run_answer_props / sizeof run_answer_props[0], RUN_SCREEN_FIXED},
    {"run_buttons", "Row", run_buttons_props, sizeof run_buttons_props / sizeof run_buttons_props[0], RUN_SCREEN_FIXED},
    {"run_stop", "Button", run_stop_props, sizeof run_stop_props / sizeof run_stop_props[0], RUN_SCREEN_FIXED},
    {"run_stop_label", "Text", run_stop_label_props, sizeof run_stop_label_props / sizeof run_stop_label_props[0], RUN_SCREEN_FIXED},
    {"run_publish", "Button", run_publish_props, sizeof run_publish_props / sizeof run_publish_props[0], RUN_SCREEN_FIXED},
    {"run_publish_label", "Text", run_publish_label_props, sizeof run_publish_label_props / sizeof run_publish_label_props[0], RUN_SCREEN_FIXED},
    {"run_discard", "Button", run_discard_props, sizeof run_discard_props / sizeof run_discard_props[0], RUN_SCREEN_FIXED},
    {"run_discard_label", "Text", run_discard_label_props, sizeof run_discard_label_props / sizeof run_discard_label_props[0], RUN_SCREEN_FIXED},
    {"run_retry", "Button", run_retry_props, sizeof run_retry_props / sizeof run_retry_props[0], RUN_SCREEN_FIXED},
    {"run_retry_label", "Text", run_retry_label_props, sizeof run_retry_label_props / sizeof run_retry_label_props[0], RUN_SCREEN_FIXED},
    {"run_show", "Button", run_show_props, sizeof run_show_props / sizeof run_show_props[0], RUN_SCREEN_FIXED},
    {"run_show_label", "Text", run_show_label_props, sizeof run_show_label_props / sizeof run_show_label_props[0], RUN_SCREEN_FIXED},
    {"run_said", "Button", run_said_props, sizeof run_said_props / sizeof run_said_props[0], RUN_SCREEN_FIXED},
    {"run_said_label", "Text", run_said_label_props, sizeof run_said_label_props / sizeof run_said_label_props[0], RUN_SCREEN_FIXED},
    {"run_body", "Row", run_body_props, sizeof run_body_props / sizeof run_body_props[0], RUN_SCREEN_LIVE_BODY},
    {"patch_card", "Card", patch_card_props, sizeof patch_card_props / sizeof patch_card_props[0], RUN_SCREEN_FIXED},
    {"patch_page", "Column", NULL, 0, RUN_SCREEN_LIVE_PATCH},
    {"patch_title", "Descriptions", patch_title_props, sizeof patch_title_props / sizeof patch_title_props[0], RUN_SCREEN_FIXED},
    {"patch_name", "Text", patch_name_props, sizeof patch_name_props / sizeof patch_name_props[0], RUN_SCREEN_FIXED},
    {"patch_facts", "Text", patch_facts_props, sizeof patch_facts_props / sizeof patch_facts_props[0], RUN_SCREEN_FIXED},
    {"patch_note", "Text", patch_note_props, sizeof patch_note_props / sizeof patch_note_props[0], RUN_SCREEN_FIXED},
    {"patch_words", "Text", patch_words_props, sizeof patch_words_props / sizeof patch_words_props[0], RUN_SCREEN_FIXED},
    {"patch_buttons", "Row", NULL, 0, RUN_SCREEN_LIVE_PARTS},
    {"patch_publish", "Button", patch_publish_props, sizeof patch_publish_props / sizeof patch_publish_props[0], RUN_SCREEN_FIXED},
    {"patch_publish_label", "Text", patch_publish_label_props, sizeof patch_publish_label_props / sizeof patch_publish_label_props[0], RUN_SCREEN_FIXED},
    {"patch_said", "Button", patch_said_props, sizeof patch_said_props / sizeof patch_said_props[0], RUN_SCREEN_FIXED},
    {"patch_said_label", "Text", patch_said_label_props, sizeof patch_said_label_props / sizeof patch_said_label_props[0], RUN_SCREEN_FIXED},
    {"patch_show", "Button", patch_show_props, sizeof patch_show_props / sizeof patch_show_props[0], RUN_SCREEN_FIXED},
    {"patch_show_label", "Text", patch_show_label_props, sizeof patch_show_label_props / sizeof patch_show_label_props[0], RUN_SCREEN_FIXED},
    {"patch_back", "Button", patch_back_props, sizeof patch_back_props / sizeof patch_back_props[0], RUN_SCREEN_FIXED},
    {"patch_back_label", "Text", patch_back_label_props, sizeof patch_back_label_props / sizeof patch_back_label_props[0], RUN_SCREEN_FIXED},
    {"patch_next", "Button", patch_next_props, sizeof patch_next_props / sizeof patch_next_props[0], RUN_SCREEN_FIXED},
    {"patch_next_label", "Text", patch_next_label_props, sizeof patch_next_label_props / sizeof patch_next_label_props[0], RUN_SCREEN_FIXED},
    {"patch_close", "Button", patch_close_props, sizeof patch_close_props / sizeof patch_close_props[0], RUN_SCREEN_FIXED},
    {"patch_close_label", "Text", patch_close_label_props, sizeof patch_close_label_props / sizeof patch_close_label_props[0], RUN_SCREEN_FIXED},
    {"run_log_area", "Column", run_log_area_props, sizeof run_log_area_props / sizeof run_log_area_props[0], RUN_SCREEN_FIXED},
    {"run_log_frame", "Column", run_log_frame_props, sizeof run_log_frame_props / sizeof run_log_frame_props[0], RUN_SCREEN_FIXED},
    {"run_log_inner", "Column", run_log_inner_props, sizeof run_log_inner_props / sizeof run_log_inner_props[0], RUN_SCREEN_FIXED},
    {"run_log", "LogView", run_log_props, sizeof run_log_props / sizeof run_log_props[0], RUN_SCREEN_LIVE_LOG},
    {"run_side", "Column", run_side_props, sizeof run_side_props / sizeof run_side_props[0], RUN_SCREEN_FIXED},
    {"run_files", "List", run_files_props, sizeof run_files_props / sizeof run_files_props[0], RUN_SCREEN_FIXED},
    {"file_row", "Text", file_row_props, sizeof file_row_props / sizeof file_row_props[0], RUN_SCREEN_FIXED},
};

static core_str_t run_screen_text(const char *text) {
    return core_str_from_cstr(text);
}

static a2ui_view_rc_t run_screen_put_part(const uiscreens_draw *draw, const run_screen_part *part) {
    a2ui_view_rc_t step_rc = a2ui_view_begin_component(draw->out, run_screen_text(part->name), run_screen_text(part->type));
    for (uint32_t index = 0; index < part->count && step_rc == A2UI_VIEW_OK; index++) {
        const run_screen_prop *prop = &part->props[index];
        step_rc = a2ui_view_prop_json(draw->out, draw->scratch, run_screen_text(prop->key), run_screen_text(prop->json));
    }
    if (step_rc != A2UI_VIEW_OK || part->live == RUN_SCREEN_FIXED) return step_rc;
    return run_screen_put_live(draw, draw->state, part->live);
}

a2ui_view_rc_t run_screen_render(const uiscreens_draw *draw) {
    a2ui_view_rc_t step_rc;
    if (draw == NULL || draw->out == NULL || draw->scratch == NULL) return A2UI_VIEW_BAD_ARG;
    if (draw->surface != 0u) return A2UI_VIEW_OK;
    if (draw->state != NULL && draw->bytes != sizeof(run_screen_sight)) return A2UI_VIEW_BAD_ARG;
    step_rc = a2ui_view_set_meta(draw->out, run_screen_text("1.0"), run_screen_text("run"), run_screen_text(RUN_SCREEN_CATALOG));
    for (size_t index = 0; index < sizeof run_screen_parts / sizeof run_screen_parts[0]; index++) {
        if (step_rc == A2UI_VIEW_OK) step_rc = run_screen_put_part(draw, &run_screen_parts[index]);
    }
    if (step_rc == A2UI_VIEW_OK) step_rc = run_screen_data(draw, draw->state);
    return step_rc;
}
