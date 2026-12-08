# Librerías externas del servidor

Copiadas como código fuente (sin gestor de paquetes), solo los archivos necesarios. Todas con licencia permisiva y compatibles entre sí. Se compilan con `third_party/CMakeLists.txt`, sin los avisos estrictos de nuestro código.

| Librería | Versión | Licencia | Para qué | Origen |
|---|---|---|---|---|
| ENet | 1.3.18 | MIT | UDP fiable: la conexión de juego con el worldserver | github.com/lsalzman/enet (tag v1.3.18) |
| SQLite | 3.55.0 (amalgamation) | Dominio público | Bases de datos `auth` y `characters` | sqlite.org/2026/sqlite-amalgamation-3550000.zip |
| Argon2 (implementación de referencia) | 20190702 | CC0 o Apache-2.0 | Contraseñas (Argon2id) y BLAKE2b con clave | github.com/P-H-C/phc-winner-argon2 |
| Mbed TLS | 3.6.8 LTS | Apache-2.0 | TLS del authserver HTTPS; SHA-256, HMAC, AES, números aleatorios | github.com/Mbed-TLS/mbedtls (release mbedtls-3.6.8) |
| cpp-httplib | 0.70.0 | MIT | Servidor HTTPS del authserver y cliente HTTP del cliente simulado | github.com/yhirose/cpp-httplib |
| nlohmann/json | 3.12.0 | MIT | JSON de la API del authserver y del contenido en `server/data/` | github.com/nlohmann/json |

## Cambios nuestros

- `mbedtls_config/`: activa `MBEDTLS_THREADING_C` (cpp-httplib lo exige) con mutex propios en Windows (`MBEDTLS_THREADING_ALT`, implementados en `server/src/common/tls_init.cpp` con SRW locks). No se toca ningún archivo de Mbed TLS.
- De Mbed TLS se han quitado `library/Makefile` y `library/CMakeLists.txt` (los compila nuestro CMake).
- `json.hpp` está en `json/nlohmann/` para poder incluirlo como `<nlohmann/json.hpp>`.

Para actualizar una librería: sustituye su carpeta por la versión nueva, apunta aquí la versión y ejecuta los tests.
