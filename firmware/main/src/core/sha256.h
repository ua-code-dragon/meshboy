#ifndef SHA256_H
#define SHA256_H
#include <stddef.h>
#include <stdint.h>
/* One-shot SHA-256 (FIPS 180-4). Turns a channel passphrase into a key. */
void sha256(const void *data, size_t len, uint8_t out[32]);
#endif
