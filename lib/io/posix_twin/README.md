# lib/io/posix_twin

One memory, seen twice. A program works something out in the *trial* view of a state, and afterwards every trace of it is gone. Linux does
the work: a shared and a private mapping of one memory file, both at fixed places inside the caller's area.

    static ptwin_page pages[2 * STATE_PAGES];
    static ptwin twin;
    ptwin_open_real(&twin, (ptwin_area){pages, 2 * STATE_PAGES});
    void *state = ptwin_true(&twin);
    void *trial = ptwin_begin(&twin);
    ...
    ptwin_forget(&twin);

- The first half of the area is the true view, the second half the trial view. Both are zero after `ptwin_open` and after `ptwin_close`.
- The type `ptwin_page` gives the area its place in memory: 4096 bytes at a multiple of 4096. A system with other pages is refused with
  `PTWIN_E_SYSTEM`.
- Write the true view between trials. `ptwin_begin` then gives a trial view with the same bytes. In a trial, a page that was written stops
  following the true view until `ptwin_forget`.
- `ptwin_forget` comes after every trial, also after one without a write: `ptwin_begin` gives NULL until then.
- A failed call is `PTWIN_E_SYSTEM`. After a failed `ptwin_forget` there is no trial until a later one succeeds. After a failed open or close
  use the area no more.
- An address stored in the state leads to the true view, also when it is read in the trial view. Keep offsets, not addresses.
- A child made by `fork` shares the true view: what it writes there, the parent sees.
- The system refuses to drop locked pages: `ptwin_forget` fails while a page of the trial view is held by `mlock`.
- `ptwin_open_copy` makes a twin that copies the whole state instead, for tests without the kernel. Its trial view follows the true one only at
  `ptwin_begin` and `ptwin_forget`.
- `ptwin_sys` is the table of the calls to the system; tests give their own. Caller storage only; one thread at a time per object.
