# rootwatch: the driver that lets an application judge its own figures

Once a minute, when the program serves and its request times are kept, the root shows the sums of `lib/io/reqtime` to the application
(`root_watch_plan` in `root_config`): `next` gets the sums, one state of the front system by its selector, the program and the time, and
answers with an event, or with none. The event goes into the front system as an input. After an event it is asked again in the next turn, until
it has nothing more to say; so one event a turn, and the application sees its own event folded before it judges again.

`piece` is called in every turn, for a count that the application makes over its states a little at a time.

An application that comes as a file holds no memory that can be written, so what it counts lives in a room of this program: 65,536 bytes in
`root_memory`, given to `piece` and, for reading, to `next`. The plan says how much it needs (`room_bytes`); a program whose room is too small
does not start and says why. The room belongs to the application that runs: `root_watch_begin` clears it at every start of an application, so a new
one finds it empty and counts again.

Nothing is judged before the program knows its own version (`lib/drv/roottimes` reads it after the start), while the
disk is short of space, and nothing at all without request times (`REQUEST_TIMES=off`). The sums are figures, so
they never enter the event file; what was decided from them is an ordinary event (`docs/measurements.md`, R1 and R2). `sums_known` is false
until the sums of the last days are read back after a start.
