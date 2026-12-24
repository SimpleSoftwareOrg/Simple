#include "lib/view/findlist/src/findlist_internal.h"

static const findlist_deed choose_deeds[FINDLIST_LAST] = {[FINDLIST_DO] = FINDLIST_NOTHING,
                                                          [FINDLIST_GO_TO] = FINDLIST_OPEN_SCREEN,
                                                          [FINDLIST_PANELS] = FINDLIST_OPEN_PANEL,
                                                          [FINDLIST_FOUND] = FINDLIST_OPEN_FOUND};

static findlist_choice choose_action(const findlist_action *action) {
    findlist_choice choice = {.name = action->name, .arguments = action->arguments, .deed = FINDLIST_RUN};
    if (action->can_be_undone) return choice;
    if (action->page.len == 0) return (findlist_choice){0};
    choice.name = action->page;
    choice.deed = FINDLIST_OPEN_PAGE;
    return choice;
}

findlist_choice findlist_choose(const findlist_lists *lists, core_str_t key) {
    findlist_spot spot;
    if (!findlist_fits(lists) || !findlist_look_up(lists, key, &spot)) return (findlist_choice){0};
    findlist_answer answer = findlist_ask(lists, spot);
    if (answer.right == FINDLIST_NO) return (findlist_choice){0};
    if (answer.right == FINDLIST_NOT_NOW) return (findlist_choice){.reason = answer.reason};
    if (spot.source == FINDLIST_DO) return choose_action(&lists->actions[spot.number]);
    return (findlist_choice){.name = findlist_at(lists, spot).name, .deed = choose_deeds[spot.source]};
}
