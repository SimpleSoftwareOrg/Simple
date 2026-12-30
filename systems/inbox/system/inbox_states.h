#ifndef SYSTEMS_INBOX_SYSTEM_INBOX_STATES_H
#define SYSTEMS_INBOX_SYSTEM_INBOX_STATES_H

#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/outcall/outcall.h"
#include "systems/inbox/mail/inbox_setup/inbox_setup.h"
#include "systems/inbox/mail/inbox_view/inbox_view.h"
#include "systems/inbox/mail/mail_actor/mail_actor.h"
#include "systems/inbox/mail/mail_bridge/mail_bridge.h"
#include "systems/inbox/mail/mail_link/mail_link.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"
#include "systems/inbox/mail/waiting_summary/waiting_summary.h"
#include "systems/inbox/sources/hooks_in/hooks_in.h"
#include "systems/inbox/sources/hooks_send/hooks_send.h"
#include "systems/inbox/sources/reviews_in/reviews_in.h"
#include "systems/inbox/sources/reviews_send/reviews_send.h"
#include "systems/inbox/sources/sources_setup/sources_setup.h"
#include "systems/inbox/sources/submit_ask/submit_ask.h"
#include "systems/inbox/sources/telegram_in/telegram_in.h"
#include "systems/inbox/sources/telegram_send/telegram_send.h"

typedef struct inbox_states {
    messages_state messages;
    replies_state replies;
    inbox_view_state mail_view;
    inbox_setup_state mail_setup;
    declare_state mail_declare;
    call_state mail_call;
    mail_actor_state mail_actor;
    mail_link_state mail_link;
    mail_bridge_state mail_bridge;
    waiting_summary_state waiting_summary;
    telegram_in_state telegram_in;
    reviews_in_state reviews_in;
    hooks_in_state hooks_in;
    outcall_state outcall;
    submit_ask_state submit_ask;
    sources_setup_state sources_setup;
    declare_state sources_declare;
    call_state sources_call;
    telegram_send_state telegram_send;
    reviews_send_state reviews_send;
    hooks_send_state hooks_send;
} inbox_states;

extern inbox_states inbox_memory;

#endif
