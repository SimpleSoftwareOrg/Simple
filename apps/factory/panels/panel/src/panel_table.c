#include "apps/factory/panels/panel/panel_facts.h"

static const panel_row table_rows[PANEL_NAMES] = {
    {.name = "foryou", .title = "For you", .empty = "Nothing waits for you", .unknown = "Not known yet what waits for you",
     .one = "1 entry waits for you", .many = "# entries wait for you", .facts_bytes = sizeof(foryou_facts)},
    {.name = "news", .title = "News", .empty = "Nothing new", .unknown = "Not known yet what is new",
     .one = "1 piece of news", .many = "# pieces of news", .facts_bytes = sizeof(news_facts)},
    {.name = "agents", .title = "Agents", .empty = "No agent is at work", .unknown = "Not known yet who is at work",
     .one = "1 agent has work", .many = "# agents have work", .facts_bytes = sizeof(agents_facts)},
    {.name = "decision", .title = "Decision", .empty = "No question is chosen", .unknown = "Not known yet what is asked",
     .one = "1 question is open", .many = "# questions are open", .facts_bytes = sizeof(decision_facts)},
    {.name = "code", .title = "Change", .empty = "There is no change to show", .unknown = "Not known yet what was changed",
     .one = "1 part of the change", .many = "# parts of the change", .facts_bytes = sizeof(code_facts)},
    {.name = "log", .title = "Log", .empty = "No line was written", .unknown = "Not known yet what was written",
     .one = "1 line", .many = "# lines", .facts_bytes = sizeof(log_facts)},
    {.name = "release", .title = "Release", .empty = "No version is on its way", .unknown = "Not known yet which version is on its way",
     .one = "1 version is on its way", .many = "# versions are on their way", .facts_bytes = sizeof(release_facts)},
    {.name = "report", .title = "Report", .empty = "Nothing happened in this time", .unknown = "Not known yet what happened",
     .one = "1 thing happened", .many = "# things happened", .facts_bytes = sizeof(report_facts)},
    {.name = "work", .title = "Work", .empty = "Nothing is in the queue", .unknown = "Not known yet what is in the queue",
     .one = "1 piece of work", .many = "# pieces of work", .facts_bytes = sizeof(work_facts)},
    {.name = "request", .title = "Request", .empty = "No wish is open", .unknown = "Not known yet which wishes are open",
     .one = "1 wish is open", .many = "# wishes are open", .facts_bytes = sizeof(request_facts)},
};

const panel_row *panel_at(uint32_t index) {
    return index < PANEL_NAMES ? &table_rows[index] : NULL;
}

const panel_row *panel_find(core_str_t name) {
    for (uint32_t index = 0; index < PANEL_NAMES; index++) {
        if (core_str_eq(core_str_from_cstr(table_rows[index].name), name)) return &table_rows[index];
    }
    return NULL;
}
