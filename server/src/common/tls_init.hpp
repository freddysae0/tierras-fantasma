// Mbed TLS start-up: installs the mutexes (Windows) and initialises PSA crypto.
// Safe to call many times and from any thread; must run before the first
// Mbed TLS call (crypto functions, httplib SSL server or client).
#pragma once

namespace tf::crypto {

void init_mbedtls();

}  // namespace tf::crypto
