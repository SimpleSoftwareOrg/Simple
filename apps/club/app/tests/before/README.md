# The log of the version before

`events.raw.z` is the log of a club with invented names, written by the version that is live, and `notes.txt` says which version that was, when it
stopped, and what each post was then (0 live, 1 planned, 2 approved, 3 stale, 4 draft; then the planned time, the post id and its name).
`club_life_update_test` starts today's version on it: nothing leaves twice, nothing is lost without a word, and an old approval
that no longer counts says so; one new approval then sends the post.

Renew it after a deploy that changed posting. In a checkout of the commit that is live now, with an empty DIR:

    CLUB_LIFE_OUT=DIR CLUB_LIFE_VERSION=COMMIT buck2 run //apps/club/app:club_life_record_test
    python3 -c "import sys, zlib; sys.stdout.buffer.write(zlib.compress(sys.stdin.buffer.read(), 9))" < DIR/events.raw > events.raw.z

Then copy `events.raw.z` and `DIR/notes.txt` here. When the test is red, first compare the version in `notes.txt` with the live one.
A log of the live version that turns the test red is a fault of the new version: do not renew it away.

A change of how an id or an approval is formed must show here that a planned hand-written post can still be approved after the update:
the row edits, approves and schedules every post that no longer counts, and each must be sent once.
