/* Mutex type for MBEDTLS_THREADING_ALT on Windows. `lock` holds an SRWLOCK
 * (one pointer, zero = unlocked); kept as void* so this header does not need
 * <windows.h>. Implementation: server/src/common/tls_init.cpp. */
#pragma once
typedef struct mbedtls_threading_mutex_t {
    void *lock;
    char is_valid;
} mbedtls_threading_mutex_t;
