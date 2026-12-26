#include "apps/desk/keys/desk_press.h"

#include <string.h>

#include "systems/desk/guest/catalog/guest_catalog.h"

static bool desk_press_move(const unsigned char *payload, uint32_t len, desk_app_mon_req *req) {
    guest_input_pointer_move move;
    if (len != sizeof move) return false;
    memcpy(&move, payload, sizeof move);
    req->kind = DESK_MON_MOVE;
    req->pos_x = move.pos_x;
    req->pos_y = move.pos_y;
    req->request_id = move.request_id;
    return true;
}

static bool desk_press_button(const unsigned char *payload, uint32_t len, desk_app_mon_req *req) {
    guest_input_button button;
    if (len != sizeof button) return false;
    memcpy(&button, payload, sizeof button);
    req->kind = DESK_MON_BUTTON;
    req->button_or_pressed = button.button;
    req->key_or_pad = button.pressed;
    req->request_id = button.request_id;
    return true;
}

static bool desk_press_key(const unsigned char *payload, uint32_t len, desk_app_mon_req *req) {
    guest_input_key key_ev;
    if (len != sizeof key_ev) return false;
    memcpy(&key_ev, payload, sizeof key_ev);
    req->kind = DESK_MON_KEY;
    req->button_or_pressed = key_ev.pressed;
    req->key_or_pad = key_ev.key_code;
    req->request_id = key_ev.request_id;
    return true;
}

static bool desk_press_blob_key(const unsigned char *payload, uint32_t len, desk_app_mon_req *req) {
    guest_input_blob_key bkey;
    if (len != sizeof bkey) return false;
    memcpy(&bkey, payload, sizeof bkey);
    req->kind = DESK_MON_BLOB_KEY;
    req->pos_x = bkey.offset;
    req->pos_y = bkey.length;
    req->key_index = bkey.key_index;
    req->request_id = bkey.request_id;
    memcpy(req->blob_hash, bkey.blob_hash, EV_BLOB_HASH_BYTES);
    return true;
}

static bool desk_press_shot(const unsigned char *payload, uint32_t len, desk_app_mon_req *req) {
    guest_screen_wanted wanted;
    if (len != sizeof wanted) return false;
    memcpy(&wanted, payload, sizeof wanted);
    req->kind = DESK_MON_SHOT;
    req->pos_x = wanted.step_num;
    return true;
}

bool desk_press_read(uint16_t kind, const unsigned char *payload, uint32_t len, desk_app_mon_req *out_req) {
    memset(out_req, 0, sizeof *out_req);
    if (kind == GUEST_DRIVER_POINTER_MOVE) return desk_press_move(payload, len, out_req);
    if (kind == GUEST_DRIVER_BUTTON) return desk_press_button(payload, len, out_req);
    if (kind == GUEST_DRIVER_KEY) return desk_press_key(payload, len, out_req);
    if (kind == GUEST_DRIVER_BLOB_KEY) return desk_press_blob_key(payload, len, out_req);
    if (kind == GUEST_DRIVER_SCREEN_WANTED) return desk_press_shot(payload, len, out_req);
    return false;
}
