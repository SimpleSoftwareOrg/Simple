#include "apps/desk/app/desk_app.h"
#include "lib/base/core/units.h"
#include "systems/desk/guest/input/input.h"

static const input_state *desk_word_input(const desk_app *app) {
    uint32_t bytes = 0u;
    const input_state *input = desk_app_selector_state(app, app->sel_input, &bytes);
    return bytes == sizeof *input ? input : NULL;
}

static bool desk_word_chord(const desk_app *app) {
    const input_state *input = desk_word_input(app);
    return input != NULL && input->active_kind == INPUT_ACTIVE_KEY;
}

static bool desk_word_space_press(desk_app *app, const desk_app_mon_req *req) {
    uint16_t desk_key = 0u;
    uint8_t pressed = 0u;
    if (req->kind == DESK_MON_BLOB_KEY) {
        return desk_app_blob_desk_key(app, req, &desk_key, &pressed) == DESK_APP_ERR_NONE && pressed != 0u &&
               desk_key == GUEST_KEY_SPACE;
    }
    return req->kind == DESK_MON_KEY && req->button_or_pressed != 0u && req->key_or_pad == GUEST_KEY_SPACE &&
           !desk_word_chord(app);
}

static uint64_t desk_word_now_ms(const desk_app *app) {
    return app->config.mono.ops->now_ms(app->config.mono.ctx);
}

static bool desk_word_ask(desk_app *app) {
    app->mon_word.number++;
    if (app->mon_word.number == 0u) app->mon_word.number = 1u;
    app->mon_word.state = DESK_WORD_WAITING;
    app->mon_word.deadline_ms = desk_word_now_ms(app) + DESK_APP_WORD_WAIT_US / CORE_MICROS_PER_MILLI;
    return true;
}

bool desk_app_word_holds(desk_app *app) {
    if (app->mon_count == 0u || !desk_word_space_press(app, &app->mon_q[app->mon_head])) return false;
    if (app->mon_word.state == DESK_WORD_NONE && desk_word_input(app) == NULL) return true;
    if (app->mon_word.state == DESK_WORD_NONE) return desk_word_ask(app);
    if (app->mon_word.state == DESK_WORD_WAITING && desk_word_now_ms(app) < app->mon_word.deadline_ms) return true;
    bool shown = app->mon_word.state == DESK_WORD_SHOWN;
    app->mon_word.state = DESK_WORD_NONE;
    if (!shown) desk_app_fail_head(app, DESK_APP_ERR_WORD_NOT_SHOWN);
    return !shown;
}

uint32_t desk_app_word_waiting(const desk_app *app) {
    return app->mon_word.state == DESK_WORD_WAITING ? app->mon_word.number : 0u;
}

bool desk_app_word_answer(desk_app *app, uint32_t number, bool shown) {
    if (number == 0u || number != desk_app_word_waiting(app) || desk_word_now_ms(app) >= app->mon_word.deadline_ms) {
        return false;
    }
    app->mon_word.state = shown ? DESK_WORD_SHOWN : DESK_WORD_REFUSED;
    return true;
}
