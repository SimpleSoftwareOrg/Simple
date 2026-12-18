#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_F533_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_F533_H

    {.family = "knowhow", .name = "create", .summary = "Write a new article (staff; owners-only access needs an owner).", .tool = "create_knowhow_article"},
    {.family = "knowhow", .name = "update", .summary = "Make a new version of an article (owners).", .tool = "update_knowhow_article"},
    {.family = "knowhow", .name = "get", .summary = "Read an article or an earlier version.", .tool = "get_knowhow_article"},
    {.family = "knowhow", .name = "list", .summary = "The articles, by category, tag or staleness.", .tool = "list_knowhow_articles"},
    {.family = "knowhow", .name = "search", .summary = "Find a text in the articles.", .tool = "search_knowhow"},
    {.family = "knowhow", .name = "history", .summary = "An article's versions and who changed them.", .tool = "get_knowhow_history"},
    {.family = "knowhow", .name = "restore", .summary = "Bring back an earlier version (owners).", .tool = "restore_knowhow_version"},

#endif
