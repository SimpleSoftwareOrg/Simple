#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/container/container.h"
#include "apps/factory/container/container_policy.h"

enum { CONTAINER_DECIMAL = 10, CONTAINER_CPU_SCALE = 1000, CONTAINER_PROBE_ID = 1 };

typedef struct container_writer {
    container_list *list;
    size_t start;
    bool failed;
} container_writer;

typedef struct container_out {
    char *bytes;
    size_t cap;
    size_t used;
    bool failed;
} container_out;

const char container_run_program[] = "docker";
const char container_kill_program[] = "docker-kill";

static const char *const container_programs[CONTAINER_LAST_PLACE + 1] = {container_run_program, container_run_program, "docker-2",
                                                                          "docker-3", "docker-4"};
static const char container_digit_text[] = "0123456789";
static const char word_run[] = "run";
static const char word_remove[] = "--rm";
static const char word_init[] = "--init";
static const char word_kill[] = "kill";
static const char word_signal[] = "--signal=KILL";
static const char flag_name[] = "--name=";
static const char flag_env_file[] = "--env-file=";
static const char flag_volume[] = "--volume=";
static const char flag_memory[] = "--memory=";
static const char flag_swap[] = "--memory-swap=";
static const char flag_cpus[] = "--cpus=";
static const char flag_pids[] = "--pids-limit=";
static const char mark_none[] = "";
static const char mark_dash[] = "-";
static const char mark_slash[] = "/";
static const char mark_colon[] = ":";
static const char mark_dot[] = ".";
static const char mark_read_only[] = ":ro";

const char *container_program_of(uint8_t place) {
    return place <= CONTAINER_LAST_PLACE ? container_programs[place] : container_run_program;
}

size_t container_decimal(uint64_t value, char *out) {
    char reversed[CONTAINER_DIGITS_MAX];
    uint64_t rest = value;
    size_t count = 0;
    do {
        reversed[count] = container_digit_text[rest % CONTAINER_DECIMAL];
        rest /= CONTAINER_DECIMAL;
        count++;
    } while (rest != 0u);
    for (size_t index = 0; index < count; index++) {
        out[index] = reversed[count - 1u - index];
    }
    return count;
}

static void put_bytes(container_writer *writer, const char *text, size_t len) {
    container_list *list = writer->list;
    if (writer->failed || len > CONTAINER_TEXT_BYTES - list->used) {
        writer->failed = true;
        return;
    }
    memcpy(list->text + list->used, text, len);
    list->used += len;
}

static void put_text(container_writer *writer, const char *text) {
    put_bytes(writer, text, strlen(text));
}

static void put_number(container_writer *writer, uint64_t value) {
    char digits[CONTAINER_DIGITS_MAX];
    put_bytes(writer, digits, container_decimal(value, digits));
}

static void begin(container_writer *writer) {
    writer->start = writer->list->used;
}

static const char *finish(container_writer *writer) {
    put_bytes(writer, mark_none, sizeof mark_none);
    return writer->failed ? NULL : writer->list->text + writer->start;
}

static void add_piece(container_writer *writer, const char *prefix, uint8_t slot, const char *suffix) {
    container_list *list = writer->list;
    if (writer->failed || prefix == NULL || list->count >= CONTAINER_PIECES_MAX) {
        writer->failed = true;
        return;
    }
    list->pieces[list->count] = (container_piece){.prefix = prefix, .suffix = suffix, .slot = slot};
    list->count++;
}

static void add_fixed(container_writer *writer, const char *first, const char *second) {
    begin(writer);
    put_text(writer, first);
    if (second != NULL) put_text(writer, second);
    add_piece(writer, finish(writer), CONTAINER_FIXED, NULL);
}

static void add_number(container_writer *writer, const char *flag, uint64_t value) {
    begin(writer);
    put_text(writer, flag);
    put_number(writer, value);
    add_piece(writer, finish(writer), CONTAINER_FIXED, NULL);
}

static void add_cpus(container_writer *writer, uint32_t millis) {
    char digits[CONTAINER_DIGITS_MAX];
    size_t count = container_decimal(millis % CONTAINER_CPU_SCALE + CONTAINER_CPU_SCALE, digits);
    begin(writer);
    put_text(writer, flag_cpus);
    put_number(writer, millis / CONTAINER_CPU_SCALE);
    put_text(writer, mark_dot);
    put_bytes(writer, digits + 1, count - 1u);
    add_piece(writer, finish(writer), CONTAINER_FIXED, NULL);
}

static void add_name(container_writer *writer, const char *flag, const char *prefix, uint8_t slot) {
    begin(writer);
    put_text(writer, flag);
    put_text(writer, prefix);
    put_text(writer, mark_dash);
    add_piece(writer, finish(writer), slot, NULL);
}

static const char *mount_tail(container_writer *writer, const container_mount *mount) {
    begin(writer);
    put_text(writer, mark_colon);
    put_text(writer, mount->target);
    if (mount->read_only) put_text(writer, mark_read_only);
    return finish(writer);
}

static void add_mount(container_writer *writer, const container_mount *mount) {
    const char *head;
    const char *tail;
    begin(writer);
    put_text(writer, flag_volume);
    put_text(writer, mount->source);
    if (mount->per_run) put_text(writer, mark_slash);
    head = finish(writer);
    tail = mount_tail(writer, mount);
    add_piece(writer, head, mount->per_run ? CONTAINER_RUN_ID : CONTAINER_FIXED, tail);
}

static bool start(container_writer *writer, const container_spec *spec, container_list *list) {
    memset(list, 0, sizeof *list);
    *writer = (container_writer){.list = list};
    return container_spec_ok(spec);
}

static bool done(container_writer *writer) {
    if (writer->failed) memset(writer->list, 0, sizeof *writer->list);
    return !writer->failed;
}

static void add_guards(container_writer *writer, bool offline) {
    for (uint32_t index = 0; index < CONTAINER_GUARDS; index++) {
        bool network = index == CONTAINER_NETWORK_GUARD;
        add_fixed(writer, network && offline ? container_offline : container_guards[index], NULL);
    }
}

static void add_login_disk(container_writer *writer, const container_spec *spec) {
    bool login = false;
    for (uint32_t index = 0; index < spec->mount_count; index++) login = login || container_place_private(spec->mounts[index].target);
    if (login) add_fixed(writer, container_login_disk, NULL);
}

static void add_options(container_writer *writer, const container_spec *spec, bool harvest) {
    add_fixed(writer, spec->docker, NULL);
    add_fixed(writer, word_run, NULL);
    if (harvest) add_fixed(writer, word_remove, NULL);
    add_fixed(writer, word_init, NULL);
    add_name(writer, flag_name, spec->prefix, CONTAINER_RUN_ID);
    add_guards(writer, spec->offline);
    if (spec->env_file != NULL) add_fixed(writer, flag_env_file, spec->env_file);
    for (uint32_t index = 0; index < spec->mount_count; index++) add_mount(writer, &spec->mounts[index]);
    add_login_disk(writer, spec);
    add_number(writer, flag_memory, spec->memory_bytes);
    add_number(writer, flag_swap, spec->memory_bytes);
    add_fixed(writer, container_no_core, NULL);
    add_cpus(writer, spec->cpu_millis);
    add_number(writer, flag_pids, spec->pids);
}

static bool policy_holds(container_list *list, bool harvest, uint8_t place) {
    container_fill fill = {.run_id = CONTAINER_PROBE_ID};
    size_t used = container_render(list, fill, list->probe, sizeof list->probe);
    if (used == 0u) return false;
    if (harvest) return container_policy_check_harvest(list->probe, used, CONTAINER_PROBE_ID) == CONTAINER_POLICY_OK;
    if (place == 0u) place = CONTAINER_FIRST_PLACE;
    return container_policy_check(list->probe, used, CONTAINER_PROBE_ID, place) == CONTAINER_POLICY_OK;
}

static bool build_run(const container_spec *spec, container_list *list, bool harvest) {
    container_writer writer;
    if (list == NULL || !start(&writer, spec, list)) return false;
    add_options(&writer, spec, harvest);
    add_fixed(&writer, spec->image, NULL);
    for (uint32_t index = 0; index < spec->command_count; index++) add_fixed(&writer, spec->command[index], NULL);
    if (!writer.failed && !policy_holds(list, harvest, spec->place)) writer.failed = true;
    return done(&writer);
}

bool container_run_list(const container_spec *spec, container_list *list) {
    return build_run(spec, list, false);
}

bool container_harvest_list(const container_spec *spec, container_list *list) {
    return build_run(spec, list, true);
}

bool container_kill_list(const container_spec *spec, container_list *list) {
    container_writer writer;
    if (list == NULL || !start(&writer, spec, list)) return false;
    add_fixed(&writer, spec->docker, NULL);
    add_fixed(&writer, word_kill, NULL);
    add_fixed(&writer, word_signal, NULL);
    add_name(&writer, mark_none, spec->prefix, CONTAINER_VALUE);
    return done(&writer);
}

static void out_put(container_out *out, const char *text, size_t len) {
    if (out->failed || len > out->cap - out->used) {
        out->failed = true;
        return;
    }
    memcpy(out->bytes + out->used, text, len);
    out->used += len;
}

static void render_slot(container_out *out, uint64_t value) {
    char digits[CONTAINER_DIGITS_MAX];
    out_put(out, digits, container_decimal(value, digits));
}

static void render_piece(container_out *out, const container_piece *piece, container_fill fill) {
    if (piece->prefix != NULL) out_put(out, piece->prefix, strlen(piece->prefix));
    if (piece->slot == CONTAINER_RUN_ID) render_slot(out, fill.run_id);
    if (piece->slot == CONTAINER_VALUE) render_slot(out, fill.value);
    if (piece->suffix != NULL) out_put(out, piece->suffix, strlen(piece->suffix));
    out_put(out, mark_none, sizeof mark_none);
}

size_t container_render(const container_list *list, container_fill fill, char *bytes, size_t cap) {
    container_out out = {.bytes = bytes, .cap = cap};
    if (list == NULL || bytes == NULL || list->count == 0u) return 0;
    for (uint32_t index = 0; index < list->count; index++) render_piece(&out, &list->pieces[index], fill);
    return out.failed ? 0u : out.used;
}
