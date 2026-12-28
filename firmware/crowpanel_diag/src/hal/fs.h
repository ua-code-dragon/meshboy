#ifndef FS_H
#define FS_H
/*
 * Small C wrapper around FatFs (compiled as C++ in namespace fatfs).
 * Two independent file handles. All functions return 0 on success or a
 * FatFs FRESULT code (> 0) / negative wrapper error.
 */
#include <stdbool.h>
#include <stdint.h>

#define FS_HANDLES 2

typedef struct {
    bool mounted;
    uint8_t fs_type;       /* 1 FAT12, 2 FAT16, 3 FAT32, 4 exFAT */
    uint32_t total_kib, free_kib;
    char label[24];
} fs_info_t;

int fs_mount(void);             /* initialises the card if needed */
int fs_unmount(void);
int fs_remount(void);           /* unmount + remount: drops FatFs caches */
bool fs_mounted(void);
int fs_info(fs_info_t *out);    /* may take seconds on large FAT32 cards */
const char *fs_type_name(uint8_t t);
const char *fs_err_name(int rc);

int fs_mkdir_p(const char *path);   /* creates if missing, OK if exists */
bool fs_exists(const char *path);
int fs_open(int h, const char *path, const char *mode); /* "wx" create-new, "r", "w" */
int fs_write(int h, const void *buf, uint32_t len, uint32_t *written);
int fs_read(int h, void *buf, uint32_t len, uint32_t *got);
int fs_sync(int h);
int fs_close(int h);
int fs_size(int h, uint32_t *size);
int fs_unlink(const char *path);
/* Directory iteration (one at a time). */
int fs_opendir(const char *path);
int fs_readdir(char *name, uint32_t cap, bool *is_dir, uint32_t *size); /* name[0]=0 at end */
int fs_closedir(void);
#endif
