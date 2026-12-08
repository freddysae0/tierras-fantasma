# server · authserver y worldserver (C++)

Dos programas, como en WoW:

- **authserver:** registro, login, sesiones y lista de reinos.
- **worldserver:** el reino; personajes y todo el juego.

C++ con CMake y las Build Tools de MSVC. Ligero: sin Boost ni dependencias grandes. Diseño completo en [`docs/arquitectura/multijugador.md`](../docs/arquitectura/multijugador.md).

**Estado:** vacío, pendiente de diseño detallado.
