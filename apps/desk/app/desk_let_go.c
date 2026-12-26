#include "apps/desk/app/desk_app.h"

static void desk_app_send_release(desk_app *app, uint16_t code) {
    uint8_t pressed = 0u;
    bool on_field = app->mon_focus == DESK_FOCUS_ON_FIELD;
    uint16_t sent = desk_keys_release_with(&app->mon_release, code, on_field, &pressed);
    guestmon_key key_ev = {.request_num = app->next_mon_req_num, .key_code = sent, .pressed = pressed};
    desk_app_mon_req req = {.kind = DESK_MON_KEY};
    desk_app_mon_msg msg = {.driver_kind = GUEST_GUESTMON_KEY, .len = sizeof key_ev, .payload = &key_ev};
    desk_app_dispatch_mon_payload(app, &req, &msg);
}

static void desk_app_send_button_up(desk_app *app) {
    guestmon_button button = {.request_num = app->next_mon_req_num, .button = app->opening.button_down, .pressed = 0u};
    desk_app_mon_req req = {.kind = DESK_MON_BUTTON};
    app->mon_active_button = 0u;
    desk_app_mon_msg msg = {.driver_kind = GUEST_GUESTMON_BUTTON, .len = sizeof button, .payload = &button};
    app->mon_release.active = 1u;
    desk_app_dispatch_mon_payload(app, &req, &msg);
}

static void desk_app_send_step_away(desk_app *app) {
    guestmon_pointer_move move = {.request_num = app->next_mon_req_num, .pos_x = GUESTMON_NEUTRAL_X, .pos_y = GUESTMON_NEUTRAL_Y};
    desk_app_mon_req req = {.kind = DESK_MON_MOVE};
    desk_app_mon_msg msg = {.driver_kind = GUEST_GUESTMON_POINTER_MOVE, .len = sizeof move, .payload = &move};
    app->mon_release.active = 1u;
    desk_app_dispatch_mon_payload(app, &req, &msg);
}

static void desk_app_send_start_release(desk_app *app) {
    guestmon_release wanted = {.request_num = app->next_mon_req_num,
                               .keep_space = desk_app_keys_any(&app->mon_keys_down) ? 1u : 0u};
    desk_app_mon_req req = {.kind = DESK_MON_RELEASE};
    desk_app_mon_msg msg = {.driver_kind = GUEST_GUESTMON_RELEASE, .len = sizeof wanted, .payload = &wanted};
    app->mon_release.active = 1u;
    desk_app_dispatch_mon_payload(app, &req, &msg);
}

static bool desk_app_release_is_stuck(desk_app *app) {
    if (app->mon_count == 0u || app->mon_q[app->mon_head].kind == DESK_MON_SHOT) return false;
    desk_app_fail_head(app, DESK_APP_ERR_STUCK_KEY);
    return true;
}

static bool desk_app_dispatch_start_release(desk_app *app) {
    if (app->mon_release.refused >= DESK_APP_RELEASE_TRIES) return desk_app_release_is_stuck(app);
    if (guestmon_session_state(&app->guestmon_drv) == GUESTMON_ST_READY) desk_app_send_start_release(app);
    return true;
}

bool desk_app_dispatch_release(desk_app *app) {
    if (app->mon_start_release != 0u) return desk_app_dispatch_start_release(app);
    uint16_t code = desk_keys_next(&app->mon_keys_down);
    if (code == 0u && app->opening.button_down == 0u) app->mon_release_pending = 0u;
    if (app->mon_release_pending == 0u) return false;
    if (app->mon_release.refused < DESK_APP_RELEASE_TRIES &&
        guestmon_session_state(&app->guestmon_drv) == GUESTMON_ST_READY) {
        if (code != 0u) desk_app_send_release(app, code);
        else if (app->mon_release.moved_away == 0u) desk_app_send_step_away(app);
        else desk_app_send_button_up(app);
        return true;
    }
    return desk_app_release_is_stuck(app);
}
