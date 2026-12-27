#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_parts/run_parts.h"
#include "systems/factory_work/run/run_parts/src/run_parts_again.h"

static const run_screen_prop root_props[] = {
    {"child", "\"run_page\""},
};
static const run_screen_prop run_title_props[] = {
    {"@catalogId", "\"io.github.simplesoftwareorg.jui.table.v1\""},
    {"title", "\"Run an agent on an issue\""},
    {"children", "[]"},
    {"weight", "3"},
};
static const run_screen_prop run_form_props[] = {
    {"align", "\"end\""},
    {"children", "[\"run_issue\",\"run_minutes\",\"run_steps\",\"run_start\",\"run_reload\"]"},
};
static const run_screen_prop run_issue_props[] = {
    {"label", "\"Issue number\""},
    {"value", "{\"@path\":\"/issue\"}"},
    {"weight", "1"},
};
static const run_screen_prop run_minutes_props[] = {
    {"label", "\"Minutes (empty: 60)\""},
    {"value", "{\"@path\":\"/minutes\"}"},
    {"weight", "1"},
};
static const run_screen_prop run_steps_props[] = {
    {"label", "\"Steps (empty: 150)\""},
    {"value", "{\"@path\":\"/steps\"}"},
    {"weight", "1"},
};
static const run_screen_prop run_start_props[] = {
    {"child", "\"run_start_label\""},
    {"action", "{\"event\":{\"name\":\"start\",\"context\":{\"issue\":{\"@path\":\"/issue\"},"
               "\"minutes\":{\"@path\":\"/minutes\"},\"steps\":{\"@path\":\"/steps\"}}}}"},
    {"@checks", "[{\"condition\":{\"@call\":\"not\",\"args\":{\"value\":{\"@path\":\"/active\"}}},\"message\":\"No place is free for another run\"}]"},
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
    {"text", "{\"@call\":\"formatString\",\"args\":{\"value\":\"#${id} ${t}\"}}"},
    {"weight", "1"},
    {"juiVerbatim", "true"},
};
static const run_screen_prop issue_start_props[] = {
    {"child", "\"issue_start_label\""},
    {"@accessibility", "{\"label\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Start ${id}\"}}}"},
    {"action", "{\"event\":{\"name\":\"start\",\"context\":{\"listed\":true,\"issue\":{\"@path\":\"id\"},"
               "\"minutes\":{\"@path\":\"/minutes\"},\"steps\":{\"@path\":\"/steps\"}}}}"},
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
    {"children", "[\"earlier_text\",\"earlier_publishes\",\"earlier_drops\",\"earlier_discards\",\"earlier_retries\",\"issue_end\"]"},
};
static const run_screen_prop earlier_text_props[] = {
    {"text", "{\"@path\":\"t\"}"},
    {"weight", "1"},
    {"juiVerbatim", "true"},
};
static const run_screen_prop earlier_publishes_props[] = {
    {"children", "{\"path\":\"publish\",\"componentId\":\"earlier_publish\"}"},
};
static const run_screen_prop earlier_publish_props[] = {
    {"child", "\"earlier_publish_label\""},
    {"@accessibility", "{\"label\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Publish ${id}\"}}}"},
    {"action", "{\"event\":{\"name\":\"patch\",\"context\":{\"run\":{\"@path\":\"id\"}}}}"},
};
static const run_screen_prop earlier_publish_label_props[] = {
    {"text", "\"Publish\xE2\x80\xA6\""},
};
static const run_screen_prop earlier_drops_props[] = {
    {"children", "{\"path\":\"drop\",\"componentId\":\"earlier_drop\"}"},
};
static const run_screen_prop earlier_drop_props[] = {
    {"child", "\"earlier_drop_label\""},
    {"@accessibility", "{\"label\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Discard ${id}\"}}}"},
    {"action", "{\"event\":{\"name\":\"patch\",\"context\":{\"run\":{\"@path\":\"id\"}}}}"},
};
static const run_screen_prop earlier_drop_label_props[] = {
    {"text", "\"Discard\xE2\x80\xA6\""},
};
static const run_screen_prop earlier_discards_props[] = {
    {"children", "{\"path\":\"discard\",\"componentId\":\"earlier_discard\"}"},
};
static const run_screen_prop earlier_discard_props[] = {
    {"child", "\"earlier_discard_label\""},
    {"@accessibility", "{\"label\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Discard ${id}\"}}}"},
    {"action", "{\"event\":{\"name\":\"discard\",\"context\":{\"run\":{\"@path\":\"id\"}}}}"},
};
static const run_screen_prop earlier_discard_label_props[] = {
    {"text", "\"Discard\""},
};
static const run_screen_prop earlier_retries_props[] = {
    {"children", "{\"path\":\"retry\",\"componentId\":\"earlier_retry\"}"},
};
static const run_screen_prop earlier_retry_props[] = {
    {"child", "\"earlier_retry_label\""},
    {"@accessibility", "{\"label\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Retry ${id}\"}}}"},
    {"action", "{\"event\":{\"name\":\"retry\",\"context\":{\"run\":{\"@path\":\"id\"}}}}"},
};
static const run_screen_prop earlier_retry_label_props[] = {
    {"text", "\"Retry\""},
};
static const run_screen_prop run_other_props[] = {
    {"children", "{\"path\":\"/other\",\"componentId\":\"other_row\"}"},
};
static const run_screen_prop other_row_props[] = {
    {"align", "\"center\""},
    {"children", "[\"other_text\",\"other_log\",\"other_stops\"]"},
};
static const run_screen_prop other_text_props[] = {
    {"text", "{\"@path\":\"t\"}"},
    {"weight", "1"},
};
static const run_screen_prop other_log_props[] = {
    {"child", "\"other_log_label\""},
    {"@accessibility", "{\"label\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Log of run ${id}\"}}}"},
    {"action", "{\"event\":{\"name\":\"log\",\"context\":{\"run\":{\"@path\":\"id\"}}}}"},
};
static const run_screen_prop other_log_label_props[] = {
    {"text", "\"Log\""},
};
static const run_screen_prop other_stops_props[] = {
    {"children", "{\"path\":\"stop\",\"componentId\":\"other_stop\"}"},
};
static const run_screen_prop other_stop_props[] = {
    {"child", "\"other_stop_label\""},
    {"action", "{\"event\":{\"name\":\"stop\",\"context\":{\"run\":{\"@path\":\"id\"}}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"on\"},\"message\":\"Not now\"}]"},
};
static const run_screen_prop other_stop_label_props[] = {
    {"text", "{\"@call\":\"formatString\",\"args\":{\"value\":\"Stop run ${id}\"}}"},
};
static const run_screen_prop run_card_props[] = {
    {"child", "\"run_run\""},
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
    {"juiVerbatim", "true"},
};
static const run_screen_prop run_spent_props[] = {
    {"text", "{\"@path\":\"/spent\"}"},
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
    {"children", "{\"path\":\"/card\",\"componentId\":\"run_acts\"}"},
};
static const run_screen_prop run_stop_props[] = {
    {"child", "\"run_stop_label\""},
    {"action", "{\"event\":{\"name\":\"stop\",\"context\":{\"run\":{\"@path\":\"id\"}}}}"},
    {"juiBusy", "{\"@path\":\"/stopping\"}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/can/stop\"},\"message\":\"No run can be stopped now\"}]"},
};
static const run_screen_prop run_stop_label_props[] = {
    {"text", "{\"@path\":\"/stop\"}"},
};
static const run_screen_prop run_stopped_props[] = {
    {"child", "\"run_stopped_label\""},
    {"@accessibility", "{\"label\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Stop, this run has ended\"}}}"},
    {"action", "{\"event\":{\"name\":\"stop\",\"context\":{\"run\":{\"@path\":\"id\"}}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/can/stop\"},\"message\":\"This run has ended\"}]"},
};
static const run_screen_prop run_stopped_label_props[] = {
    {"text", "\"Stop\""},
};
static const run_screen_prop run_publish_props[] = {
    {"child", "\"run_publish_label\""},
    {"action", "{\"event\":{\"name\":\"patch\",\"context\":{\"run\":{\"@path\":\"id\"}}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/can/publish\"},\"message\":\"Only a ready run with a good patch can be published\"}]"},
};
static const run_screen_prop run_publish_label_props[] = {
    {"text", "\"Publish\xE2\x80\xA6\""},
};
static const run_screen_prop run_discard_props[] = {
    {"child", "\"run_discard_label\""},
    {"action", "{\"event\":{\"name\":\"discard\",\"context\":{\"run\":{\"@path\":\"id\"}}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/can/discard\"},\"message\":\"Only a run that has ended can be discarded\"}]"},
};
static const run_screen_prop run_discard_label_props[] = {
    {"text", "\"Discard\""},
};
static const run_screen_prop run_drop_props[] = {
    {"child", "\"run_drop_label\""},
    {"action", "{\"event\":{\"name\":\"patch\",\"context\":{\"run\":{\"@path\":\"id\"}}}}"},
};
static const run_screen_prop run_drop_label_props[] = {
    {"text", "\"Discard\xE2\x80\xA6\""},
};
static const run_screen_prop run_retry_props[] = {
    {"child", "\"run_retry_label\""},
    {"action", "{\"event\":{\"name\":\"retry\",\"context\":{\"run\":{\"@path\":\"id\"}}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/can/retry\"},\"message\":\"Only a run that has ended can be tried again\"}]"},
};
static const run_screen_prop run_retry_label_props[] = {
    {"text", "\"Retry\""},
};
static const run_screen_prop run_show_props[] = {
    {"child", "\"run_show_label\""},
    {"action", "{\"event\":{\"name\":\"patch\",\"context\":{\"run\":{\"@path\":\"id\"}}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/can/patch\"},\"message\":\"This run has no patch\"}]"},
};
static const run_screen_prop run_show_label_props[] = {
    {"text", "\"Patch\""},
};
static const run_screen_prop run_said_props[] = {
    {"child", "\"run_said_label\""},
    {"action", "{\"event\":{\"name\":\"patch\",\"context\":{\"run\":{\"@path\":\"id\"},\"what\":3}}}"},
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
    {"juiVerbatim", "true"},
};
static const run_screen_prop patch_facts_props[] = {
    {"text", "{\"@path\":\"/patch/facts\"}"},
    {"juiVerbatim", "true"},
};
static const run_screen_prop patch_note_props[] = {
    {"text", "{\"@path\":\"/patch/note\"}"},
};
static const run_screen_prop patch_guard_props[] = {{"text", "{\"@path\":\"/patch/guard\"}"}, {"juiVerbatim", "true"}};
static const run_screen_prop patch_words_props[] = {
    {"text", "{\"@path\":\"/patch/words\"}"},
};
static const run_screen_prop patch_publish_props[] = {
    {"child", "\"patch_publish_label\""},
    {"action", "{\"event\":{\"name\":\"publish\",\"context\":{\"run\":{\"@path\":\"/patch/run\"}}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/patch/publish\"},\"message\":\"Needs all parts opened, a ready run, a good patch and no final refusal\"}]"},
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
static const run_screen_prop patch_stop_props[] = {
    {"child", "\"patch_stop_label\""},
    {"action", "{\"event\":{\"name\":\"stop\",\"context\":{\"run\":{\"@path\":\"/patch/run\"}}}}"},
    {"@checks", "[{\"condition\":{\"@path\":\"/patch/stop\"},\"message\":\"Not now\"}]"},
};
static const run_screen_prop patch_stop_label_props[] = {
    {"text", "\"Stop\""},
};
static const run_screen_prop patch_close_props[] = {
    {"child", "\"patch_close_label\""},
    {"action", "{\"event\":{\"name\":\"log\"}}"},
};
static const run_screen_prop patch_close_label_props[] = {
    {"text", "\"Close\""},
};
static const run_screen_prop patch_discard_props[] = {
    {"child", "\"patch_discard_label\""},
    {"action", "{\"event\":{\"name\":\"discard\",\"context\":{\"run\":{\"@path\":\"/patch/run\"}}}}"},
};
static const run_screen_prop patch_discard_label_props[] = {
    {"text", "\"Discard for good\""},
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

static const run_screen_part run_screen_parts[] = {
    {"root", "Card", root_props, sizeof root_props / sizeof root_props[0], RUN_SCREEN_FIXED},
    {"run_page", "Column", NULL, 0, RUN_SCREEN_LIVE_PAGE},
    {"run_title", "Descriptions", run_title_props, sizeof run_title_props / sizeof run_title_props[0], RUN_SCREEN_FIXED},
    {"run_form", "Row", run_form_props, sizeof run_form_props / sizeof run_form_props[0], RUN_SCREEN_FIXED},
    {"run_issue", "TextField", run_issue_props, sizeof run_issue_props / sizeof run_issue_props[0], RUN_SCREEN_FIXED},
    {"run_minutes", "TextField", run_minutes_props, sizeof run_minutes_props / sizeof run_minutes_props[0], RUN_SCREEN_FIXED},
    {"run_steps", "TextField", run_steps_props, sizeof run_steps_props / sizeof run_steps_props[0], RUN_SCREEN_FIXED},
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
    {"earlier_drops", "Row", earlier_drops_props, sizeof earlier_drops_props / sizeof earlier_drops_props[0], RUN_SCREEN_FIXED},
    {"earlier_drop", "Button", earlier_drop_props, sizeof earlier_drop_props / sizeof earlier_drop_props[0], RUN_SCREEN_FIXED},
    {"earlier_drop_label", "Text", earlier_drop_label_props, sizeof earlier_drop_label_props / sizeof earlier_drop_label_props[0], RUN_SCREEN_FIXED},
    {"earlier_discards", "Row", earlier_discards_props, sizeof earlier_discards_props / sizeof earlier_discards_props[0], RUN_SCREEN_FIXED},
    {"earlier_discard", "Button", earlier_discard_props, sizeof earlier_discard_props / sizeof earlier_discard_props[0], RUN_SCREEN_FIXED},
    {"earlier_discard_label", "Text", earlier_discard_label_props,
     sizeof earlier_discard_label_props / sizeof earlier_discard_label_props[0], RUN_SCREEN_FIXED},
    {"earlier_retries", "Row", earlier_retries_props, sizeof earlier_retries_props / sizeof earlier_retries_props[0], RUN_SCREEN_FIXED},
    {"earlier_retry", "Button", earlier_retry_props, sizeof earlier_retry_props / sizeof earlier_retry_props[0], RUN_SCREEN_FIXED},
    {"earlier_retry_label", "Text", earlier_retry_label_props, sizeof earlier_retry_label_props / sizeof earlier_retry_label_props[0], RUN_SCREEN_FIXED},
    {"run_other", "Column", run_other_props, sizeof run_other_props / sizeof run_other_props[0], RUN_SCREEN_FIXED},
    {"other_row", "Row", other_row_props, sizeof other_row_props / sizeof other_row_props[0], RUN_SCREEN_FIXED},
    {"other_text", "Text", other_text_props, sizeof other_text_props / sizeof other_text_props[0], RUN_SCREEN_FIXED},
    {"other_log", "Button", other_log_props, sizeof other_log_props / sizeof other_log_props[0], RUN_SCREEN_FIXED},
    {"other_log_label", "Text", other_log_label_props, sizeof other_log_label_props / sizeof other_log_label_props[0], RUN_SCREEN_FIXED},
    {"other_stops", "Row", other_stops_props, sizeof other_stops_props / sizeof other_stops_props[0], RUN_SCREEN_FIXED},
    {"other_stop", "Button", other_stop_props, sizeof other_stop_props / sizeof other_stop_props[0], RUN_SCREEN_FIXED},
    {"other_stop_label", "Text", other_stop_label_props, sizeof other_stop_label_props / sizeof other_stop_label_props[0], RUN_SCREEN_FIXED},
    {"run_card", "Card", run_card_props, sizeof run_card_props / sizeof run_card_props[0], RUN_SCREEN_LIVE_CARD},
    {"run_run", "Column", NULL, 0, RUN_SCREEN_LIVE_RUN},
    {"run_status", "Timeline", run_status_props, sizeof run_status_props / sizeof run_status_props[0], RUN_SCREEN_FIXED},
    {"run_phase", "TimelineItem", run_phase_props, sizeof run_phase_props / sizeof run_phase_props[0], RUN_SCREEN_LIVE_TONE},
    {"run_facts", "Text", run_facts_props, sizeof run_facts_props / sizeof run_facts_props[0], RUN_SCREEN_FIXED},
    {"run_spent", "Text", run_spent_props, sizeof run_spent_props / sizeof run_spent_props[0], RUN_SCREEN_FIXED},
    {"run_result", "Text", run_result_props, sizeof run_result_props / sizeof run_result_props[0], RUN_SCREEN_FIXED},
    {"run_pull", "Text", run_pull_props, sizeof run_pull_props / sizeof run_pull_props[0], RUN_SCREEN_FIXED},
    {"run_why", "Text", run_why_props, sizeof run_why_props / sizeof run_why_props[0], RUN_SCREEN_FIXED},
    {"run_answer", "Text", run_answer_props, sizeof run_answer_props / sizeof run_answer_props[0], RUN_SCREEN_FIXED},
    {"run_buttons", "Row", run_buttons_props, sizeof run_buttons_props / sizeof run_buttons_props[0], RUN_SCREEN_FIXED},
    {"run_acts", "Row", NULL, 0, RUN_SCREEN_LIVE_BUTTONS},
    {"run_stop", "Button", run_stop_props, sizeof run_stop_props / sizeof run_stop_props[0], RUN_SCREEN_FIXED},
    {"run_stop_label", "Text", run_stop_label_props, sizeof run_stop_label_props / sizeof run_stop_label_props[0], RUN_SCREEN_FIXED},
    {"run_stopped", "Button", run_stopped_props, sizeof run_stopped_props / sizeof run_stopped_props[0], RUN_SCREEN_FIXED},
    {"run_stopped_label", "Text", run_stopped_label_props, sizeof run_stopped_label_props / sizeof run_stopped_label_props[0], RUN_SCREEN_FIXED},
    {"run_publish", "Button", run_publish_props, sizeof run_publish_props / sizeof run_publish_props[0], RUN_SCREEN_LIVE_PUBLISH},
    {"run_publish_label", "Text", run_publish_label_props, sizeof run_publish_label_props / sizeof run_publish_label_props[0], RUN_SCREEN_FIXED},
    {"run_discard", "Button", run_discard_props, sizeof run_discard_props / sizeof run_discard_props[0], RUN_SCREEN_FIXED},
    {"run_discard_label", "Text", run_discard_label_props, sizeof run_discard_label_props / sizeof run_discard_label_props[0], RUN_SCREEN_FIXED},
    {"run_drop", "Button", run_drop_props, sizeof run_drop_props / sizeof run_drop_props[0], RUN_SCREEN_FIXED},
    {"run_drop_label", "Text", run_drop_label_props, sizeof run_drop_label_props / sizeof run_drop_label_props[0], RUN_SCREEN_FIXED},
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
    {"patch_guard", "Text", patch_guard_props, sizeof patch_guard_props / sizeof patch_guard_props[0], RUN_SCREEN_FIXED},
    {"patch_words", "Text", patch_words_props, sizeof patch_words_props / sizeof patch_words_props[0], RUN_SCREEN_FIXED},
    {"patch_buttons", "Row", NULL, 0, RUN_SCREEN_LIVE_PARTS},
    {"patch_publish", "Button", patch_publish_props, sizeof patch_publish_props / sizeof patch_publish_props[0], RUN_SCREEN_LIVE_PUBLISH},
    {"patch_publish_label", "Text", patch_publish_label_props, sizeof patch_publish_label_props / sizeof patch_publish_label_props[0], RUN_SCREEN_FIXED},
    {"patch_said", "Button", patch_said_props, sizeof patch_said_props / sizeof patch_said_props[0], RUN_SCREEN_FIXED},
    {"patch_said_label", "Text", patch_said_label_props, sizeof patch_said_label_props / sizeof patch_said_label_props[0], RUN_SCREEN_FIXED},
    {"patch_show", "Button", patch_show_props, sizeof patch_show_props / sizeof patch_show_props[0], RUN_SCREEN_FIXED},
    {"patch_show_label", "Text", patch_show_label_props, sizeof patch_show_label_props / sizeof patch_show_label_props[0], RUN_SCREEN_FIXED},
    {"patch_back", "Button", patch_back_props, sizeof patch_back_props / sizeof patch_back_props[0], RUN_SCREEN_FIXED},
    {"patch_back_label", "Text", patch_back_label_props, sizeof patch_back_label_props / sizeof patch_back_label_props[0], RUN_SCREEN_FIXED},
    {"patch_next", "Button", patch_next_props, sizeof patch_next_props / sizeof patch_next_props[0], RUN_SCREEN_FIXED},
    {"patch_next_label", "Text", patch_next_label_props, sizeof patch_next_label_props / sizeof patch_next_label_props[0], RUN_SCREEN_FIXED},
    {"patch_stop", "Button", patch_stop_props, sizeof patch_stop_props / sizeof patch_stop_props[0], RUN_SCREEN_FIXED},
    {"patch_stop_label", "Text", patch_stop_label_props, sizeof patch_stop_label_props / sizeof patch_stop_label_props[0], RUN_SCREEN_FIXED},
    {"patch_close", "Button", patch_close_props, sizeof patch_close_props / sizeof patch_close_props[0], RUN_SCREEN_FIXED},
    {"patch_close_label", "Text", patch_close_label_props, sizeof patch_close_label_props / sizeof patch_close_label_props[0], RUN_SCREEN_FIXED},
    {"patch_end", "Row", NULL, 0, RUN_SCREEN_LIVE_END},
    {"patch_discard", "Button", patch_discard_props, sizeof patch_discard_props / sizeof patch_discard_props[0], RUN_SCREEN_FIXED},
    {"patch_discard_label", "Text", patch_discard_label_props, sizeof patch_discard_label_props / sizeof patch_discard_label_props[0], RUN_SCREEN_FIXED},
    {"run_log_area", "Column", run_log_area_props, sizeof run_log_area_props / sizeof run_log_area_props[0], RUN_SCREEN_FIXED},
    {"run_log_frame", "Column", run_log_frame_props, sizeof run_log_frame_props / sizeof run_log_frame_props[0], RUN_SCREEN_FIXED},
    {"run_log_inner", "Column", run_log_inner_props, sizeof run_log_inner_props / sizeof run_log_inner_props[0], RUN_SCREEN_FIXED},
    {"run_log", "LogView", run_log_props, sizeof run_log_props / sizeof run_log_props[0], RUN_SCREEN_LIVE_LOG},
};

const run_screen_part *run_screen_part_at(uint32_t index) {
    const uint32_t count = sizeof run_screen_parts / sizeof run_screen_parts[0];
    return index < count ? &run_screen_parts[index] : run_screen_again_part_at(index - count);
}
