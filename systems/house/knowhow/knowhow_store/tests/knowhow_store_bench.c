#include "systems/house/knowhow/knowhow_store/tests/knowhow_store_bench.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/sim/testfit/testfit.h"
#include "lib/view/rows/rows.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/knowhow/knowhow_ask/knowhow_ask.h"
#include "systems/house/knowhow/knowhow_store/knowhow_store.h"
#include "systems/house/shared/house_roles/house_roles.h"

enum { AREA_BYTES = 1048576, JOURNAL_BYTES = 33554432, SENT_BYTES = 65536, BLOBS = 80, PERSON = 1, CONN = 7, SYSTEM = 6 };

enum { STREAM_SHIFT = 32, MAIL_BYTES = 17, NAME_BYTES = 4, HASH_STEP = 31 };

typedef struct store_bench_blob {
    uint8_t hash[IO_HASH_BYTES];
    uint32_t bytes;
    unsigned char text[KNOWHOW_TEXT_MAX];
} store_bench_blob;

static _Alignas(16) unsigned char area[AREA_BYTES];
static _Alignas(16) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(knowhow_ask_scratch)];
static _Alignas(16) unsigned char sent[SENT_BYTES];
static unsigned char written[KNOWHOW_TEXT_MAX];
static char rendered[ROWS_TEXT_MAX + 1];
static knowhow_keep_state keep_state;
static knowhow_store_state store_state;
static house_roles_state roles_state;
static store_bench_blob blobs[BLOBS];
static uint32_t blob_count;
static store_bench_write open_write;
static io_blob_stored last_answer;
static uint64_t starts;
static int64_t now_us;
static evtest_kit kit;

static const ev_instance instances[] = {
    {.module = &knowhow_keep_module, .state = &keep_state, .state_bytes = sizeof keep_state},
    {.module = &knowhow_ask_module},
    {.module = &knowhow_store_module, .state = &store_state, .state_bytes = sizeof store_state},
};

static const ev_instance shared[] = {
    {.module = &house_roles_module, .state = &roles_state, .state_bytes = sizeof roles_state},
};

static const ev_subsystem subsystem = {.name = "knowhow", .catalog = &knowhow_catalog, .instances = instances,
                                       .instance_count = sizeof instances / sizeof instances[0]};

static const ev_kind_ref inputs[] = {
    {KNOWHOW_CALL_ASKED, &call_asked_entry},
    {KNOWHOW_IO_BLOB_STORED, &io_blob_stored_entry},
};

static const unsigned char *find_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    *bytes = 0;
    for (uint32_t index = 0; index < blob_count; index++) {
        if (memcmp(blobs[index].hash, hash, IO_HASH_BYTES) != 0) continue;
        *bytes = blobs[index].bytes;
        return blobs[index].text;
    }
    return NULL;
}

static bool bench_open(void) {
    evtest_config config = {.system_name = "house", .subsystem = &subsystem, .foreign = &house_foreign, .shared = shared,
                            .shared_count = 1, .module = "knowhow.ask", .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = AREA_BYTES, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0], .blobs = find_blob};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static bool fold(uint16_t kind, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = sent, .time_us = now_us, .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

static bool owner(void) {
    people_added added = {.person = PERSON, .name_bytes = NAME_BYTES, .email_bytes = MAIL_BYTES};
    people_owners_seeded seeded = {.count = 1, .email_1_bytes = MAIL_BYTES};
    memcpy(sent, &added, sizeof added);
    memcpy(sent + sizeof added, "Olgaowner@example.com", NAME_BYTES + MAIL_BYTES);
    if (!fold(HOUSE_FOREIGN_PEOPLE_ADDED, sizeof added + NAME_BYTES + MAIL_BYTES)) return false;
    memcpy(sent, &seeded, sizeof seeded);
    memcpy(sent + sizeof seeded, "owner@example.com", MAIL_BYTES);
    return fold(HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, sizeof seeded + MAIL_BYTES);
}

static bool output_at(uint32_t index, uint16_t kind, const unsigned char **payload) {
    ev_head head;
    return evtest_output(&kit.bench, index, &head, payload) && head.kind == kind;
}

static bool note_write(void) {
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        io_blob_part part;
        if (!output_at(index, KNOWHOW_IO_BLOB_PART, &payload)) continue;
        memcpy(&part, payload, sizeof part);
        if (part.starts != starts || part.bytes > sizeof written) return false;
        memcpy(written, payload + sizeof part, part.bytes);
        open_write = (store_bench_write){.starts = part.starts, .article = (part.stream >> STREAM_SHIFT) & UINT32_MAX,
                                         .version = part.stream & UINT32_MAX, .bytes = part.bytes, .writes = open_write.writes + 1u};
    }
    return true;
}

static bool step(uint16_t kind, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = sent, .time_us = now_us, .stored = false};
    if (evtest_kit_step(&kit, &event) != EVTEST_OK) return false;
    return note_write();
}

bool store_bench_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) opened = bench_open();
    if (!opened) return false;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    blob_count = 0;
    starts = 0;
    now_us = 1797000000000000;
    memset(&last_answer, 0, sizeof last_answer);
    open_write = (store_bench_write){0};
    return evtest_kit_refold(&kit) == EVTEST_OK && owner() && store_bench_restart();
}

bool store_bench_restart(void) {
    starts++;
    now_us += 3600000000;
    open_write.article = 0;
    if (evtest_kit_refold(&kit) != EVTEST_OK || evtest_kit_start(&kit, starts, now_us) != EVTEST_OK) return false;
    return note_write();
}

static const char *reply_text(void) {
    const unsigned char *payload = NULL;
    call_reply fixed;
    core_buf_t buffer;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        if (!output_at(index, KNOWHOW_CALL_REPLY, &payload)) continue;
        memcpy(&fixed, payload, sizeof fixed);
        if (!core_buf_init(&buffer, rendered, sizeof rendered)) return "";
        if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return "";
        rendered[core_buf_str(&buffer).len] = 0;
        return rendered;
    }
    return "";
}

const char *store_bench_ask(uint16_t tool, const char *arguments) {
    uint32_t length = testfit_u32(strlen(arguments));
    call_request call = {.ticket = {.conn = CONN, .person = PERSON, .tool = tool, .caller = CALL_CALLER_PERSON}, .starts = starts,
                         .address = {.system = SYSTEM, .slot = 1}, .args_bytes = length};
    if (length > sizeof sent - CALL_REQUEST_BYTES) return "";
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, &call, sizeof call);
    memcpy(sent + CALL_REQUEST_BYTES, arguments, length);
    return step(KNOWHOW_CALL_ASKED, CALL_REQUEST_BYTES + length) ? reply_text() : "";
}

const store_bench_write *store_bench_open_write(void) {
    return &open_write;
}

static bool keep_blob(const uint8_t *hash) {
    uint32_t bytes = 0;
    if (find_blob(NULL, hash, &bytes) != NULL) return true;
    if (blob_count == BLOBS) return false;
    memcpy(blobs[blob_count].hash, hash, IO_HASH_BYTES);
    memcpy(blobs[blob_count].text, written, open_write.bytes);
    blobs[blob_count].bytes = open_write.bytes;
    blob_count++;
    return true;
}

static void hash_of(uint8_t *hash) {
    uint64_t value = open_write.bytes;
    memset(hash, 0, IO_HASH_BYTES);
    for (uint32_t index = 0; index < open_write.bytes; index++) value = value * HASH_STEP + written[index];
    memcpy(hash, &value, sizeof value);
    hash[IO_HASH_BYTES - 1u] = 1;
}

bool store_bench_send(const io_blob_stored *answer) {
    memcpy(sent, answer, sizeof *answer);
    return step(KNOWHOW_IO_BLOB_STORED, sizeof *answer);
}

bool store_bench_answer(uint8_t outcome) {
    if (open_write.article == 0u) return false;
    last_answer = (io_blob_stored){.stream = ((uint64_t)open_write.article << STREAM_SHIFT) | open_write.version,
                                   .bytes = open_write.bytes, .system = SYSTEM, .source = IO_SOURCE_PARTS, .outcome = outcome};
    if (outcome == IO_STORED_OK) {
        hash_of(last_answer.hash);
        if (!keep_blob(last_answer.hash)) return false;
    }
    open_write.article = 0;
    return store_bench_send(&last_answer);
}

bool store_bench_answer_again(void) {
    return store_bench_send(&last_answer);
}

const knowhow_book *store_bench_book(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "knowhow.book", &bytes);
}

bool store_bench_refolds_same(void) {
    static knowhow_book before;
    memcpy(&before, store_bench_book(), sizeof before);
    return evtest_kit_refold(&kit) == EVTEST_OK && memcmp(&before, store_bench_book(), sizeof before) == 0;
}
