#include "apps/club/clubd/clubd_page_switches.h"

#include <string.h>

#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "lib/view/pageswitch/pageswitch.h"

static const char *const switch_press_names[CLUBD_PRESS_COUNT] = {"knowhow", "posting", "notifications", "money", "screens", "sales"};
static const char *const switch_press_pages[CLUBD_PRESS_COUNT] = {"knowhow", "posts", NULL, NULL, NULL, NULL};

static bool switch_said(bool understood, const pageswitch_result *result, uint64_t *bits, char *bad) {
    *bits = result->bits;
    if (understood) return true;
    memcpy(bad, result->bad, result->bad_len);
    bad[result->bad_len] = '\0';
    return false;
}

bool clubd_switch_off(core_str_t line, uint64_t *bits, char *bad, size_t bad_cap) {
    pageswitch_result result;
    if (bad == NULL || bad_cap <= PAGESWITCH_BAD_BYTES) return false;
    bool understood = pageswitch_read_known(line, clubd_plan_off_names, CLUBD_PLAN_OFF_NAMES, &result);
    return switch_said(understood, &result, bits, bad);
}

static void switch_put_item(core_buf_t *out, bool *first, const char *word) {
    if (!*first) core_buf_put_str(out, core_str_from_cstr(", "));
    core_buf_put_str(out, core_str_from_cstr(word));
    *first = false;
}

void clubd_switch_off_note(uint64_t bits, core_buf_t *out) {
    const bool system_on = (bits >> CLUBD_PLAN_SYSTEM_ON & 1u) != 0;
    bool first = true;
    bool other_on = false;
    core_buf_put_str(out, core_str_from_cstr("off: "));
    for (uint32_t index = 0; index < CLUBD_PLAN_SYSTEM_ON; index++) {
        if ((bits >> index & 1u) != 0) switch_put_item(out, &first, clubd_plan_off_names[index]);
        else other_on = true;
    }
    if (!system_on) switch_put_item(out, &first, "/system");
    if (first) core_buf_put_str(out, core_str_from_cstr("none"));
    if (system_on && other_on) core_buf_put_str(out, core_str_from_cstr("; on: /system and everything else"));
    else if (system_on) core_buf_put_str(out, core_str_from_cstr("; on: /system"));
    else core_buf_put_str(out, core_str_from_cstr(other_on ? "; on: everything else" : "; on: / and /menu"));
}

bool clubd_switch_press(core_str_t line, uint64_t *bits, char *bad, size_t bad_cap) {
    pageswitch_result result;
    if (bad == NULL || bad_cap <= PAGESWITCH_BAD_BYTES) return false;
    bool understood = pageswitch_read(line, switch_press_names, CLUBD_PRESS_COUNT, &result);
    return switch_said(understood, &result, bits, bad);
}

bool clubd_switch_press_on(clubd_plan_desk *plan, uint64_t bits, clubd_press_family family) {
    uint32_t bit = (uint32_t)family;
    if (bit >= CLUBD_PRESS_COUNT || clubd_plan_page_off(plan, switch_press_pages[bit])) return false;
    return (bits & (UINT64_C(1) << bit)) != 0;
}
