#include "systems/posting/editorial/shown_state/shown_state.h"

static goes_out_plan plan_of(const posting_columns_item *item, const shown_state_facts *facts) {
    return (goes_out_plan){.post_id = item->post_id, .due_utc = item->leaves, .channel = facts->channel};
}

static bool has_no_facts(const posting_columns_item *item, const shown_state_facts *facts) {
    return facts->goes == NULL || facts->goes->content == NULL || item->has_post_id == 0u;
}

goes_out_why shown_state_way_out(const posting_columns_item *item, const shown_state_facts *facts) {
    const goes_out_plan plan = plan_of(item, facts);
    goes_out_why why;
    if (has_no_facts(item, facts)) return GOES_OUT_BY_ITSELF;
    why = goes_out_as_things_stand(facts->goes, &plan);
    if (why != GOES_OUT_BY_ITSELF && why != GOES_OUT_LATER && why != GOES_OUT_PAUSED) return why;
    return goes_out_key_of(facts->goes, facts->channel) == GOES_OUT_KEY_MISSING ? GOES_OUT_NO_KEY : why;
}

bool shown_state_is_change(const posting_columns_item *item, const shown_state_facts *facts) {
    const goes_out_plan plan = {.post_id = item->post_id, .channel = facts->channel};
    if (facts->goes == NULL || facts->goes->content == NULL || item->has_post_id == 0u) return false;
    return goes_out_is_change(facts->goes, &plan);
}
