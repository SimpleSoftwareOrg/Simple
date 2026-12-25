#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/buildwork/catalog/buildwork_read.h"
#include "lib/mod/buildwork/catalog/src/buildwork_rules.h"

enum { FOLDER = 1u << BUILDWORK_KIND_FOLDER, PARENTS = 1u << BUILDWORK_KIND_PARENTS, WHOLE = 1u << BUILDWORK_KIND_WHOLE,
       REQUIRED = 1u << BUILDWORK_KIND_REQUIRED, ANY_KIND = FOLDER | PARENTS | WHOLE | REQUIRED };

enum { LOOK = 1u << BUILDWORK_USE_LOOK, LAND = 1u << BUILDWORK_USE_LAND };

typedef enum { AGAINST_NOTHING, AGAINST_ITS_VERSION, AGAINST_EITHER, AGAINST_ANY } against_rule;

typedef struct why_rule {
    uint8_t kinds;
    uint8_t uses;
    against_rule against;
    bool of_workspace;
    bool serves;
    bool of_night;
    bool by_list;
} why_rule;

static const why_rule rules[BUILDWORK_WHY_PERSON + 1] = {
    [BUILDWORK_WHY_FOLDERS] = {FOLDER, LOOK, AGAINST_ITS_VERSION, true, false, false, false},
    [BUILDWORK_WHY_PARENTS] = {PARENTS, LOOK, AGAINST_ITS_VERSION, true, false, false, false},
    [BUILDWORK_WHY_LATEST] = {FOLDER | PARENTS, LOOK, AGAINST_ITS_VERSION, true, false, false, false},
    [BUILDWORK_WHY_DONE] = {PARENTS, LAND, AGAINST_ITS_VERSION, true, false, false, true},
    [BUILDWORK_WHY_BEFORE] = {FOLDER | PARENTS, LOOK, AGAINST_NOTHING, false, true, false, false},
    [BUILDWORK_WHY_PROOF] = {FOLDER, LOOK, AGAINST_EITHER, true, true, false, false},
    [BUILDWORK_WHY_LANDING] = {ANY_KIND, LOOK | LAND, AGAINST_ANY, false, false, false, true},
    [BUILDWORK_WHY_NIGHT] = {WHOLE, LOOK, AGAINST_NOTHING, false, false, true, true},
    [BUILDWORK_WHY_DIFFERS] = {FOLDER, LOOK, AGAINST_NOTHING, false, true, true, false},
    [BUILDWORK_WHY_PERSON] = {ANY_KIND, LOOK | LAND, AGAINST_ANY, false, false, false, true},
};

static bool digests_sound(const buildwork_asked *asked) {
    bool named = buildwork_digest_set(asked->key) && buildwork_digest_set(asked->tree) && buildwork_digest_set(asked->question);
    return named && buildwork_digest_set(asked->required) == (asked->kind != BUILDWORK_KIND_REQUIRED);
}

static bool against_sound(const buildwork_asked *asked, against_rule rule) {
    if (rule == AGAINST_ANY) return true;
    if (asked->against == 0) return rule != AGAINST_ITS_VERSION;
    return rule != AGAINST_NOTHING && asked->against == asked->version;
}

static bool for_whom_sound(const buildwork_asked *asked, const why_rule *rule) {
    if ((asked->workspace != 0) != rule->of_workspace || (asked->workspace == 0 && asked->edit != 0)) return false;
    if ((asked->day != 0) != rule->of_night || (rule->of_night && asked->fresh == 0)) return false;
    if (asked->person != 0 && asked->why != BUILDWORK_WHY_PERSON) return false;
    return (asked->serves != 0) == (rule->serves || asked->helps != BUILDWORK_HELPS_NOBODY);
}

static bool kind_sound(const buildwork_asked *asked, const why_rule *rule) {
    if (asked->use == BUILDWORK_USE_LAND && asked->kind != BUILDWORK_KIND_PARENTS && asked->kind != BUILDWORK_KIND_WHOLE) return false;
    if (asked->use == BUILDWORK_USE_LAND && asked->kind == BUILDWORK_KIND_PARENTS && asked->against == 0) return false;
    if (asked->helps == BUILDWORK_HELPS_LIST) return asked->kind == BUILDWORK_KIND_REQUIRED;
    return (rule->kinds >> asked->kind & 1u) != 0 && (rule->uses >> asked->use & 1u) != 0;
}

static bool help_sound(const buildwork_asked *asked, const why_rule *rule) {
    if (asked->part > asked->parts || (asked->parts > 1) != (asked->helps == BUILDWORK_HELPS_PART)) return false;
    if (asked->helps == BUILDWORK_HELPS_NOBODY) return true;
    if (!rule->by_list || (asked->helps == BUILDWORK_HELPS_PART && asked->use != BUILDWORK_USE_LAND)) return false;
    return !buildwork_digest_set(asked->asker) && asked->answer_to == 0 && asked->changed == 0;
}

static bool names_its_targets(const buildwork_asked *asked) {
    if (asked->helps == BUILDWORK_HELPS_PART || asked->kind == BUILDWORK_KIND_FOLDER) return true;
    return asked->kind == BUILDWORK_KIND_PARENTS && asked->why != BUILDWORK_WHY_LANDING;
}

static bool numbers_sound(const buildwork_asked *asked) {
    if ((asked->targets != 0) != names_its_targets(asked) || asked->targets % buildwork_mode_count(asked->modes) != 0) return false;
    if (asked->changed != 0 && (asked->workspace == 0 || asked->why == BUILDWORK_WHY_PROOF)) return false;
    return (asked->not_machines & 1u) == 0;
}

static bool try_sound(const buildwork_asked *asked) {
    if ((asked->try > 1) != (asked->first_try != 0)) return false;
    if (asked->first_try != 0) return asked->question_bytes == 0;
    return asked->question_bytes != 0 || asked->helps == BUILDWORK_HELPS_PART;
}

static bool codes_sound(const buildwork_asked *asked) {
    if (!buildwork_code_known(BUILDWORK_CODE_WHY, asked->why) || !buildwork_code_known(BUILDWORK_CODE_KIND, asked->kind)) return false;
    return buildwork_code_known(BUILDWORK_CODE_USE, asked->use) && (asked->modes & BUILDWORK_MODES_ALL) != 0;
}

bool buildwork_asked_sound(const buildwork_asked *asked) {
    if (!codes_sound(asked)) return false;
    const why_rule *rule = &rules[asked->why];
    if (!digests_sound(asked) || !for_whom_sound(asked, rule) || !against_sound(asked, rule->against)) return false;
    return kind_sound(asked, rule) && help_sound(asked, rule) && numbers_sound(asked) && try_sound(asked);
}
