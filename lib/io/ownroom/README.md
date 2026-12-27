# lib/io/ownroom

A new folder for each run of a program, and nobody has to clear up after a run that was ended by force.

    static ownroom room;
    if (!ownroom_open(&room, "/tmp", "landfit-room-")) return false;
    use(room.path);
    ownroom_clear(&room);
    ownroom_end(&room);

- `ownroom_open` makes `BASE/HEAD` and four numbers (process, seconds, nanoseconds, try: `room-12-34-56-0`), mode 0700, and holds a lock (`flock`) on it. Before that it takes away the rooms
  that nobody holds: folders in `BASE` with the same `HEAD`, then exactly four such numbers, of the same user. So choose a `HEAD` that nobody else uses.
- The kernel frees the lock when the program dies, however it dies. The lock is close-on-exec: a started program does not keep it, so a program that
  outlives its starter can find its files gone.
- `ownroom_stands` says whether the folder at `room.path` is still the held one. Ask before you write by the path.
- `ownroom_clear` empties the room, `ownroom_end` empties it and takes it away. There is no limit for depth, length of a path or number of files.
- Only what lies in the held folder itself is taken away. All work goes through the open folder, never through its path, and a link is removed,
  never followed: also when somebody moves the room aside and puts a link in its place. The room that was moved is empty then and stays.
- `BASE` begins with `/`. `room.path` has at most 1,000 bytes, `HEAD` and numbers at most 127; longer is `false`, and nothing stays behind.
- What cannot be taken away (a folder without the right to write in it) stays, and the next run tries it again.

`tests/real_test.c` does all this on a real disk.
