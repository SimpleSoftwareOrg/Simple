# notices: what a person should know or decide

The system `notices` of the application `factory`, not linked yet. It has one subsystem, `foryou`: all its modules read the same list, and a
module reads only what is in its own subsystem.

## The form of the folder

These are the places for a package. `tools/evborders.py` checks the form.

| Folder | What lies there |
|---|---|
| `foryou/catalog` | the numbers of the events, with lock |
| `foryou/NAME` | a module or a helper. A helper has the header `NAME.h`, no `src/NAME_glue.c`, and never names `ev_module` |
| `system` | the system put together |
| `foreign` | the catalog of the events of other systems, with lock |
| `shared/NAME` | code for several subsystems. With one subsystem there is no use for it |

Refused is a package in `foryou` itself, deeper than `foryou/NAME`, or right below `systems/notices` other than `system` and `foreign`. A second
subsystem would pass the check, but there is to be only one. Only `foryou/catalog` is there today.
