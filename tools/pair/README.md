# tools/pair: the released pair against the linked club

The jobs `release` and `release-twin` (`docs/ci.md`) build `clubd`, and from the same commit `club.so` and `club_host`, the program that loads it.
`release-twin` compares them here, because it has no right to sign. `pair.py` starts `clubd` and
the pair at once and compares them. `clubd` is the control: what it does is right.

```
sudo python3 -B tools/pair/pair.py CLUBD CLUB_HOST CLUB_SO tools/e2e/seeds/full_venue.raw FILE_TEST
```

| Compared | How |
|---|---|
| the answers to the requests of `cases.py` | byte for byte, but a minute that an answer names (`2026-12-30 16:11`) may lie two minutes from the other one. At most 12 requests may be refused by both |
| the pages, the answers to an owner, the events and the states | `file_test` (`//apps/club/clubd:file_test`), given the folder in `CLUB_APP_FOLDER`, loads the same file in the simulated host of the tests, whose sign-in has made-up keys, and says which file it was. The released programs take no made-up key, so they cannot show a page here |
| the processes | read from the system, not from the program: no other user reads its memory, no mapping is writable and executable, one listener, on 127.0.0.1, `Seccomp`, `NoNewPrivs`, no capability, the same signals and limits, the same files and rights in the state folder except one file `application` of `club_host` alone (`lib/drv/rootanswer`), which has to name the loaded file, no made-up secret in the log, a clean end |

Both run as transient services with the settings that a server of this kind gets, as another user than the owner of the application's folder.
All events, names and secrets are made up, and only loopback can be reached.

No chance decides here, since a red run stops a merge group:
- Each of the two does its own work in its own time, such as the first try to reach an outside system. While they differ, both are asked again, for 20 seconds in the whole run.
- The two requests that write are asked once and before all others, so both hold the same entries.
- A day ends at a full hour. In the last minute of an hour the two start only when it is over.

It says how large `club.so` is and warns from 14 MiB on: a host refuses more than 16 MiB (`apps/club/host/README.md`).
