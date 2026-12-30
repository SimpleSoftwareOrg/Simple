#include <string.h>

#include "lib/mod/relbook/tests/relbook_story.h"
#include "lib/sim/testfit/testfit.h"

enum { OTHERS = 2000, SECOND_MICROS = 1000000 };

const char relbook_story_usual[] =
    "relplan 1\nstep shadow answers 200\nstep person\nstep share 10% wait 1d good\nstep all\nend\n";
const char relbook_story_copy[] =
    "relplan 1\nstep shadow answers 200\nstep copy\nstep share 10% wait 1d good\nstep all\nend\n";
const char relbook_story_empty[] = "reldecl 1\nend\n";

static uint32_t current = RELBOOK_STORY_PROJECT;

void relbook_story_in(uint32_t project) {
    current = project;
}

static _Alignas(8) unsigned char record[sizeof(release_ordered) + RELEASE_TEXT_MOST];

const relbook_pair *relbook_story_pair(uint32_t project, const char *system) {
    const relbook_book *book = relbook_bench_book();
    for (uint32_t place = 0; place < RELBOOK_SYSTEMS; place++) {
        const relbook_system *kept = &book->systems[place];
        if (kept->project == project && core_str_eq((core_str_t){kept->name, kept->name_bytes}, core_str_from_cstr(system))) {
            return &kept->now;
        }
    }
    return NULL;
}

uint8_t relbook_story_served(uint32_t project, const char *system) {
    const relbook_pair *pair = relbook_story_pair(project, system);
    if (pair == NULL || pair->new_digest[0] == 0u) return 1;
    return pair->live != 0u || pair->release == 0u ? pair->new_digest[0] : pair->old_digest[0];
}

relbook_story relbook_story_of(uint64_t release, const char *plan) {
    return (relbook_story){.system = "till", .plan = plan, .declaration = relbook_story_empty, .release = release,
                           .approval = 100u + release, .before = 1, .after = (release % 200u + 2u) & UINT8_MAX, .replay = RELEASE_GREEN,
                           .way = RELEASE_AS_FILE, .project = current,
                           .approval_what = RELEASE_QUESTION};
}

static uint32_t put(uint32_t place, const char *text) {
    size_t length = strlen(text);
    memcpy(record + place, text, length);
    return place + (length & UINT32_MAX);
}

static uint32_t put_order(const relbook_story *story) {
    release_ordered event = {.release = story->release, .approval = story->approval, .person = RELBOOK_STORY_BEN,
                             .approved_by = RELBOOK_STORY_ANN,
                             .approval_what = story->approval_what, .project = story->project, .replay = story->replay, .way = story->way};
    uint32_t length = sizeof event;
    memset(event.old_digest, story->before, sizeof event.old_digest);
    memset(event.new_digest, story->after, sizeof event.new_digest);
    memset(event.commit, RELBOOK_STORY_COMMIT, 20);
    memset(event.mark, story->nobody ? 0 : 9, sizeof event.mark);
    event.name_bytes = testfit_u16(strlen(story->system));
    event.plan_bytes = testfit_u16(strlen(story->plan));
    event.declaration_bytes = testfit_u16(strlen(story->declaration));
    length = put(put(put(length, story->system), story->plan), story->declaration);
    memcpy(record, &event, sizeof event);
    return length;
}

bool relbook_story_order(const relbook_story *story) {
    uint32_t length = put_order(story);
    return relbook_bench_step(RELBOOK_BENCH_ORDERED, record, length);
}

void relbook_story_fold_into(relbook_book *book, const relbook_story *story) {
    uint32_t length = put_order(story);
    release_ordered event;
    ev_head head = {.time_us = relbook_bench_t0, .len = length};
    memcpy(&event, record, sizeof event);
    relbook_book_on_ordered(book, &head, &event, (ev_bytes){.bytes = record + sizeof event, .len = length - (sizeof event & UINT32_MAX)});
}

bool relbook_story_fold_order(const relbook_story *story) {
    uint32_t length = put_order(story);
    return relbook_bench_fold(RELBOOK_BENCH_ORDERED, record, length);
}

bool relbook_story_begin(uint64_t release, const char *plan) {
    relbook_story story = relbook_story_of(release, plan);
    story.before = relbook_story_served(current, "till");
    return relbook_story_order(&story) && relbook_story_ready(release);
}

bool relbook_story_live_for_one(uint64_t release, const char *plan) {
    return relbook_story_begin(release, plan) && relbook_story_found(release, RELBOOK_STORY_ASKER) &&
           relbook_story_answer(release, 200, 0) &&
           relbook_story_stage(release) == RELEASE_ONE_PERSON;
}

bool relbook_story_at_a_tenth(uint64_t release, const char *plan) {
    return relbook_story_live_for_one(release, plan) && relbook_story_yes(release, 3, 1000u + release, RELEASE_QUESTION) &&
           relbook_story_ready(release) && relbook_story_stage(release) == RELEASE_A_SHARE;
}

const relbook_row *relbook_story_row(uint64_t release) {
    const relbook_book *book = relbook_bench_book();
    uint32_t place = relbook_place(book, current, release);
    return place < book->count ? &book->rows[place] : NULL;
}

uint32_t relbook_story_stage(uint64_t release) {
    const relbook_row *row = relbook_story_row(release);
    return row == NULL ? UINT32_MAX : row->stage;
}

uint32_t relbook_story_result(uint64_t release) {
    const relbook_ended *entry = relbook_end_of(relbook_bench_book(), current, release);
    return entry == NULL ? 0u : entry->end.result;
}

bool relbook_story_said(uint64_t release, uint8_t result, uint8_t reason) {
    release_ended event;
    return relbook_bench_last(RELBOOK_BENCH_ENDED, &event, sizeof event) && event.project == current && event.release == release &&
           event.result == result && event.reason == reason;
}

uint32_t relbook_story_reason(uint64_t release) {
    const relbook_ended *entry = relbook_end_of(relbook_bench_book(), current, release);
    return entry == NULL ? 0u : entry->end.reason;
}

release_figures relbook_story_figures(uint64_t release, uint64_t compared, uint8_t judged) {
    const relbook_row *row = relbook_story_row(release);
    return (release_figures){.release = release, .project = current, .round = row == NULL ? 0u : row->round,
                             .compared = compared, .step = row == NULL ? (uint16_t)0 : row->step, .ready = 1,
                             .judged = judged, .named = 1};
}

bool relbook_story_send(const release_figures *event) {
    return relbook_bench_step(RELBOOK_BENCH_FIGURES, event, sizeof *event);
}

bool relbook_story_answer(uint64_t release, uint64_t compared, uint8_t judged) {
    release_figures event = relbook_story_figures(release, compared, judged);
    return relbook_story_send(&event);
}

bool relbook_story_ready(uint64_t release) {
    const relbook_row *row = relbook_story_row(release);
    return row != NULL && row->asked == RELBOOK_ASKED_READY && relbook_story_answer(release, 0, 0);
}

bool relbook_story_found(uint64_t release, uint64_t customer) {
    release_person_found event = {.release = release, .project = current, .customer = customer};
    return relbook_bench_step(RELBOOK_BENCH_PERSON_FOUND, &event, sizeof event);
}

bool relbook_story_copy_until(uint64_t release, int64_t until_us) {
    release_copy_ready event = {.release = release, .project = current, .until_us = until_us};
    return relbook_bench_step(RELBOOK_BENCH_COPY_READY, &event, sizeof event);
}

bool relbook_story_yes(uint64_t release, uint16_t step, uint64_t number, uint8_t what) {
    const relbook_row *row = relbook_story_row(release);
    release_agreed event = {.release = release, .project = current, .round = row == NULL ? 0u : row->round,
                            .number = number, .person = RELBOOK_STORY_BEN, .step = step, .what = what};
    return relbook_bench_step(RELBOOK_BENCH_AGREED, &event, sizeof event);
}

bool relbook_story_stop(uint64_t release, uint8_t why) {
    release_stop_asked event = {.release = release, .project = current, .person = RELBOOK_STORY_BEN,
                                .from_whom = RELEASE_FROM_PERSON, .why = why};
    return relbook_bench_step(RELBOOK_BENCH_STOP_ASKED, &event, sizeof event);
}

bool relbook_story_guard(uint64_t release) {
    release_stopped event = {.release = release, .project = current, .value = 1, .limit = 1, .sequence = 77, .kind = 5, .reason = RELEASE_BY_DIFFERENCE};
    return relbook_bench_step(RELBOOK_BENCH_STOPPED, &event, sizeof event);
}

bool relbook_story_freeze(uint8_t is_on, uint8_t reason, uint32_t person) {
    release_frozen event = {.person = person, .is_on = is_on, .reason = reason};
    return relbook_bench_step(RELBOOK_BENCH_FROZEN, &event, sizeof event);
}

bool relbook_story_hold(uint32_t project, uint8_t is_on, uint8_t reason) {
    release_frozen event = {.person = RELBOOK_STORY_BEN, .is_on = is_on, .reason = reason, .project = project};
    return relbook_bench_step(RELBOOK_BENCH_FROZEN, &event, sizeof event);
}

static bool runs(release_found_live *event, const char *system, uint8_t digest, uint8_t before) {
    uint32_t length = sizeof *event;
    memset(event->digest, digest, sizeof event->digest);
    memset(event->before, before, sizeof event->before);
    event->journal_line = 5;
    event->name_bytes = testfit_u16(strlen(system));
    length = put(length, system);
    memcpy(record, event, sizeof *event);
    return relbook_bench_step(RELBOOK_BENCH_FOUND_LIVE, record, length);
}

bool relbook_story_runs(uint32_t project, const char *system, uint8_t digest, uint8_t before) {
    release_found_live event = {.project = project, .by_whom = RELEASE_FOUND_BY_HAND};
    return runs(&event, system, digest, before);
}

bool relbook_story_went_back(uint32_t project, uint8_t digest, uint8_t before) {
    release_found_live event = {.project = project, .by_whom = RELEASE_FOUND_GONE_BACK};
    return runs(&event, "till", digest, before);
}

bool relbook_story_tick(uint32_t seconds) {
    clock_tick event = {.missed = 0};
    relbook_bench_pass(seconds);
    event.at_s = relbook_bench_now() < 0 ? 0u : testfit_signed_u32(relbook_bench_now() / SECOND_MICROS);
    return relbook_bench_step(RELBOOK_BENCH_TICK, &event, sizeof event);
}

bool relbook_story_has(const char *system, uint64_t customer, uint64_t country) {
    relroute_known known = {.customer = customer, .properties = {0, country}};
    relbook_service service;
    if (!relbook_share(relbook_bench_book(), current, core_str_from_cstr(system), &service)) return false;
    return relroute_version_of(&service.share, &known) == RELROUTE_NEW;
}

uint32_t relbook_story_others(const char *system) {
    uint32_t found = 0;
    for (uint64_t customer = 0; customer < OTHERS; customer++) {
        if (relbook_story_has(system, customer, 0)) found++;
    }
    return found;
}
