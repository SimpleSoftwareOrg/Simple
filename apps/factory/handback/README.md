# factory-handback: can the program from before go on with what this one writes?

It runs before each upgrade. `factory-handback check OLD-PROGRAM RECORDED-DIR WORK-DIR [LEAST-RECORDS]` works on a
copy of `RECORDED-DIR/events.raw` in `WORK-DIR`; the recorded file is only read. `OLD-PROGRAM` is the `factory-handback`
of the version that runs now. All three paths start with `/`, and the two folders are never the same one. The check is `lib/rt/evhandback` with the factory's own tables:

1. This version opens the copy, takes the inputs of `src/handback_plan.c`, closes, opens again, and answers three
   questions: the runs in the ledger, the tasks, the presses.
2. The old version, a process of its own, opens what was written. It may skip only the kinds that the plan of the new
   version lists. It gets the last two inputs again and must give the same three answers.

The ending is 0 for "can go back", 1 for everything else and 2 for wrong words. The output names each skipped kind with
its name, its number and its count, and says when it was not allowed. Fewer than `LEAST-RECORDS` (1,000) recorded
records prove nothing and end with 1.

Both answers come after a restart, because a restart ends a run that was at work: only then are the two comparable.
Neither side starts a program or sends anything: every outlet is taken and dropped.

## A piece that adds a kind of event

- When the kind is an input of the system, add one to `plan_inputs`, so that the check really writes it.
- Add it to the list of kinds that may be skipped only when an older version stays right without it. The reader of the
  piece decides that. A kind that is missing there makes the check red as soon as it is written.

`project.set` is an input and may be skipped while every project is open: an older version has one project and goes on with it. `project.held` may be
skipped too: whether a hold still counts is asked by the ledger answer, see below. The inputs hold a project of their own and lift the hold again.

`ui.viewer` may be skipped: nothing in an older version asks who looks at a window. The test's older version skips two of them, the one in the recorded
file and the one that the check itself writes, and gives the same answers as before.

`run.guard.check` and `run.patch.guarded` say which files of a patch are protected. A run with a good patch writes them since runs look at
the list of protected files; an older version shows no such mark and does everything else as before, so both may be skipped. `run.list.asked`,
`run.list.check` and `run.project.issues` are the lists of open issues of the later projects; an older version has the list of the first project only and no
answer depends on them, so all three may be skipped. `run.project.asked` and
`run.project.set` may not: an older version would take the run of another project for one of its own.

## A project that starts nothing: no way back while it is held

An older version does not know that a closed or held project starts no run, also when it can read both events. So the answer about the ledger
names each such project. While there is none, the answer is the same as before; with one, an older version answers differently and cannot come
back. When the projects are open again, it can. The second line of the output names each such project and who holds it.

This is the answer of the check only. The starter of a release that goes back by itself after a failed start does not ask it, and the older
version then does not obey a hold: nothing may start work until somebody has looked.

## Between the two processes

The old program is started as `OLD-PROGRAM serve WORK-DIR` and answers messages on its standard input and output
(`src/handback_wire.h`). This form is kept for ever, because the old side is always the older build. A program that
does not answer, answers something else or ends badly is never a "can go back"; it is killed, and nothing of it stays.

## What it does not show

- Kinds that neither the recorded file nor the inputs write.
- What the programs would have started, and the screens and tools.
- Which build answered: the output names the path of the old program, and whoever calls the check gives the right one.
- Fields that are not in `src/handback_facts.c`. The ledger answer has every field of a row and the limit; a piece that
  adds a field to a row leaves it out there, because the old version does not have it.
