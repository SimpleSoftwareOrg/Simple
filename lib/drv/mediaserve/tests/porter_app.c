#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediaserve/tests/porter.h"

enum { FIRST_UPLOAD = 1000, NUMBER_MASK = 0xFFFF, STATUS_GO_ON = 202 };
enum { INBOX_BYTES = 16384, RULE_FIELDS = 2, ENTRIES = 9 };

porter_state porter_book;
porter_item porter_items[PORTER_ITEMS];

static const ev_field rule_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(porter_rule, starts), .count = 1},
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(porter_rule, conn), .count = 1},
};

static const ev_entry rule_entry = {.name = "porter.rule", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(porter_rule), .fields = rule_fields, .field_count = RULE_FIELDS};

static const ev_entry *const entries[] = {&upload_asked_entry, &upload_part_put_entry, &upload_finished_entry,
                                          &upload_answer_entry, &upload_serve_entry, &upload_sent_entry,
                                          &upload_revoked_entry, &upload_sweep_entry, &rule_entry};
static const ev_catalog *const libraries[] = {&upload_library};
static const ev_catalog catalog = {.name = "house.porter", .scope = 1, .entries = entries, .entry_count = ENTRIES,
                                   .libraries = libraries, .library_count = 1};

static void emit(ev_out *out, uint16_t kind, const void *record, uint32_t bytes) {
    unsigned char *reserved = ev_reserve(out, kind, bytes);
    if (reserved == NULL) return;
    memcpy(reserved, record, bytes);
    ev_commit(out);
}

static const porter_item *item_of(uint32_t number) {
    for (uint32_t index = 0; index < PORTER_ITEMS; index++) {
        if (porter_items[index].number == number) return &porter_items[index];
    }
    return NULL;
}

static void refuse(const upload_asked *asked, ev_out *out) {
    upload_answer answer = {.starts = asked->starts, .conn = asked->conn, .status = MEDIA_STATUS_NOT_FOUND};
    if (asked->number == PORTER_UNMADE) answer.status = MEDIA_STATUS_CONFLICT;
    emit(out, KIND_ANSWER, &answer, sizeof answer);
}

static void grant(const upload_asked *asked, const porter_item *item, ev_out *out) {
    unsigned char record[UPLOAD_SERVE_BYTES + 3 * UPLOAD_HASH_BYTES];
    upload_serve serve = {.starts = asked->starts, .conn = asked->conn, .bytes = item->bytes, .media = item->number,
                          .type = item->type, .store = item->store, .parts = item->parts};
    uint32_t tail = (uint32_t)item->parts * UPLOAD_HASH_BYTES;
    memcpy(record, &serve, sizeof serve);
    memcpy(record + sizeof serve, item->hashes, tail);
    emit(out, KIND_SERVE, record, UPLOAD_SERVE_BYTES + tail);
}

static void answer(const upload_asked *asked, uint16_t status, ev_out *out) {
    uint32_t fresh = asked->conn & NUMBER_MASK;
    uint32_t number = asked->route == UPLOAD_ASK_OPEN ? FIRST_UPLOAD + fresh : asked->number;
    upload_answer record = {.starts = asked->starts, .conn = asked->conn, .upload = number, .status = status};
    emit(out, KIND_ANSWER, &record, sizeof record);
}

static void on_open(const upload_asked *asked, ev_out *out) {
    if (porter_mind == PORTER_BREAKS_OPEN) emit(out, KIND_SENT, asked, sizeof(upload_sent));
    else answer(asked, porter_mind == PORTER_REFUSES_OPEN ? MEDIA_STATUS_TOO_LARGE : MEDIA_STATUS_OK, out);
}

static void on_done(const upload_asked *asked, ev_out *out) {
    if (porter_mind == PORTER_BREAKS_DONE) emit(out, KIND_SENT, asked, sizeof(upload_sent));
    else answer(asked, porter_mind == PORTER_REFUSES_DONE ? MEDIA_STATUS_NOT_FOUND : STATUS_GO_ON, out);
}

static void on_finished(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    upload_finished finished;
    upload_answer record;
    (void)view;
    (void)head;
    memcpy(&finished, payload, sizeof finished);
    record = (upload_answer){.starts = finished.starts, .conn = finished.conn, .upload = finished.upload,
                             .media = finished.upload, .status = MEDIA_STATUS_OK};
    if (finished.outcome != UPLOAD_PUT_OK || porter_mind == PORTER_REFUSES_RECORD) record.status = MEDIA_STATUS_CONFLICT;
    emit(out, porter_mind == PORTER_BREAKS_RECORD ? KIND_SENT : KIND_ANSWER, &record, sizeof record);
}

static void on_file(const upload_asked *asked, ev_out *out) {
    const porter_item *item = item_of(asked->number);
    if (asked->number == PORTER_SILENT) return;
    if (asked->number == PORTER_BROKEN) {
        emit(out, KIND_SENT, asked, sizeof(upload_sent));
    } else if (porter_mind == PORTER_REFUSES_FILE || item == NULL || (item->store == UPLOAD_STORE_EXPORTS) != (asked->route == UPLOAD_ASK_EXPORT)) {
        refuse(asked, out);
    } else {
        grant(asked, item, out);
    }
}

static void on_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    upload_asked asked;
    (void)view;
    (void)head;
    memcpy(&asked, payload, sizeof asked);
    if (asked.route == UPLOAD_ASK_OPEN) on_open(&asked, out);
    else if (asked.route == UPLOAD_ASK_DONE) on_done(&asked, out);
    else on_file(&asked, out);
}

static void on_rule(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    upload_revoked revoked;
    (void)view;
    (void)head;
    memcpy(&revoked, payload, sizeof revoked);
    emit(out, KIND_REVOKED, &revoked, sizeof revoked);
}

static void fold_asked(void *context, const ev_head *head, const unsigned char *payload) {
    porter_state *state = context;
    upload_asked asked;
    (void)head;
    memcpy(&asked, payload, sizeof asked);
    state->asked++;
    state->exports += asked.route == UPLOAD_ASK_EXPORT ? 1u : 0u;
    state->last_conn = asked.conn;
    state->last_number = asked.number;
    state->last_route = asked.route;
    state->email_bytes = asked.email_bytes;
    state->dones += asked.route == UPLOAD_ASK_DONE ? 1u : 0u;
    if (asked.route != UPLOAD_ASK_OPEN) return;
    state->opens++;
    state->open_bytes = asked.bytes;
    state->open_kind = asked.kind;
    state->open_scope = asked.scope;
    state->case_id = asked.case_id;
}

static void fold_finished(void *context, const ev_head *head, const unsigned char *payload) {
    porter_state *state = context;
    upload_finished finished;
    (void)head;
    memcpy(&finished, payload, sizeof finished);
    state->finished++;
    state->finished_outcome = finished.outcome;
    state->finished_type = finished.type;
    state->finished_parts = finished.parts;
    memcpy(state->last_hash.hash, finished.hash, sizeof finished.hash);
}

static void fold_answer(void *context, const ev_head *head, const unsigned char *payload) {
    porter_state *state = context;
    upload_answer record;
    (void)head;
    memcpy(&record, payload, sizeof record);
    state->recorded += record.media != 0 && record.status == MEDIA_STATUS_OK ? 1u : 0u;
}

static void fold_sent(void *context, const ev_head *head, const unsigned char *payload) {
    porter_state *state = context;
    upload_sent sent;
    (void)head;
    memcpy(&sent, payload, sizeof sent);
    state->sent++;
    state->sent_bytes = sent.bytes;
    state->last_outcome = sent.outcome;
}

static const ev_emit asked_emits[] = {{.kind = KIND_ANSWER, .most = 1, .entry = &upload_answer_entry},
                                      {.kind = KIND_SERVE, .most = 1, .entry = &upload_serve_entry}};
static const ev_emit rule_emits[] = {{.kind = KIND_REVOKED, .most = 1, .entry = &upload_revoked_entry}};

static const ev_emit finished_emits[] = {{.kind = KIND_ANSWER, .most = 1, .entry = &upload_answer_entry}};

static const ev_handler handlers[] = {
    {.kind = KIND_FINISHED, .least = sizeof(upload_finished), .entry = &upload_finished_entry, .handle = on_finished,
     .emits = finished_emits, .emit_count = 1},
    {.kind = KIND_ASKED, .least = sizeof(upload_asked), .entry = &upload_asked_entry, .handle = on_asked, .emits = asked_emits, .emit_count = 2},
    {.kind = KIND_RULE, .least = sizeof(porter_rule), .entry = &rule_entry, .handle = on_rule, .emits = rule_emits, .emit_count = 1}};

static const ev_fold folds[] = {
    {.kind = KIND_ASKED, .least = sizeof(upload_asked), .entry = &upload_asked_entry, .fold = fold_asked},
    {.kind = KIND_SENT, .least = sizeof(upload_sent), .entry = &upload_sent_entry, .fold = fold_sent},
    {.kind = KIND_FINISHED, .least = sizeof(upload_finished), .entry = &upload_finished_entry, .fold = fold_finished},
    {.kind = KIND_ANSWER, .least = sizeof(upload_answer), .entry = &upload_answer_entry, .fold = fold_answer}};

static const ev_selector selectors[] = {
    {.name = "porter.book", .offset = 0, .bytes = sizeof(porter_state), .folds = folds, .fold_count = 4}};

static const ev_module porter = {.name = "porter.keeper", .handlers = handlers, .handler_count = 3,
                                 .selectors = selectors, .selector_count = 1, .state_bytes = sizeof(porter_state)};
static const ev_instance instances[] = {{.module = &porter, .state = &porter_book, .state_bytes = sizeof porter_book}};
static const ev_subsystem subsystems[] = {{.name = "porter", .catalog = &catalog, .instances = instances, .instance_count = 1}};
static const ev_kind_ref inputs[] = {{.kind = KIND_ASKED, .entry = &upload_asked_entry},
                                     {.kind = KIND_SENT, .entry = &upload_sent_entry},
                                     {.kind = KIND_FINISHED, .entry = &upload_finished_entry},
                                     {.kind = KIND_SWEEP, .entry = &upload_sweep_entry},
                                     {.kind = KIND_RULE, .entry = &rule_entry}};
static const ev_kind_ref outlets[] = {{.kind = KIND_ASKED, .entry = &upload_asked_entry},
                                      {.kind = KIND_SENT, .entry = &upload_sent_entry},
                                      {.kind = KIND_FINISHED, .entry = &upload_finished_entry},
                                      {.kind = KIND_SWEEP, .entry = &upload_sweep_entry},
                                      {.kind = KIND_ANSWER, .entry = &upload_answer_entry},
                                      {.kind = KIND_SERVE, .entry = &upload_serve_entry},
                                      {.kind = KIND_REVOKED, .entry = &upload_revoked_entry}};

static const ev_system house = {.name = "house", .subsystems = subsystems, .subsystem_count = 1, .inputs = inputs, .input_count = 5,
                                .outlets = outlets, .outlet_count = 7, .step_bytes = PORTER_STEP_BYTES, .inbox_bytes = INBOX_BYTES,
                                .inbox_inputs = PORTER_INBOX};
static const ev_system *const systems[] = {&house};

const ev_application porter_application = {.name = "porter", .systems = systems, .system_count = 1};
