#ifndef SD_SHARED_H
#define SD_SHARED_H
/* Shared helpers for SD users (SD page, soak, AD KEY interference test). */
#include <stddef.h>
#include "core/sdcheck.h"
/* sdc_io_t bound to FatFs wrapper handle h (0 or 1). */
void sd_io_for_handle(sdc_io_t *io, int h);
/* First free /PBDIAG/T####.BIN name (creates /PBDIAG). 0 on success. */
int sd_new_test_path(char *path, size_t cap);
#endif
