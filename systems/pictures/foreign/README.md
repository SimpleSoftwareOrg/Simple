# pictures.foreign catalog

The foreign catalog of the system `pictures` (scope 15, kinds from 61,440): the facts of other systems that decide what is printed on a picture and
who may act. It lists the owners' entries by pointer and owns none.

| Index | Kind | Entry | Says |
|---:|---|---|---|
| 0 | `PICTURES_FOREIGN_CALENDAR_EVENT_SET` | `calendar.event_set` | an event is new, moved or changed |
| 1 | `PICTURES_FOREIGN_CALENDAR_EVENT_NAMED` | `calendar.event_named` | its name |
| 2 | `PICTURES_FOREIGN_CALENDAR_EVENT_SLUGGED` | `calendar.event_slugged` | its slug |
| 3 | `PICTURES_FOREIGN_CALENDAR_EVENT_REMOVED` | `calendar.event_removed` | it left the calendar |
| 4 | `PICTURES_FOREIGN_CALENDAR_EVENT_CONTENT_SET` | `calendar.event_content_set` | line-up, descriptions, dress code |
| 5 | `PICTURES_FOREIGN_CALENDAR_EVENT_IMAGES_SET` | `calendar.event_images_set` | its pictures on the website |
| 6 | `PICTURES_FOREIGN_CALENDAR_EVENT_SERIES_SET` | `calendar.event_series_set` | the series it belongs to |
| 7 | `PICTURES_FOREIGN_CALENDAR_SERIES_SET` | `calendar.series_set` | a series and its name |
| 8 | `PICTURES_FOREIGN_CALENDAR_SERIES_REMOVED` | `calendar.series_removed` | a series is gone |
| 9 | `PICTURES_FOREIGN_CALENDAR_BRAND_SET` | `calendar.brand_set` | a brand and its name |
| 10 | `PICTURES_FOREIGN_PEOPLE_ADDED` | `people.added` | a person of the directory |
| 11 | `PICTURES_FOREIGN_PEOPLE_NAMED` | `people.named` | their name |
| 12 | `PICTURES_FOREIGN_PEOPLE_EMAIL_SET` | `people.email_set` | their e-mail |
| 13 | `PICTURES_FOREIGN_PEOPLE_REMOVED` | `people.removed` | they left |
| 14 | `PICTURES_FOREIGN_PEOPLE_OWNERS_SEEDED` | `people.owners_seeded` | the e-mails of the owners |
| 15 | `PICTURES_FOREIGN_EDITORIAL_POSTING_APPROVER_SET` | `editorial.posting_approver_set` | who may approve |
| 16 | `PICTURES_FOREIGN_EDITORIAL_POSTING_EDITOR_SET` | `editorial.posting_editor_set` | who may edit |

All are listed now, although some are used later: an old kind can be routed into a new system freely, into an existing one only as a step that cannot
be taken back. An application that links `pictures` routes the `calendar` and `people` facts from Venue and the two `editorial` facts from Posting.

`sets.book` folds `calendar.event_set`. No other entry has a reader yet.

The lock is produced by `python3 -I -B tools/evlock.py write systems/pictures/foreign`.

## Tests

`pictures_foreign_lock_test` (layout and lock), `pictures_foreign_entries_test` (name, scope, order, kinds by value, borders).
