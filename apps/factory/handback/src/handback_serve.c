#include <string.h>
#include <unistd.h>

#include "apps/factory/handback/handback.h"
#include "apps/factory/handback/src/handback_wire.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { SERVE_DIR_MODE = 448 };

typedef struct serve_desk {
    handback_side side;
    posix_fs_t files;
    handback_message message;
    evhost_skip_kind skips[EVHOST_MAX_SKIPPED_KINDS];
    _Alignas(8) unsigned char payload[HANDBACK_PAYLOAD_BYTES];
} serve_desk;

static serve_desk desk;

static bool take_all(void *into, size_t bytes) {
    unsigned char *place = into;
    size_t used = 0;
    while (used < bytes) {
        ssize_t got = read(STDIN_FILENO, place + used, bytes - used);
        if (got <= 0) return false;
        used += (size_t)got;
    }
    return true;
}

static bool give_all(const void *from, size_t bytes) {
    const unsigned char *place = from;
    size_t used = 0;
    while (used < bytes) {
        ssize_t gone = write(STDOUT_FILENO, place + used, bytes - used);
        if (gone <= 0) return false;
        used += (size_t)gone;
    }
    return true;
}

static void pack_kinds(const evhandback_open_result *opened) {
    uint16_t count = opened->skipped_kinds == NULL ? 0 : opened->skipped_kind_count;
    for (uint16_t row = 0; row < count; row++) {
        const evhost_skipped *from = &opened->skipped_kinds[row];
        handback_wire_kind wire = {.system = from->system, .kind = from->kind, .count = from->count};
        memcpy(wire.name, from->system_name, sizeof from->system_name);
        memcpy(desk.payload + row * sizeof wire, &wire, sizeof wire);
    }
    desk.message.count = count;
    desk.message.bytes = (uint32_t)count * HANDBACK_WIRE_KIND_BYTES;
}

static void serve_open(const evhandback_program *program) {
    evhandback_open_result opened = {.result = EVHOST_ARG};
    evhandback_open_args args = {.files = posix_fs_port(&desk.files), .file_name = core_str_from_cstr("events.raw"),
                                 .skip_rule = EVHOST_SKIP_LISTED,
                                 .skip_kinds = desk.skips,
                                 .skip_kind_count = desk.message.count};
    bool fits = desk.message.count <= EVHOST_MAX_SKIPPED_KINDS &&
                desk.message.bytes == (uint32_t)desk.message.count * HANDBACK_WIRE_SKIP_BYTES;
    if (fits) memcpy(desk.skips, desk.payload, desk.message.bytes);
    desk.message.result = (int32_t)(fits ? program->open(program->context, &args, &opened) : EVHOST_ARG);
    pack_kinds(&opened);
    desk.message.more = opened.more_skipped_kinds ? 1u : 0u;
    desk.message.skipped = opened.skipped;
    desk.message.future_systems = opened.future_systems;
    desk.message.ahead_catalogs = opened.ahead_catalogs;
    desk.message.system = opened.system;
    desk.message.seq = opened.seq;
    desk.message.offset = opened.offset;
}

static void serve_push(const evhandback_program *program) {
    evhost_input input = {.system = desk.message.system, .kind = desk.message.kind, .len = desk.message.bytes,
                          .payload = desk.payload};
    desk.message.result = (int32_t)program->push(program->context, &input);
    desk.message.bytes = 0;
}

static void serve_run(const evhandback_program *program) {
    evhost_ran ran = {0};
    desk.message.result = (int32_t)program->run(program->context, &ran);
    desk.message.steps = ran.steps;
}

static void serve_look(const evhandback_program *program) {
    evhandback_answer answer = {0};
    desk.message.result = program->look(program->context, desk.message.question, &answer) ? 1 : 0;
    desk.message.value = answer.value;
    desk.message.bytes = answer.bytes;
    memcpy(desk.payload, answer.data, sizeof answer.data);
}

static bool serve_one(const evhandback_program *program) {
    uint32_t operation = desk.message.operation;
    if (operation == HANDBACK_HELLO) desk.message.max_reason = program->max_reason;
    else if (operation == HANDBACK_OPEN) serve_open(program);
    else if (operation == HANDBACK_PUSH) serve_push(program);
    else if (operation == HANDBACK_RUN) serve_run(program);
    else if (operation == HANDBACK_LOOK) serve_look(program);
    else return false;
    return give_all(&desk.message, sizeof desk.message) && give_all(desk.payload, desk.message.bytes);
}

static bool take_message(void) {
    if (!take_all(&desk.message, sizeof desk.message)) return false;
    if (desk.message.mark != HANDBACK_WIRE_MARK || desk.message.bytes > sizeof desk.payload) return false;
    return take_all(desk.payload, desk.message.bytes);
}

int32_t handback_serve(const handback_plan *plan, const char *work) {
    evhandback_program program;
    if (!handback_side_init(&desk.side, plan->host)) return HANDBACK_CANNOT;
    if (posix_fs_open(&desk.files, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){work, SERVE_DIR_MODE}) != PORTS_KFS_OK) return HANDBACK_CANNOT;
    program = handback_side_program(&desk.side);
    while (take_message() && serve_one(&program)) {
    }
    program.close(program.context);
    posix_fs_close(&desk.files);
    return desk.message.operation == HANDBACK_CLOSE ? HANDBACK_CAN : HANDBACK_CANNOT;
}
