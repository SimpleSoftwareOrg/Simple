#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/proc/src/procd_internal.h"

typedef struct procd_builder {
    char *bytes;
    size_t used;
    size_t cap;
    const char *next;
    size_t left;
    uint32_t taken;
    const char *root;
    uint64_t run_id;
} procd_builder;

static bool put(procd_builder *build, const char *source, size_t len) {
    if (len > build->cap - build->used) return false;
    memcpy(build->bytes + build->used, source, len);
    build->used += len;
    return true;
}

static bool put_text(procd_builder *build, const char *source) {
    return source == NULL || put(build, source, strlen(source));
}

static bool put_end(procd_builder *build) {
    return put(build, "", 1u);
}

static const char procd_tag_name[] = "SIMPLE_PROC_TAG=";
static const char procd_tag_gap[] = ":";

static bool value_next(procd_builder *build, const char **value, size_t *len) {
    const char *end = build->left == 0u ? NULL : memchr(build->next, '\0', build->left);
    if (end == NULL) return false;
    *value = build->next;
    *len = (size_t)(end - build->next);
    build->left -= *len + 1u;
    build->next = end + 1;
    build->taken++;
    return true;
}

static bool slot_ok(uint8_t slot, const char *value, size_t len) {
    if (slot == PROCD_SLOT_IDENT) return procd_ident_ok(value, len);
    if (slot == PROCD_SLOT_UINT) return procd_uint_ok(value, len);
    return procd_path_ok(value, len);
}

static size_t decimal(uint64_t value, char *out) {
    static const char digit_text[] = "0123456789";
    char reversed[PROCD_UINT_DIGITS];
    uint64_t rest = value;
    size_t count = 0;
    do {
        reversed[count] = digit_text[rest % PROCD_DECIMAL];
        rest /= PROCD_DECIMAL;
        count++;
    } while (rest != 0u);
    for (size_t index = 0; index < count; index++) {
        out[index] = reversed[count - 1u - index];
    }
    return count;
}

static bool fill_slot(procd_builder *build, const procd_template *item) {
    char digits[PROCD_UINT_DIGITS];
    const char *value = digits;
    size_t len = 0;
    if (item->source == PROCD_FROM_RUN_ID) {
        len = decimal(build->run_id, digits);
    } else if (!value_next(build, &value, &len) || !slot_ok(item->slot, value, len)) {
        return false;
    }
    if (item->slot == PROCD_SLOT_PATH && !(put_text(build, build->root) && put(build, "/", 1u))) return false;
    return put(build, value, len);
}

static bool fill_template(procd_builder *build, const procd_template *item) {
    if (!put_text(build, item->prefix)) return false;
    if (item->slot != PROCD_SLOT_NONE && !fill_slot(build, item)) return false;
    return put_text(build, item->suffix) && put_end(build);
}

static bool fill_argv(procd_builder *build, procd_run *run, const procd_program *program) {
    run->argv[0] = run->text;
    if (!put_text(build, program->path) || !put_end(build)) return false;
    for (uint32_t index = 0; index < program->template_count; index++) {
        run->argv[index + 1u] = run->text + build->used;
        if (!fill_template(build, &program->templates[index])) return false;
    }
    run->argv[program->template_count + 1u] = NULL;
    return true;
}

static bool fill_tag(procd_builder *build, const char *instance, uint16_t kind) {
    char digits[PROCD_UINT_DIGITS];
    if (!put_text(build, procd_tag_name) || !put_text(build, instance)) return false;
    if (!put_text(build, procd_tag_gap) || !put(build, digits, decimal(kind, digits))) return false;
    if (!put_text(build, procd_tag_gap)) return false;
    return put(build, digits, decimal(build->run_id, digits)) && put_end(build);
}

static bool fill_env(procd_builder *build, procd_run *run, const procd_program *program, const procd_config *config) {
    uint32_t first = 0;
    build->cap = sizeof run->text;
    if (config->instance != NULL) {
        run->envp[0] = run->text + build->used;
        if (!fill_tag(build, config->instance, config->kinds.start_wanted)) return false;
        first = 1u;
    }
    for (uint32_t index = 0; index < program->env_count; index++) {
        run->envp[first + index] = run->text + build->used;
        if (!put_text(build, program->environment[index]) || !put_end(build)) return false;
    }
    run->envp[first + program->env_count] = NULL;
    return true;
}

static uint32_t request_slots(const procd_program *program) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < program->template_count; index++) {
        const procd_template *item = &program->templates[index];
        count += item->slot != PROCD_SLOT_NONE && item->source == PROCD_FROM_REQUEST ? 1u : 0u;
    }
    return count;
}

static uint64_t limit_of(uint64_t asked, uint64_t fallback, bool untrusted) {
    return asked == 0u && untrusted ? fallback : asked;
}

bool procd_build(const procd *driver, procd_run *run, const procd_program *program, const procd_request *request) {
    procd_builder build = {.bytes = run->text, .cap = PROCD_TEXT_BYTES, .next = request->args,
                           .left = request->fixed.args_bytes, .root = driver->config.work_root,
                           .run_id = request->fixed.run_id};
    if (request->fixed.arg_count != request_slots(program)) return false;
    if (!fill_argv(&build, run, program) || build.left != 0u) return false;
    if (build.taken != request->fixed.arg_count || !fill_env(&build, run, program, &driver->config)) return false;
    run->limits.memory_bytes = limit_of(request->fixed.mem_limit_bytes, program->mem_default_bytes, program->untrusted);
    run->limits.cpu_ms = limit_of(request->fixed.cpu_limit_ms, program->cpu_default_ms, program->untrusted);
    run->limits.process_count = program->nproc_limit;
    return true;
}

bool procd_prefix(const char *instance, char *out, size_t capacity) {
    procd_builder build = {.bytes = out, .cap = capacity};
    if (instance == NULL || out == NULL || capacity == 0u) return false;
    memset(out, 0, capacity);
    bool built = put_text(&build, procd_tag_name) && put_text(&build, instance) && put_text(&build, procd_tag_gap);
    return built && put_end(&build);
}
