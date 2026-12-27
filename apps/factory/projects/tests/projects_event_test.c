#include <string.h>

#include "apps/factory/projects/projects_event.h"
#include "ctest/ctest.h"

enum { EVENT_WHY = 256 };

static projects_list list;
static projects_event event;
static project_book book;
static project_book before;
static char why_text[EVENT_WHY];

static void add(uint32_t number, const char *name, const char *repository, const char *image) {
    projects_row *row = &list.rows[list.count];
    memset(row, 0, sizeof *row);
    row->number = number;
    row->state = PROJECT_OPEN;
    row->starts = PROJECT_STARTS_NOBODY;
    row->release = PROJECT_RELEASE_NONE;
    memcpy(row->name, name, strlen(name));
    memcpy(row->repository, repository, strlen(repository));
    memcpy(row->branch, "main", sizeof "main");
    memcpy(row->label, "factory", sizeof "factory");
    memcpy(row->image, image, strlen(image));
    list.count++;
}

static void two_projects(void) {
    memset(&list, 0, sizeof list);
    memset(&book, 0, sizeof book);
    add(1, "Clock", "someone/clock", "box/clock:1");
    add(2, "Kettle", "someone/kettle", "box/kettle:1");
}

static projects_verdict said_at(uint32_t place) {
    core_buf_t why;
    projects_ask ask = {.list = &list, .book = &before, .place = place, .reserved = 0};
    (void)core_buf_init(&why, why_text, sizeof why_text);
    return projects_event_at(&ask, &event, &why);
}

static uint32_t start(void) {
    static ev_head head;
    ev_bytes tail;
    uint32_t wrote = 0;
    memset(&head, 0, sizeof head);
    head.time_us = 5000;
    before = book;
    for (uint32_t place = 0; place < PROJECTS_MOST; place++) {
        if (said_at(place) != PROJECTS_WRITE) continue;
        tail = (ev_bytes){.bytes = (const unsigned char *)event.tail, .len = event.tail_bytes};
        head.seq++;
        head.len = PROJECT_SET_BYTES + event.tail_bytes;
        project_book_on_set(&book, &head, &event.facts, tail);
        wrote++;
    }
    return wrote;
}

static uint32_t version(uint32_t project) {
    const project_row *row = project_find(&book, project);
    return row == NULL ? 0u : row->facts.version;
}

static void t_a_start_writes_only_what_changed(ctest_t *test) {
    two_projects();
    CHECK_EQ_U64(test, start(), 2);
    CHECK_EQ_U64(test, start(), 0);
    memcpy(list.rows[1].image, "box/kettle:2", sizeof "box/kettle:2");
    CHECK_EQ_U64(test, start(), 1);
    CHECK_EQ_U64(test, version(1), 1);
    CHECK_EQ_U64(test, version(2), 2);
    CHECK_EQ_U64(test, book.refused, 0);
}

static void t_every_setting_makes_a_new_version(ctest_t *test) {
    projects_row *row = &list.rows[1];
    char *const texts[] = {row->name, row->branch, row->label, row->gate_repository, row->gate_branch,
                           row->image, row->tools, row->checks, row->people};
    uint8_t *const counts[] = {&row->starts, &row->release, &row->state};
    two_projects();
    CHECK_EQ_U64(test, start(), 2);
    for (size_t index = 0; index < sizeof texts / sizeof texts[0]; index++) {
        texts[index][0] = 'x';
        CHECK_EQ_U64(test, start(), 1);
    }
    for (size_t index = 0; index < sizeof counts / sizeof counts[0]; index++) {
        *counts[index] = 2;
        CHECK_EQ_U64(test, start(), 1);
    }
    CHECK_EQ_U64(test, version(2), 13);
    CHECK_EQ_U64(test, version(1), 1);
}

static void t_a_project_that_is_gone_is_closed_once(ctest_t *test) {
    two_projects();
    CHECK_EQ_U64(test, start(), 2);
    list.count = 1;
    CHECK_EQ_U64(test, start(), 1);
    CHECK_EQ_U64(test, project_find(&book, 2)->facts.state, PROJECT_CLOSED);
    CHECK_EQ_U64(test, start(), 0);
    list.count = 2;
    CHECK_EQ_U64(test, start(), 1);
    CHECK_EQ_U64(test, project_find(&book, 2)->facts.state, PROJECT_OPEN);
    CHECK_EQ_U64(test, version(2), 3);
}

static void t_a_number_keeps_its_repository(ctest_t *test) {
    two_projects();
    CHECK_EQ_U64(test, start(), 2);
    memcpy(list.rows[1].repository, "someone/teapot", sizeof "someone/teapot");
    before = book;
    CHECK_EQ_I64(test, said_at(1), PROJECTS_REFUSED);
    CHECK_EQ_STR(test, why_text,
                 "project 2 does not fit the log: this number belongs to another repository for ever; give the new repository a new number");
}

static void t_a_gone_project_without_a_place_stops_the_start(ctest_t *test) {
    static const char *const names[] = {"Aa", "Bb", "Cc", "Dd"};
    static const char *const places[] = {"someone/aa", "someone/bb", "someone/cc", "someone/dd"};
    two_projects();
    CHECK_EQ_U64(test, start(), 2);
    list.count = 1;
    for (uint32_t index = 0; index < 4u; index++) add(index + 3u, names[index], places[index], "box/more:1");
    before = book;
    CHECK_EQ_I64(test, said_at(0), PROJECTS_REFUSED);
    CHECK_EQ_STR(test, why_text,
                 "project 2 does not fit the log: it is gone from the list and there is no place left to close it; "
                 "leave a new project out, start, then add it");
}

static bool says(core_str_t have, const char *want) {
    return core_str_eq(have, core_str_from_cstr(want));
}

static void t_the_event_says_each_text_in_its_place(ctest_t *test) {
    project_texts texts;
    two_projects();
    memcpy(list.rows[1].branch, "trunk", sizeof "trunk");
    memcpy(list.rows[1].label, "boiling", sizeof "boiling");
    list.rows[1].starts = PROJECT_STARTS_SCRIPT;
    list.rows[1].release = PROJECT_RELEASE_FACTORY;
    CHECK_EQ_U64(test, start(), 2);
    texts = project_texts_of(project_find(&book, 2));
    CHECK(test, says(texts.name, "Kettle") && says(texts.repository, "someone/kettle"));
    CHECK(test, says(texts.branch, "trunk") && says(texts.label, "boiling"));
    CHECK_EQ_U64(test, project_find(&book, 2)->facts.starts, PROJECT_STARTS_SCRIPT);
    CHECK_EQ_U64(test, project_find(&book, 2)->facts.release, PROJECT_RELEASE_FACTORY);
    list.count = 1;
    CHECK_EQ_U64(test, start(), 1);
    texts = project_texts_of(project_find(&book, 2));
    CHECK(test, says(texts.branch, "trunk") && says(texts.label, "boiling"));
}

static void t_two_projects_that_are_gone_are_both_closed(ctest_t *test) {
    two_projects();
    add(3, "Lamp", "someone/lamp", "box/lamp:1");
    CHECK_EQ_U64(test, start(), 3);
    list.count = 1;
    CHECK_EQ_U64(test, start(), 2);
    CHECK_EQ_U64(test, project_find(&book, 2)->facts.state, PROJECT_CLOSED);
    CHECK_EQ_U64(test, project_find(&book, 3)->facts.state, PROJECT_CLOSED);
    CHECK_EQ_U64(test, start(), 0);
}

static void t_the_last_place_of_the_book_goes_to_one(ctest_t *test) {
    static const char first[] = "ABCDEFGH";
    static const char second[] = "abcdefgh";
    char name[] = "Aa";
    char repository[] = "someone/aa";
    two_projects();
    CHECK_EQ_U64(test, start(), 2);
    for (uint32_t number = 3; number < PROJECT_MOST; number++) {
        list.count = 1;
        name[0] = first[number & 7u];
        name[1] = second[number >> 3];
        memcpy(repository + 8, name, 2);
        add(number, name, repository, "box/more:1");
        CHECK(test, start() > 0u);
    }
    list.count = 1;
    add(100, "Next", "someone/next", "box/next:1");
    add(101, "Last", "someone/last", "box/last:1");
    before = book;
    CHECK_EQ_I64(test, said_at(1), PROJECTS_WRITE);
    CHECK_EQ_I64(test, said_at(2), PROJECTS_REFUSED);
    CHECK_EQ_STR(test, why_text, "project 101 does not fit the log: the book of projects is full");
}

CTEST_SUITE("projects_event", {"a_start_writes_only_what_changed", t_a_start_writes_only_what_changed},
            {"every_setting_makes_a_new_version", t_every_setting_makes_a_new_version},
            {"a_project_that_is_gone_is_closed_once", t_a_project_that_is_gone_is_closed_once},
            {"a_number_keeps_its_repository", t_a_number_keeps_its_repository},
            {"a_gone_project_without_a_place_stops_the_start", t_a_gone_project_without_a_place_stops_the_start},
            {"the_event_says_each_text_in_its_place", t_the_event_says_each_text_in_its_place},
            {"two_projects_that_are_gone_are_both_closed", t_two_projects_that_are_gone_are_both_closed},
            {"the_last_place_of_the_book_goes_to_one", t_the_last_place_of_the_book_goes_to_one})
