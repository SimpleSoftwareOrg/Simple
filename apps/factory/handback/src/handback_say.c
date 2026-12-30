#include <inttypes.h>
#include <stdio.h>

#include "apps/factory/handback/handback.h"

static const char *const say_phases[] = {
    "nothing", "the arguments, or the old program did not start", "reading the recorded file", "the inputs",
    "copying the recorded file", "opening", "taking an input", "running", "answering", "reading what the new one wrote",
    "opening", "taking an input", "running", "answering"};

static const char *const say_questions[] = {"nothing", "the runs in the ledger", "the tasks", "the presses"};

static const char *const say_sides[] = {"neither", "the new program", "the old program"};

static const char *pick(const char *const *names, size_t count, size_t index) {
    return index < count ? names[index] : "unknown";
}

static const char *name_in(const ev_catalog *catalog, uint16_t kind) {
    uint16_t place = kind % EV_SCOPE_KINDS;
    if (catalog == NULL || catalog->scope != kind / EV_SCOPE_KINDS || place >= catalog->entry_count) return NULL;
    return catalog->entries[place]->name;
}

const char *handback_kind_name(const ev_application *application, uint16_t system, uint16_t kind) {
    const char *name = NULL;
    if (system >= application->system_count) return "a kind of a system that the new program lacks";
    for (uint16_t row = 0; row < application->systems[system]->subsystem_count && name == NULL; row++) {
        name = name_in(application->systems[system]->subsystems[row].catalog, kind);
    }
    if (name == NULL) name = name_in(application->systems[system]->foreign, kind);
    return name == NULL ? "a kind that the new program lacks" : name;
}

static bool may_skip(const handback_plan *plan, const evhost_skipped *kind) {
    for (uint16_t row = 0; row < plan->skip_count; row++) {
        if (plan->skips[row].system == kind->system && plan->skips[row].kind == kind->kind) return true;
    }
    return false;
}

static void say_skipped(FILE *out, const handback_plan *plan, const evhandback_report *report) {
    (void)fprintf(out, "skipped by the old program: %" PRIu64 " records\n", report->skipped);
    for (uint16_t row = 0; row < report->skipped_kind_count; row++) {
        const evhost_skipped *kind = &report->skipped_kinds[row];
        (void)fprintf(out, "  %s %s (kind %u): %" PRIu64 " records, %s\n", kind->system_name,
                     handback_kind_name(plan->host->application, kind->system, kind->kind), kind->kind, kind->count,
                     may_skip(plan, kind) ? "may be skipped" : "NOT ALLOWED to be skipped");
    }
    if (report->more_skipped_kinds) (void)fputs("  and more kinds than this list has room for\n", out);
}

static void say_place(FILE *out, const evhandback_report *report) {
    (void)fprintf(out, "where: %s, %s\n", pick(say_sides, sizeof say_sides / sizeof say_sides[0], report->failed_side),
                 pick(say_phases, sizeof say_phases / sizeof say_phases[0], report->phase));
    (void)fprintf(out, "host result %d, file result %d, system %u, seq %" PRIu64 ", offset %" PRIu64 ", input %u\n",
                 (int)report->host_result, (int)report->file_result, report->system, report->seq, report->offset,
                 report->input_index);
    if (report->verdict != EVHANDBACK_DIFFERENT) return;
    (void)fprintf(out, "different: %s; the new program says %" PRIu64 ", the old one %" PRIu64 "\n",
                 pick(say_questions, sizeof say_questions / sizeof say_questions[0], report->question), report->new_value,
                 report->old_value);
}

static void say_verdict(FILE *out, const evhandback_report *report, const char *held) {
    bool stops = report->verdict == EVHANDBACK_DIFFERENT && report->question == HANDBACK_LEDGER && held[0] != 0;
    (void)fprintf(out, "way back: %s", evhandback_verdict_name(report->verdict));
    if (stops) (void)fprintf(out, "; %s: open it and lift every hold first, then check again, because an older version does not obey a hold", held);
    (void)fputs("\n", out);
}

bool handback_say(FILE *out, const handback_plan *plan, const evhandback_report *report, const char *held) {
    say_verdict(out, report, held);
    (void)fprintf(out, "records: %" PRIu64 " recorded, %" PRIu64 " after the new program; %u inputs, %u of them again\n",
                 report->source_records, report->work_records, plan->input_count, plan->again_count);
    say_skipped(out, plan, report);
    if (report->unknown_refusals > 0) (void)fprintf(out, "refusals the old program does not know: %" PRIu64 "\n", report->unknown_refusals);
    if (report->verdict != EVHANDBACK_CAN_GO_BACK) say_place(out, report);
    return fflush(out) == 0 && ferror(out) == 0;
}
