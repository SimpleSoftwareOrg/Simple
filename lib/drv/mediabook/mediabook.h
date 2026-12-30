#ifndef LIB_DRV_MEDIABOOK_MEDIABOOK_H
#define LIB_DRV_MEDIABOOK_MEDIABOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/upload/catalog/upload_catalog.h"

enum {
    MBOOK_PERMITS = 32,
    MBOOK_PERMIT_MS = 600000,
    MBOOK_UNUSED_MS = 10000,
    MBOOK_UPLOADS = 16,
    MBOOK_UPLOAD_MS = 3600000,
    MBOOK_PEOPLE = 64,
    MBOOK_NONE = 255
};

enum {
    MBOOK_READS_MINUTE = 60,
    MBOOK_READS_HOUR = 600,
    MBOOK_MISSES = 20,
    MBOOK_OPENS_HOUR = 60,
    MBOOK_MINUTE_MS = 60000,
    MBOOK_MISSES_MS = 600000,
    MBOOK_HOUR_MS = 3600000
};

typedef struct mbook_email {
    size_t len;
    char text[UPLOAD_EMAIL_MAX + 1];
} mbook_email;

typedef enum mbook_phase { MBOOK_FREE = 0, MBOOK_OPEN = 1, MBOOK_ENDED = 2 } mbook_phase;

typedef struct mbook_permit {
    uint64_t granted_ms;
    uint64_t sent;
    upload_serve serve;
    mbook_phase phase;
    uint32_t running;
    bool used;
    bool missing;
    bool original;
    mbook_email email;
    upload_hash parts[UPLOAD_PARTS_MAX];
} mbook_permit;

typedef struct mbook_permits {
    mbook_permit rows[MBOOK_PERMITS];
} mbook_permits;

typedef struct mbook_grant {
    upload_serve serve;
    mbook_email email;
    const unsigned char *hashes;
    uint32_t hash_bytes;
    bool original;
} mbook_grant;

typedef struct mbook_file {
    const mbook_email *email;
    uint32_t media;
    uint8_t store;
} mbook_file;

typedef enum mbook_end { MBOOK_END_PART = 0, MBOOK_END_WHOLE = 1, MBOOK_END_MISSING = 2 } mbook_end;

typedef enum mbook_stage {
    MBOOK_STAGE_FREE = 0,
    MBOOK_STAGE_ASKED = 1,
    MBOOK_STAGE_TAKING = 2,
    MBOOK_STAGE_ENDING = 3,
    MBOOK_STAGE_STORING = 4,
    MBOOK_STAGE_TELLING = 5,
    MBOOK_STAGE_WAITING = 6,
    MBOOK_STAGE_CLEARING = 7
} mbook_stage;

typedef struct mbook_upload {
    uint64_t since_ms;
    uint64_t bytes;
    uint64_t stored;
    uint64_t conn;
    uint32_t upload;
    uint32_t parts;
    mbook_stage stage;
    mbook_email email;
} mbook_upload;

typedef struct mbook_uploads {
    mbook_upload rows[MBOOK_UPLOADS];
} mbook_uploads;

typedef enum mbook_act { MBOOK_ACT_READ = 0, MBOOK_ACT_MISS = 1, MBOOK_ACT_OPEN = 2 } mbook_act;

typedef struct mbook_window {
    uint64_t began_ms;
    uint32_t count;
} mbook_window;

typedef struct mbook_person {
    uint64_t last_ms;
    mbook_window reads_minute;
    mbook_window reads_hour;
    mbook_window misses;
    mbook_window opens_hour;
    mbook_email email;
} mbook_person;

typedef struct mbook_rates {
    mbook_person rows[MBOOK_PEOPLE];
} mbook_rates;

__attribute__((warn_unused_result)) bool mbook_email_set(mbook_email *email, core_str_t text);
__attribute__((warn_unused_result)) bool mbook_email_same(const mbook_email *left, const mbook_email *right);

__attribute__((warn_unused_result)) uint32_t mbook_permit_open(mbook_permits *permits, const mbook_grant *grant, uint64_t now_ms);
__attribute__((warn_unused_result)) uint32_t mbook_permit_find(const mbook_permits *permits, const mbook_file *file, uint64_t now_ms);
__attribute__((warn_unused_result)) bool mbook_permit_live(const mbook_permits *permits, uint32_t index, uint64_t conn);
void mbook_permit_begin(mbook_permits *permits, uint32_t index);
void mbook_permit_add(mbook_permits *permits, uint32_t index, uint64_t bytes);
void mbook_permit_finish(mbook_permits *permits, uint32_t index, mbook_end end);
void mbook_permit_revoke(mbook_permits *permits, uint64_t conn);
void mbook_permits_age(mbook_permits *permits, uint64_t now_ms);
__attribute__((warn_unused_result)) uint32_t mbook_permit_ended(const mbook_permits *permits, upload_sent *record);
void mbook_permit_free(mbook_permits *permits, uint32_t index);
__attribute__((warn_unused_result)) uint32_t mbook_permits_taken(const mbook_permits *permits);

__attribute__((warn_unused_result)) uint32_t mbook_upload_open(mbook_uploads *uploads, const mbook_upload *upload);
__attribute__((warn_unused_result)) bool mbook_upload_named(mbook_uploads *uploads, uint32_t index, uint32_t number);
__attribute__((warn_unused_result)) uint32_t mbook_upload_of(const mbook_uploads *uploads, uint64_t conn);
__attribute__((warn_unused_result)) uint32_t mbook_upload_at(const mbook_uploads *uploads, mbook_stage stage);
__attribute__((warn_unused_result)) uint32_t mbook_upload_part_bytes(const mbook_uploads *uploads, uint32_t index, uint32_t part);
__attribute__((warn_unused_result)) uint32_t mbook_upload_find(const mbook_uploads *uploads, uint32_t upload, const mbook_email *email);
__attribute__((warn_unused_result)) bool mbook_upload_mark(mbook_uploads *uploads, uint32_t index, uint32_t part);
__attribute__((warn_unused_result)) bool mbook_upload_complete(const mbook_uploads *uploads, uint32_t index);
__attribute__((warn_unused_result)) uint32_t mbook_upload_stale(const mbook_uploads *uploads, uint64_t now_ms);
void mbook_uploads_clamp(mbook_uploads *uploads, uint64_t now_ms);
void mbook_upload_free(mbook_uploads *uploads, uint32_t index);

__attribute__((warn_unused_result)) bool mbook_allowed(const mbook_rates *rates, const mbook_email *email, mbook_act act, uint64_t now_ms);
void mbook_note(mbook_rates *rates, const mbook_email *email, mbook_act act, uint64_t now_ms);

#endif
