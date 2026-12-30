#include "lib/sim/testfit/testfit.h"
#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_bench.h"

#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/view/rows/rows.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/shared/house_roles/house_roles.h"

enum { AREA_BYTES = 1048576, JOURNAL_BYTES = 4194304, SENT_BYTES = CALL_REQUEST_BYTES + BENCH_TAIL_MAX + 16, BLOBS = 8 };

enum { PEOPLE_ROOM = 256, STREAM_SHIFT = 32 };

typedef struct bench_blob {
    uint8_t hash[IO_HASH_BYTES];
    uint32_t bytes;
    unsigned char text[KNOWHOW_TEXT_MAX];
} bench_blob;

const int64_t bench_time_us = 1797000000000000;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static knowhow_ask_scratch scratch;
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static knowhow_keep_state keep_state;
static house_roles_state roles_state;
static bench_blob blobs[BLOBS];
static uint32_t blob_count;
static int64_t now_us;
static evtest_kit kit;
static unsigned char people_payload[PEOPLE_ROOM];

static const ev_instance instances[] = {
    {.module = &knowhow_keep_module, .state = &keep_state, .state_bytes = sizeof keep_state},
    {.module = &knowhow_ask_module},
};

static const ev_instance shared[] = {
    {.module = &house_roles_module, .state = &roles_state, .state_bytes = sizeof roles_state},
};

static const ev_subsystem subsystem = {.name = "knowhow", .catalog = &knowhow_catalog, .instances = instances, .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {KNOWHOW_CALL_ASKED, &call_asked_entry},
    {KNOWHOW_IO_BLOB_STORED, &io_blob_stored_entry},
};

static const unsigned char *find_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    for (uint32_t index = 0; index < blob_count; index++) {
        if (memcmp(blobs[index].hash, hash, IO_HASH_BYTES) != 0) continue;
        *bytes = blobs[index].bytes;
        return blobs[index].text;
    }
    *bytes = 0;
    return NULL;
}

static bool bench_open(void) {
    evtest_config config = {.system_name = "house", .subsystem = &subsystem, .foreign = &house_foreign, .shared = shared,
                            .shared_count = 1, .module = "knowhow.ask", .area = area, .area_bytes = sizeof area, .scratch = &scratch,
                            .scratch_bytes = sizeof scratch, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0], .blobs = find_blob};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

uint32_t knowhow_ask_bench_length(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) length++;
    return length;
}

evtest_rc knowhow_ask_bench_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = now_us, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

static void person(uint32_t number, const char *name, const char *email) {
    unsigned char *payload = people_payload;
    people_added added = {.person = number, .name_bytes = knowhow_ask_bench_length(name) & UINT16_MAX,
                          .email_bytes = knowhow_ask_bench_length(email) & UINT16_MAX};
    memcpy(payload, &added, sizeof added);
    memcpy(payload + sizeof added, name, added.name_bytes);
    memcpy(payload + sizeof added + added.name_bytes, email, added.email_bytes);
    testfit_sure(knowhow_ask_bench_fold(HOUSE_FOREIGN_PEOPLE_ADDED, payload, (sizeof added + added.name_bytes + added.email_bytes) & UINT32_MAX) == EVTEST_OK);
}

static void people(void) {
    unsigned char *payload = people_payload;
    people_owners_seeded seeded = {.count = 1, .email_1_bytes = 17};
    people_removed removed = {.person = BENCH_GONE};
    ev_started started = {.starts = BENCH_STARTS};
    person(BENCH_OWNER, "Olga Example", "OWNER@example.com");
    person(BENCH_STAFF, "Sam Example", "staff@example.com");
    person(BENCH_GONE, "Gil Example", "gone@example.com");
    memcpy(payload, &seeded, sizeof seeded);
    memcpy(payload + sizeof seeded, "owner@example.com", seeded.email_1_bytes);
    testfit_sure(knowhow_ask_bench_fold(HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, payload, (sizeof seeded + seeded.email_1_bytes) & UINT32_MAX) == EVTEST_OK);
    testfit_sure(knowhow_ask_bench_fold(HOUSE_FOREIGN_PEOPLE_REMOVED, &removed, sizeof removed) == EVTEST_OK);
    testfit_sure(knowhow_ask_bench_fold(EV_KIND_STARTED, &started, sizeof started) == EVTEST_OK);
}

bool knowhow_ask_bench_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) opened = bench_open();
    if (!opened) return false;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    blob_count = 0;
    now_us = bench_time_us;
    if (evtest_kit_refold(&kit) != EVTEST_OK) return false;
    people();
    return true;
}

void bench_at(int64_t time_us) {
    now_us = time_us;
}

const knowhow_book *knowhow_ask_bench_book(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "knowhow.book", &bytes);
}

const knowhow_text *bench_text(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "knowhow.text", &bytes);
}

const knowhow_receipts *bench_receipts(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "knowhow.receipts", &bytes);
}

const house_roles_book *bench_roles(void) {
    return &roles_state.book;
}

evtest_rc knowhow_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes) {
    evtest_event event = {.kind = KNOWHOW_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent, .time_us = now_us,
                          .stored = true};
    if (tail_bytes > BENCH_TAIL_MAX) return EVTEST_ARG;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0u) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc knowhow_ask_bench_ask_as(uint16_t tool, uint32_t person_number, const char *arguments) {
    uint32_t length = knowhow_ask_bench_length(arguments);
    call_request call = {.ticket = {.conn = BENCH_CONN, .person = person_number, .tool = tool, .caller = CALL_CALLER_PERSON},
                         .starts = BENCH_STARTS, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}, .args_bytes = length};
    return knowhow_ask_bench_send(&call, arguments, length);
}

evtest_rc knowhow_ask_bench_ask(uint16_t tool, const char *arguments) {
    return knowhow_ask_bench_ask_as(tool, BENCH_OWNER, arguments);
}

evtest_rc knowhow_ask_bench_deliver(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = now_us, .stored = true};
    return evtest_kit_deliver(&kit, &event);
}

uint32_t knowhow_ask_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t knowhow_ask_bench_output_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

bool knowhow_ask_bench_output_payload(uint32_t index, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    if (!evtest_output(&kit.bench, index, &head, payload)) return false;
    *bytes = head.len;
    return true;
}

const char *knowhow_ask_bench_reply(bool *is_error) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    call_reply fixed;
    core_buf_t buffer;
    uint32_t last = knowhow_ask_bench_outputs();
    if (last == 0u || knowhow_ask_bench_output_kind(last - 1u) != KNOWHOW_CALL_REPLY) return NULL;
    if (!knowhow_ask_bench_output_payload(last - 1u, &payload, &bytes) || bytes < CALL_REPLY_BYTES) return NULL;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != BENCH_CONN || !core_buf_init(&buffer, rendered, ROWS_TEXT_MAX + 1u)) return NULL;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return NULL;
    rendered[core_buf_str(&buffer).len] = 0;
    *is_error = fixed.is_error != 0u;
    return rendered;
}

static bool last_error;

static bool answer_with(uint16_t tool, uint32_t person_number, const char *arguments, const char *text) {
    const char *reply = NULL;
    last_error = false;
    if (knowhow_ask_bench_ask_as(tool, person_number, arguments) != EVTEST_OK) return false;
    reply = knowhow_ask_bench_reply(&last_error);
    return reply != NULL && strcmp(reply, text) == 0;
}

bool knowhow_ask_bench_answer_is(uint16_t tool, const char *arguments, const char *text) {
    return answer_with(tool, BENCH_OWNER, arguments, text) && !last_error;
}

bool knowhow_ask_bench_refused_is(uint16_t tool, uint32_t person_number, const char *arguments, const char *text) {
    return answer_with(tool, person_number, arguments, text) && last_error && knowhow_ask_bench_outputs() == 1u;
}

bool bench_done_is(uint16_t tool, uint32_t person_number, const char *arguments, const char *text) {
    if (!answer_with(tool, person_number, arguments, text) || last_error) return false;
    return evtest_kit_fold_outputs(&kit) == EVTEST_OK;
}

bool bench_preset_receipts(const knowhow_receipts *receipts) {
    return evtest_kit_preset(&kit, "knowhow.receipts", receipts, sizeof *receipts) == EVTEST_OK;
}

evtest_rc knowhow_ask_bench_fold_outputs(void) {
    return evtest_kit_fold_outputs(&kit);
}

uint32_t bench_create(const char *arguments) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    knowhow_article_set event;
    if (knowhow_ask_bench_ask(KNOWHOW_TOOL_CREATE, arguments) != EVTEST_OK || knowhow_ask_bench_outputs() != 4u) return 0;
    if (!knowhow_ask_bench_output_payload(0, &payload, &bytes) || bytes < sizeof event) return 0;
    memcpy(&event, payload, sizeof event);
    if (knowhow_ask_bench_fold_outputs() != EVTEST_OK || bench_store(IO_STORED_OK) != EVTEST_OK) return 0;
    return knowhow_ask_bench_fold_outputs() == EVTEST_OK ? event.article : 0u;
}

static bool last_part(io_blob_part *part, const unsigned char **text) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    for (uint32_t index = 0; index < knowhow_ask_bench_outputs(); index++) {
        if (knowhow_ask_bench_output_kind(index) != KNOWHOW_IO_BLOB_PART || !knowhow_ask_bench_output_payload(index, &payload, &bytes)) continue;
        memcpy(part, payload, sizeof *part);
        *text = payload + sizeof *part;
        return bytes == sizeof *part + part->bytes;
    }
    return false;
}

evtest_rc bench_store(uint8_t outcome) {
    io_blob_part part;
    const unsigned char *text = NULL;
    io_blob_stored stored = {.system = BENCH_SYSTEM, .source = IO_SOURCE_PARTS, .outcome = outcome};
    bench_blob *blob = &blobs[blob_count % BLOBS];
    if (!last_part(&part, &text)) return EVTEST_ARG;
    stored.stream = part.stream;
    stored.bytes = part.bytes;
    memset(stored.hash, 0, sizeof stored.hash);
    memcpy(stored.hash, &part.stream, sizeof part.stream);
    stored.hash[IO_HASH_BYTES - 1u] = 0xA5u;
    memcpy(blob->hash, stored.hash, sizeof blob->hash);
    blob->bytes = part.bytes;
    memcpy(blob->text, text, part.bytes);
    blob_count++;
    return knowhow_ask_bench_deliver(KNOWHOW_IO_BLOB_STORED, &stored, sizeof stored);
}

evtest_rc bench_wanted(void) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    static knowhow_version_wanted wanted;
    if (knowhow_ask_bench_outputs() != 1u || knowhow_ask_bench_output_kind(0) != KNOWHOW_VERSION_WANTED) return EVTEST_ARG;
    if (!knowhow_ask_bench_output_payload(0, &payload, &bytes) || bytes != sizeof wanted) return EVTEST_ARG;
    memcpy(&wanted, payload, sizeof wanted);
    return knowhow_ask_bench_deliver(KNOWHOW_VERSION_WANTED, &wanted, sizeof wanted);
}

bool knowhow_ask_bench_preset(const knowhow_keep_state *state) {
    if (evtest_kit_preset(&kit, "knowhow.book", &state->book, sizeof state->book) != EVTEST_OK) return false;
    return evtest_kit_preset(&kit, "knowhow.text", &state->text, sizeof state->text) == EVTEST_OK;
}

uint32_t bench_change(uint16_t tool, const char *arguments) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    knowhow_article_set event;
    if (knowhow_ask_bench_ask(tool, arguments) != EVTEST_OK || knowhow_ask_bench_outputs() != 4u) return 0;
    if (!knowhow_ask_bench_output_payload(0, &payload, &bytes) || bytes < sizeof event) return 0;
    memcpy(&event, payload, sizeof event);
    return knowhow_ask_bench_fold_outputs() == EVTEST_OK ? event.version : 0u;
}

uint32_t bench_number_after(const char *text, const char *label) {
    const char *place = text == NULL ? NULL : strstr(text, label);
    if (place == NULL) return 0;
    return strtoul(place + knowhow_ask_bench_length(label), NULL, 10) & UINT32_MAX;
}

uint32_t bench_text_reads(void) {
    return scratch.offsets[0];
}

uint32_t bench_comparisons(void) {
    return scratch.offsets[1];
}
