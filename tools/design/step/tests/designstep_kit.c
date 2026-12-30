#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "tools/design/step/tests/designstep_kit.h"

designstep_state designstep_kit_state;
char designstep_kit_out[DESIGNSTEP_REPORT_BYTES];
checkreport designstep_kit_report;
char designstep_kit_result_buf[DESIGNSTEP_FILE_BYTES];
char designstep_kit_agreed_buf[DESIGNSTEP_FILE_BYTES];
static char kit_path[DESIGNSTEP_PATH_BYTES];
static uint32_t kit_counter;

static const char agreed_design_text[] =
    "form 1\n"
    "kind design\n"
    "name door.entry\n"
    "goal A ticket lets one person in once.\n"
    "one person yes\n"
    "in door.scan from door\n"
    "out door.refused to record\n"
    "on door.scan gives door.refused\n"
    "event door.scan draft ticket:u64\n"
    "event door.refused draft ticket:u64\n"
    "module systems/door/entry\n"
    "risk low single door\n"
    "rule R1 A ticket enters once.\n"
    "rule R2 An unknown ticket is refused.\n"
    "example X1 for R1\n"
    "when door.scan ticket=7\n"
    "then door.refused ticket=7\n"
    "example X2 for R2\n"
    "when door.scan ticket=9\n"
    "then door.refused ticket=9\n";

static const char agreed_analysis_text[] =
    "form 1\n"
    "kind analysis\n"
    "name door.once\n"
    "goal A ticket enters once.\n"
    "changes event yes\n"
    "changes screen no\n"
    "changes rights no\n"
    "changes money no\n"
    "changes data yes\n"
    "seen outside no\n"
    "one person yes\n"
    "rule R1 Reject repeated ticket.\n"
    "example X1 for R1\n"
    "when door.scan ticket=7\n"
    "then door.refused ticket=7\n";

static const char agreed_no_rules_text[] =
    "form 1\n"
    "kind design\n"
    "name lamp\n"
    "goal Light turns on.\n"
    "one person yes\n"
    "in lamp.on from button\n"
    "module systems/lamp\n"
    "risk low simple lamp\n";

core_str_t designstep_kit_agreed_design(void) {
    return core_str_from_cstr(agreed_design_text);
}

core_str_t designstep_kit_agreed_analysis(void) {
    return core_str_from_cstr(agreed_analysis_text);
}

core_str_t designstep_kit_agreed_no_rules(void) {
    return core_str_from_cstr(agreed_no_rules_text);
}

void designstep_kit_hex(const uint8_t hash[DESIGNFORM_HASH_BYTES], char out[65]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0u; index < DESIGNFORM_HASH_BYTES; index++) {
        out[2u * index] = digits[(hash[index] >> 4u) & 0x0fu];
        out[2u * index + 1u] = digits[hash[index] & 0x0fu];
    }
    out[64] = '\0';
}

core_str_t designstep_kit_make_result_hash(const char *hex_hash, const char *rule_lines) {
    core_buf_t buf;
    (void)core_buf_init(&buf, designstep_kit_result_buf, sizeof designstep_kit_result_buf);
    core_buf_put_str(&buf, core_str_from_cstr("form 1\nkind result\nname door.entry\ngoal Check door.\nfrom "));
    core_buf_put_str(&buf, core_str_from_cstr(hex_hash));
    core_buf_put_str(&buf, core_str_from_cstr("\napp door\ncommit 4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d\n"
                                              "tree 9e029e029e029e029e029e029e029e029e029e02\n"));
    core_buf_put_str(&buf, core_str_from_cstr(rule_lines));
    return core_buf_str(&buf);
}

core_str_t designstep_kit_make_result(core_str_t agreed, const char *rule_lines) {
    uint8_t hash[DESIGNFORM_HASH_BYTES] = {0};
    char hex[65];
    (void)designform_hash(agreed, hash);
    designstep_kit_hex(hash, hex);
    return designstep_kit_make_result_hash(hex, rule_lines);
}

int designstep_kit_run(designstep_check check, core_str_t agreed, core_str_t result, core_str_t examples) {
    designstep_reset(&designstep_kit_state);
    designstep_inputs inputs = {.agreed = agreed, .result = result, .examples = examples};
    return designstep_run(check, &inputs, &designstep_kit_state);
}

bool designstep_kit_encode_and_read(core_str_t *encoded) {
    core_buf_t buf;
    if (!core_buf_init(&buf, designstep_kit_out, sizeof designstep_kit_out)) return false;
    if (checkreport_write(&designstep_kit_state.report, &buf) != CHECKREPORT_FINE) return false;
    core_str_t text = core_buf_str(&buf);
    if (encoded != NULL) *encoded = text;
    checkreport_refusal refusal = {0};
    return checkreport_read(text, &designstep_kit_report, &refusal);
}

bool designstep_kit_has_find(const char *rule, const char *needle) {
    for (uint32_t index = 0u; index < designstep_kit_report.find_count; index++) {
        const checkreport_find *item = &designstep_kit_report.find[index];
        if (!core_str_eq(item->rule, core_str_from_cstr(rule))) continue;
        if (core_str_find(item->text, core_str_from_cstr(needle)) != CORE_NPOS) return true;
    }
    return false;
}

bool designstep_kit_has_place_find(const char *place, const char *rule) {
    for (uint32_t index = 0u; index < designstep_kit_report.find_count; index++) {
        const checkreport_find *item = &designstep_kit_report.find[index];
        if (core_str_eq(item->place, core_str_from_cstr(place)) && core_str_eq(item->rule, core_str_from_cstr(rule))) return true;
    }
    return false;
}

bool designstep_kit_make_dirs(char *in_dir, size_t in_cap, char *out_dir, size_t out_cap) {
    const char *base = getenv("TMPDIR");
    if (base == NULL || base[0] == '\0') base = ".";
    kit_counter++;
    (void)snprintf(in_dir, in_cap, "%s/dstep_in_%ld_%lu", base, (long)getpid(), (unsigned long)kit_counter);
    (void)snprintf(out_dir, out_cap, "%s/dstep_out_%ld_%lu", base, (long)getpid(), (unsigned long)kit_counter);
    return mkdir(in_dir, 0700) == 0 && mkdir(out_dir, 0700) == 0;
}

void designstep_kit_drop_dirs(const char *in_dir, const char *out_dir) {
    (void)rmdir(in_dir);
    (void)rmdir(out_dir);
}

void designstep_kit_write_file(const char *dir, const char *name, core_str_t text) {
    (void)snprintf(kit_path, sizeof kit_path, "%s/%s", dir, name);
    FILE *handle = fopen(kit_path, "wb");
    if (handle == NULL) return;
    if (text.len > 0u) (void)fwrite(text.ptr, 1u, text.len, handle);
    (void)fclose(handle);
}

void designstep_kit_drop_file(const char *dir, const char *name) {
    (void)snprintf(kit_path, sizeof kit_path, "%s/%s", dir, name);
    (void)unlink(kit_path);
}

bool designstep_kit_read_file(const char *path, char *dest, size_t cap, size_t *out_len) {
    FILE *handle = fopen(path, "rb");
    if (handle == NULL) return false;
    size_t got = fread(dest, 1u, cap, handle);
    bool okay = ferror(handle) == 0 && feof(handle) != 0;
    if (fclose(handle) != 0) okay = false;
    if (okay && out_len != NULL) *out_len = got;
    return okay;
}
