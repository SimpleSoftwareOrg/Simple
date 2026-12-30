#include "lib/mod/buildwork/catalog/buildwork_catalog.h"

static const ev_field buildwork_asked_fields[] = {
    {.name = "key", .scalar = EV_U8, .offset = offsetof(buildwork_asked, key), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "tree", .scalar = EV_U8, .offset = offsetof(buildwork_asked, tree), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "question", .scalar = EV_U8, .offset = offsetof(buildwork_asked, question), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "required", .scalar = EV_U8, .offset = offsetof(buildwork_asked, required), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "asker", .scalar = EV_U8, .offset = offsetof(buildwork_asked, asker), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(buildwork_asked, workspace), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "edit", .scalar = EV_U64, .offset = offsetof(buildwork_asked, edit), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "version", .scalar = EV_U64, .offset = offsetof(buildwork_asked, version), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "against", .scalar = EV_U64, .offset = offsetof(buildwork_asked, against), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "serves", .scalar = EV_U64, .offset = offsetof(buildwork_asked, serves), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "first_try", .scalar = EV_U64, .offset = offsetof(buildwork_asked, first_try), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "answer_to", .scalar = EV_U64, .offset = offsetof(buildwork_asked, answer_to), .count = 1},
    {.name = "work", .scalar = EV_U64, .offset = offsetof(buildwork_asked, work), .count = 1},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(buildwork_asked, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(buildwork_asked, person), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "day", .scalar = EV_U32, .offset = offsetof(buildwork_asked, day), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "question_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(buildwork_asked, question_bytes), .count = 1,
     .bounded = true, .low = 0, .high = BUILDWORK_QUESTION_MOST},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(buildwork_asked, kind), .count = 1,
     .bounded = true, .low = BUILDWORK_KIND_FOLDER, .high = BUILDWORK_KIND_REQUIRED},
    {.name = "use", .scalar = EV_U8, .offset = offsetof(buildwork_asked, use), .count = 1,
     .bounded = true, .low = BUILDWORK_USE_LOOK, .high = BUILDWORK_USE_LAND},
    {.name = "modes", .scalar = EV_U8, .offset = offsetof(buildwork_asked, modes), .count = 1,
     .bounded = true, .low = BUILDWORK_MODE_RELEASE, .high = BUILDWORK_MODES_ALL},
    {.name = "part", .scalar = EV_U8, .offset = offsetof(buildwork_asked, part), .count = 1,
     .bounded = true, .low = 1, .high = BUILDWORK_PARTS_MOST},
    {.name = "parts", .scalar = EV_U8, .offset = offsetof(buildwork_asked, parts), .count = 1,
     .bounded = true, .low = 1, .high = BUILDWORK_PARTS_MOST},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(buildwork_asked, why), .count = 1,
     .bounded = true, .low = BUILDWORK_WHY_FOLDERS, .high = BUILDWORK_WHY_PERSON},
    {.name = "try", .scalar = EV_U8, .offset = offsetof(buildwork_asked, try), .count = 1,
     .bounded = true, .low = 1, .high = BUILDWORK_TRIES_MOST},
    {.name = "fresh", .scalar = EV_U8, .offset = offsetof(buildwork_asked, fresh), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "helps", .scalar = EV_U8, .offset = offsetof(buildwork_asked, helps), .count = 1,
     .bounded = true, .low = BUILDWORK_HELPS_NOBODY, .high = BUILDWORK_HELPS_PART},
    {.name = "changed", .scalar = EV_U8, .offset = offsetof(buildwork_asked, changed), .count = 1,
     .bounded = true, .low = 0, .high = BUILDWORK_CHANGED_ALL},
    {.name = "targets", .scalar = EV_U32, .offset = offsetof(buildwork_asked, targets), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "not_machines", .scalar = EV_U32, .offset = offsetof(buildwork_asked, not_machines), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
};

static const ev_field buildwork_joined_fields[] = {
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(buildwork_joined, asked), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "with", .scalar = EV_U64, .offset = offsetof(buildwork_joined, with), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "waiting", .scalar = EV_U8, .offset = offsetof(buildwork_joined, waiting), .count = 1,
     .bounded = true, .low = 2, .high = BUILDWORK_WAITING_MOST},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(buildwork_joined, spare), .count = 7,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field buildwork_fit_wanted_fields[] = {
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(buildwork_fit_wanted, workspace), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "edit", .scalar = EV_U64, .offset = offsetof(buildwork_fit_wanted, edit), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "version", .scalar = EV_U64, .offset = offsetof(buildwork_fit_wanted, version), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "spare", .scalar = EV_U64, .offset = offsetof(buildwork_fit_wanted, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field buildwork_red_fields[] = {
    {.name = "check", .scalar = EV_U64, .offset = offsetof(buildwork_red, check), .count = 1},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(buildwork_red, status), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "modes", .scalar = EV_U8, .offset = offsetof(buildwork_red, modes), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "machine", .scalar = EV_U8, .offset = offsetof(buildwork_red, machine), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(buildwork_red, spare), .count = 5,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field buildwork_answered_fields[] = {
    {.name = "key", .scalar = EV_U8, .offset = offsetof(buildwork_answered, key), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "answer", .scalar = EV_U8, .offset = offsetof(buildwork_answered, answer), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "details", .scalar = EV_U8, .offset = offsetof(buildwork_answered, details), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "engine", .scalar = EV_U8, .offset = offsetof(buildwork_answered, engine), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "image", .scalar = EV_U8, .offset = offsetof(buildwork_answered, image), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(buildwork_answered, asked), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "repeats", .scalar = EV_U64, .offset = offsetof(buildwork_answered, repeats), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "work", .scalar = EV_U64, .offset = offsetof(buildwork_answered, work), .count = 1},
    {.name = "peak_bytes", .scalar = EV_U64, .offset = offsetof(buildwork_answered, peak_bytes), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "required", .scalar = EV_U32, .offset = offsetof(buildwork_answered, required), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "covered", .scalar = EV_U32, .offset = offsetof(buildwork_answered, covered), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "red", .scalar = EV_U32, .offset = offsetof(buildwork_answered, red), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "ran", .scalar = EV_U32, .offset = offsetof(buildwork_answered, ran), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "stored", .scalar = EV_U32, .offset = offsetof(buildwork_answered, stored), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "touched", .scalar = EV_U32, .offset = offsetof(buildwork_answered, touched), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "waited_ms", .scalar = EV_U32, .offset = offsetof(buildwork_answered, waited_ms), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "first_red_ms", .scalar = EV_U32, .offset = offsetof(buildwork_answered, first_red_ms), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "ended_ms", .scalar = EV_U32, .offset = offsetof(buildwork_answered, ended_ms), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(buildwork_answered, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reds", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(buildwork_answered, reds), .count = 1,
     .bounded = true, .low = 0, .high = BUILDWORK_REDS_ROOM},
    {.name = "checks", .scalar = EV_U8, .offset = offsetof(buildwork_answered, checks), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "verdict", .scalar = EV_U8, .offset = offsetof(buildwork_answered, verdict), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(buildwork_answered, reason), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "level", .scalar = EV_U8, .offset = offsetof(buildwork_answered, level), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "engine_class", .scalar = EV_U8, .offset = offsetof(buildwork_answered, engine_class), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "made", .scalar = EV_U8, .offset = offsetof(buildwork_answered, made), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "fault", .scalar = EV_U8, .offset = offsetof(buildwork_answered, fault), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(buildwork_answered, kind), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "use", .scalar = EV_U8, .offset = offsetof(buildwork_answered, use), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "fresh", .scalar = EV_U8, .offset = offsetof(buildwork_answered, fresh), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "tries", .scalar = EV_U8, .offset = offsetof(buildwork_answered, tries), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "machine", .scalar = EV_U8, .offset = offsetof(buildwork_answered, machine), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(buildwork_answered, why), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(buildwork_answered, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field buildwork_cancelled_fields[] = {
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(buildwork_cancelled, asked), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "edit", .scalar = EV_U64, .offset = offsetof(buildwork_cancelled, edit), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(buildwork_cancelled, why), .count = 1,
     .bounded = true, .low = BUILDWORK_ENDS_NEWER_EDIT, .high = BUILDWORK_ENDS_TAKEN_BACK},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(buildwork_cancelled, spare), .count = 7,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field buildwork_told_fields[] = {
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(buildwork_told, workspace), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "call", .scalar = EV_U64, .offset = offsetof(buildwork_told, call), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "about", .scalar = EV_U64, .offset = offsetof(buildwork_told, about), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "edit", .scalar = EV_U64, .offset = offsetof(buildwork_told, edit), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(buildwork_told, what), .count = 1,
     .bounded = true, .low = BUILDWORK_TELLS_ANSWERED, .high = BUILDWORK_TELLS_PROOF},
    {.name = "said", .scalar = EV_U8, .offset = offsetof(buildwork_told, said), .count = 1,
     .bounded = true, .low = BUILDWORK_SAID_GREEN, .high = BUILDWORK_SAID_PROOF},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(buildwork_told, spare), .count = 6,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field buildwork_withdrawn_fields[] = {
    {.name = "first", .scalar = EV_U64, .offset = offsetof(buildwork_withdrawn, first), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "last", .scalar = EV_U64, .offset = offsetof(buildwork_withdrawn, last), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "witness", .scalar = EV_U64, .offset = offsetof(buildwork_withdrawn, witness), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "night", .scalar = EV_U64, .offset = offsetof(buildwork_withdrawn, night), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "engine", .scalar = EV_U8, .offset = offsetof(buildwork_withdrawn, engine), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "image", .scalar = EV_U8, .offset = offsetof(buildwork_withdrawn, image), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(buildwork_withdrawn, person), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(buildwork_withdrawn, project), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(buildwork_withdrawn, why), .count = 1,
     .bounded = true, .low = BUILDWORK_DOUBT_FRESH, .high = BUILDWORK_DOUBT_PERSON},
    {.name = "running", .scalar = EV_U8, .offset = offsetof(buildwork_withdrawn, running), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(buildwork_withdrawn, spare), .count = 6,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field buildwork_proof_row_fields[] = {
    {.name = "tree", .scalar = EV_U8, .offset = offsetof(buildwork_proof_row, tree), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "path", .scalar = EV_U64, .offset = offsetof(buildwork_proof_row, path), .count = 1},
    {.name = "test", .scalar = EV_U64, .offset = offsetof(buildwork_proof_row, test), .count = 1},
    {.name = "fits", .scalar = EV_U8, .offset = offsetof(buildwork_proof_row, fits), .count = 1,
     .bounded = true, .low = BUILDWORK_FITS, .high = BUILDWORK_FITS_NO_TEST},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(buildwork_proof_row, spare), .count = 7,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field buildwork_proof_asked_fields[] = {
    {.name = "list", .scalar = EV_U8, .offset = offsetof(buildwork_proof_asked, list), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "tree", .scalar = EV_U8, .offset = offsetof(buildwork_proof_asked, tree), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "workspace", .scalar = EV_U64, .offset = offsetof(buildwork_proof_asked, workspace), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "edit", .scalar = EV_U64, .offset = offsetof(buildwork_proof_asked, edit), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "version", .scalar = EV_U64, .offset = offsetof(buildwork_proof_asked, version), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "call", .scalar = EV_U64, .offset = offsetof(buildwork_proof_asked, call), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(buildwork_proof_asked, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "rows", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(buildwork_proof_asked, rows), .count = 1,
     .bounded = true, .low = 1, .high = BUILDWORK_PROOFS_MOST},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(buildwork_proof_asked, spare), .count = 2,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field buildwork_proof_answered_fields[] = {
    {.name = "proof", .scalar = EV_U64, .offset = offsetof(buildwork_proof_answered, proof), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "answer", .scalar = EV_U64, .offset = offsetof(buildwork_proof_answered, answer), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "before", .scalar = EV_U64, .offset = offsetof(buildwork_proof_answered, before), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "test", .scalar = EV_U64, .offset = offsetof(buildwork_proof_answered, test), .count = 1},
    {.name = "row", .scalar = EV_U8, .offset = offsetof(buildwork_proof_answered, row), .count = 1,
     .bounded = true, .low = 1, .high = BUILDWORK_PROOFS_MOST},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(buildwork_proof_answered, outcome), .count = 1,
     .bounded = true, .low = BUILDWORK_PROOF, .high = BUILDWORK_PROOF_NO_TEST},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(buildwork_proof_answered, spare), .count = 6,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field buildwork_night_judged_fields[] = {
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(buildwork_night_judged, asked), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "answer", .scalar = EV_U64, .offset = offsetof(buildwork_night_judged, answer), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "compared", .scalar = EV_U64, .offset = offsetof(buildwork_night_judged, compared), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "version", .scalar = EV_U64, .offset = offsetof(buildwork_night_judged, version), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "since", .scalar = EV_U64, .offset = offsetof(buildwork_night_judged, since), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "details", .scalar = EV_U8, .offset = offsetof(buildwork_night_judged, details), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "day", .scalar = EV_U32, .offset = offsetof(buildwork_night_judged, day), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(buildwork_night_judged, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "differs", .scalar = EV_U32, .offset = offsetof(buildwork_night_judged, differs), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(buildwork_night_judged, result), .count = 1,
     .bounded = true, .low = BUILDWORK_NIGHT_SAME, .high = BUILDWORK_NIGHT_NOTHING},
    {.name = "missed", .scalar = EV_U8, .offset = offsetof(buildwork_night_judged, missed), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "repeats", .scalar = EV_U8, .offset = offsetof(buildwork_night_judged, repeats), .count = 1,
     .bounded = true, .low = 0, .high = BUILDWORK_REPEATS_MOST},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(buildwork_night_judged, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U64, .offset = offsetof(buildwork_night_judged, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field buildwork_returned_fields[] = {
    {.name = "answer", .scalar = EV_U8, .offset = offsetof(buildwork_returned, answer), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "details", .scalar = EV_U8, .offset = offsetof(buildwork_returned, details), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(buildwork_returned, asked), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "own", .scalar = EV_U64, .offset = offsetof(buildwork_returned, own), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "spare", .scalar = EV_U64, .offset = offsetof(buildwork_returned, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field buildwork_list_taken_fields[] = {
    {.name = "list", .scalar = EV_U8, .offset = offsetof(buildwork_list_taken, list), .count = BUILDWORK_DIGEST_BYTES},
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(buildwork_list_taken, asked), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "answered", .scalar = EV_U64, .offset = offsetof(buildwork_list_taken, answered), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(buildwork_list_taken, what), .count = 1,
     .bounded = true, .low = BUILDWORK_TAKEN_TO_BUILD, .high = BUILDWORK_TAKEN_TO_REPEAT},
    {.name = "round", .scalar = EV_U8, .offset = offsetof(buildwork_list_taken, round), .count = 1,
     .bounded = true, .low = 0, .high = BUILDWORK_REPEATS_MOST},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(buildwork_list_taken, spare), .count = 6,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry buildwork_asked_entry = {
    .name = "buildwork.asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buildwork_asked),
    .fields = buildwork_asked_fields, .field_count = sizeof buildwork_asked_fields / sizeof buildwork_asked_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BUILDWORK_QUESTION_MOST};

const ev_entry buildwork_joined_entry = {
    .name = "buildwork.joined", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buildwork_joined),
    .fields = buildwork_joined_fields, .field_count = sizeof buildwork_joined_fields / sizeof buildwork_joined_fields[0]};

const ev_entry buildwork_fit_wanted_entry = {
    .name = "buildwork.fit_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buildwork_fit_wanted),
    .fields = buildwork_fit_wanted_fields, .field_count = sizeof buildwork_fit_wanted_fields / sizeof buildwork_fit_wanted_fields[0]};

const ev_entry buildwork_answered_entry = {
    .name = "buildwork.answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buildwork_answered),
    .fields = buildwork_answered_fields, .field_count = sizeof buildwork_answered_fields / sizeof buildwork_answered_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = BUILDWORK_REDS_ROOM * sizeof(buildwork_red), .tail_record_bytes = sizeof(buildwork_red),
    .tail_fields = buildwork_red_fields, .tail_field_count = sizeof buildwork_red_fields / sizeof buildwork_red_fields[0]};

const ev_entry buildwork_cancelled_entry = {
    .name = "buildwork.cancelled", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buildwork_cancelled),
    .fields = buildwork_cancelled_fields, .field_count = sizeof buildwork_cancelled_fields / sizeof buildwork_cancelled_fields[0]};

const ev_entry buildwork_told_entry = {
    .name = "buildwork.told", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buildwork_told),
    .fields = buildwork_told_fields, .field_count = sizeof buildwork_told_fields / sizeof buildwork_told_fields[0]};

const ev_entry buildwork_withdrawn_entry = {
    .name = "buildwork.withdrawn", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buildwork_withdrawn),
    .fields = buildwork_withdrawn_fields, .field_count = sizeof buildwork_withdrawn_fields / sizeof buildwork_withdrawn_fields[0]};

const ev_entry buildwork_proof_asked_entry = {
    .name = "buildwork.proof_asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buildwork_proof_asked),
    .fields = buildwork_proof_asked_fields, .field_count = sizeof buildwork_proof_asked_fields / sizeof buildwork_proof_asked_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = BUILDWORK_PROOFS_ROOM * sizeof(buildwork_proof_row), .tail_record_bytes = sizeof(buildwork_proof_row),
    .tail_fields = buildwork_proof_row_fields, .tail_field_count = sizeof buildwork_proof_row_fields / sizeof buildwork_proof_row_fields[0]};

const ev_entry buildwork_proof_answered_entry = {
    .name = "buildwork.proof_answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buildwork_proof_answered),
    .fields = buildwork_proof_answered_fields, .field_count = sizeof buildwork_proof_answered_fields / sizeof buildwork_proof_answered_fields[0]};

const ev_entry buildwork_night_judged_entry = {
    .name = "buildwork.night_judged", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buildwork_night_judged),
    .fields = buildwork_night_judged_fields, .field_count = sizeof buildwork_night_judged_fields / sizeof buildwork_night_judged_fields[0]};

const ev_entry buildwork_returned_entry = {
    .name = "buildwork.returned", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buildwork_returned),
    .fields = buildwork_returned_fields, .field_count = sizeof buildwork_returned_fields / sizeof buildwork_returned_fields[0]};

const ev_entry buildwork_list_taken_entry = {
    .name = "buildwork.list_taken", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buildwork_list_taken),
    .fields = buildwork_list_taken_fields, .field_count = sizeof buildwork_list_taken_fields / sizeof buildwork_list_taken_fields[0]};

static const ev_entry *const buildwork_entries[] = {
    &buildwork_asked_entry,
    &buildwork_joined_entry,
    &buildwork_fit_wanted_entry,
    &buildwork_answered_entry,
    &buildwork_cancelled_entry,
    &buildwork_told_entry,
    &buildwork_withdrawn_entry,
    &buildwork_proof_asked_entry,
    &buildwork_proof_answered_entry,
    &buildwork_night_judged_entry,
    &buildwork_returned_entry,
    &buildwork_list_taken_entry,
};

const ev_catalog buildwork_library = {
    .name = "buildwork",
    .scope = EV_SCOPE_LIBRARY,
    .entries = buildwork_entries,
    .entry_count = sizeof buildwork_entries / sizeof buildwork_entries[0],
};
