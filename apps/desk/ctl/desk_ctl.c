#include <string.h>

#include "apps/desk/ctl/desk_ctl.h"
#include "lib/base/core/units.h"
#include "systems/desk/guest/console_lock/console_lock.h"

static void desk_ctl_set_refused_text(desk_ctl_state *ctl, const char *text) {
    memset(ctl->last_clear_outcome, 0, sizeof ctl->last_clear_outcome);
    memcpy(ctl->last_clear_outcome, "refused", sizeof "refused");
    desk_ctl_copy_reason(ctl->last_clear_reason, text);
    memset(ctl->last_control_outcome, 0, sizeof ctl->last_control_outcome);
    memcpy(ctl->last_control_outcome, "refused", sizeof "refused");
    desk_ctl_copy_reason(ctl->last_control_reason, text);
}

static void desk_ctl_note_clear_pending(desk_ctl_state *ctl, const work_site_clear_refused *ref) {
    if (ctl->pending_clear.active == 0u ||
        memcmp(ref->site_key, ctl->pending_clear.site_key, WORK_HASH_BYTES) != 0) {
        return;
    }
    ctl->pending_clear.refused_seen = 1u;
    memset(ctl->last_control_site, 0, sizeof ctl->last_control_site);
    memcpy(ctl->last_control_site, ctl->pending_clear.site_name,
           strlen(ctl->pending_clear.site_name));
    memset(ctl->last_control_command, 0, sizeof ctl->last_control_command);
    memcpy(ctl->last_control_command, "clear", sizeof "clear");
}

static void desk_ctl_note_clear_refused(desk_ctl_state *ctl, const work_site_clear_refused *ref) {
    static const char *const reasons[5] = {
        "unknown", "unknown_site", "nothing_open", "bad_person", "bad_reason",
    };
    const char *text = ref->reason <= WORK_CLEAR_REFUSE_MAX ? reasons[ref->reason] : "unknown";
    desk_ctl_set_refused_text(ctl, text);
    desk_ctl_note_clear_pending(ctl, ref);
    ctl->status_dirty = 1u;
}

static void desk_ctl_note_club_stop(desk_ctl_state *ctl, int64_t sec, uint8_t why) {
    ctl->obs.last_club_stop_utc = sec;
    ctl->obs.last_club_stop = why != WORK_CLUB_WHY_NONE ? why : WORK_CLUB_WHY_OTHER;
    ctl->status_dirty = 1u;
}

static void desk_ctl_note_claim(desk_ctl_state *ctl, const evhost_delivery *delivery) {
    int64_t sec = delivery->head.time_us > 0 ? delivery->head.time_us / CORE_MICROS_PER_SECOND : 0;
    if (delivery->head.kind == WORK_CLUB_JOB_CLAIMED) {
        ctl->obs.last_claim_utc = sec;
        ctl->obs.last_claim_outcome = 1u;
        ctl->status_dirty = 1u;
        return;
    }
    if (delivery->head.kind == WORK_CLUB_CLAIM_DONE &&
        delivery->head.len == sizeof(work_club_claim_done) && delivery->payload != NULL) {
        work_club_claim_done done;
        memcpy(&done, delivery->payload, sizeof done);
        if (done.outcome == WORK_CLUB_CLAIM_STOPPED) desk_ctl_note_club_stop(ctl, sec, done.detail);
        if (done.outcome >= WORK_CLUB_CLAIM_EMPTY && done.outcome <= WORK_CLUB_CLAIM_FAILED) {
            ctl->obs.last_claim_utc = sec;
            ctl->obs.last_claim_outcome = desk_ctl_u8_from_u32((uint32_t)done.outcome + 1u);
            ctl->status_dirty = 1u;
        }
    }
}

static void desk_ctl_note_report(desk_ctl_state *ctl, const evhost_delivery *delivery) {
    work_club_report_done done;
    if (delivery->head.len != sizeof done || delivery->payload == NULL) return;
    memcpy(&done, delivery->payload, sizeof done);
    if (done.outcome >= WORK_CLUB_REP_ACKED && done.outcome <= WORK_CLUB_REP_MAX) {
        ctl->obs.last_report_utc = delivery->head.time_us > 0
                                       ? delivery->head.time_us / CORE_MICROS_PER_SECOND
                                       : 0;
        ctl->obs.last_report_outcome = done.outcome;
        ctl->status_dirty = 1u;
    }
}

static void desk_ctl_note_refusal(desk_ctl_state *ctl, const evhost_delivery *delivery) {
    work_run_ended ended;
    if (delivery->head.kind != WORK_RUN_ENDED || delivery->head.len != sizeof ended ||
        delivery->payload == NULL) {
        return;
    }
    memcpy(&ended, delivery->payload, sizeof ended);
    if (ended.stop_reason == WORK_STOP_VERIFIER_REFUSED) {
        desk_ctl_status_note_refusal(&ctl->obs, delivery->head.time_us);
    }
}

static void desk_ctl_note_drv_activity(desk_ctl_state *ctl, uint16_t kind) {
    if (ctl->obs.was_locked == 0u) return;
    if (kind == GUEST_DRIVER_POINTER_MOVE || kind == GUEST_DRIVER_BUTTON || kind == GUEST_DRIVER_KEY) {
        if (ctl->obs.input_since_lock < UINT64_MAX) ctl->obs.input_since_lock++;
        ctl->status_dirty = 1u;
    } else if (kind == GUEST_DRIVER_SCREEN_WANTED) {
        if (ctl->obs.capture_since_lock < UINT64_MAX) ctl->obs.capture_since_lock++;
        ctl->status_dirty = 1u;
    }
}

static void desk_ctl_note_lock_and_drv(desk_ctl_state *ctl, uint16_t kind) {
    if (kind == GUEST_CONSOLE_LOCKED) {
        ctl->obs.was_locked = 1u;
        ctl->obs.input_since_lock = 0u;
        ctl->obs.capture_since_lock = 0u;
        ctl->status_dirty = 1u;
        return;
    }
    if (kind == GUEST_CONSOLE_UNLOCKED) {
        ctl->obs.was_locked = 0u;
        ctl->status_dirty = 1u;
        return;
    }
    desk_ctl_note_drv_activity(ctl, kind);
}

static bool desk_ctl_status_kind(uint16_t kind) {
    return kind == WORK_PERSON_NEEDED || kind == WORK_RUN_ENDED || kind == GUEST_MONITOR_DOWN ||
           kind == WORK_SITE_ENABLED_SET || kind == WORK_SITE_RESTED || kind == WORK_SITE_LOOKING_SET;
}

static bool desk_ctl_note_clear_event(desk_ctl_state *ctl, const evhost_delivery *delivery) {
    work_site_clear_refused ref;
    if (delivery->head.kind != WORK_SITE_CLEAR_REFUSED ||
        delivery->head.len != sizeof ref || delivery->payload == NULL) {
        return false;
    }
    memcpy(&ref, delivery->payload, sizeof ref);
    desk_ctl_note_clear_refused(ctl, &ref);
    return true;
}

static void desk_ctl_note_work_event(desk_ctl_state *ctl, const evhost_delivery *delivery) {
    uint16_t kind = delivery->head.kind;
    if (kind == WORK_CLUB_JOB_CLAIMED || kind == WORK_CLUB_CLAIM_DONE) {
        desk_ctl_note_claim(ctl, delivery);
    } else if (kind == WORK_CLUB_REPORT_DONE) {
        desk_ctl_note_report(ctl, delivery);
    } else if (!desk_ctl_note_clear_event(ctl, delivery) && desk_ctl_status_kind(kind)) {
        ctl->status_dirty = 1u;
    }
    desk_ctl_note_refusal(ctl, delivery);
}

void desk_ctl_observe(void *context, const evhost_delivery *delivery) {
    desk_ctl_state *ctl = context;
    if (ctl == NULL || delivery == NULL || delivery->again || delivery->system != DESK_APP_SYSTEM) {
        return;
    }
    desk_ctl_note_lock_and_drv(ctl, delivery->head.kind);
    desk_ctl_note_work_event(ctl, delivery);
}

static const desk_app_observer_ops desk_ctl_observer_ops = {
    .observe = desk_ctl_observe,
};

void desk_ctl_init(desk_ctl_state *ctl, desk_app *app) {
    const console_lock_state *con;
    if (ctl == NULL || app == NULL) return;
    con = desk_app_selector_state(app, app->sel_console, NULL);
    ctl->obs.was_locked = (con == NULL || !console_lock_work_allowed(con)) ? 1u : 0u;
    ctl->obs.input_since_lock = 0u;
    ctl->obs.capture_since_lock = 0u;
    desk_app_set_observer(app, &desk_ctl_observer_ops, ctl);
}

static bool desk_ctl_poll_due(desk_ctl_state *ctl) {
    uint64_t now_ms;
    if (ctl->mono.ops == NULL) return false;
    now_ms = ctl->mono.ops->now_ms(ctl->mono.ctx);
    if (ctl->poll_started == 0u) {
        ctl->poll_started = 1u;
        ctl->last_poll_ms = now_ms;
        return true;
    }
    if (now_ms < ctl->last_poll_ms || now_ms - ctl->last_poll_ms < DESK_CTL_POLL_INTERVAL_MS) {
        return false;
    }
    ctl->last_poll_ms = now_ms;
    return true;
}

void desk_ctl_before_turn(desk_app *app, desk_ctl_state *ctl) {
    if (app == NULL || ctl == NULL) return;
    if (ctl->has_settings != 0u && desk_ctl_poll_due(ctl)) {
        desk_ctl_settings_load(app, ctl, false);
    }
    desk_ctl_landmarks_take_back(app, ctl);
    if (ctl->settings_dirty_apply != 0u) {
        desk_ctl_apply_next_setting(app, ctl);
    }
    if (ctl->has_spool != 0u) {
        desk_ctl_process_spool(app, ctl);
    }
}

void desk_ctl_after_turn(desk_app *app, desk_ctl_state *ctl) {
    if (app == NULL || ctl == NULL) return;
    if (ctl->has_spool != 0u) {
        desk_ctl_finish_spool(app, ctl);
    }
    if (ctl->has_status != 0u) {
        desk_ctl_maybe_write_status(app, ctl, false);
    }
}
