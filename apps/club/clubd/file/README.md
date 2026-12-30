# file: the club's root configuration for a shared object

A part of `apps/club/clubd` in a package of its own. `clubd_root.c` configures the linked club; this is the same club without a state of its own, for
`//apps/club/clubd:club_so`: the host brings the room (`apps/club/host`). `two_forms_test` holds the two configurations together, byte for byte.
