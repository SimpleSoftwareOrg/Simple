#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/drv/rootapp/src/rootapp_internal.h"

typedef struct sentence_part {
    evseat_rc result;
    const char *text;
} sentence_part;

static const sentence_part units[] = {
    {EVSEAT_STATES, " bytes of states"},       {EVSEAT_TABLES, " bytes of tables"},      {EVSEAT_PLAN, " rows of the plan"},
    {EVSEAT_HOST, " bytes of buffers"},        {EVSEAT_SCRATCH, " bytes of scratch memory"}, {EVSEAT_HEADS, " head rows"},
};

static const sentence_part refusals[] = {
    {EVSEAT_ARG, "the room for the application is not usable"},
    {EVSEAT_NOT_WHOLE, "the application is not whole"},
    {EVSEAT_MEMORY_GIVEN, "the application brings memory or ports of its own"},
};

static const char *text_of(const sentence_part *parts, size_t count, evseat_rc result) {
    for (size_t index = 0; index < count; index++) {
        if (parts[index].result == result) return parts[index].text;
    }
    return NULL;
}

static void put(core_buf_t *line, const char *text) {
    core_buf_put_str(line, core_str_from_cstr(text));
}

rootapp_state rootapp_say(rootapp *application, const char *text) {
    core_buf_t line;
    if (core_buf_init(&line, application->sentence, sizeof application->sentence)) put(&line, text);
    return ROOTAPP_REFUSED;
}

static void put_sizes(core_buf_t *line, const evseat_report *report, const char *unit) {
    put(line, "the application needs ");
    core_buf_put_u64(line, report->needed);
    put(line, unit);
    put(line, ", this program has ");
    core_buf_put_u64(line, report->room);
}

static void put_system(core_buf_t *line, const evseat_report *report) {
    put(line, "system ");
    core_buf_put_u64(line, report->system);
    if (report->result == EVSEAT_ROUTE) {
        put(line, " of the application has a route for an event that nobody declares");
        return;
    }
    put(line, " of the application does not fit: ");
    put(line, evgraft_result_name(report->graft.result));
    if (report->graft.name[0] == '\0') return;
    put(line, " ");
    put(line, report->graft.name);
}

rootapp_state rootapp_say_seat(rootapp *application) {
    const evseat_report *report = &application->report;
    const char *unit = text_of(units, sizeof units / sizeof units[0], report->result);
    const char *refusal = text_of(refusals, sizeof refusals / sizeof refusals[0], report->result);
    core_buf_t line;
    if (refusal != NULL) return rootapp_say(application, refusal);
    if (!core_buf_init(&line, application->sentence, sizeof application->sentence)) return ROOTAPP_REFUSED;
    if (unit != NULL) {
        put_sizes(&line, report, unit);
    } else {
        put_system(&line, report);
    }
    return ROOTAPP_REFUSED;
}
