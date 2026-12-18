#include "systems/house/cases/cases_gate/tests/cases_gate_bench.h"

#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/house/shared/house_articles/house_articles.h"
#include "systems/house/shared/house_roles/house_roles.h"

enum { ARTICLE_SET = HOUSE_FOREIGN_SCOPE * EV_SCOPE_KINDS + HOUSE_FOREIGN_COUNT, TITLE_BYTES = 8 };
enum { AREA_BYTES = 1048576, JOURNAL_BYTES = 4194304, SENT_BYTES = 4096, EMAIL_OWNER_BYTES = 17 };

const int64_t gate_time_us = 1797000000000000;

const char *const gate_emails[7] = {"", "owner@example.com", "staff-a@example.com", "gone@example.com", "staff-b@example.com",
                                    "twin@example.com", "Twin@example.com"};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static cases_keep_state keep_state;
static cases_media_state media_state;
static house_roles_state roles_state;
static house_articles_state articles_state;
static house_articles_state articles_initial;
static int64_t now_us;
static uint64_t next_conn;
static uint32_t taken_bytes;
static evtest_kit kit;

static const ev_entry *foreign_entries[HOUSE_FOREIGN_COUNT + 1];
static ev_catalog foreign;

static const ev_bind binds[] = {{CASES_GATE_BIND_ARTICLE, ARTICLE_SET}};

static const ev_instance instances[] = {
    {.module = &cases_keep_module, .state = &keep_state, .state_bytes = sizeof keep_state},
    {.module = &cases_media_module, .state = &media_state, .state_bytes = sizeof media_state},
    {.module = &cases_gate_module, .binds = binds, .bind_count = 1},
};

static const ev_selector articles_selector = {.name = "house.articles", .bytes = sizeof(house_articles_book)};

static const ev_module articles_module = {
    .name = "house.articles", .selectors = &articles_selector, .selector_count = 1, .state_bytes = sizeof(house_articles_state)};

static const ev_instance shared[] = {
    {.module = &house_roles_module, .state = &roles_state, .state_bytes = sizeof roles_state},
    {.module = &articles_module, .state = &articles_state, .initial = &articles_initial, .state_bytes = sizeof articles_state},
};

static const ev_subsystem subsystem = {.name = "cases", .catalog = &cases_catalog, .instances = instances, .instance_count = 3};

static const ev_kind_ref inputs[] = {
    {CASES_UPLOAD_ASKED, &upload_asked_entry},
    {CASES_UPLOAD_ARTICLE_ASKED, &upload_article_asked_entry},
    {CASES_MEDIA_REMOVED, &cases_media_removed_entry},
    {CASES_CLOCK_TICK, &clock_tick_entry},
    {ARTICLE_SET, &knowhow_article_set_entry},
    {CASES_UPLOAD_FINISHED, &upload_finished_entry},
    {CASES_UPLOAD_SENT, &upload_sent_entry},
    {CASES_ACCESS_SET, &cases_access_set_entry},
    {CASES_ERASED, &cases_erased_entry},
    {HOUSE_FOREIGN_PEOPLE_REMOVED, &people_removed_entry},
    {HOUSE_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry},
    {HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, &people_owners_seeded_entry},
};

static void add_article_set(void) {
    memcpy(foreign_entries, house_foreign.entries, HOUSE_FOREIGN_COUNT * sizeof foreign_entries[0]);
    foreign_entries[HOUSE_FOREIGN_COUNT] = &knowhow_article_set_entry;
    foreign = house_foreign;
    foreign.entries = foreign_entries;
    foreign.entry_count = HOUSE_FOREIGN_COUNT + 1;
}

static bool start(void) {
    evtest_config config = {.system_name = "house", .subsystem = &subsystem, .foreign = &foreign, .shared = shared,
                            .shared_count = 2, .module = "cases.gate", .area = area, .area_bytes = sizeof area, .system_number = 6};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    add_article_set();
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_rc gate_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = now_us, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

static void person(uint32_t number) {
    uint32_t length = strlen(gate_emails[number]) & UINT32_MAX;
    people_added added = {.person = number, .name_bytes = 1, .email_bytes = length & UINT16_MAX};
    memcpy(sent, &added, sizeof added);
    sent[sizeof added] = 'p';
    memcpy(sent + sizeof added + 1u, gate_emails[number], length);
    (void)gate_fold(HOUSE_FOREIGN_PEOPLE_ADDED, sent, sizeof added + 1u + length);
}

static void open_case(uint32_t case_id) {
    cases_case_set event = {.case_id = case_id, .number = 2026001u + case_id, .editor = GATE_OWNER, .status = CASES_STATUS_OPEN,
                            .place = CASES_PLACE_INSIDE, .reason = CASES_REASON_LEGAL_EVIDENCE, .title_bytes = 1};
    memcpy(sent, &event, sizeof event);
    sent[sizeof event] = 't';
    (void)gate_fold(CASES_CASE_SET, sent, sizeof event + 1u);
}

static void seed(void) {
    people_owners_seeded seeded = {.count = 1, .email_1_bytes = EMAIL_OWNER_BYTES};
    people_removed removed = {.person = GATE_GONE};
    ev_started started = {.starts = GATE_STARTS};
    for (uint32_t number = GATE_OWNER; number <= GATE_TWIN_TOO; number++) person(number);
    memcpy(sent, &seeded, sizeof seeded);
    memcpy(sent + sizeof seeded, gate_emails[GATE_OWNER], EMAIL_OWNER_BYTES);
    (void)gate_fold(HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, sent, sizeof seeded + EMAIL_OWNER_BYTES);
    (void)gate_fold(HOUSE_FOREIGN_PEOPLE_REMOVED, &removed, sizeof removed);
    (void)gate_fold(EV_KIND_STARTED, &started, sizeof started);
    open_case(GATE_CASE);
    open_case(GATE_OTHER_CASE);
    gate_grant(GATE_CASE, GATE_STAFF, CASES_LEVEL_CONTRIBUTE, 0);
    gate_grant(GATE_CASE, GATE_VIEWER, CASES_LEVEL_VIEW, 0);
}

bool gate_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) opened = start();
    if (!opened) return false;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    now_us = gate_time_us;
    next_conn = 100;
    memset(&articles_initial, 0, sizeof articles_initial);
    if (evtest_kit_refold(&kit) != EVTEST_OK) return false;
    seed();
    return true;
}

void gate_at(int64_t time_us) {
    now_us = time_us;
}

void gate_grant(uint32_t case_id, uint32_t person_number, uint8_t level, int32_t end_day) {
    cases_access_set event = {.case_id = case_id, .person = person_number, .editor = GATE_OWNER, .end_day = end_day, .level = level};
    gate_deliver(CASES_ACCESS_SET, &event, sizeof event);
}

void gate_erase(uint32_t case_id) {
    cases_erased event = {.target = case_id, .editor = GATE_OWNER, .target_kind = CASES_TARGET_CASE, .reason_bytes = 1};
    gate_deliver(CASES_ERASED, &event, sizeof event);
}

static void deliver(uint16_t kind, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = sent, .time_us = now_us, .stored = true};
    taken_bytes = bytes;
    (void)evtest_kit_step(&kit, &event);
}

void gate_deliver(uint16_t kind, const void *fixed, uint32_t bytes) {
    memcpy(sent, fixed, bytes);
    sent[bytes] = 'r';
    bytes += kind == CASES_ERASED ? 1u : 0u;
    deliver(kind, bytes);
}

uint64_t gate_permit(uint32_t media, uint32_t person_number) {
    upload_serve serve = {0};
    gate_ask(UPLOAD_ASK_GET, media, gate_emails[person_number]);
    if (!gate_output(CASES_UPLOAD_SERVE, &serve, sizeof serve)) return 0;
    return serve.conn;
}

void gate_send(const upload_asked *asked, const char *email) {
    uint32_t length = strlen(email) & UINT32_MAX;
    upload_asked event = *asked;
    event.conn = next_conn;
    event.email_bytes = length & UINT16_MAX;
    next_conn++;
    memcpy(sent, &event, sizeof event);
    memcpy(sent + sizeof event, email, length);
    deliver(CASES_UPLOAD_ASKED, sizeof event + length);
}

void gate_ask(uint8_t route, uint32_t number, const char *email) {
    upload_asked event = {.starts = GATE_STARTS, .number = number, .route = route};
    gate_send(&event, email);
}

void gate_open(uint32_t case_id, uint64_t bytes, uint8_t kind, const char *email) {
    upload_asked event = {.starts = GATE_STARTS, .bytes = bytes, .case_id = case_id, .route = UPLOAD_ASK_OPEN, .kind = kind,
                          .scope = UPLOAD_SCOPE_CASE};
    gate_send(&event, email);
}

void gate_article(uint32_t article, uint8_t access) {
    house_articles_book *book = &articles_initial.book;
    uint32_t place = 0;
    while (place < book->count && book->rows[place].article != article) place++;
    if (place >= HOUSE_ARTICLES_ROWS) return;
    if (place == book->count) book->count++;
    book->rows[place] = (house_articles_row){.article = article, .version = 1, .access = access};
    articles_state = articles_initial;
}

void gate_set_article(uint32_t article, uint8_t access) {
    knowhow_article_set event = {.article = article, .version = 2, .editor = GATE_OWNER, .access = access, .title_bytes = TITLE_BYTES};
    memcpy(sent, &event, sizeof event);
    memset(sent + sizeof event, 't', TITLE_BYTES);
    deliver(ARTICLE_SET, sizeof event + TITLE_BYTES);
    gate_article(article, access);
}

void gate_tick(void) {
    clock_tick event = {.at_s = 1, .asked_s = 1};
    gate_deliver(CASES_CLOCK_TICK, &event, sizeof event);
}

void gate_open_article(uint32_t article, uint64_t bytes, uint8_t kind, const char *email) {
    uint32_t length = strlen(email) & UINT32_MAX;
    upload_article_asked event = {.starts = GATE_STARTS, .conn = next_conn, .bytes = bytes, .article = article,
                                  .email_bytes = length & UINT16_MAX, .kind = kind};
    next_conn++;
    memcpy(sent, &event, sizeof event);
    memcpy(sent + sizeof event, email, length);
    deliver(CASES_UPLOAD_ARTICLE_ASKED, sizeof event + length);
}

void gate_remove(uint32_t media, uint32_t article) {
    cases_media_removed event = {.media = media, .article = article, .editor = GATE_OWNER};
    gate_deliver(CASES_MEDIA_REMOVED, &event, sizeof event);
}

void gate_finish(const upload_finished *finished) {
    memcpy(sent, finished, sizeof *finished);
    memset(sent + sizeof *finished, 'h', (size_t)finished->parts * CASES_HASH_BYTES);
    deliver(CASES_UPLOAD_FINISHED, sizeof *finished + (uint32_t)finished->parts * CASES_HASH_BYTES);
}

void gate_store(uint32_t upload, uint64_t bytes, uint8_t type, uint8_t outcome) {
    upload_finished event = {.starts = GATE_STARTS, .conn = next_conn, .bytes = bytes, .upload = upload, .outcome = outcome,
                             .parts = ((bytes + UPLOAD_PART_BYTES - 1u) / UPLOAD_PART_BYTES) & UINT8_MAX, .type = type};
    gate_finish(&event);
}

bool gate_output(uint16_t kind, void *fixed, uint32_t bytes) {
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != kind || head.len < bytes) continue;
        memcpy(fixed, payload, bytes);
        return true;
    }
    return false;
}

uint32_t gate_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint32_t gate_count(uint16_t kind) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t count = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        if (evtest_output(&kit.bench, index, &head, &payload) && head.kind == kind) count++;
    }
    return count;
}

uint32_t gate_status(void) {
    upload_answer answer = {0};
    return gate_output(CASES_UPLOAD_ANSWER, &answer, sizeof answer) ? answer.status : 0u;
}

uint32_t gate_why(void) {
    cases_media_seen seen = {0};
    return gate_output(CASES_MEDIA_SEEN, &seen, sizeof seen) ? seen.why : 0u;
}

uint32_t gate_upload(uint32_t person_number, uint64_t bytes) {
    cases_upload_opened opened = {0};
    gate_open(GATE_CASE, bytes, UPLOAD_KIND_IMAGE, gate_emails[person_number]);
    if (!gate_output(CASES_UPLOAD_OPENED, &opened, sizeof opened)) return 0;
    return opened.upload;
}

uint32_t gate_item(uint32_t person_number) {
    uint32_t upload = gate_upload(person_number, 5);
    gate_store(upload, 5, UPLOAD_TYPE_JPEG, UPLOAD_PUT_OK);
    if (gate_count(CASES_MEDIA_SET) != 1u) return 0;
    return upload;
}

uint32_t gate_article_item(uint32_t article, uint32_t person_number) {
    cases_article_upload opened = {0};
    gate_open_article(article, 5, UPLOAD_KIND_IMAGE, gate_emails[person_number]);
    if (!gate_output(CASES_ARTICLE_UPLOAD, &opened, sizeof opened)) return 0;
    gate_store(opened.upload, 5, UPLOAD_TYPE_JPEG, UPLOAD_PUT_OK);
    return gate_count(CASES_MEDIA_SET) == 1u ? opened.upload : 0u;
}

const cases_media_desk *gate_desk(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "cases.desk", &bytes);
}

const cases_media_book *gate_media(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "cases.media", &bytes);
}

uint32_t gate_fate(void) {
    uint8_t hash[CASES_HASH_BYTES];
    memset(hash, 'h', sizeof hash);
    return cases_media_fate(gate_media(), hash);
}

bool gate_replay(void) {
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

static uint32_t record_bytes(uint32_t payload) {
    return EV_RECORD_EVENT_OVERHEAD + ((payload + 7u) & ~7u);
}

uint32_t gate_log_bytes(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t bytes = record_bytes(taken_bytes);
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        if (evtest_output(&kit.bench, index, &head, &payload)) bytes += record_bytes(head.len);
    }
    return bytes;
}

void gate_sent(uint64_t conn, uint64_t bytes) {
    upload_sent event = {.starts = GATE_STARTS, .conn = conn, .bytes = bytes, .media = 1};
    gate_deliver(CASES_UPLOAD_SENT, &event, sizeof event);
}
