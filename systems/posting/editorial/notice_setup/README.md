# editorial.notice_setup

Handles the kind `notices` of `posting_rule_set`, for active owners only. It has no state.

- `{"kind":"notices"}` shows: on or off, the times, what is missing (time zone, approver), the last message, and the text the
  next message would have now.
- `daily`, `quiet_from`, `quiet_to` (`HH:MM`, each one alone is fine) set the times with `editorial.notices_set`. `daily`
  must not lie in the quiet hours. Unchanged times write no setting.
- Every other argument is refused: a chat and the switch cannot be set yet.
- Each call of an owner or a refused person writes one `editorial.setup_audited` (setting kind 18) and one `call.reply`.
