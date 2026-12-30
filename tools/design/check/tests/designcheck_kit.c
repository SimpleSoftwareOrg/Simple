#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "tools/design/check/tests/designcheck_kit.h"

designcheck_state designcheck_kit_state;
char designcheck_kit_out[131072];
core_buf_t designcheck_kit_buf;
static char kit_dir[256];
static char kit_path[384];

static const char root_text[] =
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

static const char mid_text[] =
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

static const char leaf_text[] =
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
    "module systems/door/book\n"
    "outside scanner hardware\n"
    "risk high two doors scan at once\n"
    "screen door.list\n"
    "skeleton\n"
    "rule R1 Reject repeated ticket.\n"
    "rule R2 Unknown ticket is refused.\n"
    "example X1 for R1\n"
    "when door.scan ticket=7\n"
    "then door.refused ticket=7\n";

static const char analysis_text[] =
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

int designcheck_kit_run(const designcheck_input_file *files, uint32_t count) {
    static const core_str_t default_figs[] = {{"door.refused", 12}};
    designcheck_options options = {.figures = default_figs, .figure_count = 1u};
    return designcheck_kit_run_with(files, count, &options);
}

int designcheck_kit_run_with(const designcheck_input_file *files, uint32_t count, const designcheck_options *options) {
    designcheck_reset(&designcheck_kit_state);
    (void)core_buf_init(&designcheck_kit_buf, designcheck_kit_out, sizeof designcheck_kit_out);
    return designcheck_run(files, count, options, &designcheck_kit_state);
}

void designcheck_kit_fresh_buf(void) {
    (void)core_buf_init(&designcheck_kit_buf, designcheck_kit_out, sizeof designcheck_kit_out);
}

static uint32_t kept_findings(void) {
    uint32_t count = designcheck_kit_state.finding_count;
    return count < DESIGNCHECK_FINDINGS ? count : DESIGNCHECK_FINDINGS;
}

const char *designcheck_kit_message(const char *file, uint32_t line, const char *rule) {
    for (uint32_t index = 0; index < kept_findings(); index++) {
        const designcheck_finding *item = &designcheck_kit_state.findings[index];
        if (!core_str_eq(item->file, core_str_from_cstr(file)) || item->line != line) continue;
        if (strcmp(item->rule, rule) == 0) return item->message;
    }
    return "";
}

bool designcheck_kit_has_finding(const char *file, uint32_t line, const char *rule) {
    return designcheck_kit_message(file, line, rule)[0] != '\0';
}

uint32_t designcheck_kit_count_rule(const char *rule) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < kept_findings(); index++) {
        count += strcmp(designcheck_kit_state.findings[index].rule, rule) == 0 ? 1u : 0u;
    }
    return count;
}

bool designcheck_kit_has_rule(const char *rule) {
    return designcheck_kit_count_rule(rule) > 0u;
}

bool designcheck_kit_make_dir(void) {
    const char *base = getenv("TMPDIR");
    if (base == NULL || base[0] == '\0') base = ".";
    (void)snprintf(kit_dir, sizeof kit_dir, "%s/designcheck_%ld", base, (long)getpid());
    return mkdir(kit_dir, 0700) == 0;
}

void designcheck_kit_drop_dir(void) {
    (void)rmdir(kit_dir);
}

const char *designcheck_kit_dir(void) {
    return kit_dir;
}

void designcheck_kit_write(const char *name, core_str_t text) {
    (void)snprintf(kit_path, sizeof kit_path, "%s/%s", kit_dir, name);
    FILE *handle = fopen(kit_path, "wb");
    if (handle == NULL) return;
    (void)fwrite(text.ptr, 1u, text.len, handle);
    (void)fclose(handle);
}

void designcheck_kit_drop(const char *name) {
    (void)snprintf(kit_path, sizeof kit_path, "%s/%s", kit_dir, name);
    (void)unlink(kit_path);
}

bool designcheck_kit_contains(const char *needle) {
    return core_str_find(core_buf_str(&designcheck_kit_buf), core_str_from_cstr(needle)) != CORE_NPOS;
}

core_str_t designcheck_kit_root_design(void) {
    return core_str_from_cstr(root_text);
}

core_str_t designcheck_kit_mid_design(void) {
    return core_str_from_cstr(mid_text);
}

core_str_t designcheck_kit_leaf_design(void) {
    return core_str_from_cstr(leaf_text);
}

core_str_t designcheck_kit_analysis(void) {
    return core_str_from_cstr(analysis_text);
}

core_str_t designcheck_kit_replace(designcheck_edit_buf target, core_str_t source, const char *old_text, const char *new_text) {
    core_str_t needle = core_str_from_cstr(old_text);
    size_t pos = core_str_find(source, needle);
    if (pos == CORE_NPOS) return (core_str_t){0};
    core_buf_t buf;
    if (!core_buf_init(&buf, target.data, target.cap)) return (core_str_t){0};
    core_buf_put(&buf, source.ptr, pos);
    core_buf_put_str(&buf, core_str_from_cstr(new_text));
    core_buf_put(&buf, source.ptr + pos + needle.len, source.len - pos - needle.len);
    return core_buf_overflow(&buf) ? (core_str_t){0} : core_buf_str(&buf);
}
