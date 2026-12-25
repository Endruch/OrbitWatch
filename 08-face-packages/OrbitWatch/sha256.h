// sha256.h — SHA-256 of a block of memory: the chip's own on the watch, the system's on the Mac
#pragma once
#include <stdint.h>
#include <stddef.h>
#ifdef ORBIT_HOST
#include <CommonCrypto/CommonDigest.h>
static void sha256(const uint8_t *p, size_t n, uint8_t out[32]) { CC_SHA256(p, (CC_LONG)n, out); }
#else
#include <mbedtls/sha256.h>
static void sha256(const uint8_t *p, size_t n, uint8_t out[32]) { mbedtls_sha256(p, n, out, 0); }
#endif
