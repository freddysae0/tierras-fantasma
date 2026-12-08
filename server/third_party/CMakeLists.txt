# External libraries, vendored as source (small, permissive licenses).
# Versions and licenses: third_party/README.md. They are compiled with their
# own warning level, never with tf_strict_warnings.

# --- ENet 1.3.18 (MIT): reliable UDP for the game connection ---------------
add_library(tf_enet STATIC
  enet/callbacks.c enet/compress.c enet/host.c enet/list.c enet/packet.c
  enet/peer.c enet/protocol.c enet/unix.c enet/win32.c)
target_include_directories(tf_enet SYSTEM PUBLIC enet/include)
if(WIN32)
  target_link_libraries(tf_enet PUBLIC ws2_32 winmm)
endif()

# --- SQLite 3.55 amalgamation (public domain): auth and characters DBs ----
add_library(tf_sqlite STATIC sqlite/sqlite3.c)
target_include_directories(tf_sqlite SYSTEM PUBLIC sqlite)
target_compile_definitions(tf_sqlite PRIVATE
  SQLITE_THREADSAFE=1 SQLITE_DEFAULT_FOREIGN_KEYS=1 SQLITE_OMIT_LOAD_EXTENSION=1
  SQLITE_DQS=0)

# --- Argon2 reference implementation 20190702 (CC0 / Apache-2.0) ----------
# Passwords (Argon2id) and BLAKE2b (keyed hashes for tickets and IPs).
add_library(tf_argon2 STATIC
  argon2/src/argon2.c argon2/src/core.c argon2/src/encoding.c
  argon2/src/ref.c argon2/src/thread.c argon2/src/blake2/blake2b.c)
target_include_directories(tf_argon2 SYSTEM PUBLIC argon2/include argon2/src)
target_compile_definitions(tf_argon2 PRIVATE ARGON2_NO_THREADS)

# --- Mbed TLS 3.6.8 LTS (Apache-2.0): TLS for HTTPS, AES/HMAC/SHA-256 -----
file(GLOB TF_MBEDTLS_SOURCES CONFIGURE_DEPENDS mbedtls/library/*.c)
add_library(tf_mbedtls STATIC ${TF_MBEDTLS_SOURCES})
target_include_directories(tf_mbedtls SYSTEM PUBLIC mbedtls/include mbedtls_config)
target_compile_definitions(tf_mbedtls PUBLIC MBEDTLS_USER_CONFIG_FILE="tf_mbedtls_config.h")
target_include_directories(tf_mbedtls PRIVATE mbedtls/library)
if(WIN32)
  target_link_libraries(tf_mbedtls PUBLIC ws2_32 bcrypt)
endif()

# --- cpp-httplib 0.70 (MIT, header only): HTTPS authserver and test client -
add_library(tf_httplib INTERFACE)
target_include_directories(tf_httplib SYSTEM INTERFACE httplib)
target_compile_definitions(tf_httplib INTERFACE CPPHTTPLIB_MBEDTLS_SUPPORT)
target_link_libraries(tf_httplib INTERFACE tf_mbedtls)

# --- nlohmann/json 3.12 (MIT, header only): HTTP bodies and content data --
add_library(tf_json INTERFACE)
target_include_directories(tf_json SYSTEM INTERFACE json)

if(MSVC)
  foreach(t tf_enet tf_sqlite tf_argon2 tf_mbedtls)
    target_compile_options(${t} PRIVATE /W0 /utf-8)
  endforeach()
  target_compile_definitions(tf_enet PRIVATE _WINSOCK_DEPRECATED_NO_WARNINGS _CRT_SECURE_NO_WARNINGS)
else()
  foreach(t tf_enet tf_sqlite tf_argon2 tf_mbedtls)
    target_compile_options(${t} PRIVATE -w)
  endforeach()
endif()
