#include "sd_spi.h"
#include <string.h>
#include "board.h"
#include "hardware/gpio.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "spi_bus.h"

static sd_type_t s_type = SD_TYPE_NONE;
static bool s_ready;
static uint32_t s_sectors;
static int s_last_err;
static uint32_t s_err_count;
static bool s_fast;

static int set_err(int e)
{
    if (e != SD_OK) {
        s_last_err = e;
        s_err_count++;
    }
    return e;
}

static void cs_low(void)
{
    gpio_put(PIN_SD_CS, 0);
}

static void cs_high(void)
{
    gpio_put(PIN_SD_CS, 1);
    bus_xfer(0xFF); /* one extra byte so the card releases DO (shared MISO) */
}

static void begin(void)
{
    bus_acquire(s_fast ? BUS_SD_FAST : BUS_SD_SLOW);
    cs_low();
}

static void end(void)
{
    cs_high();
    bus_release(s_fast ? BUS_SD_FAST : BUS_SD_SLOW);
}

static bool wait_ready(uint32_t timeout_ms)
{
    uint64_t t_end = time_us_64() + (uint64_t)timeout_ms * 1000u;
    do {
        if (bus_xfer(0xFF) == 0xFF) {
            return true;
        }
        watchdog_update();
    } while (time_us_64() < t_end);
    return false;
}

static uint8_t cmd(uint8_t c, uint32_t arg)
{
    if (c != 0 && !wait_ready(500)) {
        return 0xFF;
    }
    uint8_t crc = 0x01;
    if (c == 0) crc = 0x95;
    if (c == 8) crc = 0x87;
    uint8_t frame[6] = {(uint8_t)(0x40 | c), (uint8_t)(arg >> 24), (uint8_t)(arg >> 16),
                        (uint8_t)(arg >> 8), (uint8_t)arg, crc};
    bus_write(frame, 6);
    if (c == 12) {
        bus_xfer(0xFF); /* stuff byte */
    }
    uint8_t r = 0xFF;
    for (int i = 0; i < 10; i++) {
        r = bus_xfer(0xFF);
        if (!(r & 0x80)) {
            break;
        }
    }
    return r;
}

static uint8_t acmd(uint8_t c, uint32_t arg)
{
    uint8_t r = cmd(55, 0);
    if (r > 1) {
        return r;
    }
    return cmd(c, arg);
}

void sd_early_park(void)
{
    s_fast = false;
    bus_acquire(BUS_SD_SLOW);
    gpio_put(PIN_SD_CS, 1);
    for (int i = 0; i < 10; i++) {
        bus_xfer(0xFF); /* >= 74 clocks with CS high */
    }
    cs_low();
    (void)cmd(0, 0); /* GO_IDLE_STATE: enters SPI mode if a card is present */
    end();
}

static bool read_data(uint8_t *buf, uint32_t len, uint32_t timeout_ms)
{
    uint64_t t_end = time_us_64() + (uint64_t)timeout_ms * 1000u;
    uint8_t tok;
    do {
        tok = bus_xfer(0xFF);
        if (tok != 0xFF) break;
        watchdog_update();
    } while (time_us_64() < t_end);
    if (tok != 0xFE) {
        return false;
    }
    bus_read(0xFF, buf, len);
    bus_xfer(0xFF); /* CRC16 (not checked: data is verified end-to-end) */
    bus_xfer(0xFF);
    return true;
}

static uint32_t bits(const uint8_t *csd, int msb, int lsb)
{
    /* CSD is 128 bits, csd[0] holds bits 127..120 */
    uint32_t v = 0;
    for (int b = msb; b >= lsb; b--) {
        int byte = 15 - b / 8;
        int bit = b % 8;
        v = (v << 1) | ((csd[byte] >> bit) & 1u);
    }
    return v;
}

int sd_init(void)
{
    s_ready = false;
    s_type = SD_TYPE_NONE;
    s_sectors = 0;
    s_fast = false;
    bus_acquire(BUS_SD_SLOW);
    gpio_put(PIN_SD_CS, 1);
    for (int i = 0; i < 10; i++) {
        bus_xfer(0xFF);
    }
    cs_low();
    uint8_t r = 0xFF;
    for (int i = 0; i < 10 && r != 0x01; i++) {
        r = cmd(0, 0);
    }
    if (r != 0x01) {
        end();
        return set_err(SD_ERR_NO_RESPONSE);
    }
    sd_type_t type;
    r = cmd(8, 0x1AA);
    if (r == 0x01) {
        uint8_t r7[4];
        bus_read(0xFF, r7, 4);
        if ((r7[2] & 0x0F) != 0x01 || r7[3] != 0xAA) {
            end();
            return set_err(SD_ERR_CMD8);
        }
        type = SD_TYPE_V2_SDSC;
    } else if (r & 0x04) {
        type = SD_TYPE_V1_SDSC; /* illegal command: v1 card */
    } else {
        end();
        return set_err(SD_ERR_CMD8);
    }
    uint64_t t_end = time_us_64() + 1500000u;
    do {
        r = acmd(41, type == SD_TYPE_V2_SDSC ? 0x40000000u : 0u);
        watchdog_update();
    } while (r == 0x01 && time_us_64() < t_end);
    if (r != 0x00) {
        end();
        return set_err(SD_ERR_ACMD41_TIMEOUT);
    }
    if (type == SD_TYPE_V2_SDSC) {
        if (cmd(58, 0) != 0x00) {
            end();
            return set_err(SD_ERR_CMD58);
        }
        uint8_t ocr[4];
        bus_read(0xFF, ocr, 4);
        if (ocr[0] & 0x40) {
            type = SD_TYPE_V2_SDHC;
        }
    }
    if (type != SD_TYPE_V2_SDHC) {
        if (cmd(16, 512) != 0x00) {
            end();
            return set_err(SD_ERR_CMD16);
        }
    }
    uint8_t csd[16];
    if (cmd(9, 0) != 0x00 || !read_data(csd, 16, 300)) {
        end();
        return set_err(SD_ERR_CSD);
    }
    end();
    uint32_t structure = bits(csd, 127, 126);
    if (structure == 1) {
        uint32_t c_size = bits(csd, 69, 48);
        s_sectors = (c_size + 1u) * 1024u;
    } else {
        uint32_t c_size = bits(csd, 73, 62);
        uint32_t mult = bits(csd, 49, 47);
        uint32_t bl_len = bits(csd, 83, 80);
        uint64_t bytes = (uint64_t)(c_size + 1u) << (mult + 2u + bl_len);
        s_sectors = (uint32_t)(bytes / 512u);
    }
    s_type = type;
    s_fast = true;
    s_ready = true;
    return SD_OK;
}

void sd_deinit(void)
{
    s_ready = false;
    s_type = SD_TYPE_NONE;
}

bool sd_ready(void)
{
    return s_ready;
}

int sd_read_blocks(uint32_t lba, uint8_t *buf, uint32_t count)
{
    if (!s_ready) return set_err(SD_ERR_NOT_INIT);
    if (!count) return set_err(SD_ERR_PARAM);
    uint32_t addr = (s_type == SD_TYPE_V2_SDHC) ? lba : lba * 512u;
    int rc = SD_OK;
    begin();
    if (count == 1) {
        if (cmd(17, addr) != 0x00) {
            rc = SD_ERR_READ_CMD;
        } else if (!read_data(buf, 512, 300)) {
            rc = SD_ERR_READ_TOKEN;
        }
    } else {
        if (cmd(18, addr) != 0x00) {
            rc = SD_ERR_READ_CMD;
        } else {
            for (uint32_t i = 0; i < count; i++) {
                if (!read_data(buf + 512u * i, 512, 300)) {
                    rc = SD_ERR_READ_TOKEN;
                    break;
                }
            }
            cmd(12, 0);
            wait_ready(500);
        }
    }
    end();
    return set_err(rc);
}

static bool write_block(uint8_t token, const uint8_t *buf)
{
    if (!wait_ready(500)) {
        return false;
    }
    bus_xfer(token);
    bus_write(buf, 512);
    bus_xfer(0xFF);
    bus_xfer(0xFF);
    uint8_t resp = bus_xfer(0xFF);
    return (resp & 0x1F) == 0x05;
}

int sd_write_blocks(uint32_t lba, const uint8_t *buf, uint32_t count)
{
    if (!s_ready) return set_err(SD_ERR_NOT_INIT);
    if (!count) return set_err(SD_ERR_PARAM);
    uint32_t addr = (s_type == SD_TYPE_V2_SDHC) ? lba : lba * 512u;
    int rc = SD_OK;
    begin();
    if (count == 1) {
        if (cmd(24, addr) != 0x00) {
            rc = SD_ERR_WRITE_CMD;
        } else if (!write_block(0xFE, buf)) {
            rc = SD_ERR_WRITE_REJECT;
        } else if (!wait_ready(750)) {
            rc = SD_ERR_BUSY_TIMEOUT;
        }
    } else {
        if (cmd(25, addr) != 0x00) {
            rc = SD_ERR_WRITE_CMD;
        } else {
            for (uint32_t i = 0; i < count; i++) {
                if (!write_block(0xFC, buf + 512u * i)) {
                    rc = SD_ERR_WRITE_REJECT;
                    break;
                }
            }
            if (!wait_ready(750)) {
                rc = SD_ERR_BUSY_TIMEOUT;
            }
            bus_xfer(0xFD); /* stop transmission token */
            bus_xfer(0xFF);
            if (!wait_ready(750) && rc == SD_OK) {
                rc = SD_ERR_BUSY_TIMEOUT;
            }
        }
    }
    end();
    return set_err(rc);
}

int sd_sync(void)
{
    if (!s_ready) return set_err(SD_ERR_NOT_INIT);
    begin();
    bool ok = wait_ready(750);
    end();
    return ok ? SD_OK : set_err(SD_ERR_BUSY_TIMEOUT);
}

uint32_t sd_sector_count(void) { return s_sectors; }
sd_type_t sd_type(void) { return s_type; }
int sd_last_error(void) { return s_last_err; }
uint32_t sd_error_count(void) { return s_err_count; }

const char *sd_type_name(sd_type_t t)
{
    switch (t) {
    case SD_TYPE_V1_SDSC: return "SDSC v1";
    case SD_TYPE_V2_SDSC: return "SDSC v2";
    case SD_TYPE_V2_SDHC: return "SDHC/SDXC";
    default: return "none";
    }
}

const char *sd_err_name(int e)
{
    switch (e) {
    case SD_OK: return "OK";
    case SD_ERR_NO_RESPONSE: return "NO CARD (CMD0 no response)";
    case SD_ERR_CMD8: return "CMD8 failed";
    case SD_ERR_ACMD41_TIMEOUT: return "ACMD41 init timeout";
    case SD_ERR_CMD58: return "CMD58 OCR failed";
    case SD_ERR_CMD16: return "CMD16 blocklen failed";
    case SD_ERR_CSD: return "CSD read failed";
    case SD_ERR_READ_CMD: return "read command rejected";
    case SD_ERR_READ_TOKEN: return "read data token timeout";
    case SD_ERR_WRITE_CMD: return "write command rejected";
    case SD_ERR_WRITE_REJECT: return "write data rejected";
    case SD_ERR_BUSY_TIMEOUT: return "card busy timeout";
    case SD_ERR_NOT_INIT: return "card not initialised";
    case SD_ERR_PARAM: return "bad parameter";
    default: return "?";
    }
}
