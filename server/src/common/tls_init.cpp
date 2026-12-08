#include "common/tls_init.hpp"

#include <mbedtls/threading.h>
#include <psa/crypto.h>

#include <mutex>
#include <stdexcept>

#if defined(_WIN32) && defined(MBEDTLS_THREADING_ALT)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

static_assert(sizeof(SRWLOCK) == sizeof(void*), "SRWLOCK must fit in mbedtls_threading_mutex_t::lock");

namespace {

PSRWLOCK srw(mbedtls_threading_mutex_t* mutex) { return reinterpret_cast<PSRWLOCK>(&mutex->lock); }

void mutex_init(mbedtls_threading_mutex_t* mutex) {
    InitializeSRWLock(srw(mutex));
    mutex->is_valid = 1;
}

void mutex_free(mbedtls_threading_mutex_t* mutex) { mutex->is_valid = 0; }

int mutex_lock(mbedtls_threading_mutex_t* mutex) {
    if (!mutex->is_valid) return MBEDTLS_ERR_THREADING_BAD_INPUT_DATA;
    AcquireSRWLockExclusive(srw(mutex));
    return 0;
}

int mutex_unlock(mbedtls_threading_mutex_t* mutex) {
    if (!mutex->is_valid) return MBEDTLS_ERR_THREADING_BAD_INPUT_DATA;
    ReleaseSRWLockExclusive(srw(mutex));
    return 0;
}

}  // namespace
#endif

namespace tf::crypto {

void init_mbedtls() {
    static std::once_flag once;
    std::call_once(once, [] {
#if defined(_WIN32) && defined(MBEDTLS_THREADING_ALT)
        mbedtls_threading_set_alt(mutex_init, mutex_free, mutex_lock, mutex_unlock);
#endif
        if (psa_crypto_init() != PSA_SUCCESS) throw std::runtime_error("psa_crypto_init failed");
    });
}

}  // namespace tf::crypto
