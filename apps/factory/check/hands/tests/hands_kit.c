#include "apps/factory/check/hands/tests/hands_kit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern char *mkdtemp(char *template_name);

static const char hands_kit_hex[] = "0123456789abcdef";

static uint16_t hands_kit_u16_of(size_t value) {
    uint16_t result = 0u;
    for (uint16_t bit = 0x8000u; bit > 0u; bit /= 2u) {
        if (value >= bit) {
            result += bit;
            value -= bit;
        }
    }
    return result;
}

static ports_random_err_t hands_kit_rand_fill(void *ctx, void *out, size_t len) {
    unsigned char *bytes = out;
    unsigned char next = 1u;
    (void)ctx;
    for (size_t index = 0u; index < len; index++) {
        bytes[index] = next;
        next++;
    }
    return PORTS_RANDOM_OK;
}

static bool hands_kit_nop_visit(void *ctx, const rawfile_record *record) {
    (void)ctx;
    (void)record;
    return true;
}

static void hands_kit_make_ident(uint32_t variant, char *out) {
    out[0] = 'a';
    for (uint32_t index = 1u; index < 40u; index++) {
        uint32_t shift = (index * 3u) % 24u;
        out[index] = hands_kit_hex[((variant >> shift) + index) & 0x0Fu];
    }
    out[40] = '\0';
}

void hands_kit_add_arg(hands_kit_args *out, const char *text) {
    size_t len = strlen(text) + 1u;
    if (len > sizeof out->bytes - out->used) return;
    memcpy(out->bytes + out->used, text, len);
    out->used += hands_u32_of(len);
    out->count++;
}

static void hands_kit_fill_slot(const procd_template *item, uint64_t run_id, uint32_t variant, hands_kit_args *out) {
    char buf[64];
    if (item->slot == PROCD_SLOT_UINT) {
        uint64_t value = variant == 0u ? run_id : (uint64_t)variant + 100u;
        size_t len = hands_decimal(value, buf);
        buf[len] = '\0';
        hands_kit_add_arg(out, buf);
    } else if (item->slot == PROCD_SLOT_IDENT) {
        hands_kit_make_ident(variant, buf);
        hands_kit_add_arg(out, buf);
    } else if (item->slot == PROCD_SLOT_PATH) {
        (void)snprintf(buf, sizeof buf, "sub/dir-%u", variant);
        hands_kit_add_arg(out, buf);
    }
}

void hands_kit_make_args(const procd_program *row, uint64_t run_id, uint32_t variant, hands_kit_args *out) {
    memset(out, 0, sizeof *out);
    for (uint32_t index = 0u; index < row->template_count; index++) {
        const procd_template *item = &row->templates[index];
        if (item->slot == PROCD_SLOT_NONE || item->source != PROCD_FROM_REQUEST) continue;
        hands_kit_fill_slot(item, run_id, variant, out);
    }
}

static void hands_kit_put_part(unsigned char *out, uint32_t *pos, const char *text, size_t len) {
    if (len > 0u) memcpy(out + *pos, text, len);
    *pos += hands_u32_of(len);
}

static bool hands_kit_spec_ok(const unsigned char *out, const hands_kit_start_spec *spec) {
    return out != NULL && spec != NULL && spec->program != NULL && spec->cwd != NULL;
}

static proc_start_wanted hands_kit_fixed_of(const hands_kit_start_spec *spec, size_t prog_len, size_t cwd_len,
                                              size_t cred_len) {
    uint32_t arg_bytes = spec->args == NULL ? 0u : spec->args->used;
    uint16_t arg_count = hands_kit_u16_of(spec->args == NULL ? 0u : spec->args->count);
    return (proc_start_wanted){.starts = 1u, .run_id = spec->run_id, .wall_limit_ms = 60000u,
                               .arg_count = arg_count, .program_bytes = hands_kit_u16_of(prog_len),
                               .cwd_bytes = hands_kit_u16_of(cwd_len), .cred_ref_bytes = hands_kit_u16_of(cred_len),
                               .args_bytes = arg_bytes, .stream_mask = 3u};
}

uint32_t hands_kit_pack_start(unsigned char *out, uint32_t cap, const hands_kit_start_spec *spec) {
    if (!hands_kit_spec_ok(out, spec)) return 0u;
    size_t prog_len = strlen(spec->program);
    size_t cwd_len = strlen(spec->cwd);
    size_t cred_len = spec->cred == NULL ? 0u : strlen(spec->cred);
    uint32_t arg_bytes = spec->args == NULL ? 0u : spec->args->used;
    size_t total = PROC_START_WANTED_BYTES + prog_len + cwd_len + cred_len + arg_bytes;
    uint32_t pos = PROC_START_WANTED_BYTES;
    proc_start_wanted fixed = hands_kit_fixed_of(spec, prog_len, cwd_len, cred_len);
    if (total > cap) return 0u;
    memcpy(out, &fixed, sizeof fixed);
    hands_kit_put_part(out, &pos, spec->program, prog_len);
    hands_kit_put_part(out, &pos, spec->cwd, cwd_len);
    hands_kit_put_part(out, &pos, spec->cred, cred_len);
    hands_kit_put_part(out, &pos, spec->args == NULL ? NULL : spec->args->bytes, arg_bytes);
    return hands_u32_of(total);
}

bool hands_kit_log_begin(hands_kit_log *log, ports_kfs_t files, unsigned char *group, uint32_t group_cap) {
    static const ports_random_ops_t rand_ops = {.fill = hands_kit_rand_fill};
    rawfile_opened opened;
    rawfile_open_args args;
    memset(log, 0, sizeof *log);
    log->files = files;
    log->group = group;
    log->group_cap = group_cap;
    args = (rawfile_open_args){.files = files, .random = {.ops = &rand_ops}, .name = core_str_from_cstr("events.raw"),
                               .guard = &log->guard, .group_max = HANDS_KIT_GROUP_BYTES, .buffer = group,
                               .buffer_bytes = group_cap, .visit = hands_kit_nop_visit};
    return rawfile_open(&log->file, &args, &opened) == RAWFILE_OK;
}

static bool hands_kit_flush(hands_kit_log *log) {
    if (log->group_used == 0u) return true;
    if (rawfile_commit(&log->file, log->group, log->group_used, log->group_cap) != RAWFILE_OK) return false;
    log->group_used = 0u;
    log->records = 0u;
    return true;
}

bool hands_kit_log_event(hands_kit_log *log, const hands_kit_event *item) {
    rawfile_event event = {.system = item->system, .head = {.len = item->len, .kind = item->kind, .seq = item->seq}};
    uint32_t need = rawfile_event_bytes(RAWFILE_EVENT, item->len);
    uint32_t used;
    if (need == 0u) return false;
    if (log->group_used + need + RAWFILE_COMMIT_BYTES > log->group_cap && !hands_kit_flush(log)) return false;
    used = rawfile_put_event(log->group + log->group_used, log->group_cap - log->group_used, &event);
    if (used == 0u) return false;
    if (item->len > 0u) {
        memcpy(log->group + log->group_used + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES, item->payload, item->len);
    }
    if (!rawfile_seal(log->group + log->group_used, log->group_cap - log->group_used)) return false;
    log->group_used += used;
    log->records++;
    return true;
}

bool hands_kit_log_finish(hands_kit_log *log) {
    bool flushed = hands_kit_flush(log);
    rawfile_close(&log->file);
    return flushed;
}

bool hands_kit_make_temp_dir(char *out, size_t cap) {
    const char *base = getenv("TMPDIR");
    if (snprintf(out, cap, "%s/factory-hands-XXXXXX", base != NULL ? base : "/tmp") <= 0) return false;
    return mkdtemp(out) != NULL;
}

bool hands_kit_write_file(const char *path, const char *data, size_t len) {
    FILE *file = fopen(path, "wb");
    bool good;
    if (file == NULL) return false;
    good = (len == 0u || fwrite(data, 1u, len, file) == len) && fclose(file) == 0;
    return good;
}

bool hands_kit_read_stream(FILE *file, char *out, size_t cap, size_t *used) {
    rewind(file);
    *used = fread(out, 1u, cap - 1u, file);
    out[*used] = '\0';
    return ferror(file) == 0;
}

bool hands_kit_contains(const char *hay, size_t hay_len, const char *needle) {
    size_t len = strlen(needle);
    if (len == 0u || len > hay_len) return false;
    for (size_t pos = 0u; pos + len <= hay_len; pos++) {
        if (memcmp(hay + pos, needle, len) == 0) return true;
    }
    return false;
}

static bool hands_kit_put_opt(hands_list *list, const char *text, hands_span *out, uint32_t *count) {
    if (text == NULL) return true;
    if (!hands_pool_put(list, text, strlen(text), out)) return false;
    *count = 1u;
    return true;
}

static bool hands_kit_put_body(hands_list *list, hands_block *block, const hands_kit_sample *sample) {
    if (!hands_pool_put(list, sample->program, strlen(sample->program), &block->program)) return false;
    if (!hands_pool_put(list, "least", 5u, &block->set_name)) return false;
    if (!hands_kit_put_opt(list, sample->val, &block->values[0], &block->val_count)) return false;
    if (sample->reason != HANDS_OK) return true;
    if (!hands_kit_put_opt(list, sample->arg, &block->args[0], &block->arg_count)) return false;
    return hands_kit_put_opt(list, sample->env, &block->envs[0], &block->env_count);
}

bool hands_kit_add_sample(hands_list *list, const hands_kit_sample *sample) {
    hands_block *block;
    if (list->block_count >= HANDS_BLOCKS_MAX) return false;
    block = &list->blocks[list->block_count];
    memset(block, 0, sizeof *block);
    block->seq = sample->seq;
    block->times = 1u;
    block->reason = sample->reason;
    block->credential = sample->cred;
    if (!hands_kit_put_body(list, block, sample)) return false;
    block->key_hash = hands_block_hash(list, block);
    list->block_count++;
    return true;
}
