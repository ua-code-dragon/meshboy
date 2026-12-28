#ifndef SD_SPI_H
#define SD_SPI_H
/*
 * microSD in SPI mode on the shared SPI1 bus (CS = GP22). Card-detect is not
 * wired on this board, so presence is only inferred from command responses.
 * All waits are bounded; the watchdog is fed while waiting.
 */
#include <stdbool.h>
#include <stdint.h>
#include "lang/lang.h"

typedef enum {
    SD_TYPE_NONE = 0,
    SD_TYPE_V1_SDSC,
    SD_TYPE_V2_SDSC,
    SD_TYPE_V2_SDHC, /* SDHC / SDXC (block addressed) */
} sd_type_t;

typedef enum {
    SD_OK = 0,
    SD_ERR_NO_RESPONSE = -1,  /* CMD0 never answered: no card / not seated */
    SD_ERR_CMD8 = -2,
    SD_ERR_ACMD41_TIMEOUT = -3,
    SD_ERR_CMD58 = -4,
    SD_ERR_CMD16 = -5,
    SD_ERR_CSD = -6,
    SD_ERR_READ_CMD = -7,
    SD_ERR_READ_TOKEN = -8,
    SD_ERR_WRITE_CMD = -9,
    SD_ERR_WRITE_REJECT = -10,
    SD_ERR_BUSY_TIMEOUT = -11,
    SD_ERR_NOT_INIT = -12,
    SD_ERR_PARAM = -13,
} sd_err_t;

/* Put a card (if any) into SPI mode early so later LCD traffic cannot be
 * mistaken for SD-mode commands. Quick and harmless with no card. */
void sd_early_park(void);
int sd_init(void);
void sd_deinit(void);
bool sd_ready(void);
int sd_read_blocks(uint32_t lba, uint8_t *buf, uint32_t count);
int sd_write_blocks(uint32_t lba, const uint8_t *buf, uint32_t count);
int sd_sync(void);
uint32_t sd_sector_count(void);
sd_type_t sd_type(void);
const char *sd_type_name(sd_type_t t);
/* English, for the USB console and the reports */
const char *sd_err_name(int err);
/* The same in the language of the screen (lang/lang.h). Inline: the
 * simulators replace sd_spi.c. */
static inline const char *sd_err_text(int err)
{
    switch (err) {
    case SD_OK: return TXT_SD_ERR_OK;
    case SD_ERR_NO_RESPONSE: return TXT_SD_ERR_NO_RESPONSE;
    case SD_ERR_CMD8: return TXT_SD_ERR_CMD8;
    case SD_ERR_ACMD41_TIMEOUT: return TXT_SD_ERR_ACMD41;
    case SD_ERR_CMD58: return TXT_SD_ERR_CMD58;
    case SD_ERR_CMD16: return TXT_SD_ERR_CMD16;
    case SD_ERR_CSD: return TXT_SD_ERR_CSD;
    case SD_ERR_READ_CMD: return TXT_SD_ERR_READ_CMD;
    case SD_ERR_READ_TOKEN: return TXT_SD_ERR_READ_TOKEN;
    case SD_ERR_WRITE_CMD: return TXT_SD_ERR_WRITE_CMD;
    case SD_ERR_WRITE_REJECT: return TXT_SD_ERR_WRITE_REJECT;
    case SD_ERR_BUSY_TIMEOUT: return TXT_SD_ERR_BUSY;
    case SD_ERR_NOT_INIT: return TXT_SD_ERR_NOT_INIT;
    case SD_ERR_PARAM: return TXT_SD_ERR_PARAM;
    default: return "?";
    }
}
int sd_last_error(void);
uint32_t sd_error_count(void);
#endif
