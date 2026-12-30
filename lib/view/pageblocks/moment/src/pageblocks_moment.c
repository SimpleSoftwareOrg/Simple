#include "lib/view/pageblocks/moment/pageblocks_moment.h"

static bool pageblocks_moment_ended(const may_right *right, int64_t before_s, int64_t now_s) {
    if (right->until_s == 0) return false;
    bool held = before_s > 0 && before_s < right->until_s;
    bool holds = now_s > 0 && now_s < right->until_s;
    return held != holds;
}

static bool pageblocks_moment_same_right(const may_right *one, const may_right *other) {
    return one->area == other->area && one->level == other->level && one->until_s == other->until_s;
}

bool pageblocks_same_person(const may_person *before, int64_t before_s, const may_person *now, int64_t now_s) {
    if (before->person != now->person || before->flags != now->flags || before->count != now->count) return false;
    for (uint32_t index = 0; index < before->count && index < MAY_RIGHTS_MAX; index++) {
        if (!pageblocks_moment_same_right(&before->rights[index], &now->rights[index])) return false;
        if (pageblocks_moment_ended(&before->rights[index], before_s, now_s)) return false;
    }
    return true;
}
