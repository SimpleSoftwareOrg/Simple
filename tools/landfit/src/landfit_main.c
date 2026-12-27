#include <stdio.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/sha256/sha256.h"
#include "tools/landfit/landfit.h"

enum { EXIT_OK = 0, EXIT_USAGE = 1, HEX_BYTES = 64 };

static landfit_room main_room;
static landfit_git_state main_git;
static char main_order_text[LANDORDER_STORE_BYTES];
static char main_output_text[LANDORDER_STORE_BYTES];
static char main_hex[HEX_BYTES + 1];
static char main_repo_path[GITRUN_PATH_BYTES + 1];
static char main_why[LANDFIT_WHY_BYTES];

static void format_sha256_hex(const uint8_t digest[SHA256_BYTES], char out[HEX_BYTES + 1]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0u; index < SHA256_BYTES; index++) {
        out[index * 2u] = digits[(digest[index] >> 4u) & 0x0Fu];
        out[index * 2u + 1u] = digits[digest[index] & 0x0Fu];
    }
    out[HEX_BYTES] = '\0';
}

static bool load_order(const char *path, core_str_t *text) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        (void)fprintf(stderr, "landfit: cannot open %s\n", path);
        return false;
    }
    size_t read_bytes = fread(main_order_text, 1u, LANDORDER_STORE_BYTES, file);
    bool good = ferror(file) == 0;
    good = fclose(file) == 0 && good;
    if (!good) {
        (void)fprintf(stderr, "landfit: cannot read %s\n", path);
        return false;
    }
    if (read_bytes > LANDORDER_BYTES) {
        (void)fprintf(stderr, "landfit: order file exceeds %u bytes\n", (unsigned)LANDORDER_BYTES);
        return false;
    }
    *text = (core_str_t){main_order_text, read_bytes};
    return true;
}

static bool parse_take_back(const char *text, uint32_t *value) {
    uint64_t parsed = 0u;
    if (!core_parse_u64(core_str_from_cstr(text), &parsed) || parsed == 0u || parsed > UINT32_MAX) {
        return false;
    }
    *value = (uint32_t)parsed;
    return true;
}

static bool parse_value_flag(core_str_t word, const char *value, landfit_options *options) {
    if (core_str_eq(word, core_str_from_cstr("--take-back"))) return parse_take_back(value, &options->take_back);
    if (core_str_eq(word, core_str_from_cstr("--made-table"))) {
        options->made_table = value;
        return true;
    }
    if (core_str_eq(word, core_str_from_cstr("--made-dir"))) {
        options->made_dir = value;
        return value[0] != '\0';
    }
    if (core_str_eq(word, core_str_from_cstr("--guard"))) {
        options->guard_program = value;
        return true;
    }
    return false;
}

static bool parse_flag(int count, char **words, int *index, landfit_options *options) {
    core_str_t word = core_str_from_cstr(words[*index]);
    if (core_str_eq(word, core_str_from_cstr("--commits"))) {
        options->make_commits = true;
        return true;
    }
    if (*index + 1 >= count) return false;
    *index += 1;
    return parse_value_flag(word, words[*index], options);
}

static bool parse_arguments(int count, char **words, landfit_options *options, const char **order_path) {
    memset(options, 0, sizeof *options);
    options->made_table = "madefiles.tsv";
    options->git_program = "/usr/bin/git";
    *order_path = NULL;
    for (int index = 1; index < count; index++) {
        if (core_str_starts_with(core_str_from_cstr(words[index]), core_str_from_cstr("--"))) {
            if (!parse_flag(count, words, &index, options)) {
                return false;
            }
            continue;
        }
        if (*order_path != NULL) {
            return false;
        }
        *order_path = words[index];
    }
    return *order_path != NULL;
}

static bool emit_fitted(void) {
    core_buf_t out;
    if (!core_buf_init(&out, main_output_text, sizeof main_output_text)) {
        return false;
    }
    if (landorder_write(&out, &main_room.fitted) != LANDORDER_FINE) {
        return false;
    }
    core_str_t text = core_buf_str(&out);
    return fwrite(text.ptr, 1u, text.len, stdout) == text.len && fflush(stdout) == 0;
}

static int give_answer(void) {
    if (emit_fitted()) return EXIT_OK;
    (void)fputs("landfit: cannot write the answer\n", stderr);
    return EXIT_USAGE;
}

static void refuse_bad_order(landorder_refusal refusal) {
    (void)snprintf(main_why, sizeof main_why, "order line %u: %s", refusal.line, landorder_fault_text(refusal.fault));
    landfit_write_refused(&main_room, main_hex, main_why);
}

static bool open_order_repo(landfit_options *options) {
    core_str_t repository = main_room.order.content.fit.repository;
    if (repository.len > GITRUN_PATH_BYTES) {
        landfit_write_refused(&main_room, main_hex, "repository path too long");
        return false;
    }
    if (!landfit_copy_repo_path(repository, main_repo_path) ||
        !landfit_git_init(&main_git, options, main_repo_path)) {
        landfit_write_refused(&main_room, main_hex, "cannot open git repository");
        return false;
    }
    return true;
}

static int run_loaded(landfit_options *options, core_str_t order_text) {
    uint8_t digest[SHA256_BYTES];
    if (!sha256_of(order_text.ptr, order_text.len, digest)) {
        return EXIT_USAGE;
    }
    format_sha256_hex(digest, main_hex);
    options->order_hex = main_hex;
    landorder_refusal refusal = landorder_read(&main_room.order, LANDORDER_FORM_FIT, order_text);
    if (refusal.fault != LANDORDER_FINE) {
        refuse_bad_order(refusal);
        return give_answer();
    }
    if (!open_order_repo(options)) return give_answer();
    (void)landfit_run(&main_room, options, landfit_git_table(), &main_git);
    landfit_temp_end();
    return give_answer();
}

int main(int count, char **words) {
    landfit_options options;
    const char *order_path = NULL;
    core_str_t order_text = {NULL, 0u};
    if (!parse_arguments(count, words, &options, &order_path)) {
        (void)fputs("usage: landfit [--commits] [--take-back LANDING] [--made-table PATH] [--made-dir DIR] "
                    "[--guard PROGRAM] ORDER_FILE\n", stderr);
        return EXIT_USAGE;
    }
    if (!load_order(order_path, &order_text)) {
        return EXIT_USAGE;
    }
    return run_loaded(&options, order_text);
}
