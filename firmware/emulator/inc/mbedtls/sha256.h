#pragma once
#include <CommonCrypto/CommonDigest.h>
inline int mbedtls_sha256(const unsigned char *p, size_t n, unsigned char *out, int) { return CC_SHA256(p, (CC_LONG)n, out), 0; }
