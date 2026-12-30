#include <inttypes.h>
#include <stdio.h>

#include "apps/factory/check/check.h"

static const char *const say_results[] = {
    "every step gave the same bytes",
    "the event file does not fit the memory of this version",
    "there is too little memory",
    "this version does not fit together",
    "there is no event file",
    "the event file was marked as failed",
    "the event file cannot be read",
    "the event file is damaged",
    "the kinds in the file are not those of this version: it has more of them, or other ones",
    "the systems of the file are not those of this version",
    "a kind or a number in the file does not fit this version",
    "the file has a record that this version would not write",
    "a record went another way than this version sends it",
    "the file begins with an import that did not end",
    "a step gives other bytes now",
};

static const char *const say_verdicts[] = {"same", "different", "not proven"};

static const char *pick(const char *const *names, size_t count, size_t index) {
    return index < count ? names[index] : "unknown";
}

static const char *system_name(const ev_application *application, uint16_t system) {
    return system == 0 || system > application->system_count ? "a system that this version lacks"
                                                             : application->systems[system - 1u]->name;
}

static void say_place(FILE *out, const check_report *report, const ev_application *application) {
    const check_place *place = &report->place;
    (void)fprintf(out, "it stopped at offset %" PRIu64 ", in step %" PRIu64 "\n", report->replay.offset, report->replay.step_seq);
    if (!place->found) return;
    (void)fprintf(out, "%s record %" PRIu64 " at offset %" PRIu64 ", %s (kind %u)", system_name(application, place->system),
                  place->seq, place->offset, place->kind_name, (unsigned)place->kind);
    if (!place->unknown_kind && report->replay.result == EVREPLAY_DIFFERENT) (void)fprintf(out, ": %s", place->field_name);
    (void)fputs("\n", out);
}

static void say_silent(FILE *out, const check_report *report) {
    const uint32_t named = report->silent_count < CHECK_SILENT ? report->silent_count : CHECK_SILENT;
    (void)fprintf(out, "handlers that never ran in this file: %" PRIu32 " of %" PRIu64 "\n", report->silent_count,
                  report->handlers);
    for (uint32_t index = 0; index < named; index++) {
        (void)fprintf(out, "  %s for %s\n", report->silent[index].module, report->silent[index].kind);
    }
}

void check_say(FILE *out, const check_report *report, const ev_application *application) {
    (void)fprintf(out, "replay: %s\n", pick(say_verdicts, sizeof say_verdicts / sizeof say_verdicts[0], report->verdict));
    (void)fprintf(out, "%s\n", pick(say_results, sizeof say_results / sizeof say_results[0], report->replay.result));
    (void)fprintf(out,
                  "steps %" PRIu64 ", records %" PRIu64 ", waiting %" PRIu64 ", torn bytes %" PRIu64
                  ", of routes that are gone %" PRIu64 ", files that could not be read %" PRIu64 "\n",
                  report->replay.steps, report->replay.records, report->replay.pending, report->replay.torn_bytes,
                  report->replay.unrouted, report->missing_blobs);
    if (report->replay.result == EVREPLAY_SAME)
        say_silent(out, report);
    else
        say_place(out, report, application);
}
