#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/landing/intake/tests/intake_kit.h"

enum { SAY_ID_BYTES = 20, SAY_OUTPUT_BYTES = 90 };

static const char paths[] = "lib/rain/rain.c";
static uint32_t project = 1;

void intake_kit_use(uint32_t number) {
    project = number;
}

const intake_latest *intake_kit_latest(void) {
    static const intake_latest none;
    const intake_latest *latest = intake_latest_of(intake_kit_book(), project);
    return latest == NULL ? &none : latest;
}

void intake_kit_id(uint8_t place[LANDING_DIGEST_BYTES], uint32_t mark) {
    memset(place, 0, LANDING_DIGEST_BYTES);
    memcpy(place, &mark, sizeof mark);
    memset(place + sizeof mark, 7, SAY_ID_BYTES - sizeof mark);
}

landing_brought intake_kit_offer(uint32_t word, uint32_t mark) {
    landing_brought event = {.item = {.seq = word, .cluster = 1, .epoch = 1}, .run = {.seq = INTAKE_KIT_AUTHOR + word, .cluster = 1, .epoch = 1},
                             .answer_to = 77, .word = word, .project = project, .word_kind = LANDING_WORD_ITEM,
                             .source = LANDING_SOURCE_HOOK, .id_bytes = SAY_ID_BYTES, .tree_kind = LANDING_TREE_GIT};
    intake_kit_id(event.commit, mark);
    return event;
}

static landing_answered answer_after(evtest_rc code) {
    landing_answered event = {0};
    if (code != EVTEST_OK || intake_kit_count(INTAKE_BIND_ANSWERED) != 1) return event;
    if (!intake_kit_out(INTAKE_BIND_ANSWERED, 0, &event, sizeof event)) abort();
    return event;
}

landing_answered intake_kit_bring(const landing_brought *event) {
    return answer_after(intake_kit_step(INTAKE_BIND_BROUGHT, event, sizeof *event));
}

landing_answered intake_kit_push(uint32_t word, uint32_t mark) {
    landing_brought event = intake_kit_offer(word, mark);
    return intake_kit_bring(&event);
}

landing_answered intake_kit_push_as(uint32_t word, uint32_t mark, uint64_t run) {
    landing_brought brought = intake_kit_offer(word, mark);
    brought.run.seq = run;
    return intake_kit_bring(&brought);
}

landing_agreed intake_kit_yes_of(uint32_t change, uint64_t run) {
    landing_agreed event = {.run = {.seq = run, .cluster = 1, .epoch = 1}, .answer_to = 78, .change = change,
                            .kind = LANDING_AGREES_READ, .role = LANDING_ROLE_READER, .id_bytes = SAY_ID_BYTES};
    const intake_change *row = intake_find(intake_kit_book(), change);
    const intake_past *past = intake_find_past(intake_kit_book(), change);
    const intake_offer *offer = row != NULL ? &row->offer : NULL;
    if (offer == NULL && past != NULL) offer = &past->offer;
    if (offer == NULL) return event;
    event.version = offer->version;
    memcpy(event.commit, offer->commit, sizeof event.commit);
    return event;
}

landing_answered intake_kit_agree(const landing_agreed *event) {
    return answer_after(intake_kit_step(INTAKE_BIND_AGREED, event, sizeof *event));
}

landing_answered intake_kit_yes(uint32_t change) {
    landing_agreed event = intake_kit_yes_of(change, INTAKE_KIT_READER);
    return intake_kit_agree(&event);
}

landing_answered intake_kit_owner_yes(uint32_t change, uint32_t person) {
    landing_agreed event = intake_kit_yes_of(change, 0);
    event.run = (landing_key){0};
    event.settled = (landing_key){.seq = 812, .cluster = 1, .epoch = 1};
    event.person = person;
    event.kind = LANDING_AGREES_PROTECTED;
    event.role = LANDING_ROLE_OWNER;
    return intake_kit_agree(&event);
}

landing_answered intake_kit_no(uint32_t change, uint8_t why) {
    landing_agreed yes = intake_kit_yes_of(change, INTAKE_KIT_READER);
    landing_not_agreed event = {.run = yes.run, .answer_to = 79, .change = change, .version = yes.version, .why = why,
                                .person = why == LANDING_SAYS_NO_STOPPED ? 0 : INTAKE_KIT_OWNER, .id_bytes = SAY_ID_BYTES};
    memcpy(event.commit, yes.commit, sizeof event.commit);
    return answer_after(intake_kit_step(INTAKE_BIND_NOT_AGREED, &event, sizeof event));
}

landing_answered intake_kit_wish(uint32_t change, uint8_t what) {
    landing_agreed yes = intake_kit_yes_of(change, INTAKE_KIT_READER);
    landing_wished event = {.answer_to = 80, .person = INTAKE_KIT_OWNER, .change = change, .version = yes.version, .what = what};
    return answer_after(intake_kit_step(INTAKE_BIND_WISHED, &event, sizeof event));
}

intake_kit_fit intake_kit_trial(uint32_t change) {
    const intake_change *row = intake_find(intake_kit_book(), change);
    intake_kit_fit trial = {.wanted = 1, .change = change, .version = 1, .on_landing = intake_kit_latest()->landing,
                            .result = LANDING_FITTED_FITS, .protected = LANDING_GUARD_NOBODY};
    if (row == NULL) return trial;
    trial.version = row->offer.version;
    if (row->trial.wanted != 0) trial.wanted = row->trial.wanted;
    return trial;
}

static landing_fitted fitted_of(const intake_kit_fit *trial) {
    bool knows = trial->result != LANDING_FITTED_NOT_KNOWN && trial->result != LANDING_FITTED_NOT_HERE &&
                 trial->result != LANDING_FITTED_LATEST_NOT_HERE;
    landing_fitted event = {.wanted = trial->wanted, .change = trial->change, .version = trial->version,
                            .on_landing = trial->on_landing, .step = 1, .steps = 1, .result = trial->result,
                            .id_bytes = SAY_ID_BYTES, .tree_kind = LANDING_TREE_GIT};
    if (trial->result == LANDING_FITTED_FITS) intake_kit_id(event.tree, 50000 + trial->on_landing * 1000 + trial->change);
    if (knows) event.layout = LANDING_LAYOUT_SAME;
    if (knows) event.protected = trial->protected;
    return event;
}

bool intake_kit_fitted(const intake_kit_fit *trial) {
    struct {
        landing_fitted event;
        char paths[sizeof paths];
    } record = {.event = fitted_of(trial)};
    bool names = trial->result == LANDING_FITTED_NOT_LATEST || trial->result == LANDING_FITTED_MAKE_AGAIN;
    uint32_t bytes = sizeof record.event;
    if (names) {
        memcpy(record.paths, paths, sizeof paths);
        record.event.paths_bytes = sizeof paths;
        record.event.more_paths = 3;
        bytes += sizeof paths;
    }
    return intake_kit_step(INTAKE_BIND_FITTED, &record, bytes) == EVTEST_OK;
}

bool intake_kit_fits(uint32_t change) {
    intake_kit_fit trial = intake_kit_trial(change);
    return intake_kit_fitted(&trial);
}

bool intake_kit_seat(uint32_t word, uint32_t *change) {
    landing_answered pushed = intake_kit_push(word, word);
    *change = pushed.change;
    if (pushed.result != LANDING_RESULT_TAKEN || !intake_kit_fits(*change)) return false;
    return intake_kit_yes(*change).result == LANDING_RESULT_TAKEN && intake_find(intake_kit_book(), *change)->seat != 0;
}

uint8_t intake_kit_left(uint32_t change, uint8_t costs) {
    landing_left event;
    if (intake_kit_count(INTAKE_BIND_LEFT) != 1 || !intake_kit_out(INTAKE_BIND_LEFT, 0, &event, sizeof event)) return 0;
    if (event.change != change || event.costs != costs || event.project != project) return 0;
    return intake_find(intake_kit_book(), change) == NULL ? event.why : 0;
}

bool intake_kit_goes_back(uint32_t change, uint8_t why) {
    static const char name[] = "//lib/rain:rain_test";
    const intake_change *row = intake_find(intake_kit_book(), change);
    struct {
        landing_left event;
        char name[sizeof name - 1];
    } record = {.event = {.change = change, .version = row->offer.version, .seat = row->seat, .project = project, .why = why,
                          .costs = 1, .id_bytes = SAY_ID_BYTES}};
    bool slow = why == LANDING_LEFT_SLOW;
    memcpy(record.name, name, sizeof record.name);
    record.event.took_ms = slow ? 1 : 0;
    record.event.usual_ms = slow ? 1 : 0;
    record.event.check = slow ? 0 : 1;
    record.event.name_bytes = slow ? 0 : sizeof record.name;
    record.event.other_change = why == LANDING_LEFT_RED_TOGETHER ? 1 : 0;
    record.event.other_version = record.event.other_change;
    return intake_kit_step(INTAKE_BIND_LEFT, &record, sizeof record.event + (slow ? 0 : sizeof record.name)) == EVTEST_OK;
}

static landing_opened opened_of(uint8_t count) {
    const intake_latest *latest = intake_kit_latest();
    landing_opened event = {.landing = latest->landing + 1, .before = latest->landing, .build = 1, .attempt = 1,
                            .project = project, .changes = count, .line = LANDING_LINE_LATEST,
                            .id_bytes = SAY_ID_BYTES, .tree_kind = LANDING_TREE_GIT};
    memcpy(event.from_commit, latest->commit, LANDING_DIGEST_BYTES);
    memcpy(event.from_tree, latest->tree, LANDING_DIGEST_BYTES);
    intake_kit_id(event.to_commit, 60000 + event.landing);
    intake_kit_id(event.to_tree, 70000 + event.landing);
    intake_kit_id(event.question, 1);
    intake_kit_id(event.answer, 2);
    return event;
}

bool intake_kit_opens(const uint32_t *changes, uint8_t count) {
    static struct {
        landing_opened event;
        landing_opened_row rows[LANDING_STACK_MOST];
    } record;
    const intake_book *book = intake_kit_book();
    uint32_t bytes = sizeof record.event;
    memset(&record, 0, sizeof record);
    record.event = opened_of(count);
    for (uint32_t index = 0; index < count; index++) {
        const intake_change *row = intake_find(book, changes[index]);
        record.rows[index] = (landing_opened_row){.change = changes[index], .version = row->offer.version};
        memcpy(record.rows[index].commit, row->offer.commit, LANDING_DIGEST_BYTES);
        bytes += sizeof record.rows[0];
    }
    return intake_kit_step(INTAKE_BIND_OPENED, &record, bytes) == EVTEST_OK;
}

bool intake_kit_said(uint8_t result, uint8_t refusal, uint32_t change) {
    landing_said event = {.order = intake_kit_latest()->open, .change = change, .try = 1, .attempt = 1, .program = LANDING_PROGRAM_MOVE,
                          .result = result, .refusal = refusal, .id_bytes = SAY_ID_BYTES, .project = project,
                          .output_bytes = SAY_OUTPUT_BYTES};
    intake_kit_id(event.output, 80000);
    intake_kit_id(event.commit, 1);
    return intake_kit_step(INTAKE_BIND_SAID, &event, sizeof event) == EVTEST_OK;
}

bool intake_kit_lands(void) {
    const intake_latest *latest = intake_kit_latest();
    landing_landed event = {.opened = latest->open, .landing = latest->landing + 1, .attempt = 1, .project = project,
                            .changes = 1, .id_bytes = SAY_ID_BYTES, .tree_kind = LANDING_TREE_GIT};
    intake_kit_id(event.commit, 60000 + event.landing);
    intake_kit_id(event.tree, 70000 + event.landing);
    return intake_kit_step(INTAKE_BIND_LANDED, &event, sizeof event) == EVTEST_OK;
}

bool intake_kit_moves_to(uint32_t landing, uint32_t mark) {
    landing_moved_outside event = {.landing = landing, .project = project, .line = LANDING_LINE_LATEST, .id_bytes = SAY_ID_BYTES,
                                   .tree_kind = LANDING_TREE_GIT};
    intake_kit_id(event.commit, mark);
    intake_kit_id(event.tree, 10000 + mark);
    return intake_kit_step(INTAKE_BIND_MOVED_OUTSIDE, &event, sizeof event) == EVTEST_OK;
}

bool intake_kit_door(uint8_t reason, uint8_t state) {
    landing_door event = {.project = project, .reason = reason, .state = state, .way = state == LANDING_DOOR_BEGINS ? LANDING_WAY_SHUT : LANDING_WAY_OPEN};
    return intake_kit_step(INTAKE_BIND_DOOR, &event, sizeof event) == EVTEST_OK;
}

bool intake_kit_moves(uint32_t landing) {
    return intake_kit_moves_to(landing, 60000 + landing);
}
