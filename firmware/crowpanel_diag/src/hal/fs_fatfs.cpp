// FatFs glue: diskio for the SD SPI driver + C API (fs.h).
#include <string.h>
#include "ff.h"
#include "diskio.h"

extern "C" {
#include "fs.h"
#include "sd_spi.h"
}

using namespace fatfs;

static FATFS s_fs;
static FIL s_fil[FS_HANDLES];
static bool s_open[FS_HANDLES];
static DIR s_dir;
static bool s_dir_open;
static bool s_mounted;

namespace fatfs {

DSTATUS disk_status(BYTE pdrv)
{
    if (pdrv) return STA_NOINIT;
    return sd_ready() ? 0 : STA_NOINIT;
}

DSTATUS disk_initialize(BYTE pdrv)
{
    if (pdrv) return STA_NOINIT;
    if (sd_ready()) return 0;
    return (sd_init() == SD_OK) ? 0 : (STA_NOINIT | STA_NODISK);
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count)
{
    if (pdrv || !count) return RES_PARERR;
    if (!sd_ready()) return RES_NOTRDY;
    return sd_read_blocks((uint32_t)sector, buff, count) == SD_OK ? RES_OK : RES_ERROR;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count)
{
    if (pdrv || !count) return RES_PARERR;
    if (!sd_ready()) return RES_NOTRDY;
    return sd_write_blocks((uint32_t)sector, buff, count) == SD_OK ? RES_OK : RES_ERROR;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff)
{
    if (pdrv) return RES_PARERR;
    if (!sd_ready()) return RES_NOTRDY;
    switch (cmd) {
    case CTRL_SYNC:
        return sd_sync() == SD_OK ? RES_OK : RES_ERROR;
    case GET_SECTOR_COUNT:
        *(LBA_t *)buff = sd_sector_count();
        return RES_OK;
    case GET_SECTOR_SIZE:
        *(WORD *)buff = 512;
        return RES_OK;
    case GET_BLOCK_SIZE:
        *(DWORD *)buff = 1;
        return RES_OK;
    default:
        return RES_PARERR;
    }
}

} // namespace fatfs

static void close_all(void)
{
    for (int i = 0; i < FS_HANDLES; i++) {
        if (s_open[i]) {
            f_close(&s_fil[i]);
            s_open[i] = false;
        }
    }
    if (s_dir_open) {
        f_closedir(&s_dir);
        s_dir_open = false;
    }
}

extern "C" int fs_mount(void)
{
    if (s_mounted) return 0;
    sd_deinit(); /* force a fresh card identification */
    FRESULT r = f_mount(&s_fs, "", 1);
    s_mounted = (r == FR_OK);
    return (int)r;
}

extern "C" int fs_unmount(void)
{
    close_all();
    f_mount(NULL, "", 0);
    s_mounted = false;
    return 0;
}

extern "C" int fs_remount(void)
{
    close_all();
    f_mount(NULL, "", 0);
    s_mounted = false;
    FRESULT r = f_mount(&s_fs, "", 1); /* card stays initialised; caches dropped */
    s_mounted = (r == FR_OK);
    return (int)r;
}

extern "C" bool fs_mounted(void)
{
    return s_mounted;
}

extern "C" int fs_info(fs_info_t *out)
{
    memset(out, 0, sizeof(*out));
    if (!s_mounted) return (int)FR_NOT_READY;
    FATFS *fs;
    DWORD free_clust = 0;
    FRESULT r = f_getfree("", &free_clust, &fs);
    if (r != FR_OK) return (int)r;
    uint64_t csize = (uint64_t)fs->csize * 512u;
    out->mounted = true;
    out->fs_type = fs->fs_type;
    out->total_kib = (uint32_t)(((uint64_t)(fs->n_fatent - 2) * csize) / 1024u);
    out->free_kib = (uint32_t)(((uint64_t)free_clust * csize) / 1024u);
    char label[24] = {0};
    DWORD vsn = 0;
    if (f_getlabel("", label, &vsn) == FR_OK) {
        strncpy(out->label, label, sizeof(out->label) - 1);
    }
    return 0;
}

extern "C" const char *fs_type_name(uint8_t t)
{
    switch (t) {
    case 1: return "FAT12";
    case 2: return "FAT16";
    case 3: return "FAT32";
    case 4: return "exFAT";
    default: return "?";
    }
}

extern "C" const char *fs_err_name(int rc)
{
    static const char *const names[] = {
        "OK", "DISK_ERR", "INT_ERR", "NOT_READY", "NO_FILE", "NO_PATH", "INVALID_NAME",
        "DENIED", "EXIST", "INVALID_OBJECT", "WRITE_PROTECTED", "INVALID_DRIVE", "NOT_ENABLED",
        "NO_FILESYSTEM", "MKFS_ABORTED", "TIMEOUT", "LOCKED", "NOT_ENOUGH_CORE",
        "TOO_MANY_OPEN_FILES", "INVALID_PARAMETER"};
    if (rc >= 0 && rc < (int)(sizeof(names) / sizeof(names[0]))) return names[rc];
    return "WRAPPER_ERR";
}

extern "C" int fs_mkdir_p(const char *path)
{
    FILINFO fi;
    FRESULT r = f_stat(path, &fi);
    if (r == FR_OK) {
        return (fi.fattrib & AM_DIR) ? 0 : (int)FR_EXIST;
    }
    return (int)f_mkdir(path);
}

extern "C" bool fs_exists(const char *path)
{
    FILINFO fi;
    return f_stat(path, &fi) == FR_OK;
}

extern "C" int fs_open(int h, const char *path, const char *mode)
{
    if (h < 0 || h >= FS_HANDLES) return -1;
    if (s_open[h]) {
        f_close(&s_fil[h]);
        s_open[h] = false;
    }
    BYTE m;
    if (strcmp(mode, "r") == 0) m = FA_READ;
    else if (strcmp(mode, "wx") == 0) m = FA_WRITE | FA_CREATE_NEW;
    else if (strcmp(mode, "w") == 0) m = FA_WRITE | FA_CREATE_ALWAYS;
    else return -1;
    FRESULT r = f_open(&s_fil[h], path, m);
    s_open[h] = (r == FR_OK);
    return (int)r;
}

extern "C" int fs_write(int h, const void *buf, uint32_t len, uint32_t *written)
{
    if (h < 0 || h >= FS_HANDLES || !s_open[h]) return -1;
    UINT bw = 0;
    FRESULT r = f_write(&s_fil[h], buf, len, &bw);
    if (written) *written = bw;
    return (int)r;
}

extern "C" int fs_read(int h, void *buf, uint32_t len, uint32_t *got)
{
    if (h < 0 || h >= FS_HANDLES || !s_open[h]) return -1;
    UINT br = 0;
    FRESULT r = f_read(&s_fil[h], buf, len, &br);
    if (got) *got = br;
    return (int)r;
}

extern "C" int fs_sync(int h)
{
    if (h < 0 || h >= FS_HANDLES || !s_open[h]) return -1;
    return (int)f_sync(&s_fil[h]);
}

extern "C" int fs_close(int h)
{
    if (h < 0 || h >= FS_HANDLES || !s_open[h]) return -1;
    s_open[h] = false;
    return (int)f_close(&s_fil[h]);
}

extern "C" int fs_size(int h, uint32_t *size)
{
    if (h < 0 || h >= FS_HANDLES || !s_open[h]) return -1;
    *size = (uint32_t)f_size(&s_fil[h]);
    return 0;
}

extern "C" int fs_unlink(const char *path)
{
    return (int)f_unlink(path);
}

extern "C" int fs_opendir(const char *path)
{
    if (s_dir_open) {
        f_closedir(&s_dir);
    }
    FRESULT r = f_opendir(&s_dir, path);
    s_dir_open = (r == FR_OK);
    return (int)r;
}

extern "C" int fs_readdir(char *name, uint32_t cap, bool *is_dir, uint32_t *size)
{
    name[0] = '\0';
    if (!s_dir_open) return -1;
    FILINFO fi;
    FRESULT r = f_readdir(&s_dir, &fi);
    if (r != FR_OK) return (int)r;
    if (fi.fname[0] == '\0') return 0;
    strncpy(name, fi.fname, cap - 1);
    name[cap - 1] = '\0';
    if (is_dir) *is_dir = (fi.fattrib & AM_DIR) != 0;
    if (size) *size = (uint32_t)fi.fsize;
    return 0;
}

extern "C" int fs_closedir(void)
{
    if (!s_dir_open) return 0;
    s_dir_open = false;
    return (int)f_closedir(&s_dir);
}
