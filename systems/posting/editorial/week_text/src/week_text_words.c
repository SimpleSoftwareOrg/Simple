#include "systems/posting/editorial/week_text/week_text.h"

_Static_assert(WEEK_TEXT_EVENTS_MAX == 128, "the words give the most events of a round-up");

static void week_text_say_ways(posting_view_buf *buf, const week_text_out *out) {
    bool open_line = out->has_opening != 0u;
    bool close_line = out->has_closing != 0u;
    bool picture = out->picture_open != 0u;
    if (!open_line && !close_line) {
        posting_view_buf_cstr(buf, picture ? " Send it without a picture." : " Shorten the event titles.");
        return;
    }
    posting_view_buf_cstr(buf, " Leave out ");
    if (open_line && close_line) {
        posting_view_buf_cstr(buf, "the opening or the closing");
    } else {
        posting_view_buf_cstr(buf, open_line ? "the opening" : "the closing");
    }
    posting_view_buf_cstr(buf, picture ? " line, or send it without a picture." : " line.");
}

static void week_text_say_too_long(posting_view_buf *buf, const week_text_out *out) {
    posting_view_buf_cstr(buf, "The text is ");
    posting_view_buf_u64(buf, out->over_by);
    posting_view_buf_cstr(buf, out->over_by == 1u ? " sign over the " : " signs over the ");
    posting_view_buf_u64(buf, out->limit);
    posting_view_buf_cstr(buf, " that this channel takes");
    if (out->picture_open != 0u) {
        posting_view_buf_cstr(buf, " with a picture");
    }
    posting_view_buf_cstr(buf, ".");
    week_text_say_ways(buf, out);
}

static void week_text_say_empty(posting_view_buf *buf, const week_text_out *out) {
    if (out->cancelled == 0u) {
        posting_view_buf_cstr(buf, "There are no events in this week.");
        return;
    }
    posting_view_buf_cstr(buf, "There are no events left in this week (");
    posting_view_buf_u64(buf, out->cancelled);
    posting_view_buf_cstr(buf, " cancelled).");
}

static const char *week_text_plain_refusal(uint8_t outcome) {
    static const char *const messages[] = {
        [WEEK_TEXT_DUPLICATE_ID] = "Two events have the same id.",
        [WEEK_TEXT_NO_TITLE] = "An event in this week has no title.",
        [WEEK_TEXT_BAD_TEXT] = "A title, line, or link is not valid UTF-8 or has a line break or an unseen sign.",
        [WEEK_TEXT_BAD_LANGUAGE] = "The language is not supported; use English or Bulgarian.",
        [WEEK_TEXT_TOO_MANY_EVENTS] = "More than 128 events were given; at most 128 fit in one round-up.",
        [WEEK_TEXT_NO_SPACE] = "The output room is too small for the text.",
        [WEEK_TEXT_BAD_DATE] = "A date or time in the request is not valid.",
        [WEEK_TEXT_BAD_ARG] = "The request is missing a required value.",
        [WEEK_TEXT_LINE_TOO_LONG] = "The opening or closing line is longer than 300 bytes."
    };
    if (outcome >= sizeof messages / sizeof messages[0] || messages[outcome] == NULL) {
        return "";
    }
    return messages[outcome];
}

void week_text_say_refusal(posting_view_buf *buf, const week_text_out *out) {
    if (buf == NULL || out == NULL || out->outcome == WEEK_TEXT_OK) {
        return;
    }
    if (out->outcome == WEEK_TEXT_EMPTY) {
        week_text_say_empty(buf, out);
        return;
    }
    if (out->outcome == WEEK_TEXT_TOO_LONG) {
        week_text_say_too_long(buf, out);
        return;
    }
    posting_view_buf_cstr(buf, week_text_plain_refusal(out->outcome));
}
