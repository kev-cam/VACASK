# libsvcd (vendored)

Super-VCD's library, the parts that write a SPICE run's store and make
its raw file again, copied unchanged from `libsvcd/` in kev-cam/surfer-ams
at cfcfaae1: `svcd.h`, `svcd_nvc.h`, `svcd_nvcw.h`, `svcd_spice.h`,
`svcd_index.h`, `svcd_internal.h` and the `.c` files `svcd-vacask.c`
includes.  `svcd-vacask.c` is VACASK's: the library as one C translation
unit.  GPL-3.0-or-later (compatible with VACASK's AGPL-3.0).

Built on Linux unless `-DVACASK_SVCD=OFF`.  Then `options rawfile="svcd"`
is the default: a transient (`tran`) writes `NAME.svcd`, a store of its
points (each a level and the slope to the next point, the time of each
exact), and `NAME.raw` is a symbolic link into svcdfs, the FUSE file
system of libsvcd that makes the raw file from the store when it is read,
byte for byte the file VACASK would have written (mounted on demand;
`svcdfs` must be on `PATH` or named by `$SVCDFS`).  Without svcdfs, or
with `SVCD_RAW=file`, `NAME.raw` is written as a file from the store;
with `SVCD_RAW=none` there is no raw file.  The other analyses, and
`rawfile="binary"` or `"ascii"`, write the raw file as before.

Surfer opens the store directly; `svcd export-raw NAME.svcd` writes the
raw file.

To update: copy the same files from libsvcd at a later commit and name it
here.
