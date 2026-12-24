#include <string.h>

#include "apps/desk/pages/desk_pages.h"
#include "lib/fmt/deskplan/address/deskaddress.h"
#include "lib/fmt/sha256/sha256.h"

_Static_assert(DESKPLAN_STEPS_MAX == WORK_PAGE_STEPS_MAX, "every step of a plan has its place");
_Static_assert(DESKPLAN_SCREENS_MAX == WORK_PAGE_SCREENS_MAX, "every screen of a plan has its place");
_Static_assert(DESKPLAN_CONTROLS_MAX == WORK_PAGE_CONTROLS_MAX, "every control of a plan has its place");
_Static_assert(DESKPLAN_WAIT_MAX == WORK_PAGE_WAIT_MAX_MS, "a step waits as long as its plan may say");
_Static_assert((uint32_t)DESKPLAN_JOB_COUNT == (uint32_t)WORK_PAGE_JOB_MAX, "every job has its number");
_Static_assert((uint32_t)DESKPLAN_STEP_KIND_COUNT == (uint32_t)WORK_PAGE_STEP_MAX, "every kind of step has its number");

static bool desk_pages_refuse(desk_pages_error *error, desk_pages_error found) {
    *error = found;
    return false;
}

static bool desk_pages_parse(desk_pages_plan *out, core_str_t plan_text, core_str_t site_text, desk_pages_error *error) {
    deskplan_error_t in_plan = {.reason = DESKPLAN_OK};
    desksite_error_t in_site = {.reason = DESKSITE_OK};
    desksite_finding_t finding = {.reason = DESKSITE_OK};
    if (deskplan_parse(plan_text, &out->plan, &in_plan) != DESKPLAN_OK) {
        return desk_pages_refuse(error, (desk_pages_error){DESK_PAGES_PLAN_REFUSED, in_plan.reason, in_plan.line});
    }
    if (desksite_parse(site_text, &out->site, &in_site) != DESKSITE_OK) {
        return desk_pages_refuse(error, (desk_pages_error){DESK_PAGES_SITE_REFUSED, in_site.reason, in_site.line});
    }
    if (desksite_check_plan(&out->site, &out->plan, &finding) != DESKSITE_OK) {
        return desk_pages_refuse(error, (desk_pages_error){DESK_PAGES_NOT_OF_SITE, finding.reason, 0u});
    }
    return true;
}

static bool desk_pages_screens_ok(const deskplan_t *plan, desk_pages_error *error) {
    uint8_t screen = 0;
    for (uint32_t idx = 0; idx < plan->step_count; idx++) {
        screen = plan->steps[idx].kind == DESKPLAN_STEP_OPEN ? plan->steps[idx].target : screen;
        if (plan->screens[screen].control_count == 0u) {
            return desk_pages_refuse(error, (desk_pages_error){DESK_PAGES_EMPTY_SCREEN, idx + 1u, 0u});
        }
    }
    return true;
}

bool desk_pages_load(desk_pages_plan *out, core_str_t plan_text, core_str_t site_text, desk_pages_error *error) {
    memset(out, 0, sizeof *out);
    *error = (desk_pages_error){DESK_PAGES_GOOD, 0u, 0u};
    if (!desk_pages_parse(out, plan_text, site_text, error) || !desk_pages_screens_ok(&out->plan, error)) {
        return false;
    }
    desk_pages_error order = desk_pages_order(&out->plan);
    if (order.where != DESK_PAGES_GOOD) {
        return desk_pages_refuse(error, order);
    }
    if (!sha256_of(plan_text.ptr, plan_text.len, out->plan_hash) || !sha256_of(site_text.ptr, site_text.len, out->site_hash)) {
        return desk_pages_refuse(error, (desk_pages_error){DESK_PAGES_NO_HASH, 0u, 0u});
    }
    out->ready = true;
    return true;
}

static bool desk_pages_all_test(const deskplan_host_t *hosts, uint32_t count) {
    for (uint32_t idx = 0; idx < count; idx++) {
        if (!deskaddress_is_test_host((core_str_t){hosts[idx].pattern, hosts[idx].len})) {
            return false;
        }
    }
    return true;
}

bool desk_pages_own_test(const desk_pages_plan *loaded) {
    const deskplan_t *plan = &loaded->plan;
    if (!loaded->ready || plan->host_count == 0u || loaded->site.host_count == 0u) {
        return false;
    }
    for (uint32_t idx = 0; idx < loaded->site.host_count; idx++) {
        if (!deskaddress_is_test_host((core_str_t){loaded->site.hosts[idx].name, loaded->site.hosts[idx].len})) {
            return false;
        }
    }
    return deskaddress_is_test_host((core_str_t){plan->start.host, plan->start.host_len}) &&
           desk_pages_all_test(plan->hosts, plan->host_count) && desk_pages_all_test(plan->frame_hosts, plan->frame_host_count);
}

static work_page_step desk_pages_step(const deskplan_step_t *from, uint8_t screen) {
    work_page_step step = {.wait_ms = from->wait_ms, .kind = from->kind, .screen = screen};
    step.kind++;
    if (from->kind != DESKPLAN_STEP_OPEN && from->kind != DESKPLAN_STEP_KEY && from->kind != DESKPLAN_STEP_WAIT) {
        step.control = from->target;
    }
    if (from->kind == DESKPLAN_STEP_TYPE) {
        step.field = from->arg;
        step.field++;
    }
    return step;
}

static void desk_pages_fill_header(const desk_pages_plan *loaded, work_page_plan_loaded *header) {
    memcpy(header->plan_hash, loaded->plan_hash, sizeof header->plan_hash);
    memcpy(header->site_hash, loaded->site_hash, sizeof header->site_hash);
    header->step_count = loaded->plan.step_count;
    header->screen_count = loaded->plan.screen_count;
    header->job = loaded->plan.job;
    header->job++;
    header->own_test = desk_pages_own_test(loaded) ? 1u : 0u;
    for (uint32_t idx = 0; idx < loaded->plan.screen_count; idx++) {
        header->screen_controls[idx] = loaded->plan.screens[idx].control_count;
    }
}

uint32_t desk_pages_event(const desk_pages_plan *loaded, unsigned char bytes[DESK_PAGES_EVENT_MOST]) {
    work_page_plan_loaded header = {.reserved = {0}};
    uint8_t screen = 0;
    if (!loaded->ready) {
        return 0u;
    }
    desk_pages_fill_header(loaded, &header);
    memcpy(bytes, &header, sizeof header);
    for (uint32_t idx = 0; idx < loaded->plan.step_count; idx++) {
        const deskplan_step_t *from = &loaded->plan.steps[idx];
        screen = from->kind == DESKPLAN_STEP_OPEN ? from->target : screen;
        work_page_step step = desk_pages_step(from, screen);
        memcpy(bytes + sizeof header + (size_t)idx * sizeof step, &step, sizeof step);
    }
    return WORK_PAGE_PLAN_LOADED_BYTES + (uint32_t)loaded->plan.step_count * WORK_PAGE_STEP_BYTES;
}
