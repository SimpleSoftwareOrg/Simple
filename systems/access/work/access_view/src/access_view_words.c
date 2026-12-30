#include <stddef.h>
#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/access/work/access_view/src/access_view_glue.h"

enum { ACCESS_VIEW_US_PER_S = 1000000, ACCESS_VIEW_S_PER_DAY = 86400, ACCESS_VIEW_S_PER_HOUR = 3600, ACCESS_VIEW_S_PER_MIN = 60 };

static const char access_view_digits[] = "0123456789";

static const char *const access_view_refusals[] = {
    [ACCESS_NOT_KNOWN] = "you are not known here.\n",
    [ACCESS_OWNERS_ONLY] = "only an owner may do this.\n",
    [ACCESS_FOR_PEOPLE] = "only a person may do this, not a program.\n",
    [ACCESS_NOT_THERE] = "there is no such number.\n",
    [ACCESS_LAST_OWNER] = "the last owner who can sign in stays.\n",
    [ACCESS_OWNER_ALREADY] = "this person is an owner already.\n",
    [ACCESS_NOT_ON_LIST] = "the address of this person is not on the list of owners.\n",
    [ACCESS_IN_TEAM] = "this person is in this team already.\n",
    [ACCESS_NOT_IN_TEAM] = "this person is not in this team.\n",
    [ACCESS_TEAM_FULL] = "there is no room in this team.\n",
    [ACCESS_LAST_PASSKEY] = "the last passkey stays; add another one first.\n",
    [ACCESS_NEEDS_SECOND] = "an owner keeps two passkeys; add another one first.\n",
    [ACCESS_AGREED_ALREADY] = "this act has its yes already.\n",
    [ACCESS_MACHINE_ALREADY] = "this machine is in already.\n",
    [ACCESS_PAPER_STAYS] = "the paper can only be replaced.\n",
    [ACCESS_NOT_PAPER] = "this opener is not the paper.\n",
    [ACCESS_TOO_MANY] = "too many questions wait; answer one first.\n",
    [ACCESS_OPENERS_FULL] = "there is no room for another opener.\n",
    [ACCESS_NOT_POSSIBLE] = "this is not possible.\n",
    [ACCESS_NO_TIME] = "the time is not known yet.\n",
};

bool access_view_moment_known(int64_t time_us) {
    if (time_us < 0) return false;
    return time_us / ACCESS_VIEW_US_PER_S / ACCESS_VIEW_S_PER_DAY <= WORDS_LAST_DAY;
}

static void access_view_clock_text(int64_t into_day, char clock[5]) {
    int64_t hour = into_day / ACCESS_VIEW_S_PER_HOUR;
    int64_t minute = into_day % ACCESS_VIEW_S_PER_HOUR / ACCESS_VIEW_S_PER_MIN;
    clock[0] = access_view_digits[hour / 10];
    clock[1] = access_view_digits[hour % 10];
    clock[2] = ':';
    clock[3] = access_view_digits[minute / 10];
    clock[4] = access_view_digits[minute % 10];
}

void access_view_put_moment(rows *builder, uint8_t key, int64_t time_us) {
    char clock[5];
    int64_t seconds;
    if (!access_view_moment_known(time_us)) {
        rows_literal(builder, "an unknown time");
        return;
    }
    seconds = time_us / ACCESS_VIEW_US_PER_S;
    access_view_clock_text(seconds % ACCESS_VIEW_S_PER_DAY, clock);
    words_put_date(builder, key, seconds / ACCESS_VIEW_S_PER_DAY);
    rows_literal(builder, " ");
    rows_text(builder, key, (core_str_t){clock, sizeof clock});
    rows_literal(builder, " UTC");
}

void access_view_put_more(rows *builder, uint32_t hidden, uint64_t last) {
    rows_begin(builder, ACCESS_VIEW_SHAPE_MORE);
    rows_unsigned(builder, ACCESS_VIEW_KEY_COUNT, hidden);
    rows_literal(builder, " more; ask again with after ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_NUMBER, last);
    rows_literal(builder, ".\n");
}

void access_view_put_more_plain(rows *builder, uint32_t hidden) {
    rows_begin(builder, ACCESS_VIEW_SHAPE_MORE);
    rows_unsigned(builder, ACCESS_VIEW_KEY_COUNT, hidden);
    rows_literal(builder, " more are not shown.\n");
}

static size_t access_view_write_digits(uint64_t value, char digits[20]) {
    size_t count = 0;
    do {
        digits[count] = access_view_digits[value % 10u];
        count++;
        value /= 10u;
    } while (value != 0u);
    return count;
}

void access_view_put_page(rows *builder, uint8_t key, uint64_t number, bool data) {
    static const char prefix[] = "/door/act/";
    char text[32];
    char digits[20];
    size_t count = access_view_write_digits(number, digits);
    size_t length = sizeof prefix - 1u;
    for (size_t index = 0; index < length; index++) text[index] = prefix[index];
    while (count > 0u) {
        count--;
        text[length] = digits[count];
        length++;
    }
    if (data) rows_text_data(builder, key, (core_str_t){text, length});
    else rows_text(builder, key, (core_str_t){text, length});
}

void access_view_fill_waits(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    rows_begin(builder, ACCESS_VIEW_SHAPE_ANSWER);
    rows_literal(builder, "This waits for a touch: open /door/act/");
    rows_unsigned(builder, ACCESS_VIEW_KEY_ACT, view_subject->number);
    rows_literal(builder, " and touch a passkey. Nothing happens before that.\n");
}

void access_view_fill_open_already(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    rows_begin(builder, ACCESS_VIEW_SHAPE_ANSWER);
    rows_literal(builder, "The same question is open already: open /door/act/");
    rows_unsigned(builder, ACCESS_VIEW_KEY_ACT, view_subject->number);
    rows_literal(builder, " and touch a passkey.\n");
}

void access_view_fill_page(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, ACCESS_VIEW_SHAPE_ANSWER);
    rows_literal(builder, "Make the invitation on the page /door/invite. The page shows the link once.\n");
}

static void access_view_put_done_pair(rows *builder, uint32_t person, uint32_t project) {
    rows_literal(builder, "Person ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_PERSON, person);
    rows_literal(builder, " is out of the team of project ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_PROJECT, project);
    rows_literal(builder, ".\n");
}

static void access_view_put_done_one(rows *builder, const char *first, uint64_t number, const char *last) {
    rows_literal(builder, first);
    rows_unsigned(builder, ACCESS_VIEW_KEY_NUMBER, number);
    rows_literal(builder, last);
}

void access_view_fill_done(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    const access_answered *answered = view_subject->answered;
    uint16_t tool = answered->call.ticket.tool;
    rows_begin(builder, ACCESS_VIEW_SHAPE_ANSWER);
    if (tool == ACCESS_TOOL_INVITATION_WITHDRAW) access_view_put_done_one(builder, "Invitation ", answered->first, " is withdrawn.\n");
    else if (tool == ACCESS_TOOL_PERSON_REMOVE) access_view_put_done_one(builder, "Person ", answered->first, " is removed.\n");
    else if (tool == ACCESS_TOOL_TEAM_TAKE_OUT) access_view_put_done_pair(builder, answered->first, answered->second);
    else if (tool == ACCESS_TOOL_PASSKEY_REMOVE) access_view_put_done_one(builder, "Passkey ", answered->first, " is removed.\n");
    else if (tool == ACCESS_TOOL_SESSION_END) access_view_put_done_one(builder, "Session ", answered->first, " is ended.\n");
    else if (tool == ACCESS_TOOL_ACT_REFUSE) access_view_put_done_one(builder, "Act ", answered->number, " is refused. It opens nothing.\n");
    else rows_literal(builder, "Refused: this could not be read or done.\n");
}

void access_view_fill_bad_arguments(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    rows_begin(builder, ACCESS_VIEW_SHAPE_ANSWER);
    rows_text(builder, ACCESS_VIEW_KEY_TEXT, view_subject->text);
}

void access_view_fill_refused(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint8_t refusal = view_subject->answered->refusal;
    const char *words = refusal >= ACCESS_NOT_KNOWN && refusal <= ACCESS_NO_TIME ? access_view_refusals[refusal] : access_view_refusals[ACCESS_NOT_POSSIBLE];
    rows_begin(builder, ACCESS_VIEW_SHAPE_ANSWER);
    rows_literal(builder, "Refused: ");
    rows_literal(builder, words);
}

void access_view_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, ACCESS_VIEW_SHAPE_ANSWER);
    rows_literal(builder, "Refused: this could not be read or done.\n");
}

static void access_view_put_look_line(rows *builder, const char *first, const access_view_subject *view_subject, const char *last) {
    const access_answered *info = view_subject->answered;
    rows_literal(builder, first);
    rows_unsigned(builder, ACCESS_VIEW_KEY_NUMBER, info->number);
    rows_literal(builder, " in system ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_PLACE, info->first);
    rows_literal(builder, last);
    rows_unsigned(builder, ACCESS_VIEW_KEY_NUMBER, view_subject->number);
    rows_literal(builder, ".\n");
}

void access_view_fill_look(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint32_t answer = view_subject->answered->second;
    rows_begin(builder, ACCESS_VIEW_SHAPE_ANSWER);
    if (answer == LOOKS_OPENED) {
        access_view_put_look_line(builder, "The content of event ", view_subject, " is open. The look is noted as number ");
    } else if (answer == LOOKS_SHAPE_ONLY) {
        access_view_put_look_line(builder, "Only the shape of event ", view_subject, " may be seen. The look is noted as number ");
    } else if (answer == LOOKS_REFUSED) {
        access_view_put_look_line(builder, "Refused: the content of event ", view_subject, " stays closed. The try is noted as number ");
    } else {
        rows_literal(builder, "Refused: this could not be read or done.\n");
    }
}
