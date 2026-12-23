#include "systems/posting/channels/gbp/src/gbp_parse_part.h"

static bool same_when_asked(core_str_t asked, core_str_t named) {
    return asked.len == 0 || core_str_eq(asked, named);
}

static core_str_t short_of(core_str_t number) {
    return gbp_valid_post_name(number) ? gbp_short_post_id(number) : number;
}

static bool asks_for_one_post(const gbp_parse_input *input) {
    return input->operation == CHANNELS_OP_EDIT || (input->operation == CHANNELS_OP_CHECK && input->by_name != 0);
}

static bool names_what_was_asked(const gbp_parse_input *input, core_str_t name) {
    if (!same_when_asked(input->asked->location, gbp_post_location(name))) return false;
    return !asks_for_one_post(input) || same_when_asked(short_of(input->asked->number), gbp_short_post_id(name));
}

void gbp_place_check(const gbp_parse_input *input, gbp_parsed *parsed) {
    core_str_t name = {parsed->remote_name, parsed->remote_name_bytes};
    bool is_other;
    if (input->asked == NULL) return;
    is_other = name.len > 0 && !names_what_was_asked(input, name);
    if (input->operation != CHANNELS_OP_CHECK) {
        if (is_other) gbp_verdict_init_result(input, OUTCALL_OUTCOME_BAD_ANSWER, 1, parsed);
        return;
    }
    if (parsed->result.outcome != OUTCALL_OUTCOME_OK) return;
    if (is_other || input->asked->is_moved != 0) gbp_verdict_named(input, CHANNELS_CHECK_UNSURE, parsed);
}
