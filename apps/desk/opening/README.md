# desk opening

The host's half of bringing up a page: `systems/desk/work/page_run` says what is wanted, and this package turns it into key releases
and one written link. It has no I/O of its own; the caller gives it the port that writes.

- **`work.page_release_wanted`**: Alt, Home, Shift, Ctrl, the right Alt and the left mouse button count as held, whatever the app
  remembers. After a restart the app remembers nothing, while the guest may still hold Alt. The app lets go of Alt first, before any
  other key or click, and says `work.page_released` only when the guest has taken every release. A second order begins again.
  The order also ends the act `guest.input` has under way (`guest.input_end_wanted`), and the app drops every part of it that has not
  gone out yet, a part queued behind a picture too. `work.page_released` waits until both are done, so no press can follow it.
  One mouse button is remembered as held. That is enough while both run modules click with the left one only: a release order would
  overwrite any other button with the left one.
- **`work.page_link_wanted`**: the port writes the link (`apps/desk/link`) once, and its answer goes back as `work.page_link_written`.
  Without a port the answer is "cannot write", and the run stops before the first key.

Neither answer can come from the control command or the club: the app refuses both kinds from outside.

Tests: `desk_opening_test` here; `apps/desk/root/tests/desk_root_opening_test.c` runs the whole program up to the bytes for the guest.
