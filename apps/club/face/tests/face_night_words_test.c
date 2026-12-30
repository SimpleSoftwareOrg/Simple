#include <stdio.h>

#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/face/tests/say_kit.h"
#include "ctest/ctest.h"

enum { WORDS_DATA_BYTES = 8192 };

typedef struct words_case {
    const char *block;
    const char *night;
    const char *said;
} words_case;

static char words_data[WORDS_DATA_BYTES];

static const char words_likes[] =
    "\"likes\":{\"lead\":{\"id\":\"lead\",\"what\":\"event\",\"title\":\"Velvet\",\"night_day\":\"2026-12-04\","
    "\"other_year\":false,\"start_at\":\"2026-12-04T22:00\",\"end_at\":\"2026-12-05T06:00\","
    "\"to_night\":\"night:2026-12-04\",\"from_before\":false,\"begun\":false,\"wait_hours_count\":10,"
    "\"wait_minutes_count\":0,\"wait_days_count\":null,\"more_count\":0,\"over_count\":0,\"cancelled_title\":null,"
    "\"my_state\":\"planned\",\"my_position\":\"barman\",\"my_position_number\":1,\"my_start_at\":\"2026-12-04T22:00\","
    "\"my_end_at\":\"2026-12-05T06:00\",\"my_event_title\":null,\"cancelled\":[]},\"next\":{\"id\":\"lead\","
    "\"what\":\"next\",\"title\":\"Late Velvet\",\"night_day\":\"2027-01-22\",\"other_year\":false,"
    "\"start_at\":\"2027-01-22T21:30\",\"end_at\":\"2027-01-23T03:00\",\"to_night\":\"night:2026-12-04\","
    "\"from_before\":false,\"begun\":null,\"wait_hours_count\":null,\"wait_minutes_count\":null,"
    "\"wait_days_count\":6,\"more_count\":0,\"over_count\":0,\"cancelled_title\":null,\"my_state\":\"none\","
    "\"my_position\":null,\"my_position_number\":null,\"my_start_at\":null,\"my_end_at\":null,"
    "\"my_event_title\":null,\"cancelled\":[]},\"none\":{\"id\":\"lead\",\"what\":\"none\",\"title\":null,"
    "\"night_day\":null,\"other_year\":false,\"start_at\":null,\"end_at\":null,\"to_night\":null,"
    "\"from_before\":false,\"begun\":null,\"wait_hours_count\":null,\"wait_minutes_count\":null,"
    "\"wait_days_count\":null,\"more_count\":0,\"over_count\":0,\"cancelled_title\":null,\"my_state\":\"none\","
    "\"my_position\":null,\"my_position_number\":null,\"my_start_at\":null,\"my_end_at\":null,"
    "\"my_event_title\":null,\"cancelled\":[]},\"event\":{\"id\":\"e1\",\"title\":\"Velvet\",\"what\":\"coming\","
    "\"night_day\":\"2026-12-04\",\"other_year\":false,\"start_at\":\"2026-12-04T22:00\","
    "\"end_at\":\"2026-12-05T06:00\",\"state\":\"open\",\"first\":true,\"leads\":false,\"to_night\":\"night:2026-12-04\","
    "\"kind\":\"party\",\"series\":null,\"line_up\":null,\"line_up_more_count\":null,\"about\":null,\"dress\":null,"
    "\"tickets\":[],\"mine\":[]},\"shift\":{\"id\":\"s\",\"position_name\":\"barman\",\"position_number\":1,"
    "\"start_at\":\"2026-12-04T22:00\",\"end_at\":\"2026-12-05T06:00\",\"state\":\"planned\",\"leads\":false,"
    "\"overlap\":false,\"overlap_title\":null,\"overlap_start_at\":null,\"overlap_end_at\":null},"
    "\"night\":{\"id\":\"night\",\"night_day\":\"2026-12-04\",\"events_count\":0,\"left_out_count\":0,"
    "\"next_title\":null,\"next_day\":null,\"next_other_year\":null,\"next_in_days_count\":null,\"to_next\":null,"
    "\"earlier_day\":null,\"later_day\":null,\"to_earlier\":null,\"to_later\":null,\"troubles\":[],\"lead\":[],"
    "\"events\":[]}}";

static const words_case words_lead[] = {
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\"}],\"events\":[{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 10 h|You: barman, 22:00 to 06:00."},
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\",\"wait_hours_count\":2,\"wait_minutes_count\":40}],"
     "\"events\":[{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 2 h 40 min|You: barman, 22:00 to 06:00."},
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\",\"wait_hours_count\":0,\"wait_minutes_count\":40}],"
     "\"events\":[{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 40 min|You: barman, 22:00 to 06:00."},
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\",\"wait_hours_count\":0}],\"events\":[{\"like\":\"event\","
     "\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens now|You: barman, 22:00 to 06:00."},
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\",\"wait_hours_count\":2,\"wait_minutes_count\":40,"
     "\"more_count\":1}],\"events\":[{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 2 h 40 min. One more event tonight.|You: barman, "
     "22:00 to 06:00."},
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\",\"wait_hours_count\":6,\"wait_minutes_count\":30,"
     "\"more_count\":8}],\"events\":[{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 6 h 30 min. 8 more events tonight.|You: barman, "
     "22:00 to 06:00."},
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\",\"begun\":true,\"wait_hours_count\":null,"
     "\"wait_minutes_count\":null}],\"events\":[{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Open until 06:00|You: barman, 22:00 to 06:00."},
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\",\"begun\":true,\"wait_hours_count\":null,"
     "\"wait_minutes_count\":null,\"more_count\":2}],\"events\":[{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Open until 06:00. 2 more events tonight.|You: barman, "
     "22:00 to 06:00."},
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\",\"end_at\":\"2026-12-05T09:05\",\"from_before\":true,\"begun\":true,"
     "\"wait_hours_count\":null,\"wait_minutes_count\":null,\"more_count\":1,\"my_state\":\"running\","
     "\"my_end_at\":\"2026-12-05T09:05\"}],\"events\":[{\"like\":\"event\",\"leads\":true}]",
     "Since Friday 4 December, 22:00|Velvet|Open until 09:05. One more event tonight.|You: barman, until "
     "09:05."},
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\",\"my_position\":\"host\",\"my_start_at\":\"2026-12-04T23:00\","
     "\"my_end_at\":\"2026-12-05T05:00\",\"my_event_title\":\"Moss Club\"}],\"events\":[{\"like\":\"event\","
     "\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 10 h|You: host, 23:00 to 05:00, at Moss Club."},
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\",\"my_position\":null,\"my_position_number\":7}],"
     "\"events\":[{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 10 h|You: position 7, 22:00 to 06:00."},
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\",\"my_state\":\"none\"}],\"events\":[{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 10 h|You do not work tonight."},
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\",\"my_state\":\"unknown\"}],\"events\":[{\"like\":\"event\","
     "\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 10 h"},
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\",\"title\":null}],\"events\":[{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|(no name)|Opens in 10 h|You: barman, 22:00 to 06:00."},
};

static const words_case words_next[] = {
    {"tonight",
     "\"next_title\":\"Late Velvet\",\"next_day\":\"2027-01-22\",\"next_other_year\":false,\"next_in_days_count\":6,"
     "\"to_next\":\"night:2027-01-22\",\"lead\":[{\"like\":\"next\"}]",
     "No event tonight. Next: Friday 22 January, 21:30 to 03:00|Late Velvet|In 6 days"},
    {"tonight",
     "\"next_title\":\"Late Velvet\",\"next_day\":\"2027-01-22\",\"next_other_year\":false,\"next_in_days_count\":6,"
     "\"to_next\":\"night:2027-01-22\",\"lead\":[{\"like\":\"next\",\"wait_days_count\":1}]",
     "No event tonight. Next: Friday 22 January, 21:30 to 03:00|Late Velvet|Tomorrow"},
    {"tonight",
     "\"next_title\":\"Late Velvet\",\"next_day\":\"2027-01-22\",\"next_other_year\":false,\"next_in_days_count\":6,"
     "\"to_next\":\"night:2027-01-22\",\"lead\":[{\"like\":\"next\",\"wait_days_count\":0}]",
     "No event tonight. Next: Friday 22 January, 21:30 to 03:00|Late Velvet|Today"},
    {"tonight",
     "\"next_title\":\"Late Velvet\",\"next_day\":\"2027-01-22\",\"next_other_year\":false,\"next_in_days_count\":6,"
     "\"to_next\":\"night:2027-01-22\",\"lead\":[{\"like\":\"next\",\"over_count\":1}]",
     "The event of tonight is over. Next: Friday 22 January, 21:30 to 03:00|Late Velvet|In 6 days"},
    {"tonight",
     "\"next_title\":\"Late Velvet\",\"next_day\":\"2027-01-22\",\"next_other_year\":false,\"next_in_days_count\":6,"
     "\"to_next\":\"night:2027-01-22\",\"lead\":[{\"like\":\"next\",\"over_count\":2}]",
     "The events of tonight are over. Next: Friday 22 January, 21:30 to 03:00|Late Velvet|In 6 days"},
    {"tonight",
     "\"next_title\":\"Late Velvet\",\"next_day\":\"2027-01-22\",\"next_other_year\":false,\"next_in_days_count\":6,"
     "\"to_next\":\"night:2027-01-22\",\"lead\":[{\"like\":\"next\",\"cancelled_title\":\"Velvet Saturday\"}]",
     "Velvet Saturday is cancelled. Next: Friday 22 January, 21:30 to 03:00|Late Velvet|In 6 days"},
    {"tonight",
     "\"next_title\":\"Late Velvet\",\"next_day\":\"2027-01-22\",\"next_other_year\":false,\"next_in_days_count\":6,"
     "\"to_next\":\"night:2027-01-22\",\"lead\":[{\"like\":\"next\",\"cancelled_title\":\"Velvet Saturday\","
     "\"cancelled\":[{\"id\":\"b\",\"title\":\"Amber\"}]}]",
     "Velvet Saturday is cancelled. Next: Friday 22 January, 21:30 to 03:00|Late Velvet|In 6 days|Amber "
     "is cancelled."},
    {"tonight",
     "\"next_title\":\"Late Velvet\",\"next_day\":\"2027-01-22\",\"next_other_year\":false,\"next_in_days_count\":6,"
     "\"to_next\":\"night:2027-01-22\",\"lead\":[{\"like\":\"next\",\"night_day\":\"2027-01-02\",\"other_year\":true}]",
     "No event tonight. Next: Saturday 2 January 2027, 21:30 to 03:00|Late Velvet|In 6 days"},
    {"tonight",
     "\"next_title\":\"Late Velvet\",\"next_day\":\"2027-01-22\",\"next_other_year\":false,\"next_in_days_count\":6,"
     "\"to_next\":\"night:2027-01-22\",\"lead\":[{\"like\":\"next\",\"my_state\":\"planned\",\"my_position\":\"barman\","
     "\"my_start_at\":\"2026-12-04T22:00\",\"my_end_at\":\"2026-12-05T05:00\",\"my_event_title\":\"Pine Set\"}]",
     "No event tonight. Next: Friday 22 January, 21:30 to 03:00|Late Velvet|In 6 days|You: barman, 22:00 "
     "to 05:00, at Pine Set."},
};

static const words_case words_none[] = {
    {"tonight",
     "\"lead\":[{\"like\":\"none\"}]",
     "No event tonight."},
    {"tonight",
     "\"lead\":[{\"like\":\"none\",\"over_count\":1}]",
     "The event of tonight is over."},
    {"tonight",
     "\"lead\":[{\"like\":\"none\",\"over_count\":2}]",
     "The events of tonight are over."},
    {"tonight",
     "\"lead\":[{\"like\":\"none\",\"cancelled\":[{\"id\":\"a\",\"title\":\"Amber\"},{\"id\":\"b\",\"title\":null}]}]",
     "No event tonight.|Amber is cancelled.|(no name) is cancelled."},
    {"tonight",
     "\"lead\":[{\"like\":\"none\",\"what\":\"unread\",\"more_count\":null,\"over_count\":null,\"my_state\":\"unknown\"}]",
     "The events of tonight could not be read just now."},
};

static const words_case words_trouble[] = {
    {"night_plan",
     "\"troubles\":[{\"id\":\"t\",\"why\":\"running_unread\",\"title\":null}]",
     "Whether an earlier event is still running could not be read just now. Load the page again.|No event "
     "on this night."},
    {"night_plan",
     "\"troubles\":[{\"id\":\"t\",\"why\":\"shifts_unread_too\",\"title\":null}]",
     "Your own shift could not be read just now.|No event on this night."},
    {"night_plan",
     "\"troubles\":[{\"id\":\"t\",\"why\":\"shifts_unread\",\"title\":null}]",
     "Your own shift could not be read just now. Load the page again.|No event on this night."},
    {"night_plan",
     "\"troubles\":[{\"id\":\"t\",\"why\":\"calendar_unread\",\"title\":null}]",
     "The events of this night could not be read just now. Load the page again.|No event on this night."},
    {"night_plan",
     "\"troubles\":[{\"id\":\"t\",\"why\":\"event_gone\",\"title\":null}]",
     "You have a shift on this night, but its event is no longer in the calendar.|No event on this night."},
    {"night_plan",
     "\"troubles\":[{\"id\":\"t\",\"why\":\"event_gone_running\",\"title\":null}]",
     "You have a shift that still runs, but its event is no longer in the calendar.|No event on this "
     "night."},
    {"night_plan",
     "\"troubles\":[{\"id\":\"t\",\"why\":\"event_gone_undated\",\"title\":null}]",
     "You have a shift whose event is no longer in the calendar. Its day is not known here. Ask who plans "
     "the shifts.|No event on this night."},
    {"night_plan",
     "\"events_count\":1,\"troubles\":[{\"id\":\"t\",\"why\":\"elsewhere\",\"title\":\"Afterparty\"},{\"id\":\"t\","
     "\"why\":\"elsewhere\",\"title\":null}],\"events\":[{\"like\":\"event\"}]",
     "You also work at another event of this night: Afterparty|You also work at another event of this "
     "night: (no name)|Friday 4 December, 22:00 to 06:00"},
};

static const words_case words_left[] = {
    {"night_plan",
     "\"events_count\":1,\"left_out_count\":1,\"events\":[{\"like\":\"event\"}]",
     "1 more event of this night is not shown here. To see all of them, ask Claude: \"Show me every event "
     "on 2026-12-04.\"|Friday 4 December, 22:00 to 06:00"},
    {"night_plan",
     "\"events_count\":1,\"left_out_count\":3,\"events\":[{\"like\":\"event\"}]",
     "3 more events of this night are not shown here. To see all of them, ask Claude: \"Show me every "
     "event on 2026-12-04.\"|Friday 4 December, 22:00 to 06:00"},
    {"tonight",
     "\"events_count\":1,\"left_out_count\":2,\"lead\":[{\"like\":\"lead\"}],\"events\":[{\"like\":\"event\","
     "\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 10 h|You: barman, 22:00 to 06:00.|2 more events "
     "of this night are not shown here. To see all of them, ask Claude: \"Show me every event on "
     "2026-12-04.\""},
};

static const words_case words_plan[] = {
    {"night_plan",
     "\"events_count\":1,\"events\":[{\"like\":\"event\",\"state\":\"sold_out\",\"line_up\":\"Aster and Birch\","
     "\"line_up_more_count\":0,\"about\":\"Slow music until late, two bars open.\",\"dress\":\"black\","
     "\"tickets\":[{\"id\":\"1\",\"name\":\"Early entry\",\"number_count\":1,\"price_cents\":1500,\"for_two\":false},"
     "{\"id\":\"2\",\"name\":\"Pair\",\"number_count\":2,\"price_cents\":3000,\"for_two\":true},{\"id\":\"3\",\"name\":null,"
     "\"number_count\":3,\"price_cents\":0,\"for_two\":false},{\"id\":\"4\",\"name\":\"Free\",\"number_count\":4,"
     "\"price_cents\":null,\"for_two\":false},{\"id\":\"5\",\"name\":\"Table\",\"number_count\":5,\"price_cents\":125000,"
     "\"for_two\":true}],\"mine\":[{\"like\":\"shift\",\"position_name\":\"Bar\",\"overlap\":true,"
     "\"overlap_title\":\"Quiet Garden\",\"overlap_start_at\":\"2026-12-04T23:00\","
     "\"overlap_end_at\":\"2026-12-05T05:00\"}]}]",
     "Friday 4 December, 22:00 to 06:00|Sold out|You work|Bar, 22:00 to 06:00|Overlaps Quiet Garden, from "
     "23:00.|Line-up|Aster and Birch|About|Slow music until late, two bars open.|At the door|Early entry|"
     "15.00\xC2\xA0\xE2\x82\xAC|Pair|30.00\xC2\xA0\xE2\x82\xAC for two|Ticket 3|0.00\xC2\xA0\xE2\x82\xAC|Free|Table|1,250.00\xC2\xA0\xE2\x82\xAC for "
     "two|Dress: black"},
    {"night_plan",
     "\"events_count\":2,\"events\":[{\"like\":\"event\"},{\"like\":\"event\",\"id\":\"e2\",\"title\":\"Paper Moon\","
     "\"start_at\":\"2026-12-04T23:00\",\"state\":\"cancelled\",\"first\":false,\"mine\":[{\"like\":\"shift\","
     "\"state\":\"cancelled\",\"overlap\":true,\"overlap_title\":\"Velvet\",\"overlap_start_at\":\"2026-12-04T21:00\","
     "\"overlap_end_at\":\"2026-12-04T23:59\"}]}]",
     "Friday 4 December, 22:00 to 06:00|Paper Moon|23:00 to 06:00|Cancelled|You work|barman, 22:00 to "
     "06:00|This event is cancelled.|Overlaps Velvet, until 23:59."},
    {"night_plan",
     "\"events_count\":1,\"events\":[{\"like\":\"event\",\"dress\":\"dark coat\",\"mine\":[{\"like\":\"shift\","
     "\"overlap\":true}]}]",
     "Friday 4 December, 22:00 to 06:00|You work|barman, 22:00 to 06:00|This shift overlaps another one "
     "of yours.|At the door|Dress: dark coat"},
    {"night_plan",
     "\"events_count\":1,\"events\":[{\"like\":\"event\",\"what\":\"over\",\"night_day\":\"2028-01-16\",\"other_year\":true,"
     "\"start_at\":\"2028-01-16T21:00\",\"end_at\":\"2028-01-17T02:00\"}]",
     "Sunday 16 January 2028, 21:00 to 02:00, over"},
    {"night_plan",
     "\"events_count\":1,\"events\":[{\"like\":\"event\",\"what\":\"over\",\"state\":\"cancelled\"}]",
     "Friday 4 December, 22:00 to 06:00|Cancelled"},
    {"night_plan",
     "\"events_count\":1,\"events\":[{\"like\":\"event\",\"state\":\"draft\"}]",
     "Friday 4 December, 22:00 to 06:00|Draft, not public"},
    {"night_plan",
     "\"events_count\":1,\"events\":[{\"like\":\"event\",\"state\":\"completed\"}]",
     "Friday 4 December, 22:00 to 06:00|Over"},
    {"night_plan",
     "\"events_count\":1,\"events\":[{\"like\":\"event\",\"state\":\"hidden\"}]",
     "Friday 4 December, 22:00 to 06:00|Not public"},
};

static const words_case words_calm[] = {
    {"night_plan",
     "\"next_title\":\"Later Example\",\"next_day\":\"2026-12-04\",\"next_other_year\":false,\"next_in_days_count\":0",
     "No event on this night. Next: Later Example, Today, Fri 4 Dec."},
    {"night_plan",
     "\"next_title\":\"Later Example\",\"next_day\":\"2026-12-05\",\"next_other_year\":false,\"next_in_days_count\":1",
     "No event on this night. Next: Later Example, Tomorrow, Sat 5 Dec."},
    {"night_plan",
     "\"next_title\":\"Later Example\",\"next_day\":\"2026-12-13\",\"next_other_year\":false,\"next_in_days_count\":9",
     "No event on this night. Next: Later Example, Sun 13 Dec."},
    {"night_plan",
     "\"next_title\":\"Later Example\",\"next_day\":\"2027-01-17\",\"next_other_year\":true,\"next_in_days_count\":44",
     "No event on this night. Next: Later Example, Sun 17 Jan 2027."},
    {"tonight",
     "\"next_title\":\"Later Example\",\"next_day\":\"2026-12-05\",\"next_other_year\":false,\"next_in_days_count\":1,"
     "\"lead\":[{\"like\":\"none\"}]",
     "No event tonight.|Next: Later Example, Tomorrow, Sat 5 Dec."},
};

static const words_case words_other[] = {
    {"tonight",
     "\"events_count\":2,\"lead\":[{\"like\":\"lead\"}],\"events\":[{\"like\":\"event\",\"id\":\"r\",\"title\":\"Paper Moon\","
     "\"what\":\"running\",\"start_at\":\"2026-12-03T22:00\",\"end_at\":\"2026-12-04T09:00\",\"mine\":[{\"like\":\"shift\","
     "\"position_name\":\"Bar\",\"end_at\":\"2026-12-04T09:00\"}]},{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 10 h|You: barman, 22:00 to 06:00.|Paper Moon|"
     "Still running, since 22:00 until 09:00|You work: Bar, 22:00 to 09:00"},
    {"tonight",
     "\"events_count\":2,\"lead\":[{\"like\":\"lead\"}],\"events\":[{\"like\":\"event\",\"id\":\"o\",\"title\":\"Late Room\","
     "\"what\":\"over\",\"start_at\":\"2026-12-04T10:00\",\"end_at\":\"2026-12-04T12:00\",\"mine\":[{\"like\":\"shift\","
     "\"start_at\":\"2026-12-04T10:00\",\"end_at\":\"2026-12-04T12:00\"}]},{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 10 h|You: barman, 22:00 to 06:00.|Late Room|10:00 "
     "to 12:00, over|You work: barman, 10:00 to 12:00"},
    {"tonight",
     "\"events_count\":2,\"lead\":[{\"like\":\"lead\"}],\"events\":[{\"like\":\"event\",\"id\":\"o\",\"title\":\"Late Room\","
     "\"what\":\"over\",\"start_at\":\"2026-12-04T10:00\",\"end_at\":\"2026-12-04T12:00\",\"state\":\"completed\","
     "\"mine\":[{\"like\":\"shift\",\"start_at\":\"2026-12-04T10:00\",\"end_at\":\"2026-12-04T12:00\"}]},"
     "{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 10 h|You: barman, 22:00 to 06:00.|Late Room|10:00 "
     "to 12:00, over|You work: barman, 10:00 to 12:00"},
    {"tonight",
     "\"events_count\":2,\"lead\":[{\"like\":\"lead\"}],\"events\":[{\"like\":\"event\",\"id\":\"o\",\"title\":\"Late Room\","
     "\"what\":\"over\",\"start_at\":\"2026-12-04T10:00\",\"end_at\":\"2026-12-04T12:00\",\"state\":\"sold_out\","
     "\"mine\":[{\"like\":\"shift\",\"start_at\":\"2026-12-04T10:00\",\"end_at\":\"2026-12-04T12:00\"}]},"
     "{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 10 h|You: barman, 22:00 to 06:00.|Late Room|10:00 "
     "to 12:00, over|You work: barman, 10:00 to 12:00"},
    {"tonight",
     "\"events_count\":2,\"lead\":[{\"like\":\"lead\"}],\"events\":[{\"like\":\"event\",\"id\":\"o\",\"title\":\"Late Room\","
     "\"what\":\"over\",\"start_at\":\"2026-12-04T10:00\",\"end_at\":\"2026-12-04T12:00\",\"state\":\"cancelled\","
     "\"mine\":[{\"like\":\"shift\",\"start_at\":\"2026-12-04T10:00\",\"end_at\":\"2026-12-04T12:00\"}]},"
     "{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 10 h|You: barman, 22:00 to 06:00.|Late Room|10:00 "
     "to 12:00 \xC2\xB7 Cancelled|You work: barman, 10:00 to 12:00"},
    {"tonight",
     "\"events_count\":2,\"lead\":[{\"like\":\"lead\"}],\"events\":[{\"like\":\"event\",\"id\":\"o\",\"title\":\"Late Room\","
     "\"what\":\"over\",\"start_at\":\"2026-12-04T10:00\",\"end_at\":\"2026-12-04T12:00\",\"state\":\"draft\","
     "\"mine\":[{\"like\":\"shift\",\"start_at\":\"2026-12-04T10:00\",\"end_at\":\"2026-12-04T12:00\"}]},"
     "{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 10 h|You: barman, 22:00 to 06:00.|Late Room|10:00 "
     "to 12:00 \xC2\xB7 Draft, not public|You work: barman, 10:00 to 12:00"},
    {"tonight",
     "\"events_count\":2,\"lead\":[{\"like\":\"lead\"}],\"events\":[{\"like\":\"event\",\"id\":\"o\",\"title\":\"Late Room\","
     "\"what\":\"over\",\"start_at\":\"2026-12-04T10:00\",\"end_at\":\"2026-12-04T12:00\",\"state\":\"hidden\","
     "\"mine\":[{\"like\":\"shift\",\"start_at\":\"2026-12-04T10:00\",\"end_at\":\"2026-12-04T12:00\"}]},"
     "{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 10 h|You: barman, 22:00 to 06:00.|Late Room|10:00 "
     "to 12:00 \xC2\xB7 Not public|You work: barman, 10:00 to 12:00"},
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\"}],\"events\":[{\"like\":\"event\",\"state\":\"sold_out\",\"leads\":true,"
     "\"line_up\":\"DJ Alpha\",\"line_up_more_count\":2,\"about\":\"Slow music until late, two bars open.\","
     "\"dress\":\"black\",\"tickets\":[{\"id\":\"1\",\"name\":\"Early entry\",\"number_count\":1,\"price_cents\":1500,"
     "\"for_two\":false},{\"id\":\"2\",\"name\":\"Pair\",\"number_count\":2,\"price_cents\":3000,\"for_two\":true},"
     "{\"id\":\"3\",\"name\":null,\"number_count\":3,\"price_cents\":0,\"for_two\":false},{\"id\":\"4\",\"name\":\"Free\","
     "\"number_count\":4,\"price_cents\":null,\"for_two\":false},{\"id\":\"5\",\"name\":\"Table\",\"number_count\":5,"
     "\"price_cents\":125000,\"for_two\":true}],\"mine\":[{\"like\":\"shift\",\"position_name\":\"Bar\",\"leads\":true,"
     "\"overlap\":true,\"overlap_title\":\"Quiet Garden\",\"overlap_start_at\":\"2026-12-04T23:00\","
     "\"overlap_end_at\":\"2026-12-05T05:00\"}]}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 10 h|You: barman, 22:00 to 06:00.|Sold out|"
     "Overlaps Quiet Garden, from 23:00.|Line-up|DJ Alpha and 2 more|Early entry|15.00\xC2\xA0\xE2\x82\xAC|Pair|30.00\xC2\xA0\xE2\x82\xAC for "
     "two|Ticket 3|0.00\xC2\xA0\xE2\x82\xAC|Table|1,250.00\xC2\xA0\xE2\x82\xAC for two|Dress|black|Notes|Slow music until late, two bars open."},
    {"tonight",
     "\"events_count\":2,\"lead\":[{\"like\":\"lead\"}],\"events\":[{\"like\":\"event\",\"leads\":true},{\"like\":\"event\","
     "\"id\":\"e2\",\"title\":\"Second\",\"state\":\"cancelled\",\"mine\":[{\"like\":\"shift\",\"state\":\"cancelled\"}]}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 10 h|You: barman, 22:00 to 06:00.|Second|22:00 to "
     "06:00|Cancelled|You work: barman, 22:00 to 06:00|This event is cancelled."},
};

static const words_case words_closed[] = {
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\",\"end_at\":\"2026-12-05T11:30\",\"to_night\":null,"
     "\"from_before\":true,\"begun\":true,\"wait_hours_count\":null,\"wait_minutes_count\":null,\"more_count\":2,"
     "\"my_state\":\"none\"}],\"events\":[{\"like\":\"event\",\"leads\":true}]",
     "Since Friday 4 December, 22:00|Velvet|Open until 11:30. 2 more events tonight.|You do not work "
     "tonight."},
    {"tonight",
     "\"events_count\":1,\"lead\":[{\"like\":\"lead\",\"to_night\":null}],\"events\":[{\"like\":\"event\",\"leads\":true}]",
     "Friday 4 December, 22:00 to 06:00|Velvet|Opens in 10 h|You: barman, 22:00 to 06:00."},
    {"tonight",
     "\"next_title\":\"Late Velvet\",\"next_day\":\"2027-01-22\",\"next_other_year\":false,\"next_in_days_count\":6,"
     "\"lead\":[{\"like\":\"next\",\"to_night\":null}]",
     "No event tonight. Next: Friday 22 January, 21:30 to 03:00|Late Velvet|In 6 days"},
    {"tonight",
     "\"lead\":[{\"like\":\"none\"}]",
     "No event tonight."},
};

static void words_check(ctest_t *test, const words_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        const screenfile_block *block = face_day_kit_read(cases[index].block, SCREENFILE_WIDE);
        int bytes = snprintf(words_data, sizeof words_data, "{%s,\"night\":{\"none\":[],\"rows\":[{\"like\":\"night\"%s%s}]}}", words_likes,
                             cases[index].night[0] == '\0' ? "" : ",", cases[index].night);
        CHECK(test, bytes > 0 && (size_t)bytes < sizeof words_data);
        CHECK_EQ_STR(test, block == NULL ? "no block" : say_kit_said(block->drawn.document, words_data), cases[index].said);
    }
}

static void t_the_line_of_tonight_s_event(ctest_t *test) {
    words_check(test, words_lead, sizeof words_lead / sizeof words_lead[0]);
}

static void t_nothing_left_tonight_names_the_next_event(ctest_t *test) {
    words_check(test, words_next, sizeof words_next / sizeof words_next[0]);
}

static void t_a_night_without_any_event(ctest_t *test) {
    words_check(test, words_none, sizeof words_none / sizeof words_none[0]);
}

static void t_each_trouble_has_its_sentence(ctest_t *test) {
    words_check(test, words_trouble, sizeof words_trouble / sizeof words_trouble[0]);
}

static void t_events_left_out_are_said(ctest_t *test) {
    words_check(test, words_left, sizeof words_left / sizeof words_left[0]);
}

static void t_a_night_has_only_cards_with_something_in_them(ctest_t *test) {
    words_check(test, words_plan, sizeof words_plan / sizeof words_plan[0]);
}

static void t_a_night_without_an_event_names_the_next_one(ctest_t *test) {
    words_check(test, words_calm, sizeof words_calm / sizeof words_calm[0]);
}

static void t_the_other_events_of_tonight(ctest_t *test) {
    words_check(test, words_other, sizeof words_other / sizeof words_other[0]);
}

static void t_a_closed_page_of_the_nights_hides_no_event(ctest_t *test) {
    words_check(test, words_closed, sizeof words_closed / sizeof words_closed[0]);
}

CTEST_SUITE("face_night_words",
            {"the_line_of_tonight_s_event", t_the_line_of_tonight_s_event},
            {"nothing_left_tonight_names_the_next_event", t_nothing_left_tonight_names_the_next_event},
            {"a_night_without_any_event", t_a_night_without_any_event},
            {"each_trouble_has_its_sentence", t_each_trouble_has_its_sentence},
            {"events_left_out_are_said", t_events_left_out_are_said},
            {"a_night_has_only_cards_with_something_in_them", t_a_night_has_only_cards_with_something_in_them},
            {"a_night_without_an_event_names_the_next_one", t_a_night_without_an_event_names_the_next_one},
            {"the_other_events_of_tonight", t_the_other_events_of_tonight},
            {"a_closed_page_of_the_nights_hides_no_event", t_a_closed_page_of_the_nights_hides_no_event})
