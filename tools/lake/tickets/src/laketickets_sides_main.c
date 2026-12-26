#include <stdio.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"
#include "tools/lake/tickets/laketickets_sides.h"

enum {
    SIDES_EXIT_USAGE = 3,
    SIDES_EXIT_INPUT = 2,
    SIDES_EXIT_OUTPUT = 6
};

static laketickets_book main_book;
static laketickets_sides main_sides;
static laketickets_days main_days;
static laketickets_head main_head;
static laketickets_item main_item;
static char main_line[LAKETICKETS_SIDES_LINE_BYTES + 2];
static char main_out[LAKETICKETS_SIDES_LINE_BYTES];
static const char *main_paths[LAKETICKETS_PROJECTS_MOST];

typedef struct main_file_state {
    FILE *file;
    bool got_bytes;
} main_file_state;

static size_t read_file(void *context, char *place, size_t room) {
    main_file_state *state = (main_file_state *)context;
    size_t got = fread(place, 1, room, state->file);
    if (got > 0) state->got_bytes = true;
    return ferror(state->file) != 0 ? SIZE_MAX : got;
}

static bool write_text(const core_buf_t *out) {
    size_t length = core_buf_len(out);
    return fwrite(core_buf_cstr(out), 1, length, stdout) == length;
}

static bool write_difference(void *context, const laketickets_difference *difference) {
    core_buf_t out;
    (void)context;
    if (!core_buf_init(&out, main_out, sizeof main_out)) return false;
    if (!laketickets_put_difference(&main_book, difference, &out)) return false;
    return write_text(&out);
}

static void say_fault(laketickets_sides_code code, uint64_t number) {
    core_buf_t out;
    if (!core_buf_init(&out, main_out, sizeof main_out)) return;
    laketickets_put_sides_fault(code, number, &out);
    (void)fputs(core_buf_cstr(&out), stderr);
}

static bool take_line(FILE *file, core_str_t *line, bool *at_end) {
    size_t length;
    if (fgets(main_line, sizeof main_line, file) == NULL) {
        *at_end = ferror(file) == 0;
        return false;
    }
    length = strlen(main_line);
    *at_end = false;
    if (length == 0 || main_line[length - 1] != '\n') return false;
    *line = (core_str_t){main_line, length - 1};
    return true;
}

static bool read_now(const char *text, uint64_t *now) {
    uint64_t limit = (uint64_t)LAKETICKETS_SIDES_LAST_DAY * LAKETICKETS_SIDES_DAY_SECONDS + LAKETICKETS_SIDES_DAY_SECONDS - 1;
    if (!core_parse_u64(core_str_from_cstr(text), now)) return false;
    return *now <= limit;
}

static bool load_project(uint32_t index) {
    const char *path = main_paths[main_book.projects[index].place];
    FILE *file = fopen(path, "rb");
    main_file_state state = {file, false};
    laketickets_source source = {read_file, &state};
    laketickets_code code;
    if (file == NULL) {
        (void)fprintf(stderr, "sides: cannot open %s\n", path);
        return false;
    }
    code = laketickets_read(&main_book, index, &source);
    if (fclose(file) != 0 && code == LAKETICKETS_DONE) code = LAKETICKETS_UNREAD;
    if (code == LAKETICKETS_DONE && state.got_bytes) return true;
    (void)fprintf(stderr, "sides: cannot use %s\n", path);
    return false;
}

static bool load_counts(const char *path) {
    FILE *file = fopen(path, "rb");
    core_str_t line = {NULL, 0};
    bool at_end = false;
    laketickets_sides_code code;
    if (file == NULL) return false;
    if (!take_line(file, &line, &at_end)) {
        (void)fclose(file);
        return false;
    }
    code = laketickets_sides_head(&main_sides, LAKETICKETS_HERE, line);
    if (code == LAKETICKETS_SIDES_FINE && take_line(file, &line, &at_end)) code = LAKETICKETS_SIDES_BROKEN;
    if (code == LAKETICKETS_SIDES_FINE && !at_end) code = LAKETICKETS_SIDES_BROKEN;
    (void)fclose(file);
    if (code == LAKETICKETS_SIDES_FINE) return true;
    say_fault(code, 1);
    return false;
}

static laketickets_sides_code read_item_lines(FILE *file, uint64_t *number) {
    core_str_t line = {NULL, 0};
    bool at_end = false;
    laketickets_sides_code code = LAKETICKETS_SIDES_FINE;
    while (code == LAKETICKETS_SIDES_FINE && take_line(file, &line, &at_end)) {
        (*number)++;
        code = laketickets_sides_item(&main_sides, line);
    }
    if (code == LAKETICKETS_SIDES_FINE && !at_end) {
        (*number)++;
        code = LAKETICKETS_SIDES_BROKEN;
    }
    return code == LAKETICKETS_SIDES_FINE ? laketickets_sides_finish(&main_sides) : code;
}

static int load_items(const char *path) {
    FILE *file = fopen(path, "rb");
    core_str_t line = {NULL, 0};
    bool at_end = false;
    uint64_t number = 1;
    laketickets_sides_code code;
    if (file == NULL || !take_line(file, &line, &at_end)) {
        if (file != NULL) (void)fclose(file);
        say_fault(LAKETICKETS_SIDES_BROKEN, 1);
        return SIDES_EXIT_INPUT;
    }
    code = laketickets_sides_head(&main_sides, LAKETICKETS_THERE, line);
    if (code == LAKETICKETS_SIDES_FINE) code = read_item_lines(file, &number);
    (void)fclose(file);
    if (code != LAKETICKETS_SIDES_FINE) say_fault(code, number);
    return code == LAKETICKETS_SIDES_FINE ? 0 : laketickets_sides_exit(code, 0);
}

static bool write_book_line(const char *book_path) {
    core_buf_t out;
    FILE *file;
    size_t length;
    bool wrote_all;
    if (!core_buf_init(&out, main_out, sizeof main_out) || !laketickets_put_day(&main_sides, &out)) return false;
    file = fopen(book_path, "ab");
    if (file == NULL) return false;
    length = core_buf_len(&out);
    wrote_all = fwrite(core_buf_cstr(&out), 1, length, file) == length;
    return fclose(file) == 0 && wrote_all;
}

static void write_summary(void) {
    for (uint32_t index = 0; index < main_book.project_count; index++) {
        core_str_t name = main_book.projects[index].name;
        (void)fprintf(stderr, "sides: %.*s: %u compared, %u differences\n", (int)name.len, name.ptr,
                      (unsigned)main_sides.compared[index], (unsigned)main_sides.differences[index]);
    }
}

static int print_days(int32_t today) {
    for (uint32_t index = 0; index < main_days.run_count; index++) {
        const laketickets_run *run = &main_days.runs[index];
        char date[EUTIME_DAY_TEXT_BYTES];
        if (eutime_day_to_text(run->last, date, sizeof date) != EUTIME_DAY_TEXT_BYTES) return SIDES_EXIT_OUTPUT;
        if (fprintf(stdout, "%.*s\t%u\t%.*s\n", (int)run->length, run->name, (unsigned)laketickets_days_equal(&main_days, index, today),
                    EUTIME_DAY_TEXT_BYTES, date) < 0) return SIDES_EXIT_OUTPUT;
    }
    return fflush(stdout) == 0 ? 0 : SIDES_EXIT_OUTPUT;
}

static int read_days_file(FILE *file, uint64_t *number) {
    core_str_t line = {NULL, 0};
    bool at_end = false;
    while (take_line(file, &line, &at_end)) {
        (*number)++;
        if (!laketickets_days_line(&main_days, line)) return SIDES_EXIT_INPUT;
    }
    if (!at_end) (*number)++;
    return at_end && *number > 0 ? 0 : SIDES_EXIT_INPUT;
}

static int run_days(uint64_t now, const char *path) {
    FILE *file = fopen(path, "rb");
    uint64_t number = 0;
    int32_t today = (int32_t)(now / LAKETICKETS_SIDES_DAY_SECONDS);
    int status;
    if (file == NULL) return SIDES_EXIT_INPUT;
    status = read_days_file(file, &number);
    (void)fclose(file);
    if (status != 0) {
        say_fault(LAKETICKETS_SIDES_BROKEN, number);
        return SIDES_EXIT_INPUT;
    }
    if (main_days.last > today) {
        say_fault(LAKETICKETS_SIDES_AHEAD, number);
        return SIDES_EXIT_INPUT;
    }
    return print_days(today);
}

static laketickets_sides_code check_since_counts(void) {
    for (uint32_t index = 0; index < main_head.project_count; index++) {
        if (main_head.taken[index] < main_head.said[index]) return LAKETICKETS_SIDES_CUT;
    }
    return LAKETICKETS_SIDES_FINE;
}

static laketickets_sides_code process_since_line(core_str_t line, uint64_t start) {
    core_buf_t out;
    if (!laketickets_item_read(&main_item, line)) return LAKETICKETS_SIDES_BROKEN;
    if (laketickets_head_take(&main_head, main_item.project) != LAKETICKETS_SIDES_FINE) return LAKETICKETS_SIDES_BROKEN;
    if (!core_buf_init(&out, main_out, sizeof main_out)) return LAKETICKETS_SIDES_STOPPED;
    if (!laketickets_put_since(&main_item, start, &out) || !write_text(&out)) return LAKETICKETS_SIDES_STOPPED;
    return LAKETICKETS_SIDES_FINE;
}

static laketickets_sides_code read_since_lines(FILE *file, uint64_t start, uint64_t *number) {
    core_str_t line = {NULL, 0};
    bool at_end = false;
    laketickets_sides_code code = LAKETICKETS_SIDES_FINE;
    while (code == LAKETICKETS_SIDES_FINE && take_line(file, &line, &at_end)) {
        (*number)++;
        code = process_since_line(line, start);
    }
    if (code == LAKETICKETS_SIDES_FINE && !at_end) {
        (*number)++;
        code = LAKETICKETS_SIDES_BROKEN;
    }
    return code == LAKETICKETS_SIDES_FINE ? check_since_counts() : code;
}

static int run_since(uint64_t now, uint64_t start, const char *path) {
    FILE *file = fopen(path, "rb");
    core_str_t line = {NULL, 0};
    bool at_end = false;
    uint64_t number = 1;
    laketickets_sides_code code;
    if (file == NULL || !take_line(file, &line, &at_end)) {
        if (file != NULL) (void)fclose(file);
        say_fault(LAKETICKETS_SIDES_BROKEN, 1);
        return SIDES_EXIT_INPUT;
    }
    code = laketickets_head_read(&main_head, line, now);
    if (code == LAKETICKETS_SIDES_FINE) code = read_since_lines(file, start, &number);
    (void)fclose(file);
    if (code != LAKETICKETS_SIDES_FINE) {
        say_fault(code, number);
        return laketickets_sides_exit(code, 0);
    }
    return fflush(stdout) == 0 ? 0 : SIDES_EXIT_OUTPUT;
}

static int parse_projects(int count, char **arguments, int pos) {
    uint32_t seen = 0;
    laketickets_start(&main_book);
    while (pos < count) {
        laketickets_project project;
        if (pos + 2 >= count || seen >= LAKETICKETS_PROJECTS_MOST) return SIDES_EXIT_USAGE;
        project = (laketickets_project){core_str_from_cstr(arguments[pos]), core_str_from_cstr(arguments[pos + 1]), seen, false};
        if (!laketickets_add_project(&main_book, &project)) return SIDES_EXIT_USAGE;
        main_paths[seen++] = arguments[pos + 2];
        pos += 3;
    }
    return seen == 0 ? SIDES_EXIT_USAGE : 0;
}

static int finish_compare(const char *book_path) {
    if (fflush(stdout) != 0) {
        say_fault(LAKETICKETS_SIDES_STOPPED, 0);
        return SIDES_EXIT_OUTPUT;
    }
    if (book_path != NULL && !write_book_line(book_path)) {
        say_fault(LAKETICKETS_SIDES_STOPPED, 0);
        return SIDES_EXIT_OUTPUT;
    }
    write_summary();
    return laketickets_sides_exit(LAKETICKETS_SIDES_FINE, laketickets_sides_differences(&main_sides));
}

static int run_compare(uint64_t now, const char *book_path, const char *counts_path, const char *items_path) {
    int status;
    for (uint32_t index = 0; index < main_book.project_count; index++) {
        if (!load_project(index)) return SIDES_EXIT_INPUT;
    }
    laketickets_finish(&main_book);
    laketickets_sides_start(&main_sides, &main_book, now);
    main_sides.say = write_difference;
    if (!load_counts(counts_path)) return SIDES_EXIT_INPUT;
    status = load_items(items_path);
    return status != 0 ? status : finish_compare(book_path);
}

static int run_compare_args(uint64_t now, int count, char **arguments) {
    int pos = 3;
    const char *book_path = NULL;
    if (pos + 1 < count && strcmp(arguments[pos], "--book") == 0) {
        book_path = arguments[pos + 1];
        pos += 2;
    }
    if (pos + 3 >= count || strcmp(arguments[pos], "--counts") != 0 || strcmp(arguments[pos + 2], "--items") != 0) return SIDES_EXIT_USAGE;
    if (parse_projects(count, arguments, pos + 4) != 0) return SIDES_EXIT_USAGE;
    return run_compare(now, book_path, arguments[pos + 1], arguments[pos + 3]);
}

int main(int count, char **arguments) {
    uint64_t now = 0;
    if (count < 5 || strcmp(arguments[1], "--now") != 0 || !read_now(arguments[2], &now)) return SIDES_EXIT_USAGE;
    if (count == 5 && strcmp(arguments[3], "--days") == 0) return run_days(now, arguments[4]);
    if (count == 7 && strcmp(arguments[3], "--since") == 0 && strcmp(arguments[5], "--items") == 0) {
        int32_t day = 0;
        if (!eutime_day_from_text(core_str_from_cstr(arguments[4]), &day)) return SIDES_EXIT_USAGE;
        return run_since(now, (uint64_t)day * LAKETICKETS_SIDES_DAY_SECONDS, arguments[6]);
    }
    return run_compare_args(now, count, arguments);
}
