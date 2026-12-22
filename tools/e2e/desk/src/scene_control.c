#include <string.h>

#include "tools/e2e/desk/src/scene_internal.h"

typedef struct desk_scene_move_walk {
    desk_scene_move *moves;
    uint32_t capacity;
    uint32_t count;
} desk_scene_move_walk;

typedef struct desk_scene_reply_walk {
    desk_scene_locate_reply *replies;
    uint32_t capacity;
    uint32_t count;
} desk_scene_reply_walk;

typedef struct desk_scene_seen_walk {
    uint32_t run_id;
    uint16_t step_index;
    uint8_t found;
} desk_scene_seen_walk;

static bool desk_scene_move_visit(void *context, const rawfile_record *record) {
    desk_scene_move_walk *walk = context;
    work_guest_move_wanted move;
    if (walk == NULL || record == NULL) return false;
    if (record->type != RAWFILE_EVENT || record->head.kind != WORK_GUEST_MOVE_WANTED) return true;
    if (record->head.len != sizeof move || walk->count >= walk->capacity) return false;
    memcpy(&move, record->payload, sizeof move);
    walk->moves[walk->count].pos_x = move.pos_x;
    walk->moves[walk->count].pos_y = move.pos_y;
    walk->count++;
    return true;
}

bool desk_scene_moves(desk_scene *scene, desk_scene_move *moves, uint32_t capacity, uint32_t *out_count) {
    desk_scene_move_walk walk;
    if (scene == NULL || moves == NULL || out_count == NULL) return false;
    walk = (desk_scene_move_walk){moves, capacity, 0u};
    if (evhost_scan(&scene->app.host, desk_scene_move_visit, &walk) != EVHOST_OK) return false;
    *out_count = walk.count;
    return true;
}

static void desk_scene_reply_copy(desk_scene_locate_reply *target,
                                  const work_verify_replied *reply) {
    target->answer_code = reply->answer_code;
    target->question_kind = reply->question_kind;
    target->step_index = reply->step_index;
    target->point_x = reply->point_x;
    target->point_y = reply->point_y;
    target->reserved = 0u;
}

static bool desk_scene_reply_visit(void *context, const rawfile_record *record) {
    desk_scene_reply_walk *walk = context;
    work_verify_replied reply;
    if (walk == NULL || record == NULL) return false;
    if (record->type != RAWFILE_EVENT || record->head.kind != WORK_VERIFY_REPLIED) return true;
    if (record->head.len != sizeof reply) return false;
    memcpy(&reply, record->payload, sizeof reply);
    if (reply.question_code != WORK_QID_LOCATE_CONTROL) return true;
    if (walk->count >= walk->capacity) return false;
    desk_scene_reply_copy(&walk->replies[walk->count], &reply);
    walk->count++;
    return true;
}

bool desk_scene_locate_replies(desk_scene *scene, desk_scene_locate_reply *replies, uint32_t capacity,
                               uint32_t *out_count) {
    desk_scene_reply_walk walk;
    if (scene == NULL || replies == NULL || out_count == NULL) return false;
    walk = (desk_scene_reply_walk){replies, capacity, 0u};
    if (evhost_scan(&scene->app.host, desk_scene_reply_visit, &walk) != EVHOST_OK) return false;
    *out_count = walk.count;
    return true;
}

static bool desk_scene_seen_visit(void *context, const rawfile_record *record) {
    desk_scene_seen_walk *walk = context;
    work_verify_replied reply;
    if (walk == NULL || record == NULL) return false;
    if (walk->found != 0u) return true;
    if (record->type != RAWFILE_EVENT || record->head.kind != WORK_VERIFY_REPLIED) return true;
    if (record->head.len != sizeof reply) return false;
    memcpy(&reply, record->payload, sizeof reply);
    if (reply.question_code != WORK_QID_LOCATE_CONTROL) return true;
    if (reply.run_id != walk->run_id || reply.step_index != walk->step_index) return true;
    walk->found = 1u;
    return true;
}

bool desk_scene_locate_reply_seen(desk_scene *scene, uint32_t run_id, uint16_t step_index) {
    desk_scene_seen_walk walk;
    if (scene == NULL) return false;
    walk = (desk_scene_seen_walk){run_id, step_index, 0u};
    if (evhost_scan(&scene->app.host, desk_scene_seen_visit, &walk) != EVHOST_OK) return true;
    return walk.found != 0u;
}

uint32_t desk_scene_locate_asks(const desk_scene *scene) {
    return scene == NULL ? 0u : scene->locate_ask_count;
}

const char *desk_scene_locate_ask_label(const desk_scene *scene, uint32_t index) {
    if (scene == NULL || index >= scene->locate_ask_count || index >= DESK_SCENE_LOCATE_ASK_MAX) return "";
    return scene->locate_ask_labels[index];
}
