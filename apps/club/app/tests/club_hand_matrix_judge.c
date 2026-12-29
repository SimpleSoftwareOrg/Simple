#include "apps/club/app/tests/club_hand_matrix.h"

#include <stdio.h>
#include <string.h>

enum {
    JUDGE_ARGS_BYTES = 256,
    JUDGE_WORD_BYTES = 64,
    JUDGE_SETTLE_S = 120,
    JUDGE_PAUSE_S = 900
};

static char judge_args[JUDGE_ARGS_BYTES];
static char judge_action[JUDGE_WORD_BYTES];
static char judge_post[CLUB_LIFE_POST_CHARS];
static char judge_pub[CLUB_LIFE_POST_CHARS];
static char judge_line[HAND_MATRIX_ALERT_BYTES];

static bool judge_arrived(const hand_matrix_world *world, const hand_matrix_snap *snap) {
    if (world->is_withdrawn) {
        return world->had_online == 0u ? true : (snap->deletes > 0u && snap->online_count == 0u);
    }
    if (world->is_delete) return snap->deletes > 0u && snap->online_count == 0u;
    if (world->is_edit) {
        return snap->edits > 0u && club_life_telegram_online("corrected") > 0u &&
               club_life_telegram_online("first line") == 0u;
    }
    return snap->online_count == 1u;
}

static uint32_t judge_contradiction(const hand_matrix_snap *snap) {
    bool any_promise = snap->page_promise != 0u || snap->show_promise != 0u || snap->where_promise != 0u;
    bool any_denies = snap->page_denies != 0u || snap->show_denies != 0u || snap->where_denies != 0u;
    return (any_promise && any_denies) ? HAND_FAULT_CONTRADICTION : 0u;
}

static bool judge_withdrawn_mentions_send(const hand_matrix_snap *snap) {
    static const char *const bad_words[] = {
        "Goes out by itself", "it goes out", "goes out by itself", "was set to be worked by hand before it left"
    };
    if (strcmp(snap->page_held, "itself") == 0 || strcmp(snap->page_held, "change") == 0 || strcmp(snap->page_held, "handed_over") == 0) return true;
    for (uint32_t index = 0u; index < 4u; index++) {
        if (strstr(snap->show_text, bad_words[index]) != NULL) return true;
        if (strstr(snap->where_text, bad_words[index]) != NULL) return true;
    }
    return false;
}

static uint32_t judge_withdrawn(const hand_matrix_world *world, const hand_matrix_snap *snap) {
    uint32_t faults = 0u;
    if (judge_withdrawn_mentions_send(snap)) faults |= HAND_FAULT_WITHDRAWN_SEND_WORD;
    if (world->had_online != 0u && world->back_done != 0u && !judge_arrived(world, snap)) {
        faults |= HAND_FAULT_WITHDRAWN_NO_DELETE;
    }
    return faults;
}

static bool judge_event_begun_alert(const hand_matrix_world *world, const hand_matrix_snap *snap) {
    if (world->start_utc > club_life_wall() || snap->alert_count == 0u) return false;
    return strstr(snap->alerts_raw, "event has begun") != NULL ||
           strstr(snap->alerts_raw, "events have begun") != NULL;
}

static uint32_t judge_delivery(const hand_matrix_world *world, const hand_matrix_snap *before,
                               const hand_matrix_snap *after) {
    bool promised = before->page_promise != 0u || before->show_promise != 0u || before->where_promise != 0u;
    if (judge_arrived(world, after)) return 0u;
    if (promised) return HAND_FAULT_FALSE_PROMISE;
    if (after->alert_has_step == 0u && !judge_event_begun_alert(world, after)) return HAND_FAULT_SILENT_HOLD;
    return 0u;
}

uint32_t hand_matrix_judge_moment(const hand_matrix_world *world, const hand_matrix_snap *before,
                                  const hand_matrix_snap *after, const char *moment) {
    uint32_t faults = 0u;
    if (after->online_count > 1u) faults |= HAND_FAULT_TWO_ONLINE;
    faults |= judge_contradiction(after);
    if (world->is_withdrawn != 0u) {
        if (strcmp(moment, "hour") == 0) faults |= judge_withdrawn(world, after);
        return faults;
    }
    if (strcmp(moment, "hour") == 0) faults |= judge_delivery(world, before, after);
    return faults;
}

static void judge_take_field(const char *line, const char *prefix, char *dest, size_t cap) {
    const char *found = strstr(line, prefix);
    size_t len;
    dest[0] = '\0';
    if (found == NULL) return;
    found += strlen(prefix);
    len = strspn(found, "0123456789abcdefghijklmnopqrstuvwxyz_");
    if (len >= cap) len = cap - 1u;
    if (len > 0u) memcpy(dest, found, len);
    dest[len] = '\0';
}

static bool judge_pick_alert(const hand_matrix_snap *snap, const char *target_hex, bool require_target) {
    for (uint32_t index = 0u; index < snap->alert_count; index++) {
        const char *line = snap->alert_lines[index];
        judge_take_field(line, "action=", judge_action, sizeof judge_action);
        if (judge_action[0] == '\0' || strcmp(judge_action, "none") == 0) continue;
        if (require_target && strstr(line, target_hex) == NULL) continue;
        if (!require_target && (strstr(line, "kind=post_missed") != NULL || strstr(line, "kind=post_failed") != NULL)) continue;
        judge_take_field(line, "post_id=", judge_post, sizeof judge_post);
        judge_take_field(line, "pub_id=", judge_pub, sizeof judge_pub);
        (void)snprintf(judge_line, sizeof judge_line, "%s", line);
        return true;
    }
    return false;
}

static bool judge_find_step_alert(const hand_matrix_world *world, const hand_matrix_snap *snap) {
    if (judge_pick_alert(snap, world->post_hex, true)) return true;
    if (judge_event_begun_alert(world, snap)) return false;
    return judge_pick_alert(snap, world->post_hex, false);
}

static bool judge_exec_edit(const hand_matrix_world *world) {
    const char *target = judge_post[0] != '\0' ? judge_post : world->post_hex;
    (void)snprintf(judge_args, sizeof judge_args,
                   "\"action\":\"edit\",\"post_id\":\"%s\",\"text\":\"Cobalt Night corrected line\"", target);
    return club_life_call("posting", judge_args) && club_life_approve(target);
}

static bool judge_exec_schedule(const hand_matrix_world *world) {
    const char *target = judge_post[0] != '\0' ? judge_post : world->post_hex;
    (void)snprintf(judge_args, sizeof judge_args, "\"action\":\"schedule\",\"post_id\":\"%s\",\"at\":\"now\"", target);
    return club_life_call("posting", judge_args);
}

static bool judge_exec_switch(void) {
    return club_life_switch(true);
}

static bool judge_exec_resolve(const hand_matrix_world *world) {
    if (judge_pub[0] == '\0') return false;
    (void)snprintf(judge_args, sizeof judge_args, "\"action\":\"resolve\",\"pub_id\":\"%s\",\"outcome\":\"%s\"",
                   judge_pub, world->is_edit != 0u ? "online" : "online");
    return club_life_call("posting", judge_args);
}

static bool judge_exec_channel_on(void) {
    return club_life_call("posting",
                          "\"action\":\"channel_set\",\"channel\":10,\"mode\":1,\"enabled\":true,"
                          "\"lang_count\":1,\"name\":\"telegram_test\"");
}

static bool judge_exec_gates(void) {
    if (strstr(judge_line, "switch the channel on in its settings with channel_set") != NULL) {
        if (!judge_exec_channel_on()) return false;
    }
    if (strstr(judge_line, "switch publishing on with switch_set") != NULL) {
        if (!club_life_switch(true)) return false;
    }
    return true;
}

static bool judge_exec_withdraw(const hand_matrix_world *world) {
    const char *target = judge_post[0] != '\0' ? judge_post : world->post_hex;
    bool resends = strstr(judge_line, "then edit, approve and schedule") != NULL ||
                   strstr(judge_line, "approve it and schedule") != NULL;
    if (!resends) return club_life_withdraw(target);
    if (!club_life_withdraw(target)) return false;
    (void)snprintf(judge_args, sizeof judge_args,
                   "\"action\":\"edit\",\"post_id\":\"%s\",\"text\":\"Cobalt Night first line\"", target);
    if (!club_life_call("posting", judge_args) || !club_life_approve(target)) return false;
    (void)snprintf(judge_args, sizeof judge_args, "\"action\":\"schedule\",\"post_id\":\"%s\",\"at\":\"now\"", target);
    return club_life_call("posting", judge_args);
}

static bool judge_exec_show(const hand_matrix_world *world) {
    const char *target = judge_post[0] != '\0' ? judge_post : world->post_hex;
    if (!club_life_show(target)) return false;
    if (strstr(judge_line, "then edit, approve and schedule") != NULL) return judge_exec_withdraw(world);
    if (strstr(judge_line, "call edit with the new text, then approve") != NULL) return judge_exec_edit(world);
    return true;
}

static bool judge_exec_waiting(const hand_matrix_world *world) {
    if (strstr(judge_line, "let the channel run again and then schedule") != NULL) {
        if (!club_life_switch(true)) return false;
        return judge_exec_schedule(world);
    }
    if (strstr(judge_line, "can still be scheduled again") != NULL) {
        return judge_exec_schedule(world);
    }
    return false;
}

static bool judge_exec_switch_or_channel(const hand_matrix_world *world, bool is_channel) {
    bool did = is_channel ? judge_exec_channel_on() : judge_exec_switch();
    if (!did) return false;
    if (world->is_edit == 0u && strstr(judge_line, "then schedule it for a new time") != NULL) return judge_exec_schedule(world);
    return true;
}

static bool judge_exec_post_action(const hand_matrix_world *world) {
    if (strcmp(judge_action, "edit") == 0) return judge_exec_edit(world);
    if (strcmp(judge_action, "schedule") == 0) return judge_exec_schedule(world);
    if (strcmp(judge_action, "withdraw") == 0) return judge_exec_withdraw(world);
    if (strcmp(judge_action, "show") == 0) return judge_exec_show(world);
    if (strcmp(judge_action, "approve") == 0) return club_life_approve(judge_post[0] != '\0' ? judge_post : world->post_hex);
    if (strcmp(judge_action, "resolve") == 0) return judge_exec_resolve(world);
    return false;
}

static bool judge_exec_step(const hand_matrix_world *world) {
    if (strcmp(judge_action, "switch_set") == 0) return judge_exec_switch_or_channel(world, false);
    if (strcmp(judge_action, "channel_set") == 0) return judge_exec_switch_or_channel(world, true);
    if (strcmp(judge_action, "waiting") == 0) return judge_exec_waiting(world);
    return judge_exec_post_action(world);
}

static bool judge_exec_action(const hand_matrix_world *world) {
    return judge_exec_step(world) && judge_exec_gates();
}

static bool judge_exec_fail(const char *why, uint32_t *faults) {
    (void)fprintf(stderr, "  FOLLOW_FAIL: %s action=%s post=%s pub=%s\n", why, judge_action, judge_post, judge_pub);
    if (strcmp(why, "exec") == 0) (void)fprintf(stderr, "  ANSWER: %.400s\n", club_life_reply());
    *faults |= HAND_FAULT_ALERT_STEP_FAILED;
    return false;
}

static bool judge_skips_follow(const hand_matrix_world *world, const hand_matrix_snap *snap) {
    bool is_due_or_edit = world->is_edit != 0u || (world->is_delete == 0u && world->is_withdrawn == 0u);
    if (!is_due_or_edit || !judge_find_step_alert(world, snap)) return true;
    return world->start_utc <= club_life_wall() && strstr(judge_line, "withdraw what is no longer wanted") != NULL;
}

static bool judge_settle(const hand_matrix_world *world, hand_matrix_snap *snap) {
    if (!club_life_pass(JUDGE_SETTLE_S) || !hand_matrix_read_snap(world, snap)) return false;
    if (world->is_paused == 0u || judge_arrived(world, snap)) return true;
    return club_life_pass(JUDGE_PAUSE_S) && hand_matrix_read_snap(world, snap);
}

bool hand_matrix_follow_alert(const hand_matrix_world *world, hand_matrix_snap *snap, uint32_t *faults) {
    if (judge_skips_follow(world, snap) || judge_arrived(world, snap)) return true;
    if (!judge_exec_action(world)) return judge_exec_fail("exec", faults);
    if (!judge_settle(world, snap)) return judge_exec_fail("read", faults);
    if (!judge_arrived(world, snap)) return judge_exec_fail("not_arrived", faults);
    return true;
}
