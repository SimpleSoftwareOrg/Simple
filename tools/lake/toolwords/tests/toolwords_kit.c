#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/worktree/catalog/worktree_read.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"
#include "tools/lake/toolwords/tests/toolwords_kit.h"

enum {
    KIT_FILES = 4,
    KIT_DATA_BYTES = 4194304,
    KIT_STORAGE_BYTES = KIT_DATA_BYTES + 65536,
    KIT_PAYLOAD_BYTES = sizeof(worktree_called) + WORKTREE_COMMAND_TEXT_MOST,
    KIT_TEAR_BYTES = 5,
    KIT_BYTE_SHIFT = 8,
    KIT_CALLED_DIGEST = 7,
    KIT_NUMBER_AHEAD = 5000,
    KIT_ANSWERED_DIGEST = 9
};

static const int64_t KIT_ANSWERED_TIME = 1768910400000000;

static simfs_t kit_files;
static simrng_t kit_random;
static rawfile kit_file;
static rawfile_guard kit_guard;
static bool kit_writing;
static size_t kit_saved_length;
static _Alignas(16) unsigned char kit_storage[KIT_STORAGE_BYTES];
static _Alignas(8) unsigned char kit_memory[TOOLWORDS_MEMORY_BYTES];
static _Alignas(8) unsigned char kit_payload[KIT_PAYLOAD_BYTES];
static unsigned char kit_before[KIT_DATA_BYTES];
static unsigned char kit_after[KIT_DATA_BYTES];
static toolwords kit_words;

static core_str_t kit_name(void) {
    return core_str_from_cstr("events.raw");
}

static bool see_record(void *context, const rawfile_record *record) {
    (void)context;
    (void)record;
    return true;
}

static void kit_close(void) {
    if (kit_writing) rawfile_close(&kit_file);
    kit_writing = false;
}

bool toolwords_kit_open(void) {
    rawfile_opened opened;
    rawfile_open_args args;
    kit_close();
    memset(&kit_guard, 0, sizeof kit_guard);
    simrng_seed(&kit_random, 1);
    if (!simfs_init(&kit_files, (simfs_storage){kit_storage, sizeof kit_storage}, KIT_FILES, KIT_DATA_BYTES)) return false;
    memset(&args, 0, sizeof args);
    args.files = simfs_port(&kit_files);
    args.random = simrng_port(&kit_random);
    args.name = kit_name();
    args.guard = &kit_guard;
    args.group_max = RAWFILE_MIN_GROUP_BYTES;
    args.buffer = kit_memory;
    args.buffer_bytes = TOOLWORDS_MEMORY_BYTES;
    args.visit = see_record;
    kit_writing = rawfile_open(&kit_file, &args, &opened) == RAWFILE_OK;
    return kit_writing;
}

bool toolwords_kit_event(const rawfile_event *event, const void *payload) {
    uint32_t used;
    if (!kit_writing || event == NULL) return false;
    used = rawfile_put_event(kit_memory, TOOLWORDS_MEMORY_BYTES, event);
    if (used == 0) return false;
    if (event->head.len > 0) memcpy(kit_memory + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES, payload, event->head.len);
    return rawfile_seal(kit_memory, used) && rawfile_commit(&kit_file, kit_memory, used, TOOLWORDS_MEMORY_BYTES) == RAWFILE_OK;
}

static void put_behind(worktree_called *called, uint32_t behind) {
    size_t index;
    for (index = 0; index < sizeof behind; index++) {
        called->spare[WORKTREE_CALLED_BEHIND_AT + index] = (uint8_t)((behind >> (index * KIT_BYTE_SHIFT)) & UINT8_MAX);
    }
}

bool toolwords_kit_called(const toolwords_kit_call *call) {
    worktree_called called;
    rawfile_event event;
    uint16_t kept = call->text.len > WORKTREE_COMMAND_TEXT_MOST ? WORKTREE_COMMAND_TEXT_MOST : (uint16_t)(call->text.len & UINT16_MAX);
    uint32_t total = (uint32_t)sizeof called + kept;
    memset(&called, 0, sizeof called);
    called.workspace = call->workspace;
    called.number = call->seq + KIT_NUMBER_AHEAD;
    memset(called.command_digest, KIT_CALLED_DIGEST, sizeof called.command_digest);
    called.command_bytes = (uint32_t)(call->text.len & UINT32_MAX);
    called.text_bytes = kept;
    put_behind(&called, call->behind);
    memcpy(kit_payload, &called, sizeof called);
    if (kept > 0) memcpy(kit_payload + sizeof called, call->text.ptr, kept);
    if (evcat_values(&worktree_called_entry, kit_payload, total) != EVCAT_VALID) return false;
    if (!worktree_record_holds(&worktree_called_entry, kit_payload, total)) return false;
    event = (rawfile_event){
        .system = TOOLWORDS_KIT_SYSTEM,
        .head = {.len = total, .kind = TOOLWORDS_KIT_CALLED, .seq = call->seq, .time_us = call->time_us},
    };
    return toolwords_kit_event(&event, kit_payload);
}

bool toolwords_kit_answered(uint64_t seq, const worktree_answered *answered) {
    worktree_answered built = *answered;
    rawfile_event event;
    memset(built.digest, answered->bytes > 0 ? KIT_ANSWERED_DIGEST : 0, sizeof built.digest);
    built.waited_ms = 0;
    built.edit = 0;
    built.lines = 0;
    built.changed = 0;
    built.kept = 0;
    memset(built.spare_byte, 0, sizeof built.spare_byte);
    built.spare = 0;
    memcpy(kit_payload, &built, sizeof built);
    if (evcat_values(&worktree_answered_entry, kit_payload, sizeof built) != EVCAT_VALID) return false;
    if (!worktree_record_holds(&worktree_answered_entry, kit_payload, sizeof built)) return false;
    event = (rawfile_event){
        .system = TOOLWORDS_KIT_SYSTEM,
        .head = {.len = sizeof built, .kind = TOOLWORDS_KIT_ANSWERED, .seq = seq, .time_us = KIT_ANSWERED_TIME},
    };
    return toolwords_kit_event(&event, kit_payload);
}

bool toolwords_kit_tear(void) {
    ports_kfs_t files = simfs_port(&kit_files);
    size_t length = 0;
    kit_close();
    if (files.ops->read_all(files.ctx, kit_name(), (ports_room_t){kit_before, sizeof kit_before}, &length) != PORTS_KFS_OK) return false;
    if (length <= KIT_TEAR_BYTES) return false;
    return files.ops->replace(files.ctx, kit_name(), (ports_bytes_t){kit_before, length - KIT_TEAR_BYTES}, RAWFILE_FILE_MODE) == PORTS_KFS_OK;
}

bool toolwords_kit_snapshot(void) {
    ports_kfs_t files = simfs_port(&kit_files);
    kit_close();
    return files.ops->read_all(files.ctx, kit_name(), (ports_room_t){kit_before, sizeof kit_before}, &kit_saved_length) == PORTS_KFS_OK;
}

bool toolwords_kit_same(void) {
    ports_kfs_t files = simfs_port(&kit_files);
    size_t length = 0;
    if (files.ops->read_all(files.ctx, kit_name(), (ports_room_t){kit_after, sizeof kit_after}, &length) != PORTS_KFS_OK) return false;
    return length == kit_saved_length && memcmp(kit_before, kit_after, length) == 0;
}

static bool keep_text(void *context, const char *text, size_t length) {
    toolwords_kit_said *said = context;
    if (length >= sizeof said->text - said->length) return false;
    memcpy(said->text + said->length, text, length);
    said->length += length;
    said->text[said->length] = '\0';
    return true;
}

void toolwords_kit_run_with(const toolwords_kit_options *options, toolwords_kit_said *said) {
    toolwords_args args;
    kit_close();
    memset(said, 0, sizeof *said);
    memset(&args, 0, sizeof args);
    args.files = simfs_port(&kit_files);
    args.name = kit_name();
    args.system = TOOLWORDS_KIT_SYSTEM;
    args.called_kind = options->called_kind;
    args.answered_kind = options->answered_kind;
    args.write = options->write;
    args.context = options->context;
    args.memory = kit_memory;
    args.memory_bytes = sizeof kit_memory;
    said->result = toolwords_run(&kit_words, &args);
    said->counts = kit_words.counts;
}

void toolwords_kit_run(toolwords_kit_said *said) {
    const toolwords_kit_options options = {
        .called_kind = TOOLWORDS_KIT_CALLED,
        .answered_kind = TOOLWORDS_KIT_ANSWERED,
        .write = keep_text,
        .context = said,
    };
    toolwords_kit_run_with(&options, said);
}
