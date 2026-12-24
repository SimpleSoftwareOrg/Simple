# apps/desk/handover: the screen goes to a person

The console asks for the screen with a request number. The desk then starts nothing new, drops what is queued, releases every key it
holds and says "hands off, all keys up" with that number. Only after that does the console take the lock and show the screen. From
the lock on the desk sends nothing, not even releases.

`desk_handover_next` is the desk's side: what it sees (the number asked, whether keys are held, whether a send is in flight,
whether the lock is taken) goes in; what it does now comes out. It asks for nothing while no request stands and the lock is free.

`desk_handover_wait` is the console's side: it waits for the answer to its own number. After `DESK_HANDOVER_WAIT_MS` with no
answer (the desk is busy or dead) the console releases the keys itself, takes the lock and says so to the person.

The package sends and reads nothing. Nothing links it yet.
