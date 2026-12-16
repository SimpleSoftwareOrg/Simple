#include "systems/house/cases/catalog/cases_schemas.h"

const char cases_set_person_schema[] =
    "{\"type\":\"object\",\"properties\":{\"profile\":{\"type\":\"integer\",\"description\":\"The profile to change; left out, "
    "a new profile is made.\"},\"alias\":{\"type\":\"string\",\"description\":\"1 to 64 bytes: an alias such as guest-a, never "
    "a real name. Required for a new profile.\"},\"description\":{\"type\":\"string\",\"description\":\"How to recognise the "
    "person, at most 3000 bytes. Use an alias, never a real name.\"},\"contacts\":{\"type\":\"string\",\"description\":\"How to reach the "
    "person, at most 1000 bytes. Use an alias, never a real name.\"}},\"additionalProperties\":false}";

const char cases_person_schema[] =
    "{\"type\":\"object\",\"properties\":{\"profile\":{\"type\":\"integer\",\"description\":\"The profile number.\"}},"
    "\"required\":[\"profile\"],\"additionalProperties\":false}";

const char cases_page_schema[] =
    "{\"type\":\"object\",\"properties\":{\"offset\":{\"type\":\"integer\",\"minimum\":0,\"default\":0}},"
    "\"additionalProperties\":false}";

const char cases_role_schema[] =
    "{\"type\":\"object\",\"properties\":{\"case\":{\"type\":\"integer\",\"description\":\"The case number.\"},\"profile\":"
    "{\"type\":\"integer\",\"description\":\"The profile number.\"},\"role\":{\"type\":\"string\",\"enum\":[\"subject\","
    "\"victim\",\"witness\",\"reporter\",\"staff\",\"none\"],\"description\":\"The profile's part in the case; none takes it "
    "out of the case.\"}},\"required\":[\"case\",\"profile\",\"role\"],\"additionalProperties\":false}";

const char cases_relate_schema[] =
    "{\"type\":\"object\",\"properties\":{\"case\":{\"type\":\"integer\",\"description\":\"The case number.\"},\"other\":"
    "{\"type\":\"integer\",\"description\":\"The other case number.\"},\"related\":{\"type\":\"boolean\",\"default\":true,"
    "\"description\":\"false takes the link away.\"}},\"required\":[\"case\",\"other\"],\"additionalProperties\":false}";

const char cases_entry_schema[] =
    "{\"type\":\"object\",\"properties\":{\"case\":{\"type\":\"integer\",\"description\":\"The case number.\"},\"text\":"
    "{\"type\":\"string\",\"description\":\"What was seen or said, 1 to 32000 bytes; new line and tab are its only control "
    "characters. Use an alias, never a real name.\"},\"source\":{\"type\":\"string\",\"enum\":[\"staff\",\"guest\",\"camera\","
    "\"authority\",\"other\"],\"default\":\"staff\"}},\"required\":[\"case\",\"text\"],\"additionalProperties\":false}";

const char cases_entries_schema[] =
    "{\"type\":\"object\",\"properties\":{\"case\":{\"type\":\"integer\",\"description\":\"The case number.\"},\"offset\":"
    "{\"type\":\"integer\",\"minimum\":0,\"default\":0}},\"required\":[\"case\"],\"additionalProperties\":false}";

const char cases_action_schema[] =
    "{\"type\":\"object\",\"properties\":{\"case\":{\"type\":\"integer\",\"description\":\"The case number.\"},\"number\":"
    "{\"type\":\"integer\",\"description\":\"The action to change; left out, a new action is added.\"},\"what\":{\"type\":"
    "\"string\",\"description\":\"What is to be done, 1 to 500 bytes. Required for a new action. "
    "Use an alias, never a real name.\"},\"due\":{\"type\":"
    "\"string\",\"description\":\"The day it is due, YYYY-MM-DD.\"},\"assignee\":{\"type\":\"integer\",\"description\":\"The "
    "directory person who does it.\"}},\"required\":[\"case\"],\"additionalProperties\":false}";

const char cases_done_schema[] =
    "{\"type\":\"object\",\"properties\":{\"case\":{\"type\":\"integer\",\"description\":\"The case number.\"},\"number\":"
    "{\"type\":\"integer\",\"description\":\"The action number.\"},\"result\":{\"type\":\"string\",\"description\":\"What came "
    "of it, at most 2000 bytes. Use an alias, never a real name.\"},\"done\":{\"type\":\"boolean\",\"default\":true,\"description\":\"false opens the action "
    "again.\"}},\"required\":[\"case\",\"number\"],\"additionalProperties\":false}";

const char cases_outcome_schema[] =
    "{\"type\":\"object\",\"properties\":{\"case\":{\"type\":\"integer\",\"description\":\"The case number.\"},\"profile\":"
    "{\"type\":\"integer\",\"description\":\"A profile of the case.\"},\"outcome\":{\"type\":\"string\",\"enum\":[\"withdrawn\","
    "\"talked\",\"warned\",\"banned\",\"reported\"]},\"day\":{\"type\":\"string\",\"description\":\"The day it was decided, "
    "YYYY-MM-DD. Left out, it stays for the same outcome, else it is today.\"},\"from\":{\"type\":\"string\",\"description\":\"A ban's first "
    "night, YYYY-MM-DD.\"},"
    "\"until\":{\"type\":\"string\",\"description\":\"A ban's last night, included, YYYY-MM-DD.\"},\"scope\":{\"type\":\"string\",\"enum\":"
    "[\"all\",\"series\"],\"description\":\"A ban from every event, or from the series named. Left out, an existing ban "
    "keeps its own; a new ban is from every event.\"},"
    "\"series\":{\"type\":\"string\",\"description\":\"Up to 4 calendar series ids of 32 hex digits, separated by spaces.\"},"
    "\"authority\":{\"type\":\"string\",\"description\":\"The authority told, at most 160 bytes; no real names of people. "
    "Left out, the old text stays; an empty text clears it.\"},\"reference\":{\"type\":"
    "\"string\",\"description\":\"Its reference, at most 160 bytes; no real names of people. "
    "Left out, the old text stays; an empty text clears it.\"}},\"required\":[\"case\",\"profile\",\"outcome\"],"
    "\"additionalProperties\":false}";

const char cases_audit_schema[] =
    "{\"type\":\"object\",\"properties\":{\"show\":{\"type\":\"string\",\"enum\":[\"allowed\",\"refused\"],\"default\":"
    "\"allowed\",\"description\":\"allowed shows what was seen and changed; refused shows the calls that were turned down.\"},"
    "\"case\":{\"type\":\"integer\",\"description\":\"Only this case.\"},\"profile\":{\"type\":\"integer\",\"description\":"
    "\"Only this profile.\"},\"person\":{\"type\":\"integer\",\"description\":\"Only calls of this directory person.\"},"
    "\"from\":{\"type\":\"string\",\"description\":\"First day, YYYY-MM-DD.\"},\"until\":{\"type\":\"string\",\"description\":"
    "\"Last day, YYYY-MM-DD.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192,\"default\":0}},"
    "\"additionalProperties\":false}";

const char cases_erase_schema[] =
    "{\"type\":\"object\",\"properties\":{\"case\":{\"type\":\"integer\",\"description\":\"The case to erase; give this or "
    "profile.\"},\"profile\":{\"type\":\"integer\",\"description\":\"The profile to erase; give this or case.\"},\"reason\":"
    "{\"type\":\"string\",\"description\":\"Why it is erased, 1 to 512 bytes. Use an alias, never a real name.\"},"
    "\"confirm\":{\"type\":\"string\",\"description\":\"The words erase case or erase profile and the number, given only "
    "after an owner has said yes to erasing exactly that. Without it nothing is erased.\"}},"
    "\"required\":[\"reason\"],\"additionalProperties\":false}";

const char cases_export_schema[] =
    "{\"type\":\"object\",\"properties\":{\"case\":{\"type\":\"integer\",\"description\":\"The case to export.\"}},"
    "\"required\":[\"case\"],\"additionalProperties\":false}";
