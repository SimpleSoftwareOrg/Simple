#include <stdlib.h>

#include "apps/desk/pages/tests/desk_pages_plan.h"

enum { ORDER_PLACES = 4, ORDER_STEPS_MOST = 24, ORDER_TEXT_MOST = 8192, ORDER_LINKS = 32 };

typedef struct order_model {
    uint32_t step;
    uint32_t first_bad;
    desk_pages_where where;
    char before;
    bool typed;
} order_model;

static desk_pages_plan order_loaded;
static char order_text[ORDER_TEXT_MOST];

static const char order_site[] =
    "desksite local_form 1\nhost \"form.test.example\" site \"our own test form\"\npath /event/\n"
    "form /event/0 stays\nform /event/1 stays\nform /event/2 stays\nform /event/3 stays\n";

static const char order_head[] =
    "deskplan local_form create 2\nhost form.test.example\nstart https://form.test.example/event/0\nsigned_in text \"Signed in\"\n"
    "control title entry \"Title\"\ncontrol picture button \"Add picture\"\ncontrol publish button \"Publish\"\n";

static const char order_screens[] =
    "screen place_1 /event/1 title publish\nscreen place_2 /event/2 title publish\nscreen place_3 /event/3 title publish\n"
    "screen place_0 /event/0 title picture publish";

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void order_put(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static void order_put_place(core_buf_t *out, const char *text, uint32_t place, const char *rest) {
    order_put(out, text);
    core_buf_put_u64(out, place);
    order_put(out, rest);
}

static desk_pages_where order_judge(const order_model *model, char kind, uint32_t place) {
    if (model->step == 1u) {
        return kind == 'o' && place == 0u ? DESK_PAGES_GOOD : DESK_PAGES_START_ELSEWHERE;
    }
    if (model->typed && (kind == 'o' || kind == 'u')) {
        return DESK_PAGES_LEFT_AFTER_TYPING;
    }
    return kind == 'o' && model->before != 'c' ? DESK_PAGES_OPEN_WITHOUT_CLICK : DESK_PAGES_GOOD;
}

static void order_note(order_model *model, char kind, uint32_t place) {
    model->step++;
    desk_pages_where found = order_judge(model, kind, place);
    if (model->where == DESK_PAGES_GOOD && found != DESK_PAGES_GOOD) {
        model->where = found;
        model->first_bad = model->step;
    }
    model->typed = model->typed || kind == 't';
    model->before = kind;
}

static uint32_t order_step(core_buf_t *out, order_model *model, uint8_t byte, uint32_t last) {
    static const char kinds[] = {'o', 'c', 'o', 'c', 'c', 'u', 's', 't'};
    char kind = kinds[byte & 7u];
    uint32_t place = (uint32_t)(byte >> 3u) % ORDER_PLACES;
    if (kind == 'o') {
        order_put_place(out, "step open place_", place, " 9000\n");
        last = place;
    } else if (kind == 'c') {
        order_put_place(out, "step click go_", byte >> 3u, "\n");
    } else if (kind == 'u') {
        order_put(out, "step upload picture image_1 \"Choose\"\n");
    } else if (kind == 's') {
        order_put(out, "step wait 100\n");
    } else {
        order_put(out, "step type title title\n");
    }
    order_note(model, kind, place);
    return last;
}

static void order_plan(core_buf_t *out, order_model *model, const uint8_t *data, size_t size) {
    size_t steps = size < ORDER_STEPS_MOST ? size : ORDER_STEPS_MOST;
    uint32_t last = 0u;
    order_put(out, order_head);
    for (uint32_t link = 0; link < ORDER_LINKS; link++) {
        order_put_place(out, "control go_", link, " link \"Go ");
        order_put_place(out, "", link, "\"\n");
    }
    order_put(out, order_screens);
    for (uint32_t link = 0; link < ORDER_LINKS; link++) {
        order_put_place(out, " go_", link, "");
    }
    order_put(out, "\n");
    for (size_t idx = 0; idx < steps; idx++) {
        last = order_step(out, model, data[idx], last);
    }
    order_put(out, model->typed ? "compare title title\n" : "");
    order_put_place(out, "gate publish place_", last, " 15000\n");
    for (uint32_t place = 0; place < ORDER_PLACES; place++) {
        order_put_place(out, "readback place_", place, " title\n");
    }
}

static void order_require(bool holds) {
    if (!holds) {
        abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_buf_t out;
    desk_pages_error error;
    order_model model = {.where = DESK_PAGES_GOOD};
    if (size == 0u || !core_buf_init(&out, order_text, sizeof order_text)) {
        return 0;
    }
    order_plan(&out, &model, data, size);
    bool taken = desk_pages_load(&order_loaded, core_buf_str(&out), core_str_from_cstr(order_site), &error);
    order_require(!core_buf_overflow(&out));
    order_require(taken == (model.where == DESK_PAGES_GOOD) && taken == order_loaded.ready);
    order_require(error.where == model.where && error.reason == model.first_bad);
    return 0;
}
