#include "lib/view/screendoc/compute/src/screendoc_compute_internal.h"

static const struct {
    uint32_t type;
    uint8_t reserved[4];
    const char *say;
} target_raw[] = {
    {.type = COMPUTE_NUMBER, .say = "shows a bare number of the data. Put the function formatNumber around it."},
    {.type = COMPUTE_PLAIN, .say = "shows a bare number. Write it as text."},
    {.type = COMPUTE_MONEY, .say = "shows bare cents. Put the function formatMinorUnits around them."},
    {.type = COMPUTE_DAY, .say = "shows a bare day. Put the function formatDate around it."},
    {.type = COMPUTE_MOMENT, .say = "shows a bare day and time. Put the function formatDate around it."},
    {.type = COMPUTE_STATE, .say = "shows a bare state. Give it words with the function juiPick."},
    {.type = COMPUTE_SWITCH, .say = "shows a bare yes or no. Give it words with the function juiChoose."},
    {.type = COMPUTE_SURE, .say = "shows a bare yes or no. Give it words with the function juiChoose."},
    {.type = COMPUTE_LINK, .say = "a link is not shown as text. A button takes it: _go."},
    {.type = COMPUTE_LIST, .say = "is given a list, not a value. A list goes into children: {\"path\":\"...\",\"componentId\":\"...\"}."},
};

void compute_bare(const compute_job *job, const compute_node *node) {
    if (node->type == COMPUTE_SWITCH && node->field != NULL && node->field->fact == NULL) return;
    for (uint32_t index = 0; index < sizeof target_raw / sizeof *target_raw; index++) {
        if (target_raw[index].type == node->type) compute_tell(job, target_raw[index].say);
    }
}

bool screendoc_compute_room(screendoc *doc, core_arena_t *arena) {
    doc->compute = core_arena_alloc(arena, sizeof *doc->compute, _Alignof(screendoc_compute));
    return doc->compute != NULL;
}

bool screendoc_compute_begin(screendoc_judge *judge, core_arena_t *arena) {
    if (screendoc_compute_room(judge->doc, arena)) return true;
    screendoc_say(judge, screendoc_at("screen"), "holds too many values, or lists inside lists too deep. Take parts out.");
    return false;
}

static uint32_t target_type(const compute_job *job, const json_value_t *given) {
    return compute_tree(job, given) ? compute_judge(job) : (uint32_t)COMPUTE_BROKEN;
}

static compute_job target_job(const screendoc_spot *spot) {
    return (compute_job){.spot = spot, .work = spot->judge->doc->compute};
}

void screendoc_words(const screendoc_spot *spot, const json_value_t *given) {
    compute_job job = target_job(spot);
    if (target_type(&job, given) != COMPUTE_BROKEN) compute_bare(&job, &job.work->nodes[0]);
}

void screendoc_day(const screendoc_spot *spot, const json_value_t *given) {
    compute_job job = target_job(spot);
    if (json_type(given) != JSON_OBJECT) {
        screendoc_say(spot->judge, spot->where, "must be a path to a column, {\"@path\":\"...\"}, never fixed text.");
        return;
    }
    uint32_t type = target_type(&job, given);
    bool words = type == COMPUTE_TEXT && job.work->nodes[0].kind == COMPUTE_NODE_PATH;
    if (type == COMPUTE_BROKEN || type == COMPUTE_DAY || words) return;
    screendoc_say(spot->judge, spot->where, "takes a day of the data as it is, without a function that writes it.");
}

void screendoc_shown_when(const screendoc_spot *spot, const json_value_t *given) {
    compute_job job = target_job(spot);
    if (json_type(given) != JSON_OBJECT) {
        screendoc_say(spot->judge, spot->where, "is a yes or no of the data or of a function. What always stands there needs no such setting.");
        return;
    }
    uint32_t type = target_type(&job, given);
    if (type == COMPUTE_BROKEN || (type & COMPUTE_EITHER) != 0) return;
    screendoc_say(spot->judge, spot->where, "needs a yes or no: a switch of the row, a comparison such as juiGreater, or required.");
}

static bool target_given(const compute_node *node, const compute_node *around) {
    static const char *const results[] = {"then", "else", "unknown", "otherwise"};
    core_str_t function = core_str_from_cstr(around->function == NULL ? "" : around->function->name);
    if (around->kind == COMPUTE_NODE_CASES) return true;
    if (core_str_eq(node->name, core_str_from_cstr("from"))) return core_str_eq(function, core_str_from_cstr("juiPick"));
    if (!core_str_eq(function, core_str_from_cstr("juiPick")) && !core_str_eq(function, core_str_from_cstr("juiChoose"))) return false;
    for (uint32_t index = 0; index < sizeof results / sizeof *results; index++) {
        if (core_str_eq(node->name, core_str_from_cstr(results[index]))) return true;
    }
    return false;
}

static bool target_opens(const compute_node *node) {
    if (node->kind == COMPUTE_NODE_CASES) return true;
    if (node->kind != COMPUTE_NODE_CALL) return false;
    core_str_t name = core_str_from_cstr(node->function->name);
    return core_str_eq(name, core_str_from_cstr("juiPick")) || core_str_eq(name, core_str_from_cstr("juiChoose"));
}

static bool target_named(const compute_node *node, const screendoc_names *choices, bool first) {
    if (node->kind != COMPUTE_NODE_TEXT) return false;
    return (!first && node->text.len == 0) || screendoc_names_have(choices, node->text);
}

void screendoc_chosen(const screendoc_spot *spot, const screendoc_setting *setting, const json_value_t *given) {
    compute_job job = target_job(spot);
    screendoc_names choices = screendoc_names_text(setting->choices, setting->choice_count);
    if (target_type(&job, given) == COMPUTE_BROKEN) return;
    for (uint32_t index = 0; index < job.work->count; index++) {
        compute_node *node = &job.work->nodes[index];
        const compute_node *around = &job.work->nodes[node->parent];
        node->leaf = index == 0 || (around->leaf && target_given(node, around));
        if (!node->leaf || target_opens(node) || target_named(node, &choices, index == 0)) continue;
        screendoc_refuse(spot->judge, spot->where,
                         &(screendoc_reason){.before = "is chosen by name: each result of juiChoose or juiPick is written in the screen. Possible: ",
                                             .after = "", .names = choices});
        return;
    }
}
