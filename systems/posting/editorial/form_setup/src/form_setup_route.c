#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/editorial/form_setup/src/form_setup_internal.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

static const char *const REMOVE_KEYS[4] = {"kind", "route_id", "channel", "enabled"};
static const char *const FORM_KEYS[10] = {"kind",       "route_id",  "channel",        "enabled",   "parts",
                                          "date_style", "lang_two",  "text_max_chars", "image_max", "variants"};

static const char *form_setup_address(const form_setup_run *run, editorial_route_form_set *form) {
    static const form_setup_range routes = {"route_id", 1u, EDITORIAL_FORM_ROUTES_MAX};
    static const form_setup_range channels = {"channel", 1u, EDITORIAL_FORM_CHANNELS_MAX};
    uint64_t route_id = 0u;
    uint64_t channel = 0u;
    if (form_setup_number(run, &routes, &route_id) != FORM_SETUP_GIVEN ||
        !posting_values_narrow_u16(route_id, &form->route_id)) {
        return "Refused: route_id must be 1..64.\n";
    }
    if (form_setup_number(run, &channels, &channel) != FORM_SETUP_GIVEN ||
        !posting_values_narrow_u8(channel, &form->channel)) {
        return "Refused: channel must be 1..16.\n";
    }
    return NULL;
}

static const char *form_setup_switch(const form_setup_run *run, editorial_route_form_set *form) {
    const json_value_t *member = args_value(&run->args, "enabled");
    bool enabled = true;
    if (member != NULL && !json_get_bool(member, &enabled)) return "Refused: enabled must be true or false.\n";
    form->enabled = enabled ? 1u : 0u;
    return NULL;
}

static const char *form_setup_shape(form_setup_run *run, editorial_route_form_set *form) {
    const char *refusal = form_setup_address(run, form);
    if (refusal == NULL) refusal = form_setup_switch(run, form);
    if (refusal != NULL) return refusal;
    if (form->enabled == 0u) {
        return form_setup_only(run, REMOVE_KEYS, sizeof REMOVE_KEYS / sizeof REMOVE_KEYS[0])
                   ? NULL
                   : "Refused: enabled false removes the form; give only route_id and channel with it.\n";
    }
    if (!form_setup_only(run, FORM_KEYS, sizeof FORM_KEYS / sizeof FORM_KEYS[0])) {
        return "Refused: route_form takes only route_id, channel, enabled, parts, date_style, lang_two, "
               "text_max_chars, image_max and variants.\n";
    }
    return form_setup_read_form(run, form);
}

static void form_setup_answer(form_setup_run *run, const editorial_route_form_set *form) {
    posting_route_form words;
    memcpy(&words, form, sizeof words);
    core_buf_put_str(&run->sentence, core_str_from_cstr("Drafts for route "));
    core_buf_put_u64(&run->sentence, form->route_id);
    core_buf_put_str(&run->sentence, core_str_from_cstr(": "));
    if (form->enabled == 0u) {
        core_buf_put_str(&run->sentence, core_str_from_cstr("as before"));
    } else {
        form_setup_words(&run->sentence, &words, run->content->places.routes[form->route_id - 1u].lang);
    }
    core_buf_put_str(&run->sentence, core_str_from_cstr(".\n"));
}

static void form_setup_say_ahead(form_setup_run *run, const editorial_route_form_set *form) {
    posting_route_form next;
    drafting_outlook look = {.state = run->drafting, .content = run->content, .form = &next, .now_utc = run->now_us / CORE_MICROS_PER_SECOND};
    drafting_ahead ahead;
    memcpy(&next, form, sizeof next);
    ahead = drafting_look_ahead(&look);
    form_setup_ahead_words(&run->sentence, ahead.fresh, ahead.anew);
}

static bool form_setup_held(const form_setup_run *run, const editorial_route_form_set *form) {
    posting_route_form held;
    return posting_route_form_of(&run->content->places, form->route_id, form->channel, &held);
}

static const char *form_setup_route_refusal(form_setup_run *run, editorial_route_form_set *form, uint8_t *reason) {
    const char *refusal = form_setup_shape(run, form);
    if (refusal != NULL) return refusal;
    *reason = FORM_SETUP_REASON_OUT_OF_RANGE;
    if (form->enabled != 0u) refusal = form_setup_route_fits(run, form);
    if (refusal != NULL) return refusal;
    return editorial_route_form_valid(form) ? NULL : "Refused: the form's values are out of range.\n";
}

void form_setup_apply_route(form_setup_run *run) {
    editorial_route_form_set form = {.route_id = 0u};
    uint8_t reason = FORM_SETUP_REASON_BAD_ARGS;
    const char *refusal = form_setup_route_refusal(run, &form, &reason);
    if (refusal != NULL) {
        form_setup_refuse(run, reason, refusal);
        return;
    }
    if (form.enabled == 0u && !form_setup_held(run, &form)) {
        form_setup_missing(run, "Not found: that route has no form for that channel.\n");
        return;
    }
    form_setup_answer(run, &form);
    form_setup_say_ahead(run, &form);
    if (!form_setup_emit_route(run->out, &form)) return;
    form_setup_accept(run);
}
