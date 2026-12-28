#ifndef CRC32_H
#define CRC32_H
#include <stddef.h>
#include <stdint.h>
/* IEEE 802.3 CRC-32 (poly 0xEDB88320 reflected, init/xorout 0xFFFFFFFF).
 * crc32_update(0, "123456789", 9) == 0xCBF43926. Chain by passing the
 * previous return value as crc. */
uint32_t crc32_update(uint32_t crc, const void *data, size_t len);
#endif
