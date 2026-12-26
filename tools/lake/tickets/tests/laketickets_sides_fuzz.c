#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tools/lake/tickets/tests/laketickets_sides_kit.h"

enum { FUZZ_NOW = 1798156800 };

static laketickets_sides fuzz_sides;
static laketickets_days fuzz_days;
static uint32_t fuzz_calls;

static void expect(bool holds) {
    if (!holds) abort();
}

static bool count_call(void *context, const laketickets_difference *difference) {
    (void)context;
    (void)difference;
    fuzz_calls++;
    return true;
}

static laketickets_sides_code start_raw(void) {
    laketickets_kit_begin();
    laketickets_kit_ticket(1, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(2, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(3, "OPEN", laketickets_kit_work);
    (void)laketickets_kit_said(false);
    fuzz_calls = 0;
    laketickets_sides_start(&fuzz_sides, laketickets_kit_book(), FUZZ_NOW);
    fuzz_sides.say = count_call;
    memset(&fuzz_days, 0, sizeof fuzz_days);
    return laketickets_sides_head(&fuzz_sides, LAKETICKETS_HERE,
                                  core_str_from_cstr("{\"made\":1798156800,\"projects\":[{\"name\":\"amber\",\"count\":3}]}"));
}

static void fuzz_raw(const uint8_t *data, size_t size) {
    core_str_t rest = {(const char *)data, size};
    core_str_t line;
    laketickets_sides_code code = start_raw();
    bool first = true;
    while (rest.len > 0) {
        if (!core_str_split_once(rest, (core_str_t){"\n", 1}, &line, &rest)) rest = (core_str_t){NULL, 0};
        (void)laketickets_days_line(&fuzz_days, line);
        if (first) {
            code = laketickets_sides_head(&fuzz_sides, LAKETICKETS_THERE, line);
            first = false;
        } else {
            laketickets_sides_code next = laketickets_sides_item(&fuzz_sides, line);
            if (code != LAKETICKETS_SIDES_FINE) expect(next == code);
            code = next;
        }
    }
    if (code == LAKETICKETS_SIDES_FINE) code = laketickets_sides_finish(&fuzz_sides);
    else expect(laketickets_sides_finish(&fuzz_sides) == code);
    expect(laketickets_sides_differences(&fuzz_sides) == fuzz_calls);
}

static void mutate_face(laketickets_sides_kit_face *face, uint8_t kind) {
    if (kind == 0) face->title = "z";
    else if (kind == 1) face->body = "other";
    else if (kind == 2) face->parent = "amber#1";
    else face->ticked = 1;
}

static const char *kind_name(uint8_t kind) {
    static const char *const names[4] = {"title", "words", "parent", "boxes"};
    return names[kind];
}

static void check_mutation(uint8_t count, uint8_t pick, uint8_t kind, uint8_t mode) {
    static const char *const whys[4] = {"changed there", "", "changed here", "changed on both sides"};
    laketickets_sides_kit_face now = laketickets_sides_kit_usual;
    laketickets_sides_kit_face was = laketickets_sides_kit_usual;
    char wanted[64];
    laketickets_sides_kit_begin();
    for (uint32_t index = 1; index <= count; index++) {
        laketickets_kit_ticket(index, "OPEN", laketickets_kit_work);
        if (index != pick) {
            laketickets_sides_kit_item(index, 100 + index, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
            continue;
        }
        if (mode == 0 || mode == 2) mutate_face(&now, kind);
        if (mode == 1 || mode == 2) mutate_face(&was, kind);
        if (mode == 3) {
            now.title = "a";
            was.title = "b";
        }
        laketickets_sides_kit_item(index, 100 + index, &now, &was);
    }
    if (mode == 1) {
        expect(strcmp(laketickets_sides_kit_said(), "") == 0);
        return;
    }
    (void)snprintf(wanted, sizeof wanted, "amber#%u %s %s", (unsigned)pick, mode == 3 ? "title" : kind_name(kind), whys[mode]);
    expect(strcmp(laketickets_sides_kit_said(), wanted) == 0);
    expect(laketickets_sides_differences(laketickets_sides_kit_sides()) == 1);
}

static void fuzz_equal_and_one_change(const uint8_t *data, size_t size) {
    static const char *const bodies[3] = {laketickets_kit_work, "## Goal\nx\n## Done when\n- [ ] y\n", ""};
    static const char *const titles[2] = {"t", "u"};
    uint8_t count = (uint8_t)((data[0] % 12) + 1);
    uint32_t open_items = 0;
    laketickets_sides_kit_begin();
    for (uint32_t index = 1; index <= count; index++) {
        uint8_t pick = size > index ? data[index] : 0;
        bool is_closed = (pick & 1) != 0;
        const char *body = is_closed ? "" : bodies[(pick >> 1) % 3];
        const char *title = titles[(pick >> 3) % 2];
        if (is_closed) {
            laketickets_kit_ticket(index, "CLOSED", "");
        } else {
            laketickets_sides_kit_face face = {"open", title, body, NULL, "", (uint32_t)(body[0] != '\0'), 0};
            laketickets_kit_titled(index, title, body);
            laketickets_sides_kit_item(index, 100 + index, &face, &face);
            open_items++;
        }
    }
    expect(strcmp(laketickets_sides_kit_said(), "") == 0);
    expect(laketickets_sides_kit_sides()->compared[0] == open_items);
    if (size >= 4) check_mutation(count, (uint8_t)((data[1] % count) + 1), (uint8_t)(data[2] % 4), (uint8_t)(data[3] % 4));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 2) return 0;
    if ((data[0] & 1) != 0) fuzz_raw(data + 1, size - 1);
    else fuzz_equal_and_one_change(data + 1, size - 1);
    return 0;
}
