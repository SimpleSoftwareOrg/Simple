#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "tools/design/stub/tests/designstub_kit.h"

designstub_state designstub_kit_state;
designstub_state designstub_kit_other;

static const char example_root[] =
    "form 1\n"
    "kind design\n"
    "name door\n"
    "goal Let valid tickets enter once.\n"
    "one person yes\n"
    "in door.scan from scanner\n"
    "out door.refused to record\n"
    "on door.scan gives door.refused\n"
    "event door.scan draft ticket:u64\n"
    "event door.refused draft ticket:u64\n"
    "child door.entry\n"
    "risk low delegates to entry\n"
    "rule R1 A ticket enters once.\n"
    "example X1 for R1\n"
    "when door.scan ticket=7\n"
    "then door.refused ticket=7\n";

static const char example_mid[] =
    "form 1\n"
    "kind design\n"
    "name door.entry\n"
    "goal Coordinate entry checks.\n"
    "one person yes\n"
    "in door.scan from door\n"
    "out door.refused to record\n"
    "on door.scan gives door.refused\n"
    "event door.scan draft ticket:u64\n"
    "event door.refused draft ticket:u64\n"
    "child door.entry.book\n"
    "risk low coordinates book\n"
    "rule R1 Forward scans to book.\n"
    "example X1 for R1\n"
    "when door.scan ticket=7\n"
    "then door.refused ticket=7\n";

static const char example_leaf[] =
    "form 1\n"
    "kind design\n"
    "name door.entry.book\n"
    "goal Track scanned tickets.\n"
    "one person no shared ticket list across doors\n"
    "in door.scan from door.entry\n"
    "out door.refused to record\n"
    "on door.scan gives door.refused\n"
    "event door.scan draft ticket:u64\n"
    "event door.refused draft ticket:u64\n"
    "limit 5 ms per scan\n"
    "module systems/door/entry/book\n"
    "outside scanner hardware\n"
    "risk high two doors scan at once\n"
    "screen door.list\n"
    "skeleton\n"
    "rule R1 Reject repeated ticket.\n"
    "rule R2 Unknown ticket is refused.\n"
    "example X1 for R1\n"
    "when door.scan ticket=7\n"
    "then door.refused ticket=7\n";

static const char example_analysis[] =
    "form 1\n"
    "kind analysis\n"
    "name door.once\n"
    "goal A ticket lets one person in once.\n"
    "changes event yes\n"
    "changes screen yes\n"
    "changes rights no\n"
    "changes money no\n"
    "changes data yes\n"
    "seen outside no\n"
    "one person no shared ticket list across doors\n"
    "release step share 10% wait 1d good errors=door.refused\n"
    "release step all\n"
    "rule R1 Tickets are single use.\n"
    "example X1 for R1\n"
    "when door.scan ticket=7\n"
    "then door.refused ticket=7\n";

core_str_t designstub_kit_root_design(void) {
    return core_str_from_cstr(example_root);
}

core_str_t designstub_kit_mid_design(void) {
    return core_str_from_cstr(example_mid);
}

core_str_t designstub_kit_leaf_design(void) {
    return core_str_from_cstr(example_leaf);
}

core_str_t designstub_kit_analysis(void) {
    return core_str_from_cstr(example_analysis);
}

int designstub_kit_run_example(void) {
    static const core_str_t figures[] = {{"door.refused", 12u}};
    designcheck_options options = {.figures = figures, .figure_count = 1u};
    designcheck_input_file files[] = {
        {core_str_from_cstr("analysis.design"), designstub_kit_analysis()},
        {core_str_from_cstr("door.design"), designstub_kit_root_design()},
        {core_str_from_cstr("entry.design"), designstub_kit_mid_design()},
        {core_str_from_cstr("book.design"), designstub_kit_leaf_design()},
    };
    return designstub_build_inputs(files, 4u, &options, &designstub_kit_state);
}

static char design_texts[DESIGNCHECK_FILES + 1][DESIGNSTUB_KIT_TEXT_BYTES];
static char design_names[DESIGNCHECK_FILES + 1][32];
static core_buf_t design_bufs[DESIGNCHECK_FILES + 1];
static uint32_t design_count;

void designstub_kit_open(void) {
    design_count = 0u;
}

void designstub_kit_add(const char *text) {
    core_buf_put_str(&design_bufs[design_count - 1u], core_str_from_cstr(text));
}

static void add_line(const char *before, core_str_t word, const char *after) {
    designstub_kit_add(before);
    core_buf_put_str(&design_bufs[design_count - 1u], word);
    designstub_kit_add(after);
}

static bool next_word(core_str_t *rest, core_str_t *word) {
    if (rest->len == 0u) return false;
    (void)core_str_split_once(*rest, core_str_from_cstr(" "), word, rest);
    return true;
}

static void add_gives(const char *takes, const char *gives) {
    core_str_t rest = core_str_from_cstr(takes);
    core_str_t others = core_str_from_cstr(gives);
    core_str_t event = {NULL, 0u};
    core_str_t answer = {NULL, 0u};
    if (others.len == 0u) return;
    while (next_word(&rest, &event)) {
        (void)next_word(&others, &answer);
        add_line("on ", event, " gives ");
        add_line("", answer, "\n");
    }
}

static void add_events(const char *events, const char *way, const char *partner) {
    core_str_t rest = core_str_from_cstr(events);
    core_str_t event = {NULL, 0u};
    while (next_word(&rest, &event)) {
        add_line(way, event, partner);
        add_line("event ", event, " draft ticket:u64\n");
    }
}

static void add_example(const designstub_kit_part *part) {
    core_str_t rest = core_str_from_cstr(part->takes);
    core_str_t event = {NULL, 0u};
    if (part->takes[0] == '\0' || part->gives[0] == '\0') return;
    (void)next_word(&rest, &event);
    add_line("rule R1 Take it.\nexample X1 for R1\nwhen ", event, " ticket=7\n");
    rest = core_str_from_cstr(part->gives);
    (void)next_word(&rest, &event);
    add_line("then ", event, " ticket=7\n");
}

void designstub_kit_design(const designstub_kit_part *part) {
    char partner[96];
    uint32_t slot = design_count++;
    (void)core_buf_init(&design_bufs[slot], design_texts[slot], sizeof design_texts[slot]);
    (void)snprintf(design_names[slot], sizeof design_names[slot], "%s", part->file);
    (void)snprintf(partner, sizeof partner, " from %s\n", part->sender);
    add_line("form 1\nkind design\nname ", core_str_from_cstr(part->name), "\ngoal Take tickets.\none person yes\n");
    designstub_kit_add(part->below);
    add_events(part->takes, "in ", partner);
    (void)snprintf(partner, sizeof partner, " to %s\n", part->receiver == NULL ? "record" : part->receiver);
    add_events(part->gives, "out ", partner);
    add_gives(part->takes, part->gives);
    designstub_kit_add("risk low made up\n");
    add_example(part);
}

void designstub_kit_leaf(const char *name, const char *folder, const char *takes, const char *gives) {
    char file[32];
    char below[DESIGNSTUB_PATH_BYTES];
    (void)snprintf(file, sizeof file, "leaf%02u.design", design_count);
    (void)snprintf(below, sizeof below, "module %s\n", folder);
    designstub_kit_design(&(designstub_kit_part){file, name, "scanner", below, takes, gives, NULL});
}

static int build(designstub_state *state, bool backwards) {
    static designcheck_input_file files[DESIGNCHECK_FILES + 1];
    for (uint32_t index = 0; index < design_count; index++) {
        uint32_t from = backwards ? design_count - 1u - index : index;
        files[index] = (designcheck_input_file){core_str_from_cstr(design_names[from]), core_buf_str(&design_bufs[from])};
    }
    return designstub_build_inputs(files, design_count, NULL, state);
}

int designstub_kit_build(void) {
    return build(&designstub_kit_state, false);
}

int designstub_kit_build_backwards(void) {
    return build(&designstub_kit_other, true);
}

bool designstub_kit_same_files(void) {
    if (designstub_kit_state.file_count == 0u || designstub_kit_state.file_count != designstub_kit_other.file_count) return false;
    for (uint32_t index = 0; index < designstub_kit_state.file_count; index++) {
        core_str_t left = designstub_file_text(&designstub_kit_state, index);
        core_str_t right = designstub_file_text(&designstub_kit_other, index);
        if (strcmp(designstub_kit_state.files[index].path, designstub_kit_other.files[index].path) != 0) return false;
        if (!core_str_eq(left, right)) return false;
    }
    return true;
}

bool designstub_kit_refused(const char *file, uint32_t line, const char *rule) {
    const designstub_error *error = &designstub_kit_state.error;
    if (designstub_kit_state.has_error && strcmp(error->file, file) == 0 && error->line == line && strcmp(error->rule, rule) == 0) return true;
    (void)printf("refused at %s:%u: %s: %s\n", error->file, error->line, error->rule == NULL ? "" : error->rule, error->message);
    return false;
}

bool designstub_kit_file_contains(const char *path, const char *needle) {
    int32_t index = designstub_find_file(&designstub_kit_state, path);
    if (index < 0) return false;
    return core_str_find(designstub_file_text(&designstub_kit_state, (uint32_t)index), core_str_from_cstr(needle)) != CORE_NPOS;
}

bool designstub_kit_make_temp(char *dest, size_t cap, const char *tag) {
    static uint32_t counter = 0u;
    const char *base = getenv("TMPDIR");
    if (base == NULL || base[0] == '\0') base = ".";
    counter++;
    int written = snprintf(dest, cap, "%s/designstub_%s_%ld_%u", base, tag, (long)getpid(), counter);
    if (written <= 0 || (size_t)written >= cap) return false;
    return mkdir(dest, 0700) == 0;
}

static void remove_folders_above(char *path, size_t keep) {
    char *slash = strrchr(path, '/');
    while (slash != NULL && (size_t)(slash - path) >= keep) {
        *slash = '\0';
        (void)rmdir(path);
        slash = strrchr(path, '/');
    }
}

void designstub_kit_clean(const char *root_dir) {
    static char path[DESIGNSTUB_PATH_BYTES * 2];
    for (uint32_t index = 0; index < designstub_kit_state.file_count; index++) {
        (void)snprintf(path, sizeof path, "%s/%s", root_dir, designstub_kit_state.files[index].path);
        (void)unlink(path);
    }
    for (uint32_t index = 0; index < designstub_kit_state.file_count; index++) {
        (void)snprintf(path, sizeof path, "%s/%s", root_dir, designstub_kit_state.files[index].path);
        remove_folders_above(path, strlen(root_dir));
    }
    (void)rmdir(root_dir);
}
