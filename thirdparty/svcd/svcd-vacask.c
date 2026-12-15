/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The vendored libsvcd, as one translation unit: what VACASK needs to
 * write a SPICE run's results as a Super-VCD store (svcd_spice.h) and
 * to make its raw file again.  Linux only (fork, mmap, mremap). */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "svcd_util.c"
#include "svcd_cache.c"
#include "svcd_ctl.c"
#include "svcd_writer.c"
#include "svcd_reader.c"
#include "svcd_nvc.c"
#include "svcd_nvcw.c"
#include "svcd_spice.c"
#include "svcd_spice_raw.c"
#include "svcd_index.c"
