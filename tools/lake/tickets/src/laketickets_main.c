#include <stdio.h>
#include <string.h>

#include "tools/lake/tickets/laketickets.h"

enum {
    MAIN_MEMBERS_BYTES = 65536,
    MAIN_EXIT_USAGE = 1,
    MAIN_EXIT_READ = 2,
    MAIN_EXIT_LIST = 3,
    MAIN_EXIT_LIMIT = 4,
    MAIN_EXIT_OUTPUT = 6
};

static laketickets_book main_book;
static const char *main_paths[LAKETICKETS_PROJECTS_MOST];
static char main_members[MAIN_MEMBERS_BYTES];
static char main_line[LAKETICKETS_LINE_BYTES];

static size_t read_file(void *context, char *place, size_t room) {
    FILE *file = (FILE *)context;
    size_t got = fread(place, 1, room, file);
    return ferror(file) != 0 ? SIZE_MAX : got;
}

static bool load_members(const char *path, uint32_t *line) {
    FILE *file = fopen(path, "rb");
    size_t length = file == NULL ? 0 : fread(main_members, 1, MAIN_MEMBERS_BYTES, file);
    bool whole = file != NULL && ferror(file) == 0 && length < MAIN_MEMBERS_BYTES;
    if (file == NULL || fclose(file) != 0 || !whole) {
        (void)fprintf(stderr, "tickets: cannot read members %s\n", path);
        return false;
    }
    if (!laketickets_add_members(&main_book, (core_str_t){main_members, length}, line)) {
        (void)fprintf(stderr, "tickets: bad member at line %u in %s\n", (unsigned)*line, path);
        return false;
    }
    return true;
}

typedef struct main_options {
    int pos;
    bool as_json;
    const char *members_path;
} main_options;

static int parse_options(int count, char **arguments, main_options *options) {
    while (options->pos < count) {
        if (strcmp(arguments[options->pos], "--json") == 0) {
            if (options->as_json) return MAIN_EXIT_USAGE;
            options->as_json = true;
            options->pos++;
        } else if (strcmp(arguments[options->pos], "--members") == 0) {
            if (options->members_path != NULL || options->pos + 1 >= count) return MAIN_EXIT_USAGE;
            options->members_path = arguments[options->pos + 1];
            options->pos += 2;
        } else {
            break;
        }
    }
    return 0;
}

static int parse_projects(int count, char **arguments, int pos) {
    uint32_t seen = 0;
    while (pos < count) {
        bool is_private;
        laketickets_project project;
        if (pos + 3 >= count || seen >= LAKETICKETS_PROJECTS_MOST) return MAIN_EXIT_USAGE;
        if (strcmp(arguments[pos], "--public") == 0) {
            is_private = false;
        } else if (strcmp(arguments[pos], "--private") == 0) {
            is_private = true;
        } else {
            return MAIN_EXIT_USAGE;
        }
        project = (laketickets_project){core_str_from_cstr(arguments[pos + 1]), core_str_from_cstr(arguments[pos + 2]), seen, is_private};
        if (!laketickets_add_project(&main_book, &project)) return MAIN_EXIT_USAGE;
        main_paths[seen++] = arguments[pos + 3];
        pos += 4;
    }
    return seen == 0 ? MAIN_EXIT_USAGE : 0;
}

static void say_fault(laketickets_code code, const char *path) {
    core_buf_t line;
    if (!core_buf_init(&line, main_line, sizeof main_line)) return;
    laketickets_put_fault(code, path, &line);
    (void)fputs(core_buf_cstr(&line), stderr);
}

static int read_project(uint32_t index) {
    const char *path = main_paths[main_book.projects[index].place];
    FILE *file = fopen(path, "rb");
    laketickets_source source = {read_file, file};
    laketickets_code code;
    if (file == NULL) {
        (void)fprintf(stderr, "tickets: cannot open %s\n", path);
        return MAIN_EXIT_READ;
    }
    code = laketickets_read(&main_book, index, &source);
    if (fclose(file) != 0 && code == LAKETICKETS_DONE) code = LAKETICKETS_UNREAD;
    say_fault(code, path);
    if (code == LAKETICKETS_UNREAD) return MAIN_EXIT_READ;
    if (code == LAKETICKETS_NO_LIST) return MAIN_EXIT_LIST;
    return code == LAKETICKETS_TOO_MANY ? MAIN_EXIT_LIMIT : 0;
}

static bool write_line(const core_buf_t *line) {
    size_t length = core_buf_len(line);
    return fwrite(core_buf_cstr(line), 1, length, stdout) == length;
}

static bool write_all(bool as_json) {
    core_buf_t line;
    if (!as_json) {
        if (!core_buf_init(&line, main_line, sizeof main_line)) return false;
        laketickets_put_head(&line);
        if (core_buf_overflow(&line) || !write_line(&line)) return false;
    }
    for (uint32_t index = 0; index < main_book.row_count; index++) {
        bool good;
        if (!core_buf_init(&line, main_line, sizeof main_line)) return false;
        good = as_json ? laketickets_put_json(&main_book, index, &line) : laketickets_put_row(&main_book, index, &line);
        if (!good || !write_line(&line)) return false;
    }
    return fflush(stdout) == 0;
}

static void write_summary(void) {
    for (uint32_t index = 0; index < main_book.project_count; index++) {
        core_str_t name = main_book.projects[index].name;
        const laketickets_count *count = &main_book.counts[index];
        (void)fprintf(stderr, "tickets: %.*s: %u in the list, %u closed, %u rows\n", (int)name.len, name.ptr, (unsigned)count->listed,
                      (unsigned)count->closed, (unsigned)count->rows);
    }
}

static int run_book(bool as_json) {
    for (uint32_t index = 0; index < main_book.project_count; index++) {
        int status = read_project(index);
        if (status != 0) return status;
    }
    laketickets_finish(&main_book);
    if (!write_all(as_json)) return MAIN_EXIT_OUTPUT;
    write_summary();
    return 0;
}

int main(int count, char **arguments) {
    main_options options = {1, false, NULL};
    uint32_t bad_line = 0;
    int status;
    laketickets_start(&main_book);
    status = parse_options(count, arguments, &options);
    if (status == 0) status = parse_projects(count, arguments, options.pos);
    if (status != 0) return status;
    if (options.members_path != NULL && !load_members(options.members_path, &bad_line)) return MAIN_EXIT_READ;
    return run_book(options.as_json);
}
