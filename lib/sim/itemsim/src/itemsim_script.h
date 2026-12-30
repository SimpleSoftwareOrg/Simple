#ifndef LIB_SIM_ITEMSIM_SRC_ITEMSIM_SCRIPT_H
#define LIB_SIM_ITEMSIM_SRC_ITEMSIM_SCRIPT_H

#include "lib/sim/itemsim/src/itemsim_internal.h"

#define BIT(num) (1u << ((num) - 1u))

enum {
    RULE_WORK_STARTS = BIT(1),
    RULE_EXAMPLES_TEST = BIT(2),
    RULE_PERSON_APPROVES = BIT(3),
    RULE_SENDER_AND_RECEIVER = BIT(4),
    RULE_DESIGN_READ = BIT(5),
    RULE_LAST_LEVEL_FIRST = BIT(6),
    RULE_PROBLEM_GOES_UP = BIT(7),
    RULE_CHANGE_COMES_BACK = BIT(8),
    RULE_SCREEN_SEEN = BIT(9),
    RULE_SILENCE_NO_YES = BIT(10),
    RULE_SILENCE_UNDOABLE = BIT(11),
    RULE_PERSON_ORDERS = BIT(12),
    RULE_STEP_RUNS_ON = BIT(13),
    RULE_ITEM_LIMIT = BIT(14),
    RULE_TRIES = BIT(15),
    RULE_WAIT_HOLDS_NOTHING = BIT(16),
    RULE_ONE_CAUSE = BIT(17),
    RULE_WORST_ORIGIN = BIT(18),
    RULE_PRESS_FIRST = BIT(19),
    RULE_FOUR_GOALS = BIT(20),
    RULE_LIVE_FOR_ASKER = BIT(21),
    RULE_HAS_CHECK = BIT(22),
    RULE_GUARD_PROVEN = BIT(23)
};

#define OPEN_ITEM(min, key, par, cau, knd, ori, sgt, tbl, scr, nocopy) \
    .kind = ITEMSIM_FACT_ITEM_OPENED, .minute = (min), .item = (key), .parent = (par), \
     .cause = (cau), .item_kind = (knd), .origin = (ori), .sight = (sgt), \
     .table_kind = (tbl), .flag_first = (scr), .flag_second = (nocopy)
#define MOVE_ITEM(min, key, stg, tbl, grew) \
    .kind = ITEMSIM_FACT_ITEM_MOVED, .minute = (min), .item = (key), \
     .stage = (stg), .table_kind = (tbl), .flag_first = (grew)
#define STEP_START(min, key, stp, rol, plc, stg) \
    .kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = (min), .item = (key), \
     .step = (stp), .role = (rol), .place = (plc), .stage = (stg)
#define STEP_END(min, key, stp, tok, cst) \
    .kind = ITEMSIM_FACT_ITEM_STEP_ENDED, .minute = (min), .item = (key), \
     .step = (stp), .tokens = (tok), .step_costs = (cst)
#define CLOSE_ITEM(min, key, oth, how, seen) \
    .kind = ITEMSIM_FACT_ITEM_CLOSED, .minute = (min), .item = (key), \
     .other = (oth), .close_how = (how), .value = (seen)
#define ASK_OPEN(min, key, aid, knd, und, cpy, per, pap, tmo) \
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = (min), .item = (key), .ask = (aid), \
     .ask_kind = (knd), .flag_first = (und), .flag_second = (cpy), \
     .person = (per), .paper = (pap), .value = (tmo)
#define ASK_ANS(min, key, aid, ans, chc, per, own) \
    .kind = ITEMSIM_FACT_ASK_ANSWERED, .minute = (min), .item = (key), .ask = (aid), \
     .ask_answer = (ans), .value = (chc), .person = (per), .flag_first = (own)
#define ASK_SIL(min, key, aid) \
    .kind = ITEMSIM_FACT_ASK_SETTLED, .minute = (min), .item = (key), .ask = (aid)
#define CHK_PAP(min, key, rep, rls, chk, rsn, exs, res) \
    .kind = ITEMSIM_FACT_PAPER_CHECKED, .minute = (min), .item = (key), \
     .flag_first = (rep), .stage_answer = STAGETABLE_DONE, \
     .value = (rls), .extra = (chk), .tokens = (rsn), .place = (exs), .role = (res)
#define REL_ORD(min, key, cpy, oth, shr) \
    .kind = ITEMSIM_FACT_RELEASE_ORDERED, .minute = (min), .item = (key), \
     .flag_second = (cpy), .flag_third = (oth), .flag_fourth = (shr)
#define REL_END(min, key, oth) \
    .kind = ITEMSIM_FACT_RELEASE_ENDED, .minute = (min), .item = (key), .flag_third = (oth)
#define UNDONE(min, key, up) \
    .kind = ITEMSIM_FACT_ITEM_UNDONE, .minute = (min), .item = (key), .flag_first = (up)
#define ROW_CASE(num, nam, sum, end, que, run, msk, arr, pri) \
    {(num), (nam), (sum), (end), (que), (run), (msk), (arr), sizeof (arr) / sizeof (arr)[0], (pri)}

#endif
