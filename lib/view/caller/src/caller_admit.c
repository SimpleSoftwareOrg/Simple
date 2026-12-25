#include <stddef.h>

#include "lib/view/caller/src/caller_internal.h"

static const char no_caller_text[] =
    "Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy.";
static const char cannot_check_text[] = "Refused: the server cannot check sign-ins right now. Try again in a minute.";
static const char expired_text[] = "Refused: the sign-in has expired or is not valid yet. Sign in again, then retry.";
static const char no_email_text[] = "Refused: the sign-in carries no usable email address.";
static const char other_service_text[] = "Refused: this service token is not allowed here.";
static const char service_action_text[] = "Refused: this service token may not use this action. Nothing changed.";
static const char reserved_email_text[] = "Refused: this sign-in email is reserved for a service.";

static caller_admission refused(uint8_t kind, const char *text, size_t length) {
    caller_admission admission = {.kind = kind, .refusal = {text, length}, .email = caller_empty()};
    return admission;
}

static caller_admission refused_with(const char *text, size_t length) {
    return refused(CALLER_ADMIT_REFUSED, text, length);
}

static caller_admission nobody(void) {
    return refused(CALLER_ADMIT_NONE, no_caller_text, sizeof no_caller_text - 1u);
}

core_str_t caller_action_refusal(void) {
    return (core_str_t){service_action_text, sizeof service_action_text - 1u};
}

static caller_admission admitted(core_str_t email) {
    caller_admission admission = {.kind = CALLER_ADMIT_EMAIL, .refusal = caller_empty(), .email = email};
    return admission;
}

static caller_admission admitted_service(uint8_t identity, core_str_t email) {
    caller_admission admission = {.kind = CALLER_ADMIT_SERVICE, .service = identity, .refusal = caller_empty(), .email = email};
    admission.reader = identity == CALLER_IDENTITY_READER ? 1u : 0u;
    return admission;
}

static core_str_t email_of_service(const caller_emails *emails, uint8_t identity) {
    switch (identity) {
    case CALLER_IDENTITY_READER:
        return emails->reader;
    case HTTP_IDENTITY_DESK:
        return emails->desk;
    case HTTP_IDENTITY_INBOX:
        return emails->inbox;
    default:
        return caller_empty();
    }
}

static bool emails_readable(const caller_emails *emails) {
    return caller_text_readable(emails->reader) && caller_text_readable(emails->desk) && caller_text_readable(emails->inbox);
}

static bool reserved_for_service(core_str_t email, const caller_emails *emails) {
    return caller_email_reserved(email, emails->reader) || caller_email_reserved(email, emails->desk) ||
           caller_email_reserved(email, emails->inbox);
}

static bool email_usable(core_str_t email, size_t most) {
    return email.len > 0 && email.len <= most && caller_text_readable(email);
}

static caller_admission take_person(core_str_t email, const caller_emails *emails) {
    if (!email_usable(email, HTTP_EMAIL_MAX)) {
        return refused_with(no_email_text, sizeof no_email_text - 1u);
    }
    if (!emails_readable(emails)) {
        return refused_with(cannot_check_text, sizeof cannot_check_text - 1u);
    }
    if (reserved_for_service(email, emails)) {
        return refused_with(reserved_email_text, sizeof reserved_email_text - 1u);
    }
    return admitted(email);
}

static caller_admission take_identity(const caller_check *check, core_str_t email, const caller_emails *emails) {
    core_str_t service_email = email_of_service(emails, check->identity);
    if (check->identity == CALLER_IDENTITY_EMAIL) {
        return take_person(email, emails);
    }
    if (check->identity < CALLER_IDENTITY_READER || check->identity > HTTP_IDENTITY_MAX) {
        return refused_with(no_email_text, sizeof no_email_text - 1u);
    }
    if (!email_usable(service_email, HTTP_EMAIL_MAX)) {
        return refused_with(other_service_text, sizeof other_service_text - 1u);
    }
    return admitted_service(check->identity, service_email);
}

static uint8_t class_of_check(const caller_check *check) {
    uint8_t derived = caller_class_of_verdict(check->verdict);
    return derived == check->verdict_class ? derived : CALLER_CLASS_UNKNOWN;
}

static caller_admission admit_enforced(const caller_check *check, const caller_parts *parts, const caller_emails *emails) {
    switch (class_of_check(check)) {
    case CALLER_CLASS_PASS:
        return take_identity(check, parts->email, emails);
    case CALLER_CLASS_FORGED:
        return refused(CALLER_ADMIT_FORGED, caller_empty().ptr, 0);
    case CALLER_CLASS_STALE:
        return refused_with(expired_text, sizeof expired_text - 1u);
    case CALLER_CLASS_NO_EMAIL:
        return refused_with(no_email_text, sizeof no_email_text - 1u);
    default:
        return refused_with(cannot_check_text, sizeof cannot_check_text - 1u);
    }
}

static caller_admission admit_logged(const caller_check *check, const caller_parts *parts) {
    core_str_t claim = parts->claim;
    if (check->verdict >= CALLER_VERDICTS || class_of_check(check) == CALLER_CLASS_UNKNOWN ||
        check->identity > CALLER_IDENTITY_OTHER) {
        return nobody();
    }
    if (check->verdict == CALLER_VERDICT_OK) {
        claim = check->identity == CALLER_IDENTITY_EMAIL ? parts->email : caller_empty();
    }
    return email_usable(claim, HTTP_CLAIM_MAX) ? admitted(claim) : nobody();
}

caller_admission caller_admit_services(const caller_check *check, const caller_parts *parts, const caller_emails *emails) {
    caller_parts given = {caller_empty(), caller_empty(), caller_empty()};
    if (parts != NULL) {
        given = *parts;
    }
    if (check == NULL || emails == NULL || check->checked != 1u || check->present != 1u) {
        return nobody();
    }
    if (check->mode == CALLER_MODE_LOG) {
        return admit_logged(check, &given);
    }
    if (check->mode == CALLER_MODE_ENFORCE) {
        return admit_enforced(check, &given, emails);
    }
    return nobody();
}

caller_admission caller_admit(const caller_check *check, const caller_parts *parts, core_str_t service_email) {
    caller_emails emails = {service_email, caller_empty(), caller_empty()};
    return caller_admit_services(check, parts, &emails);
}
