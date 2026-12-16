#ifndef APPS_CLUB_APP_CLUB_HOUSE_BINDINGS_H
#define APPS_CLUB_APP_CLUB_HOUSE_BINDINGS_H

    {.system = CLUB_HOUSE, .kind = KNOWHOW_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = CLUB_HOUSE, .kind = KNOWHOW_CLOCK_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = CLUB_HOUSE, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_CLOCK},
    {.system = CLUB_HOUSE, .kind = KNOWHOW_IO_BLOB_PART, .reply = KNOWHOW_IO_BLOB_STORED, .driver = ROOT_DRIVER_BLOBS},
    {.system = CLUB_HOUSE, .kind = KNOWHOW_IO_BLOB_CLOSE, .reply = KNOWHOW_IO_BLOB_STORED, .driver = ROOT_DRIVER_BLOBS},
    {.system = CLUB_HOUSE, .kind = CASES_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = CLUB_HOUSE, .kind = CASES_CLOCK_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = CLUB_HOUSE, .kind = CASES_UPLOAD_ASKED, .driver = ROOT_DRIVER_MEDIA},
    {.system = CLUB_HOUSE, .kind = CASES_UPLOAD_FINISHED, .driver = ROOT_DRIVER_MEDIA},
    {.system = CLUB_HOUSE, .kind = CASES_UPLOAD_SENT, .driver = ROOT_DRIVER_MEDIA},
    {.system = CLUB_HOUSE, .kind = CASES_UPLOAD_ANSWER, .driver = ROOT_DRIVER_MEDIA},
    {.system = CLUB_HOUSE, .kind = CASES_UPLOAD_SERVE, .driver = ROOT_DRIVER_MEDIA},
    {.system = CLUB_HOUSE, .kind = CASES_UPLOAD_REVOKED, .driver = ROOT_DRIVER_MEDIA},
    {.system = CLUB_HOUSE, .kind = CASES_UPLOAD_SWEEP, .driver = ROOT_DRIVER_MEDIA},
    {.system = CLUB_HOUSE, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_MEDIA},
    {.system = CLUB_HOUSE, .kind = CASES_EXPORT_WRITE, .driver = ROOT_DRIVER_EXPORTS},
    {.system = CLUB_HOUSE, .kind = CASES_EXPORT_DROP, .driver = ROOT_DRIVER_EXPORTS},

#endif
