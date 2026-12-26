#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "tools/lake/placegrow/placegrow.h"

enum { EXIT_USAGE = 1, EXIT_INPUT = 2, EXIT_OUTPUT = 6, SMALL_BYTES = 65536, JOB_BYTES = 16777216 };

static char main_machine_text[SMALL_BYTES];
static char main_class_text[SMALL_BYTES];
static char main_job_text[JOB_BYTES];
static char main_choice_text[SMALL_BYTES];
static placereplay_machines main_machines;
static placereplay_classes main_classes;
static placereplay_jobs main_jobs;
static placegrow_choices main_choices;
static placegrow main_work;

static bool write_file(void *context, const char *text, size_t length) {
    return fwrite(text, 1, length, context) == length;
}

static bool load_file(const char *path, char *into, size_t capacity, core_str_t *text) {
    FILE *file = fopen(path, "rb");
    bool whole;
    if (file == NULL) return false;
    *text = (core_str_t){into, fread(into, 1, capacity, file)};
    whole = ferror(file) == 0 && text->len < capacity;
    return fclose(file) == 0 && whole;
}

static bool accepted_file(const char *path, uint32_t line, bool too_many_machines) {
    if (line == 0) return true;
    if (too_many_machines) {
        (void)fprintf(stderr, "placegrow: %s: line %u: more than 24 machines are not allowed\n", path, line);
    } else {
        (void)fprintf(stderr, "placegrow: %s: line %u is refused\n", path, line);
    }
    return false;
}

static bool accepted_choices(const char *path, uint32_t line, placegrow_refuse reason) {
    if (line == 0) return true;
    (void)fprintf(stderr, "placegrow: %s: line %u: %s\n", path, line, placegrow_refuse_text(reason));
    return false;
}

static bool load_all_texts(const placegrow_request *request, core_str_t *texts) {
    bool loaded = load_file(request->machines, main_machine_text, sizeof main_machine_text, &texts[0]) &&
                  load_file(request->classes, main_class_text, sizeof main_class_text, &texts[1]) &&
                  load_file(request->jobs, main_job_text, sizeof main_job_text, &texts[2]) &&
                  load_file(request->choices, main_choice_text, sizeof main_choice_text, &texts[3]);
    if (!loaded) (void)fputs("placegrow: an input file cannot be read or is too large\n", stderr);
    return loaded;
}

static bool read_all(const placegrow_request *request) {
    placereplay_places places = {&main_machines, &main_classes};
    core_str_t texts[4];
    uint32_t line;
    if (!load_all_texts(request, texts)) return false;
    line = placereplay_read_machines(texts[0], &main_machines);
    if (!accepted_file(request->machines, line, line == PLACEREPLAY_MACHINES + 2u)) return false;
    if (!accepted_file(request->classes, placereplay_read_classes(texts[1], &main_classes), false)) return false;
    if (!accepted_file(request->jobs, placereplay_read_jobs(texts[2], &places, &main_jobs), false)) return false;
    line = placegrow_read_choices(texts[3], &main_machines, &main_choices);
    return accepted_choices(request->choices, line, main_choices.refuse);
}

int main(int count, char **arguments) {
    placegrow_request request;
    placereplay_input base;
    placereplay_out out = {stdout, write_file};
    placegrow_rc result;
    if (!placegrow_request_of(count, arguments, &request)) {
        (void)fputs("usage: placegrow MACHINES CLASSES JOBS SEEDS CHOICES\nSEEDS is 1 to 1000\n", stderr);
        return EXIT_USAGE;
    }
    if (!read_all(&request)) return EXIT_INPUT;
    base = (placereplay_input){&main_machines, &main_classes, &main_jobs, 1, request.seeds};
    result = placegrow_run(&main_work, &base, &main_choices, &out);
    if (result == PLACEGROW_E_LIMIT) {
        (void)fputs("placegrow: too many jobs with 6 copies, or machines or work outside the limits of placesim\n", stderr);
        return EXIT_INPUT;
    }
    if (result == PLACEGROW_OK && fflush(stdout) == 0) return 0;
    (void)fputs("placegrow: the output cannot be written\n", stderr);
    return EXIT_OUTPUT;
}
