# Output and Sweep Options

## Raw file output

| Name | Type | Default | Allowed | Description |
|------|------|---------|---------|-------------|
| `rawfile` | string | `"svcd"` (`"binary"` without libsvcd) | `"ascii"`, `"binary"`, `"svcd"` | Raw file format. `"binary"` is more compact; `"ascii"` is human-readable. `"svcd"`: an analysis against time or frequency (transient, AC, noise, HB, ...) writes a Super-VCD store, see below; an operating point or a DC sweep writes `"binary"`. |
| `strictoutput` | int | 2 | 0, 1, 2 | Raw file cleanup on error. 0 = leave files in place. 1 = delete on error. 2 = delete before analysis starts. |

### Super-VCD stores (`rawfile="svcd"`)

With `rawfile="svcd"` (the default where VACASK is built with libsvcd,
`-DVACASK_SVCD=ON`, Linux) an analysis `NAME` against time or frequency
writes `NAME.svcd`, a Super-VCD store of its points: each a level and the
slope to the next point, so the store holds the straight lines between
them, with each point's exact value of the axis. The axis is the store's
time: `time` for a transient, `frequency` for AC, noise, harmonic balance
and the other frequency-domain analyses (Hz counted as seconds). An
operating point or a DC sweep writes its raw file as before (a store costs
some 40 ms to make, too much for a loop of operating points). A complex
analysis keeps each variable as two, `re(NAME)` and `im(NAME)`. Surfer
opens the store directly, and its spectrum pane plots the raw file below.

`NAME.raw` is still there for every raw file reader: a symbolic link into
svcdfs, the FUSE file system of libsvcd that makes the binary raw file
from the store when it is read, byte for byte the file
`rawfile="binary"` writes. svcdfs is mounted when it is first needed
(`$SVCDFS_MOUNT`; else `/tmp/svcdfs-UID` where `/etc/fuse.conf` has
`user_allow_other`, so other users read the raw files of the runs they may
read; else `$XDG_RUNTIME_DIR/svcdfs`, else `~/.cache/svcd/rawfs`, which only
their owner sees; `SVCDFS_PRIVATE=1` keeps it private; `svcdfs --where`
says which; the `svcdfs` program on `PATH`, or `$SVCDFS`). Where it cannot be had, or
with the environment variable `SVCD_RAW=file`, `NAME.raw` is written as a
file from the store; `SVCD_RAW=none` writes no raw file; `SVCD_RAW=binary`
writes no store, the raw file as `rawfile="binary"` does. `svcd export-raw
NAME.svcd` writes the raw file too.

## Save binding

| Name | Type | Default | Allowed | Description |
|------|------|---------|---------|-------------|
| `strictsave` | int | 1 | 0, 1, 2 | Behavior when a save directive cannot be bound. 0 = silently bind to constant 0. 1 = error if the first binding attempt fails; later failures bind to 0. 2 = error on every failed binding. |

## Sweep

| Name | Type | Default | Allowed | Description |
|------|------|---------|---------|-------------|
| `sweep_pointmarker` | boolean | 0 | 0, 1 | Enable sweep point synchronization marker for co-simulation. When 1, the simulator pauses before each sweep point and returns `SweepPoint`; the digital co-simulator should then reset its state before calling `resume()`. |
| `sweep_debug` | int | 0 | ≥0 | Debug verbosity for the sweep engine. 0 disables debug messages. |

- ≥1 = basic debugging (TODO)
- ≥2 = print details (TODO)
