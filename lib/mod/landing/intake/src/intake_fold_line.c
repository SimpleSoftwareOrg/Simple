#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/intake/src/intake_part.h"

void intake_book_on_opened(intake_book *book, const ev_head *head, const landing_opened *event, ev_bytes tail) {
    intake_latest *latest = event->line == LANDING_LINE_LATEST ? intake_project_row(book, event->project) : NULL;
    if (latest == NULL) return;
    latest->open = head->seq;
    for (uint32_t place = 0; tail.len - place >= sizeof(landing_opened_row); place += sizeof(landing_opened_row)) {
        landing_opened_row one;
        memcpy(&one, tail.bytes + place, sizeof one);
        intake_change *row = intake_row(book, one.change, one.version);
        if (row != NULL && row->offer.project == event->project) row->lands = 1;
    }
}

static void close_landing(intake_book *book, uint32_t project) {
    intake_project_row(book, project)->open = 0;
    for (uint32_t index = 0; index < INTAKE_CHANGES; index++) {
        if (book->changes[index].offer.project == project) book->changes[index].lands = 0;
    }
}

static void send_back(intake_book *book, uint32_t project, const landing_said *event) {
    bool all = event->result == LANDING_SAID_STOP_THE_LINE;
    bool lost = event->refusal == LANDING_WONT_NOT_HERE;
    if (!all && event->refusal == LANDING_WONT_JUDGE_ALONE) return;
    for (uint32_t index = 0; index < INTAKE_CHANGES; index++) {
        intake_change *row = &book->changes[index];
        if (row->lands == 0 || row->offer.project != project || (!all && row->offer.change != event->change)) continue;
        row->goes = (intake_goes){.why = lost ? LANDING_LEFT_NOT_HERE : LANDING_LEFT_REFUSED, .refusal = lost ? 0 : event->refusal};
    }
}

static bool ends_the_landing(uint8_t result) {
    return result >= LANDING_SAID_REFUSED && result <= LANDING_SAID_STOP_THE_LINE;
}

void intake_book_on_said(intake_book *book, const ev_head *head, const landing_said *event) {
    (void)head;
    uint32_t project = intake_project_of_order(book, event->order);
    if (project == 0 || event->program != LANDING_PROGRAM_MOVE || !ends_the_landing(event->result)) return;
    if (event->result == LANDING_SAID_REFUSED || event->result == LANDING_SAID_STOP_THE_LINE) send_back(book, project, event);
    close_landing(book, project);
}

static void begin_anew(intake_latest *latest, const ev_head *head, uint32_t landing) {
    latest->landing = landing;
    latest->began = head->seq;
    latest->rounds = 0;
    latest->ask_s = 0;
}

void intake_book_on_landed(intake_book *book, const ev_head *head, const landing_landed *event) {
    if (event->opened == 0 || intake_project_of_order(book, event->opened) != event->project) return;
    for (uint32_t index = 0; index < INTAKE_CHANGES; index++) {
        intake_change *row = &book->changes[index];
        if (row->lands == 0 || row->offer.project != event->project) continue;
        intake_remember(book, row, INTAKE_HAS_LANDED, head->seq);
        memset(row, 0, sizeof *row);
    }
    close_landing(book, event->project);
    intake_latest *latest = intake_project_row(book, event->project);
    if (event->landing <= latest->landing) return;
    begin_anew(latest, head, event->landing);
    latest->id_bytes = event->id_bytes;
    memcpy(latest->commit, event->commit, sizeof latest->commit);
    memcpy(latest->tree, event->tree, sizeof latest->tree);
}

static void try_again(intake_book *book, const landing_moved_outside *event) {
    for (uint32_t index = 0; index < INTAKE_CHANGES; index++) {
        intake_change *row = &book->changes[index];
        if (row->offer.project != event->project) continue;
        row->trial.wanted = 0;
        row->trial.tried_on = 0;
        row->trial.again_s = 0;
        if (row->offer.id_bytes != event->id_bytes && row->goes.why == 0) row->goes.why = LANDING_LEFT_NOT_HERE;
    }
}

void intake_book_on_moved_outside(intake_book *book, const ev_head *head, const landing_moved_outside *event) {
    intake_latest *latest = event->line == LANDING_LINE_LATEST ? intake_project_row(book, event->project) : NULL;
    if (latest == NULL || event->landing == 0) return;
    try_again(book, event);
    begin_anew(latest, head, event->landing);
    latest->id_bytes = event->id_bytes;
    memcpy(latest->commit, event->commit, sizeof latest->commit);
    memcpy(latest->tree, event->tree, sizeof latest->tree);
}

static uint8_t asks_by(uint8_t reason) {
    if (reason == LANDING_REASON_TRIALS_SILENT) return INTAKE_ASKS_IN_A_SILENCE;
    return reason == LANDING_REASON_LATEST_NOT_HERE ? INTAKE_ASKS_FOR_LATEST : 0;
}

void intake_book_on_door(intake_book *book, const ev_head *head, const landing_door *event) {
    (void)head;
    intake_latest *latest = intake_project_row(book, event->project);
    uint8_t why = asks_by(event->reason);
    if (latest == NULL || why == 0) return;
    latest->asks_all = event->state == LANDING_DOOR_BEGINS ? latest->asks_all | why : latest->asks_all & ~why & UINT8_MAX;
}
