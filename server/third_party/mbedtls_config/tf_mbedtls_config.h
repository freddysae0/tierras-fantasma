/* Tierras Fantasma additions to the default Mbed TLS configuration
 * (MBEDTLS_USER_CONFIG_FILE). cpp-httplib needs thread-safe Mbed TLS because
 * the HTTPS authserver serves requests on several threads. */
#define MBEDTLS_THREADING_C
#if defined(_WIN32)
/* No pthreads on MSVC: our own mutexes (SRW locks), see
 * server/src/common/tls_init.cpp and threading_alt.h. */
#define MBEDTLS_THREADING_ALT
#else
#define MBEDTLS_THREADING_PTHREAD
#endif
