#include "systems/notices/foryou/notice_kinds/src/notice_kinds_internal.h"

enum {
    FIRST_LIVE_ONLY_FOR_YOU = NOTICERULE_STEP_PERSON, ACTION_LIVE_ONLY_FOR_YOU = NOTICERULE_ACTION_OPEN,
    FIRST_READY_FOR_REVIEW = NOTICERULE_STEP_PERSON, ACTION_READY_FOR_REVIEW = NOTICERULE_ACTION_OPEN,
    FIRST_EXAMPLES_TO_CONFIRM = NOTICERULE_STEP_PERSON, ACTION_EXAMPLES_TO_CONFIRM = NOTICERULE_ACTION_OPEN,
    FIRST_MOCKUPS_TO_LOOK_AT = NOTICERULE_STEP_PERSON, ACTION_MOCKUPS_TO_LOOK_AT = NOTICERULE_ACTION_OPEN,
    FIRST_PRIORITY_SET = NOTICERULE_STEP_PERSON, ACTION_PRIORITY_SET = NOTICERULE_ACTION_NONE,
    FIRST_AGENT_QUESTION = NOTICERULE_STEP_PERSON, ACTION_AGENT_QUESTION = NOTICERULE_ACTION_OPEN,
    FIRST_IRREVERSIBLE_WAITS = NOTICERULE_STEP_PERSON, ACTION_IRREVERSIBLE_WAITS = NOTICERULE_ACTION_ANSWER,
    FIRST_LIMIT_USED_TOO_FAST = NOTICERULE_STEP_PERSON, ACTION_LIMIT_USED_TOO_FAST = NOTICERULE_ACTION_ANSWER,
    FIRST_LIMIT_USED_TOO_SLOWLY = NOTICERULE_STEP_PERSON, ACTION_LIMIT_USED_TOO_SLOWLY = NOTICERULE_ACTION_ANSWER,
    FIRST_LIMIT_USED_UP = NOTICERULE_STEP_PERSON, ACTION_LIMIT_USED_UP = NOTICERULE_ACTION_NONE,
    FIRST_LIMIT_EMPTY_EARLY = NOTICERULE_STEP_LEAD, ACTION_LIMIT_EMPTY_EARLY = NOTICERULE_ACTION_ANSWER,
    FIRST_RESET_UNUSED = NOTICERULE_STEP_LEAD, ACTION_RESET_UNUSED = NOTICERULE_ACTION_ANSWER,
    FIRST_MONEY_LIMIT_REACHED = NOTICERULE_STEP_LEAD, ACTION_MONEY_LIMIT_REACHED = NOTICERULE_ACTION_ANSWER,
    FIRST_RELEASE_STOPPED = NOTICERULE_STEP_OWNERS, ACTION_RELEASE_STOPPED = NOTICERULE_ACTION_ANSWER,
    FIRST_ROLLBACK_FAILED = NOTICERULE_STEP_OWNERS, ACTION_ROLLBACK_FAILED = NOTICERULE_ACTION_ANSWER,
    FIRST_MACHINE_LOST = NOTICERULE_STEP_LEAD, ACTION_MACHINE_LOST = NOTICERULE_ACTION_LOOK,
    FIRST_SINGLE_COPY_LEFT = NOTICERULE_STEP_LEAD, ACTION_SINGLE_COPY_LEFT = NOTICERULE_ACTION_LOOK,
    FIRST_DISK_FILLS = NOTICERULE_STEP_LEAD, ACTION_DISK_FILLS = NOTICERULE_ACTION_ANSWER,
    FIRST_MACHINE_HEAT = NOTICERULE_STEP_LEAD, ACTION_MACHINE_HEAT = NOTICERULE_ACTION_ANSWER,
    FIRST_DISK_WEARS_OUT = NOTICERULE_STEP_LEAD, ACTION_DISK_WEARS_OUT = NOTICERULE_ACTION_ANSWER,
    FIRST_BUILD_SLOWER = NOTICERULE_STEP_LEAD, ACTION_BUILD_SLOWER = NOTICERULE_ACTION_LOOK,
    FIRST_MACHINE_DOUBTED = NOTICERULE_STEP_LEAD, ACTION_MACHINE_DOUBTED = NOTICERULE_ACTION_LOOK,
    FIRST_CAPACITY_SHORT = NOTICERULE_STEP_LEAD, ACTION_CAPACITY_SHORT = NOTICERULE_ACTION_LOOK,
    FIRST_PIECE_OVER_PRICE = NOTICERULE_STEP_LEAD, ACTION_PIECE_OVER_PRICE = NOTICERULE_ACTION_ANSWER,
    FIRST_USAGE_PROPOSAL = NOTICERULE_STEP_LEAD, ACTION_USAGE_PROPOSAL = NOTICERULE_ACTION_ANSWER,
    FIRST_ACT_UNKNOWN_END = NOTICERULE_STEP_LEAD, ACTION_ACT_UNKNOWN_END = NOTICERULE_ACTION_ANSWER,
    FIRST_NOTHING_LANDS = NOTICERULE_STEP_LEAD, ACTION_NOTHING_LANDS = NOTICERULE_ACTION_LOOK,
    FIRST_EVENT_SET_ASIDE = NOTICERULE_STEP_LEAD, ACTION_EVENT_SET_ASIDE = NOTICERULE_ACTION_ANSWER,
    FIRST_KEY_MISUSED = NOTICERULE_STEP_OWNERS, ACTION_KEY_MISUSED = NOTICERULE_ACTION_LOOK,
    FIRST_KEY_TO_REPLACE = NOTICERULE_STEP_LEAD, ACTION_KEY_TO_REPLACE = NOTICERULE_ACTION_ANSWER,
    FIRST_SERVER_SILENT = NOTICERULE_STEP_OWNERS, ACTION_SERVER_SILENT = NOTICERULE_ACTION_LOOK,
    FIRST_COPY_TOO_OLD = NOTICERULE_STEP_LEAD, ACTION_COPY_TOO_OLD = NOTICERULE_ACTION_LOOK,
    FIRST_COMMAND_STUCK = NOTICERULE_STEP_AGENT, ACTION_COMMAND_STUCK = NOTICERULE_ACTION_ANSWER,
    FIRST_ASKS_SAME_AGAIN = NOTICERULE_STEP_AGENT, ACTION_ASKS_SAME_AGAIN = NOTICERULE_ACTION_ANSWER,
    FIRST_DONE = NOTICERULE_STEP_PERSON, ACTION_DONE = NOTICERULE_ACTION_NONE,
    FIRST_WENT_LIVE = NOTICERULE_STEP_PERSON, ACTION_WENT_LIVE = NOTICERULE_ACTION_NONE,
    FIRST_FAILED_HANDLED = NOTICERULE_STEP_OWNERS, ACTION_FAILED_HANDLED = NOTICERULE_ACTION_NONE,
    FIRST_EXPLORER_FIND = NOTICERULE_STEP_OWNERS, ACTION_EXPLORER_FIND = NOTICERULE_ACTION_NONE,
    FIRST_ODDITY_INVESTIGATED = NOTICERULE_STEP_OWNERS, ACTION_ODDITY_INVESTIGATED = NOTICERULE_ACTION_NONE,
    FIRST_WATCHER_SILENT = NOTICERULE_STEP_LEAD, ACTION_WATCHER_SILENT = NOTICERULE_ACTION_LOOK,
    FIRST_LIST_FULL = NOTICERULE_STEP_LEAD, ACTION_LIST_FULL = NOTICERULE_ACTION_LOOK,
    FIRST_KIND_OFTEN_WRONG = NOTICERULE_STEP_LEAD, ACTION_KIND_OFTEN_WRONG = NOTICERULE_ACTION_ANSWER,
    FIRST_TOO_MANY_SOUNDS = NOTICERULE_STEP_LEAD, ACTION_TOO_MANY_SOUNDS = NOTICERULE_ACTION_ANSWER,
    FIRST_NO_PHONE_WAY = NOTICERULE_STEP_LEAD, ACTION_NO_PHONE_WAY = NOTICERULE_ACTION_LOOK,
    FIRST_TOO_MUCH_TIME = NOTICERULE_STEP_LEAD, ACTION_TOO_MUCH_TIME = NOTICERULE_ACTION_ANSWER,
};

static const char silence_live_only_for_you[] = "Nobody else gets it. It stays here until you answer.";
static const char silence_ready_for_review[] = "It stays here until you answer.";
static const char silence_examples_to_confirm[] = "After one day the work goes on and the examples stay marked \"not confirmed\".";
static const char silence_mockups_to_look_at[] =
    "After one day the first proposal is built and marked \"nobody has looked\"; the report has it under \"decided without you\".";
static const char silence_priority_set[] = "The priority stays as the agent set it unless you change it.";
static const char silence_agent_question[] = "The question itself says what happens without an answer, and when.";
static const char silence_irreversible_waits[] = "Nothing happens. It stays here until a person decides with a touch.";
static const char silence_limit_used_too_fast[] = "At the end of the wait the account is slowed down, as proposed.";
static const char silence_limit_used_too_slowly[] = "At the end of the wait the proposed answer is taken. Without one the unused share stays free.";
static const char silence_limit_used_up[] = "Work waits or moves elsewhere. It goes on when the account answers again.";
static const char silence_limit_empty_early[] = "At the end of the wait the proposed answer is taken. Without one the work waits for the reset.";
static const char silence_reset_unused[] = "The granted reset ends unused.";
static const char silence_money_limit_reached[] = "Spending stays stopped. Silence never raises a money limit.";
static const char silence_release_stopped[] = "The release stays stopped until an owner answers.";
static const char silence_rollback_failed[] = "The failed change stays in place until an owner acts.";
static const char silence_machine_lost[] = "Work runs on other machines while this one stays absent.";
static const char silence_single_copy_left[] = "Only one copy stays available until another copy is back.";
static const char silence_disk_fills[] = "The disk keeps filling and jobs there may fail.";
static const char silence_machine_heat[] = "The machine keeps running hot and may slow down or stop.";
static const char silence_disk_wears_out[] = "The worn disk stays in use and may fail without warning.";
static const char silence_build_slower[] = "Builds keep taking longer until someone looks into it.";
static const char silence_machine_doubted[] = "Results from this machine stay doubted until it is checked.";
static const char silence_capacity_short[] = "Planned work may wait once machines fill up.";
static const char silence_piece_over_price[] = "It waits here. Silence never approves a new price.";
static const char silence_usage_proposal[] = "The proposal is not applied. Silence never says yes to it.";
static const char silence_act_unknown_end[] = "Nothing is retried by itself. It stays here until answered.";
static const char silence_nothing_lands[] = "Waiting work stays queued until landings resume.";
static const char silence_event_set_aside[] = "The event stays set aside and is not run again by itself.";
static const char silence_key_misused[] = "The alert stays open until an owner checks the key.";
static const char silence_key_to_replace[] = "The old key stays in use. Silence never replaces it.";
static const char silence_server_silent[] = "The server remains unreachable until an owner restores it.";
static const char silence_copy_too_old[] = "The copy falls further behind until syncing resumes.";
static const char silence_command_stuck[] = "At the end of the wait the proposed answer is taken. Without one the command keeps running.";
static const char silence_asks_same_again[] = "At the end of the wait the proposed answer is taken. Without one the run keeps asking the same.";
static const char silence_done[] = "Nothing is needed. The finished work stays in the list.";
static const char silence_went_live[] = "Nothing is needed. The change is live for everyone.";
static const char silence_failed_handled[] = "Nothing is needed. The planned fix continues on its own.";
static const char silence_explorer_find[] = "Nothing is needed. The find stays in the report.";
static const char silence_oddity_investigated[] = "Nothing is needed. The check continues on its own.";
static const char silence_watcher_silent[] = "Checks from that watcher stay unknown until it reports.";
static const char silence_list_full[] = "New notices may be refused until space is freed.";
static const char silence_kind_often_wrong[] = "The kind stays held at the lead until it is repaired.";
static const char silence_too_many_sounds[] = "Extra sounds keep joining messages until the rule is fixed.";
static const char silence_no_phone_way[] = "That person gets no phone messages until one is set up.";
static const char silence_too_much_time[] = "The time spent stays above target until the load drops.";

_Static_assert(FIRST_LIVE_ONLY_FOR_YOU >= 1 && FIRST_LIVE_ONLY_FOR_YOU <= 4 && ACTION_LIVE_ONLY_FOR_YOU >= 1 && ACTION_LIVE_ONLY_FOR_YOU <= 4 &&
               sizeof silence_live_only_for_you > 1 && sizeof silence_live_only_for_you - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 1");
_Static_assert(FIRST_READY_FOR_REVIEW >= 1 && FIRST_READY_FOR_REVIEW <= 4 && ACTION_READY_FOR_REVIEW >= 1 && ACTION_READY_FOR_REVIEW <= 4 &&
               sizeof silence_ready_for_review > 1 && sizeof silence_ready_for_review - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 2");
_Static_assert(FIRST_EXAMPLES_TO_CONFIRM >= 1 && FIRST_EXAMPLES_TO_CONFIRM <= 4 && ACTION_EXAMPLES_TO_CONFIRM >= 1 && ACTION_EXAMPLES_TO_CONFIRM <= 4 &&
               sizeof silence_examples_to_confirm > 1 && sizeof silence_examples_to_confirm - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 3");
_Static_assert(FIRST_MOCKUPS_TO_LOOK_AT >= 1 && FIRST_MOCKUPS_TO_LOOK_AT <= 4 && ACTION_MOCKUPS_TO_LOOK_AT >= 1 && ACTION_MOCKUPS_TO_LOOK_AT <= 4 &&
               sizeof silence_mockups_to_look_at > 1 && sizeof silence_mockups_to_look_at - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 4");
_Static_assert(FIRST_PRIORITY_SET >= 1 && FIRST_PRIORITY_SET <= 4 && ACTION_PRIORITY_SET >= 1 && ACTION_PRIORITY_SET <= 4 &&
               sizeof silence_priority_set > 1 && sizeof silence_priority_set - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 5");
_Static_assert(FIRST_AGENT_QUESTION >= 1 && FIRST_AGENT_QUESTION <= 4 && ACTION_AGENT_QUESTION >= 1 && ACTION_AGENT_QUESTION <= 4 &&
               sizeof silence_agent_question > 1 && sizeof silence_agent_question - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 6");
_Static_assert(FIRST_IRREVERSIBLE_WAITS >= 1 && FIRST_IRREVERSIBLE_WAITS <= 4 && ACTION_IRREVERSIBLE_WAITS >= 1 && ACTION_IRREVERSIBLE_WAITS <= 4 &&
               sizeof silence_irreversible_waits > 1 && sizeof silence_irreversible_waits - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 7");
_Static_assert(FIRST_LIMIT_USED_TOO_FAST >= 1 && FIRST_LIMIT_USED_TOO_FAST <= 4 && ACTION_LIMIT_USED_TOO_FAST >= 1 && ACTION_LIMIT_USED_TOO_FAST <= 4 &&
               sizeof silence_limit_used_too_fast > 1 && sizeof silence_limit_used_too_fast - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 10");
_Static_assert(FIRST_LIMIT_USED_TOO_SLOWLY >= 1 && FIRST_LIMIT_USED_TOO_SLOWLY <= 4 && ACTION_LIMIT_USED_TOO_SLOWLY >= 1 && ACTION_LIMIT_USED_TOO_SLOWLY <= 4 &&
               sizeof silence_limit_used_too_slowly > 1 && sizeof silence_limit_used_too_slowly - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 11");
_Static_assert(FIRST_LIMIT_USED_UP >= 1 && FIRST_LIMIT_USED_UP <= 4 && ACTION_LIMIT_USED_UP >= 1 && ACTION_LIMIT_USED_UP <= 4 &&
               sizeof silence_limit_used_up > 1 && sizeof silence_limit_used_up - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 12");
_Static_assert(FIRST_LIMIT_EMPTY_EARLY >= 1 && FIRST_LIMIT_EMPTY_EARLY <= 4 && ACTION_LIMIT_EMPTY_EARLY >= 1 && ACTION_LIMIT_EMPTY_EARLY <= 4 &&
               sizeof silence_limit_empty_early > 1 && sizeof silence_limit_empty_early - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 13");
_Static_assert(FIRST_RESET_UNUSED >= 1 && FIRST_RESET_UNUSED <= 4 && ACTION_RESET_UNUSED >= 1 && ACTION_RESET_UNUSED <= 4 &&
               sizeof silence_reset_unused > 1 && sizeof silence_reset_unused - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 14");
_Static_assert(FIRST_MONEY_LIMIT_REACHED >= 1 && FIRST_MONEY_LIMIT_REACHED <= 4 && ACTION_MONEY_LIMIT_REACHED >= 1 && ACTION_MONEY_LIMIT_REACHED <= 4 &&
               sizeof silence_money_limit_reached > 1 && sizeof silence_money_limit_reached - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 15");
_Static_assert(FIRST_RELEASE_STOPPED >= 1 && FIRST_RELEASE_STOPPED <= 4 && ACTION_RELEASE_STOPPED >= 1 && ACTION_RELEASE_STOPPED <= 4 &&
               sizeof silence_release_stopped > 1 && sizeof silence_release_stopped - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 18");
_Static_assert(FIRST_ROLLBACK_FAILED >= 1 && FIRST_ROLLBACK_FAILED <= 4 && ACTION_ROLLBACK_FAILED >= 1 && ACTION_ROLLBACK_FAILED <= 4 &&
               sizeof silence_rollback_failed > 1 && sizeof silence_rollback_failed - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 19");
_Static_assert(FIRST_MACHINE_LOST >= 1 && FIRST_MACHINE_LOST <= 4 && ACTION_MACHINE_LOST >= 1 && ACTION_MACHINE_LOST <= 4 &&
               sizeof silence_machine_lost > 1 && sizeof silence_machine_lost - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 20");
_Static_assert(FIRST_SINGLE_COPY_LEFT >= 1 && FIRST_SINGLE_COPY_LEFT <= 4 && ACTION_SINGLE_COPY_LEFT >= 1 && ACTION_SINGLE_COPY_LEFT <= 4 &&
               sizeof silence_single_copy_left > 1 && sizeof silence_single_copy_left - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 21");
_Static_assert(FIRST_DISK_FILLS >= 1 && FIRST_DISK_FILLS <= 4 && ACTION_DISK_FILLS >= 1 && ACTION_DISK_FILLS <= 4 &&
               sizeof silence_disk_fills > 1 && sizeof silence_disk_fills - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 22");
_Static_assert(FIRST_MACHINE_HEAT >= 1 && FIRST_MACHINE_HEAT <= 4 && ACTION_MACHINE_HEAT >= 1 && ACTION_MACHINE_HEAT <= 4 &&
               sizeof silence_machine_heat > 1 && sizeof silence_machine_heat - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 23");
_Static_assert(FIRST_DISK_WEARS_OUT >= 1 && FIRST_DISK_WEARS_OUT <= 4 && ACTION_DISK_WEARS_OUT >= 1 && ACTION_DISK_WEARS_OUT <= 4 &&
               sizeof silence_disk_wears_out > 1 && sizeof silence_disk_wears_out - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 24");
_Static_assert(FIRST_BUILD_SLOWER >= 1 && FIRST_BUILD_SLOWER <= 4 && ACTION_BUILD_SLOWER >= 1 && ACTION_BUILD_SLOWER <= 4 &&
               sizeof silence_build_slower > 1 && sizeof silence_build_slower - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 25");
_Static_assert(FIRST_MACHINE_DOUBTED >= 1 && FIRST_MACHINE_DOUBTED <= 4 && ACTION_MACHINE_DOUBTED >= 1 && ACTION_MACHINE_DOUBTED <= 4 &&
               sizeof silence_machine_doubted > 1 && sizeof silence_machine_doubted - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 26");
_Static_assert(FIRST_CAPACITY_SHORT >= 1 && FIRST_CAPACITY_SHORT <= 4 && ACTION_CAPACITY_SHORT >= 1 && ACTION_CAPACITY_SHORT <= 4 &&
               sizeof silence_capacity_short > 1 && sizeof silence_capacity_short - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 27");
_Static_assert(FIRST_PIECE_OVER_PRICE >= 1 && FIRST_PIECE_OVER_PRICE <= 4 && ACTION_PIECE_OVER_PRICE >= 1 && ACTION_PIECE_OVER_PRICE <= 4 &&
               sizeof silence_piece_over_price > 1 && sizeof silence_piece_over_price - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 28");
_Static_assert(FIRST_USAGE_PROPOSAL >= 1 && FIRST_USAGE_PROPOSAL <= 4 && ACTION_USAGE_PROPOSAL >= 1 && ACTION_USAGE_PROPOSAL <= 4 &&
               sizeof silence_usage_proposal > 1 && sizeof silence_usage_proposal - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 29");
_Static_assert(FIRST_ACT_UNKNOWN_END >= 1 && FIRST_ACT_UNKNOWN_END <= 4 && ACTION_ACT_UNKNOWN_END >= 1 && ACTION_ACT_UNKNOWN_END <= 4 &&
               sizeof silence_act_unknown_end > 1 && sizeof silence_act_unknown_end - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 30");
_Static_assert(FIRST_NOTHING_LANDS >= 1 && FIRST_NOTHING_LANDS <= 4 && ACTION_NOTHING_LANDS >= 1 && ACTION_NOTHING_LANDS <= 4 &&
               sizeof silence_nothing_lands > 1 && sizeof silence_nothing_lands - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 31");
_Static_assert(FIRST_EVENT_SET_ASIDE >= 1 && FIRST_EVENT_SET_ASIDE <= 4 && ACTION_EVENT_SET_ASIDE >= 1 && ACTION_EVENT_SET_ASIDE <= 4 &&
               sizeof silence_event_set_aside > 1 && sizeof silence_event_set_aside - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 32");
_Static_assert(FIRST_KEY_MISUSED >= 1 && FIRST_KEY_MISUSED <= 4 && ACTION_KEY_MISUSED >= 1 && ACTION_KEY_MISUSED <= 4 &&
               sizeof silence_key_misused > 1 && sizeof silence_key_misused - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 33");
_Static_assert(FIRST_KEY_TO_REPLACE >= 1 && FIRST_KEY_TO_REPLACE <= 4 && ACTION_KEY_TO_REPLACE >= 1 && ACTION_KEY_TO_REPLACE <= 4 &&
               sizeof silence_key_to_replace > 1 && sizeof silence_key_to_replace - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 34");
_Static_assert(FIRST_SERVER_SILENT >= 1 && FIRST_SERVER_SILENT <= 4 && ACTION_SERVER_SILENT >= 1 && ACTION_SERVER_SILENT <= 4 &&
               sizeof silence_server_silent > 1 && sizeof silence_server_silent - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 35");
_Static_assert(FIRST_COPY_TOO_OLD >= 1 && FIRST_COPY_TOO_OLD <= 4 && ACTION_COPY_TOO_OLD >= 1 && ACTION_COPY_TOO_OLD <= 4 &&
               sizeof silence_copy_too_old > 1 && sizeof silence_copy_too_old - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 36");
_Static_assert(FIRST_COMMAND_STUCK >= 1 && FIRST_COMMAND_STUCK <= 4 && ACTION_COMMAND_STUCK >= 1 && ACTION_COMMAND_STUCK <= 4 &&
               sizeof silence_command_stuck > 1 && sizeof silence_command_stuck - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 37");
_Static_assert(FIRST_ASKS_SAME_AGAIN >= 1 && FIRST_ASKS_SAME_AGAIN <= 4 && ACTION_ASKS_SAME_AGAIN >= 1 && ACTION_ASKS_SAME_AGAIN <= 4 &&
               sizeof silence_asks_same_again > 1 && sizeof silence_asks_same_again - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 38");
_Static_assert(FIRST_DONE >= 1 && FIRST_DONE <= 4 && ACTION_DONE >= 1 && ACTION_DONE <= 4 &&
               sizeof silence_done > 1 && sizeof silence_done - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 40");
_Static_assert(FIRST_WENT_LIVE >= 1 && FIRST_WENT_LIVE <= 4 && ACTION_WENT_LIVE >= 1 && ACTION_WENT_LIVE <= 4 &&
               sizeof silence_went_live > 1 && sizeof silence_went_live - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 41");
_Static_assert(FIRST_FAILED_HANDLED >= 1 && FIRST_FAILED_HANDLED <= 4 && ACTION_FAILED_HANDLED >= 1 && ACTION_FAILED_HANDLED <= 4 &&
               sizeof silence_failed_handled > 1 && sizeof silence_failed_handled - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 42");
_Static_assert(FIRST_EXPLORER_FIND >= 1 && FIRST_EXPLORER_FIND <= 4 && ACTION_EXPLORER_FIND >= 1 && ACTION_EXPLORER_FIND <= 4 &&
               sizeof silence_explorer_find > 1 && sizeof silence_explorer_find - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 43");
_Static_assert(FIRST_ODDITY_INVESTIGATED >= 1 && FIRST_ODDITY_INVESTIGATED <= 4 && ACTION_ODDITY_INVESTIGATED >= 1 && ACTION_ODDITY_INVESTIGATED <= 4 &&
               sizeof silence_oddity_investigated > 1 && sizeof silence_oddity_investigated - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 44");
_Static_assert(FIRST_WATCHER_SILENT >= 1 && FIRST_WATCHER_SILENT <= 4 && ACTION_WATCHER_SILENT >= 1 && ACTION_WATCHER_SILENT <= 4 &&
               sizeof silence_watcher_silent > 1 && sizeof silence_watcher_silent - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 45");
_Static_assert(FIRST_LIST_FULL >= 1 && FIRST_LIST_FULL <= 4 && ACTION_LIST_FULL >= 1 && ACTION_LIST_FULL <= 4 &&
               sizeof silence_list_full > 1 && sizeof silence_list_full - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 46");
_Static_assert(FIRST_KIND_OFTEN_WRONG >= 1 && FIRST_KIND_OFTEN_WRONG <= 4 && ACTION_KIND_OFTEN_WRONG >= 1 && ACTION_KIND_OFTEN_WRONG <= 4 &&
               sizeof silence_kind_often_wrong > 1 && sizeof silence_kind_often_wrong - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 47");
_Static_assert(FIRST_TOO_MANY_SOUNDS >= 1 && FIRST_TOO_MANY_SOUNDS <= 4 && ACTION_TOO_MANY_SOUNDS >= 1 && ACTION_TOO_MANY_SOUNDS <= 4 &&
               sizeof silence_too_many_sounds > 1 && sizeof silence_too_many_sounds - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 48");
_Static_assert(FIRST_NO_PHONE_WAY >= 1 && FIRST_NO_PHONE_WAY <= 4 && ACTION_NO_PHONE_WAY >= 1 && ACTION_NO_PHONE_WAY <= 4 &&
               sizeof silence_no_phone_way > 1 && sizeof silence_no_phone_way - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 49");
_Static_assert(FIRST_TOO_MUCH_TIME >= 1 && FIRST_TOO_MUCH_TIME <= 4 && ACTION_TOO_MUCH_TIME >= 1 && ACTION_TOO_MUCH_TIME <= 4 &&
               sizeof silence_too_much_time > 1 && sizeof silence_too_much_time - 1 <= NOTICE_KINDS_SILENCE_MOST, "kind 50");

const notice_kind_row notice_kinds_rows[NOTICE_KINDS_COUNT] = {
    {NOTICE_KIND_LIVE_ONLY_FOR_YOU, "live_only_for_you",
     {FIRST_LIVE_ONLY_FOR_YOU, ACTION_LIVE_ONLY_FOR_YOU, 0, NOTICERULE_WAY_OWN, true},
     {{NOTICELADDER_PERSON, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_APPLICATION, NOTICE_KINDS_DOOR_REQUEST, {3, {"to more people", "send back", "ask", NULL}},
     silence_live_only_for_you, NOTICE_SECTION_LIVE, false, false},
    {NOTICE_KIND_READY_FOR_REVIEW, "ready_for_review",
     {FIRST_READY_FOR_REVIEW, ACTION_READY_FOR_REVIEW, 0, NOTICERULE_WAY_OWN, true},
     {{NOTICELADDER_PERSON, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_QUESTION, NOTICE_KINDS_DOOR_REQUEST, {3, {"approve", "send back", "ask", NULL}},
     silence_ready_for_review, NOTICE_SECTION_READY, false, false},
    {NOTICE_KIND_EXAMPLES_TO_CONFIRM, "examples_to_confirm",
     {FIRST_EXAMPLES_TO_CONFIRM, ACTION_EXAMPLES_TO_CONFIRM, 0, NOTICERULE_WAY_OWN, true},
     {{NOTICELADDER_PERSON, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_QUESTION, NOTICE_KINDS_DOOR_REQUEST, {3, {"confirm", "send back", "ask", NULL}},
     silence_examples_to_confirm, NOTICE_SECTION_NEEDS_YOU, true, false},
    {NOTICE_KIND_MOCKUPS_TO_LOOK_AT, "mockups_to_look_at",
     {FIRST_MOCKUPS_TO_LOOK_AT, ACTION_MOCKUPS_TO_LOOK_AT, 0, NOTICERULE_WAY_OWN, true},
     {{NOTICELADDER_PERSON, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_QUESTION, NOTICE_KINDS_DOOR_REQUEST, {1, {"look", NULL}}, silence_mockups_to_look_at, NOTICE_SECTION_NEEDS_YOU, true, false},
    {NOTICE_KIND_PRIORITY_SET, "priority_set",
     {FIRST_PRIORITY_SET, ACTION_PRIORITY_SET, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_PERSON, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_ITEM, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_priority_set, NOTICE_SECTION_PLAN, false, false},
    {NOTICE_KIND_AGENT_QUESTION, "agent_question",
     {FIRST_AGENT_QUESTION, ACTION_AGENT_QUESTION, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_PERSON, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_QUESTION, NOTICE_KINDS_DOOR_REQUEST, {0, {NULL}}, silence_agent_question, NOTICE_SECTION_NEEDS_YOU, true, false},
    {NOTICE_KIND_IRREVERSIBLE_WAITS, "irreversible_waits",
     {FIRST_IRREVERSIBLE_WAITS, ACTION_IRREVERSIBLE_WAITS, NOTICERULE_FACT_NO_UNDO, NOTICERULE_WAY_TOUCH, false},
     {{NOTICELADDER_PERSON, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_ACT, NOTICE_KINDS_DOOR_NOTICE, {2, {"yes", "no", NULL}}, silence_irreversible_waits, NOTICE_SECTION_NEEDS_YOU, false, false},
    {NOTICE_KIND_LIMIT_USED_TOO_FAST, "limit_used_too_fast",
     {FIRST_LIMIT_USED_TOO_FAST, ACTION_LIMIT_USED_TOO_FAST, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_PERSON, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_ACCOUNT, NOTICE_KINDS_DOOR_NOTICE, {2, {"slow down", "let it run", NULL}},
     silence_limit_used_too_fast, NOTICE_SECTION_FIGURES, true, true},
    {NOTICE_KIND_LIMIT_USED_TOO_SLOWLY, "limit_used_too_slowly",
     {FIRST_LIMIT_USED_TOO_SLOWLY, ACTION_LIMIT_USED_TOO_SLOWLY, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_PERSON, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_ACCOUNT, NOTICE_KINDS_DOOR_NOTICE, {2, {"give work", "leave it", NULL}},
     silence_limit_used_too_slowly, NOTICE_SECTION_FIGURES, true, true},
    {NOTICE_KIND_LIMIT_USED_UP, "limit_used_up",
     {FIRST_LIMIT_USED_UP, ACTION_LIMIT_USED_UP, 0, NOTICERULE_WAY_OWN, true},
     {{NOTICELADDER_PERSON, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_ACCOUNT, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_limit_used_up, NOTICE_SECTION_FIGURES, true, false},
    {NOTICE_KIND_LIMIT_EMPTY_EARLY, "limit_empty_early",
     {FIRST_LIMIT_EMPTY_EARLY, ACTION_LIMIT_EMPTY_EARLY, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_PERSON, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_ACCOUNT, NOTICE_KINDS_DOOR_NOTICE, {2, {"less work", "wait", NULL}}, silence_limit_empty_early, NOTICE_SECTION_FIGURES, true, true},
    {NOTICE_KIND_RESET_UNUSED, "reset_unused",
     {FIRST_RESET_UNUSED, ACTION_RESET_UNUSED, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_PERSON, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_ACCOUNT, NOTICE_KINDS_DOOR_NOTICE, {2, {"use it", "let it end", NULL}}, silence_reset_unused, NOTICE_SECTION_FIGURES, true, false},
    {NOTICE_KIND_MONEY_LIMIT_REACHED, "money_limit_reached",
     {FIRST_MONEY_LIMIT_REACHED, ACTION_MONEY_LIMIT_REACHED, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_PERSON, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_ACCOUNT, NOTICE_KINDS_DOOR_NOTICE, {2, {"new limit", "stop", NULL}},
     silence_money_limit_reached, NOTICE_SECTION_FIGURES, false, false},
    {NOTICE_KIND_RELEASE_STOPPED, "release_stopped",
     {FIRST_RELEASE_STOPPED, ACTION_RELEASE_STOPPED, NOTICERULE_FACT_USERS_HURT, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_OWNERS, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_ITEM, NOTICE_KINDS_DOOR_NOTICE, {3, {"look", "again", "give up", NULL}},
     silence_release_stopped, NOTICE_SECTION_FAILED, false, false},
    {NOTICE_KIND_ROLLBACK_FAILED, "rollback_failed",
     {FIRST_ROLLBACK_FAILED, ACTION_ROLLBACK_FAILED, NOTICERULE_FACT_USERS_HURT | NOTICERULE_FACT_STANDSTILL, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_OWNERS, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_ITEM, NOTICE_KINDS_DOOR_NOTICE, {2, {"look", "repair", NULL}}, silence_rollback_failed, NOTICE_SECTION_FAILED, false, false},
    {NOTICE_KIND_MACHINE_LOST, "machine_lost",
     {FIRST_MACHINE_LOST, ACTION_MACHINE_LOST, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_MACHINE, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_machine_lost, NOTICE_SECTION_FIGURES, false, false},
    {NOTICE_KIND_SINGLE_COPY_LEFT, "single_copy_left",
     {FIRST_SINGLE_COPY_LEFT, ACTION_SINGLE_COPY_LEFT, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_MACHINE, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_single_copy_left, NOTICE_SECTION_FIGURES, false, false},
    {NOTICE_KIND_DISK_FILLS, "disk_fills",
     {FIRST_DISK_FILLS, ACTION_DISK_FILLS, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_MACHINE, NOTICE_KINDS_DOOR_NOTICE, {2, {"make room", "leave it", NULL}}, silence_disk_fills, NOTICE_SECTION_FIGURES, true, false},
    {NOTICE_KIND_MACHINE_HEAT, "machine_heat",
     {FIRST_MACHINE_HEAT, ACTION_MACHINE_HEAT, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_MACHINE, NOTICE_KINDS_DOOR_NOTICE, {2, {"cool", "leave it", NULL}}, silence_machine_heat, NOTICE_SECTION_FIGURES, true, false},
    {NOTICE_KIND_DISK_WEARS_OUT, "disk_wears_out",
     {FIRST_DISK_WEARS_OUT, ACTION_DISK_WEARS_OUT, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_MACHINE, NOTICE_KINDS_DOOR_NOTICE, {2, {"replace", "leave it", NULL}}, silence_disk_wears_out, NOTICE_SECTION_FIGURES, true, false},
    {NOTICE_KIND_BUILD_SLOWER, "build_slower",
     {FIRST_BUILD_SLOWER, ACTION_BUILD_SLOWER, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_MACHINE, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_build_slower, NOTICE_SECTION_FIGURES, false, false},
    {NOTICE_KIND_MACHINE_DOUBTED, "machine_doubted",
     {FIRST_MACHINE_DOUBTED, ACTION_MACHINE_DOUBTED, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_MACHINE, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_machine_doubted, NOTICE_SECTION_FIGURES, false, false},
    {NOTICE_KIND_CAPACITY_SHORT, "capacity_short",
     {FIRST_CAPACITY_SHORT, ACTION_CAPACITY_SHORT, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_NONE, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_capacity_short, NOTICE_SECTION_PLAN, false, false},
    {NOTICE_KIND_PIECE_OVER_PRICE, "piece_over_price",
     {FIRST_PIECE_OVER_PRICE, ACTION_PIECE_OVER_PRICE, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_ITEM, NOTICE_KINDS_DOOR_NOTICE, {2, {"stop", "new price", NULL}}, silence_piece_over_price, NOTICE_SECTION_PLAN, false, false},
    {NOTICE_KIND_USAGE_PROPOSAL, "usage_proposal",
     {FIRST_USAGE_PROPOSAL, ACTION_USAGE_PROPOSAL, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_NONE, NOTICE_KINDS_DOOR_NOTICE, {2, {"yes", "no", NULL}}, silence_usage_proposal, NOTICE_SECTION_PLAN, true, false},
    {NOTICE_KIND_ACT_UNKNOWN_END, "act_unknown_end",
     {FIRST_ACT_UNKNOWN_END, ACTION_ACT_UNKNOWN_END, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_RUN, NOTICE_KINDS_DOOR_NOTICE, {3, {"it happened", "do it again", "leave it", NULL}},
     silence_act_unknown_end, NOTICE_SECTION_NEEDS_YOU, false, false},
    {NOTICE_KIND_NOTHING_LANDS, "nothing_lands",
     {FIRST_NOTHING_LANDS, ACTION_NOTHING_LANDS, NOTICERULE_FACT_STANDSTILL, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_NONE, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_nothing_lands, NOTICE_SECTION_FAILED, false, false},
    {NOTICE_KIND_EVENT_SET_ASIDE, "event_set_aside",
     {FIRST_EVENT_SET_ASIDE, ACTION_EVENT_SET_ASIDE, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_RUN, NOTICE_KINDS_DOOR_NOTICE, {3, {"it happened", "do it again", "leave it", NULL}},
     silence_event_set_aside, NOTICE_SECTION_FAILED, false, false},
    {NOTICE_KIND_KEY_MISUSED, "key_misused",
     {FIRST_KEY_MISUSED, ACTION_KEY_MISUSED, NOTICERULE_FACT_USERS_HURT, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_OWNERS, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_ACT, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_key_misused, NOTICE_SECTION_FAILED, false, false},
    {NOTICE_KIND_KEY_TO_REPLACE, "key_to_replace",
     {FIRST_KEY_TO_REPLACE, ACTION_KEY_TO_REPLACE, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_ACT, NOTICE_KINDS_DOOR_NOTICE, {2, {"replace", "later", NULL}}, silence_key_to_replace, NOTICE_SECTION_FIGURES, true, false},
    {NOTICE_KIND_SERVER_SILENT, "server_silent",
     {FIRST_SERVER_SILENT, ACTION_SERVER_SILENT, NOTICERULE_FACT_USERS_HURT | NOTICERULE_FACT_STANDSTILL, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_OWNERS, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_NONE, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_server_silent, NOTICE_SECTION_FAILED, false, false},
    {NOTICE_KIND_COPY_TOO_OLD, "copy_too_old",
     {FIRST_COPY_TOO_OLD, ACTION_COPY_TOO_OLD, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_MACHINE, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_copy_too_old, NOTICE_SECTION_FIGURES, false, false},
    {NOTICE_KIND_COMMAND_STUCK, "command_stuck",
     {FIRST_COMMAND_STUCK, ACTION_COMMAND_STUCK, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_AGENT, NOTICELADDER_LEAD, NOTICELADDER_OWNERS}, {10, 30, 0}},
     NOTICE_KINDS_OPEN_RUN, NOTICE_KINDS_DOOR_NOTICE, {2, {"stop it", "let it run", NULL}}, silence_command_stuck, NOTICE_SECTION_FAILED, true, true},
    {NOTICE_KIND_ASKS_SAME_AGAIN, "asks_same_again",
     {FIRST_ASKS_SAME_AGAIN, ACTION_ASKS_SAME_AGAIN, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_AGENT, NOTICELADDER_LEAD, NOTICELADDER_OWNERS}, {10, 30, 0}},
     NOTICE_KINDS_OPEN_RUN, NOTICE_KINDS_DOOR_NOTICE, {2, {"stop it", "let it run", NULL}}, silence_asks_same_again, NOTICE_SECTION_FAILED, true, true},
    {NOTICE_KIND_DONE, "done",
     {FIRST_DONE, ACTION_DONE, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_PERSON, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_ITEM, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_done, NOTICE_SECTION_READY, false, false},
    {NOTICE_KIND_WENT_LIVE, "went_live",
     {FIRST_WENT_LIVE, ACTION_WENT_LIVE, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_PERSON, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_ITEM, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_went_live, NOTICE_SECTION_LIVE, false, false},
    {NOTICE_KIND_FAILED_HANDLED, "failed_handled",
     {FIRST_FAILED_HANDLED, ACTION_FAILED_HANDLED, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_OWNERS, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_ITEM, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_failed_handled, NOTICE_SECTION_FAILED, false, false},
    {NOTICE_KIND_EXPLORER_FIND, "explorer_find",
     {FIRST_EXPLORER_FIND, ACTION_EXPLORER_FIND, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_OWNERS, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_NONE, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_explorer_find, NOTICE_SECTION_FINDS, false, false},
    {NOTICE_KIND_ODDITY_INVESTIGATED, "oddity_investigated",
     {FIRST_ODDITY_INVESTIGATED, ACTION_ODDITY_INVESTIGATED, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_OWNERS, NOTICELADDER_NOBODY, NOTICELADDER_NOBODY}, {0, 0, 0}},
     NOTICE_KINDS_OPEN_NONE, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_oddity_investigated, NOTICE_SECTION_FINDS, false, false},
    {NOTICE_KIND_WATCHER_SILENT, "watcher_silent",
     {FIRST_WATCHER_SILENT, ACTION_WATCHER_SILENT, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_NONE, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_watcher_silent, NOTICE_SECTION_FAILED, false, false},
    {NOTICE_KIND_LIST_FULL, "list_full",
     {FIRST_LIST_FULL, ACTION_LIST_FULL, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_NONE, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_list_full, NOTICE_SECTION_FAILED, false, false},
    {NOTICE_KIND_KIND_OFTEN_WRONG, "kind_often_wrong",
     {FIRST_KIND_OFTEN_WRONG, ACTION_KIND_OFTEN_WRONG, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_NONE, NOTICE_KINDS_DOOR_NOTICE, {2, {"repair the rule", "leave held", NULL}},
     silence_kind_often_wrong, NOTICE_SECTION_FIGURES, false, false},
    {NOTICE_KIND_TOO_MANY_SOUNDS, "too_many_sounds",
     {FIRST_TOO_MANY_SOUNDS, ACTION_TOO_MANY_SOUNDS, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_NONE, NOTICE_KINDS_DOOR_NOTICE, {2, {"repair the rule", "leave it", NULL}},
     silence_too_many_sounds, NOTICE_SECTION_FIGURES, false, false},
    {NOTICE_KIND_NO_PHONE_WAY, "no_phone_way",
     {FIRST_NO_PHONE_WAY, ACTION_NO_PHONE_WAY, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_NONE, NOTICE_KINDS_DOOR_NONE, {0, {NULL}}, silence_no_phone_way, NOTICE_SECTION_FIGURES, false, false},
    {NOTICE_KIND_TOO_MUCH_TIME, "too_much_time",
     {FIRST_TOO_MUCH_TIME, ACTION_TOO_MUCH_TIME, 0, NOTICERULE_WAY_OWN, false},
     {{NOTICELADDER_LEAD, NOTICELADDER_OWNERS, NOTICELADDER_NOBODY}, {30, 0, 0}},
     NOTICE_KINDS_OPEN_NONE, NOTICE_KINDS_DOOR_NOTICE, {2, {"make rules", "fewer goals", NULL}},
     silence_too_much_time, NOTICE_SECTION_FIGURES, false, false},
};
