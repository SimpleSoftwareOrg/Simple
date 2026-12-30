#include <stdlib.h>
#include <string.h>

#include "lib/fmt/relplan/tests/relplan_kit.h"

enum { FUZZ_EDITS = 24, FUZZ_EDIT_BYTES = 4, FUZZ_ROOM = RELPLAN_BYTES + 2 };

static relplan fuzz_plan;
static relplan fuzz_again;
static relplan fuzz_after;
static char fuzz_room[FUZZ_ROOM];
static core_buf_t fuzz_buf;
static char fuzz_out[FUZZ_ROOM];
static core_buf_t fuzz_out_buf;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void splice(size_t place, size_t length, core_str_t piece) {
    size_t used = core_buf_len(&fuzz_buf);
    if (length > used - place) {
        length = used - place;
    }
    if (used - length + piece.len >= sizeof fuzz_room) {
        return;
    }
    memmove(fuzz_room + place + piece.len, fuzz_room + place + length, used - place - length);
    memcpy(fuzz_room + place, piece.ptr, piece.len);
    fuzz_buf.len = used - length + piece.len;
}

static void edit(const uint8_t *bytes) {
    static const char *const pieces[] = {
        "\n", " ", "%", ".", "0", "9", " yes", " good", " wait 24h", " max=1.50",
        "step share 60%\n", "step person\n", "copy", ""
    };
    core_str_t piece = core_str_from_cstr(pieces[bytes[2] % (sizeof pieces / sizeof pieces[0])]);
    size_t used = core_buf_len(&fuzz_buf);
    size_t place = used == 0u ? 0u : (bytes[0] * 256u + bytes[1]) % used;
    if ((bytes[3] & 1u) != 0u) {
        while (place > 0u && fuzz_room[place - 1u] != '\n') {
            place--;
        }
    }
    splice(place, bytes[3] / 8u, piece);
}

static void make_text(const uint8_t *data, size_t size) {
    (void)core_buf_init(&fuzz_buf, fuzz_room, sizeof fuzz_room);
    if ((data[0] & 1u) == 0u) {
        core_buf_put(&fuzz_buf, data + 1, size - 1u);
        return;
    }
    core_buf_put_str(&fuzz_buf, core_str_from_cstr(RELPLAN_EXAMPLE));
    for (size_t place = 1; place + FUZZ_EDIT_BYTES <= size && place < FUZZ_EDITS * FUZZ_EDIT_BYTES;
         place += FUZZ_EDIT_BYTES) {
        edit(data + place);
    }
}

static void check_figures_equal(const relplan_step *left, const relplan_step *right) {
    require(left->figure_count == right->figure_count);
    for (uint32_t place = 0; place < left->figure_count; place++) {
        require(core_str_eq(left->figures[place].name, right->figures[place].name));
        require(left->figures[place].most == right->figures[place].most);
        require(left->figures[place].cases == right->figures[place].cases);
    }
}

static void check_steps_equal(const relplan *left, const relplan *right) {
    require(left->way == right->way && left->count == right->count);
    for (uint32_t place = 0; place < left->count; place++) {
        const relplan_step *first = &left->steps[place];
        const relplan_step *second = &right->steps[place];
        require(first->kind == second->kind && first->line == second->line);
        require(core_str_eq(first->property, second->property) && first->value == second->value);
        require(first->parts == second->parts && first->wait_s == second->wait_s);
        require(first->answers == second->answers && first->good == second->good && first->yes == second->yes);
        check_figures_equal(first, second);
    }
}

static void check_wait_rules(const relplan *plan, uint32_t place) {
    const relplan_step *step = &plan->steps[place];
    relplan_wait got = relplan_waits(plan, place);
    if (place == 0u) {
        return;
    }
    const relplan_step *before = &plan->steps[place - 1u];
    bool behind_gate = before->kind == RELPLAN_PERSON || before->kind == RELPLAN_COPY;
    if (behind_gate) {
        require(step->kind != RELPLAN_ALL);
        require(got != RELPLAN_WAITS_NO);
    }
    if (got == RELPLAN_WAITS_UNLESS_GOOD) {
        require(plan->way == RELPLAN_FILE && step->kind == RELPLAN_ALL && before->kind == RELPLAN_SHARE);
        require(before->good && before->wait_s >= RELPLAN_DAY_S && !before->yes);
    }
}

static void check_plan_rules(const relplan *plan) {
    uint32_t largest = 0;
    for (uint32_t place = 0; place < plan->count; place++) {
        const relplan_step *step = &plan->steps[place];
        if (step->parts != 0u) {
            require(step->parts > largest);
            largest = step->parts;
        }
        check_wait_rules(plan, place);
    }
}

static void check_after_raw(const uint8_t *data, size_t size, relplan_way way) {
    relplan_refusal why;
    core_str_t beg = core_str_from_cstr(
        way == RELPLAN_FILE ? "step shadow wait 2h answers 500\nstep person\n" : "step person\n");
    relplan_request request = {.way = way, .beginning = beg, .lines = {(const char *)data, size}};
    if (!relplan_after(&request, &fuzz_after, &why)) {
        require(why.reason != RELPLAN_OK && fuzz_after.count == 0u);
        return;
    }
    if (way == RELPLAN_FILE) {
        require(fuzz_after.steps[0].kind == RELPLAN_SHADOW && fuzz_after.steps[1].kind == RELPLAN_PERSON);
        require(relplan_waits(&fuzz_after, 2u) == RELPLAN_WAITS_YES);
    } else {
        require(fuzz_after.steps[0].kind == RELPLAN_PERSON);
        require(relplan_waits(&fuzz_after, 1u) == RELPLAN_WAITS_YES);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    relplan_refusal why;
    if (size < 2u) {
        return 0;
    }
    relplan_way way = (data[1] & 1u) == 0u ? RELPLAN_FILE : RELPLAN_SWITCH;
    make_text(data, size);
    core_str_t text = {fuzz_room, core_buf_len(&fuzz_buf)};
    check_after_raw(data + 2u, size - 2u, way);
    if (!relplan_read(text, way, &fuzz_plan, &why)) {
        require(why.reason != RELPLAN_OK && fuzz_plan.count == 0u);
        return 0;
    }
    (void)core_buf_init(&fuzz_out_buf, fuzz_out, sizeof fuzz_out);
    require(relplan_write(&fuzz_plan, &fuzz_out_buf));
    require(core_buf_len(&fuzz_out_buf) <= text.len);
    require(relplan_read(core_buf_str(&fuzz_out_buf), way, &fuzz_again, &why));
    check_steps_equal(&fuzz_plan, &fuzz_again);
    check_plan_rules(&fuzz_plan);
    return 0;
}
