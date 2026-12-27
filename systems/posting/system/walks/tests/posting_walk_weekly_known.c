#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/walks/tests/posting_walk_weekly_kit.h"

static const char WEEKLY_EXP_OFF[] = "the channel is switched off and waiting does not say so";
static const char WEEKLY_WHY_OFF[] = "waiting omits switched off for failed, waits_person, or held rows";

static const char WEEKLY_EXP_QUIET[] = "the day of the plan is quiet and waiting does not say so";
static const char WEEKLY_WHY_QUIET[] = "waiting omits the quiet-day row when channel is on and pub is due";

static const char WEEKLY_EXP_SHORT_DRAFT[] = "the alerts never end; the last row: alert kind=draft_wait";
static const char WEEKLY_WHY_SHORT_DRAFT[] = "short text limit loops approve and edit without ending draft_wait";

static const char WEEKLY_EXP_SHORT_EDIT[] = "the alerts never end; the last row: alert kind=pub_attention";
static const char WEEKLY_WHY_SHORT_EDIT[] = "short text limit loops edit and approve on live post change";

static const char WEEKLY_EXP_QBL[] = "at the end: it is wanted and not online";
static const char WEEKLY_WHY_QBL[] = "reschedule after incomplete batch lands past start_utc and never sends";

static const char WEEKLY_EXP_REJECT_AFTER[] = "after reject and the steps that follow: the text online is not the approved one";
static const char WEEKLY_EXP_REJECT_APPROVE[] = "after approve and the steps that follow: the text online is not the approved one";
static const char WEEKLY_EXP_REJECT_END[] = "at the end: the text online is not the approved one";
static const char WEEKLY_WHY_REJECT[] = "rejecting an unapproved edit drops the prior approved edit";

static const char WEEKLY_EXP_Q_QUIET[] = "is a quiet day for channel 1";
static const char WEEKLY_WHY_Q_QUIET[] = "waiting names action=schedule for approved week post on a quiet day";

static const char WEEKLY_EXP_Q_PLACE[] = "the place this post goes to was changed";
static const char WEEKLY_WHY_Q_PLACE[] = "waiting names action=schedule after destination changed on approved post";


static const char WEEKLY_EXP_BAN_STAYS[] = "a row stays after edit: alert kind=draft_wait";
static const char WEEKLY_WHY_BAN_STAYS[] = "draft_wait keeps action=show after edit when text is kept";

static const char WEEKLY_EXP_QIA[] = "back at the API, a post goes out by itself that the switch did not name";
static const char WEEKLY_WHY_QIA[] = "channel_set reply omits held week post when switching back to API";

static const char WEEKLY_EXP_EDIT_ONLY[] = "this approval was given to change the post that is live, not to send a new one";
static const char WEEKLY_WHY_EDIT_ONLY[] = "waiting names action=schedule for edit-only approval after place change";

static const posting_walk_weekly_known WEEKLY_KNOWN[] = {
    {"QBNs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"QBXs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"QBsN", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"QBsX", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"QFs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"QNs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"QXs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"QsF", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"QsN", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"QsX", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"Qs~", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"Q~s", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nfs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlwJs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweax<s", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxCs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxDs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxFs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxIs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxOs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxSs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxTs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxVs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxds", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxqs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxs<", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxsC", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxsD", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxsF", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxsI", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxsO", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxsS", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxsT", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxsV", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxsd", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxsq", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxsv", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxsw", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxs~", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxvs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweaxws", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlweax~s", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlwes", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlwfs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlwsJ", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlwse", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nlwxs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"nxs", WEEKLY_EXP_OFF, WEEKLY_WHY_OFF, WALK_RULE_LOST_POST, 0u},
    {"n<~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nC~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nD~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nF~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nI~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nS~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nd~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nf~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlwJ~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweax<~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweaxC~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweaxD~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweaxF~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweaxO~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweaxS~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweaxT~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweaxv~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweax~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweax~<", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweax~C", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweax~D", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweax~F", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweax~O", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweax~S", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweax~T", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlweax~v", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlwe~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlw~J", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nlw~e", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nq~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nv~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"nx~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"n~", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"n~<", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"n~C", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"n~D", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"n~F", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"n~I", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"n~O", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"n~S", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"n~T", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"n~d", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"n~q", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"n~v", WEEKLY_EXP_QUIET, WEEKLY_WHY_QUIET, WALK_RULE_LOST_POST, 0u},
    {"QB<L", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBCL", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBDL", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBFL", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBIL", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBL", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBL<", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBLC", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBLD", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBLF", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBLI", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBLL", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBLN", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBLS", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBLX", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBLs", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBLv", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBNL", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBSL", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBXL", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBpL", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBsL", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QBvL", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QB~L", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"QOL", WEEKLY_EXP_QBL, WEEKLY_WHY_QBL, WALK_RULE_LOST_POST, 0u},
    {"Qpl<J", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"Qpl<e", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"QplJ<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"Qple<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nl<J", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nl<e", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nlJ<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nle<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nle<D", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nle<F", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nle<J", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nle<O", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nle<S", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nle<T", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nle<e", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nle<v", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nle<~", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nleD<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nleF<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nleJ<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nleO<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nleS<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nleT<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nlea<J", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nlea<e", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nlea<s", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nleaJ<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nleae<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nleas<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nleax<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nlee<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nlev<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nle~<", WEEKLY_EXP_SHORT_DRAFT, WEEKLY_WHY_SHORT_DRAFT, WALK_RULE_NO_END, 0u},
    {"nlea<O", WEEKLY_EXP_SHORT_EDIT, WEEKLY_WHY_SHORT_EDIT, WALK_RULE_NO_END, 0u},
    {"nlea<T", WEEKLY_EXP_SHORT_EDIT, WEEKLY_WHY_SHORT_EDIT, WALK_RULE_NO_END, 0u},
    {"nleaqO", WEEKLY_EXP_BAN_STAYS, WEEKLY_WHY_BAN_STAYS, WALK_RULE_NO_END, 0u},
    {"nleaqT", WEEKLY_EXP_BAN_STAYS, WEEKLY_WHY_BAN_STAYS, WALK_RULE_NO_END, 0u},
    {"nleaJC", WEEKLY_EXP_REJECT_AFTER, WEEKLY_WHY_REJECT, WALK_RULE_LOST_POST, 0u},
    {"nleaJI", WEEKLY_EXP_REJECT_AFTER, WEEKLY_WHY_REJECT, WALK_RULE_LOST_POST, 0u},
    {"nleaJV", WEEKLY_EXP_REJECT_AFTER, WEEKLY_WHY_REJECT, WALK_RULE_LOST_POST, 0u},
    {"nleaJV", WEEKLY_EXP_REJECT_APPROVE, WEEKLY_WHY_REJECT, WALK_RULE_LOST_POST, 0u},
    {"nleaJd", WEEKLY_EXP_REJECT_AFTER, WEEKLY_WHY_REJECT, WALK_RULE_LOST_POST, 0u},
    {"nleaJd", WEEKLY_EXP_REJECT_APPROVE, WEEKLY_WHY_REJECT, WALK_RULE_LOST_POST, 0u},
    {"nleaJr", WEEKLY_EXP_REJECT_END, WEEKLY_WHY_REJECT, WALK_RULE_LOST_POST, 0u},
    {"nleaeC", WEEKLY_EXP_REJECT_AFTER, WEEKLY_WHY_REJECT, WALK_RULE_LOST_POST, 0u},
    {"nleaeI", WEEKLY_EXP_REJECT_AFTER, WEEKLY_WHY_REJECT, WALK_RULE_LOST_POST, 0u},
    {"nleaeV", WEEKLY_EXP_REJECT_AFTER, WEEKLY_WHY_REJECT, WALK_RULE_LOST_POST, 0u},
    {"nleaeV", WEEKLY_EXP_REJECT_APPROVE, WEEKLY_WHY_REJECT, WALK_RULE_LOST_POST, 0u},
    {"nleaed", WEEKLY_EXP_REJECT_AFTER, WEEKLY_WHY_REJECT, WALK_RULE_LOST_POST, 0u},
    {"nleaed", WEEKLY_EXP_REJECT_APPROVE, WEEKLY_WHY_REJECT, WALK_RULE_LOST_POST, 0u},
    {"nleaer", WEEKLY_EXP_REJECT_END, WEEKLY_WHY_REJECT, WALK_RULE_LOST_POST, 0u},
    {"QO~", WEEKLY_EXP_Q_QUIET, WEEKLY_WHY_Q_QUIET, WALK_RULE_NAMED_STEP, 0u},
    {"Q~B", WEEKLY_EXP_Q_QUIET, WEEKLY_WHY_Q_QUIET, WALK_RULE_NAMED_STEP, 0u},
    {"Q~N", WEEKLY_EXP_Q_QUIET, WEEKLY_WHY_Q_QUIET, WALK_RULE_NAMED_STEP, 0u},
    {"Q~O", WEEKLY_EXP_Q_QUIET, WEEKLY_WHY_Q_QUIET, WALK_RULE_NAMED_STEP, 0u},
    {"Q~T", WEEKLY_EXP_Q_QUIET, WEEKLY_WHY_Q_QUIET, WALK_RULE_NAMED_STEP, 0u},
    {"Q~X", WEEKLY_EXP_Q_QUIET, WEEKLY_WHY_Q_QUIET, WALK_RULE_NAMED_STEP, 0u},
    {"QOV", WEEKLY_EXP_Q_PLACE, WEEKLY_WHY_Q_PLACE, WALK_RULE_NAMED_STEP, 0u},
    {"QOd", WEEKLY_EXP_Q_PLACE, WEEKLY_WHY_Q_PLACE, WALK_RULE_NAMED_STEP, 0u},
    {"QIA", WEEKLY_EXP_QIA, WEEKLY_WHY_QIA, WALK_RULE_WORKED_BY_HAND, 0u},
    {"nleVaV", WEEKLY_EXP_EDIT_ONLY, WEEKLY_WHY_EDIT_ONLY, WALK_RULE_NAMED_STEP, 0u},
    {"nledaU", WEEKLY_EXP_EDIT_ONLY, WEEKLY_WHY_EDIT_ONLY, WALK_RULE_NAMED_STEP, 0u},
    {"nleVareaV", WEEKLY_EXP_EDIT_ONLY, WEEKLY_WHY_EDIT_ONLY, WALK_RULE_NAMED_STEP, 0u}
};

static size_t posting_walk_weekly_known_count(void) {
    return sizeof WEEKLY_KNOWN / sizeof WEEKLY_KNOWN[0];
}

static bool posting_walk_weekly_matches(const posting_walk_weekly_known *entry, const walk_finding *finding) {
    return entry->rule == finding->rule && strstr(finding->words, entry->expected) != NULL;
}

static bool posting_walk_weekly_has_known(const char *story, const walk_finding *finding) {
    const size_t total = posting_walk_weekly_known_count();
    for (size_t index = 0; index < total; index++) {
        if (strcmp(WEEKLY_KNOWN[index].story, story) != 0) continue;
        if (posting_walk_weekly_matches(&WEEKLY_KNOWN[index], finding)) return true;
    }
    return false;
}

static bool posting_walk_weekly_has_finding(const posting_walk_weekly_known *entry, const walk_verdict *verdict) {
    for (uint32_t index = 0; index < verdict->count; index++) {
        if (posting_walk_weekly_matches(entry, &verdict->found[index])) return true;
    }
    return false;
}

void posting_walk_weekly_check_verdict(ctest_t *test, const char *story, const walk_verdict *verdict) {
    const size_t total = posting_walk_weekly_known_count();
    for (uint32_t index = 0; index < verdict->count; index++) {
        const bool matched = posting_walk_weekly_has_known(story, &verdict->found[index]);
        if (!matched) {
            (void)fprintf(stderr, "UNEXPECTED %s rule=%u words=%s\n", story,
                          (unsigned)verdict->found[index].rule, verdict->found[index].words);
        }
        posting_kit_true(test, matched, __LINE__);
    }
    for (size_t index = 0; index < total; index++) {
        if (strcmp(WEEKLY_KNOWN[index].story, story) != 0) continue;
        const bool seen = posting_walk_weekly_has_finding(&WEEKLY_KNOWN[index], verdict);
        if (!seen) {
            (void)fprintf(stderr, "CLEAN_KNOWN %s expected=%s\n", story, WEEKLY_KNOWN[index].expected);
        }
        posting_kit_true(test, seen, __LINE__);
    }
}

static bool posting_walk_weekly_same_entry(const posting_walk_weekly_known *first, const posting_walk_weekly_known *second) {
    if (first->rule != second->rule) return false;
    return strcmp(first->story, second->story) == 0 && strcmp(first->expected, second->expected) == 0;
}

static bool posting_walk_weekly_has_text(const char *words) {
    return words != NULL && words[0] != '\0';
}

static void posting_walk_weekly_check_known_entry(ctest_t *test, size_t index, size_t total) {
    const posting_walk_weekly_known *entry = &WEEKLY_KNOWN[index];
    posting_kit_true(test, posting_walk_weekly_has_text(entry->story), __LINE__);
    posting_kit_true(test, posting_walk_weekly_has_text(entry->expected), __LINE__);
    posting_kit_true(test, posting_walk_weekly_has_text(entry->why), __LINE__);
    posting_kit_true(test, entry->rule >= WALK_RULE_SHOWN && entry->rule <= WALK_RULE_WORKED_BY_HAND, __LINE__);
    for (size_t other = index + 1u; other < total; other++) {
        posting_kit_true(test, !posting_walk_weekly_same_entry(entry, &WEEKLY_KNOWN[other]), __LINE__);
    }
}

void posting_walk_weekly_check_known_table(ctest_t *test) {
    const size_t total = posting_walk_weekly_known_count();
    for (size_t index = 0; index < total; index++) {
        posting_walk_weekly_check_known_entry(test, index, total);
    }
}

void posting_walk_weekly_run_extra_known(ctest_t *test) {
    static const char *const EXTRAS[] = {"nleVaV", "nledaU", "nleVareaV"};
    for (size_t index = 0; index < sizeof EXTRAS / sizeof EXTRAS[0]; index++) {
        const walk_verdict *verdict = walk_judge_strict(test, EXTRAS[index]);
        posting_kit_u64(test, verdict->is_played, 1u, __LINE__);
        posting_walk_weekly_check_verdict(test, EXTRAS[index], verdict);
    }
}
