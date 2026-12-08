# Cliente: reinos y personajes (C2)
Fase C2 de [`docs/arquitectura/cliente.md`](../../docs/arquitectura/cliente.md): lista de reinos, pase al reino, sesión en el worldserver, selección, creación, borrado y entrada al mundo, contra un servidor simulado que sigue [`01-cuentas-y-acceso.md`](../../docs/sistemas/01-cuentas-y-acceso.md) y [`02-personajes.md`](../../docs/sistemas/02-personajes.md). Fuera de alcance: recuperar y renombrar personajes, reconexión, arte (las pantallas son provisionales) y el mundo (C3).
Rama: feature/esqueleto-del-cliente · Runner de tests: `tools/client.ps1 test`

## Specs
S1. Protocolo: "Moquea siempre que el servidor no esté listo... basado en las specs que ya él tiene. De modo que cuando él esté listo podamos sincronizarlo." Los opcodes y enums de reinos, pase, sesión y personajes van en `shared/protocol/opcodes.json` con los campos de las tablas de mensajes de 01 y 02. Tipos nuevos `bytes` y `array` en `gen.py`.
    Aceptación: `gen.py --check` en verde; el servidor C++ compila y pasa sus tests con el `opcodes.hpp` nuevo; tests de ida y vuelta de arrays y bytes en el cliente.
S2. Datos compartidos: razas, clases, combinaciones permitidas (con su porqué de `razas.md`) y número de opciones de aspecto en `shared/data/characters.json`, copiado a `client/data/` por `gen.py`.
    Aceptación: las pantallas y el servidor simulado leen de ahí; `--check` comprueba la copia.
S3. Servidor simulado (`client/dev/`): authserver y worldserver con una sola "base de datos": login, lista de reinos (uno en línea y otro fuera de línea), pase de un solo uso, `CMSG_AUTH_SESSION`, lista de personajes, comprobación y creación con las reglas de nombre R8-R12, límite de 10, borrado con `BORRAR` (nivel 5+ recuperable), entrada al mundo con introducción en el primer login y salida.
    Aceptación: tests del flujo completo.
S4. Pantallas provisionales (sin arte) con la disposición de `cliente.md`: reinos (entrada directa al último reino), selección (lista a la derecha, personaje en el centro, borrar escribiendo `BORRAR`), creación (Sello a la izquierda, Velo a la derecha, clases no permitidas en gris con tooltip, aspecto con flechas, aleatorio, nombre) y un mundo provisional con "Volver a la selección".
    Aceptación: tests de textos (todo con claves) y recorrido sin ventana con `--mock --autologin=prueba --autochar=Gorza`.
S5. Observabilidad: `realm.joined`, `character.create_result`, `world.entered`, `net.connected` y `net.disconnected` con el nombre de la conexión (`auth` o `world`).

## Tasks
- T1 | S1, S2 | principal: opcodes, enums, tipos bytes/array, datos compartidos | hecho | commit: (ver git log)
- T2 | S3 | principal: servidor simulado de reinos y personajes | hecho | commit: (ver git log)
- T3 | S4, S5 | principal: controladores y pantallas | hecho | commit: (ver git log)
- T4 | S1 | sesión del servidor: adoptar los opcodes al unir las ramas e implementar el lado real | pendiente | commit: —

## Log
L1. Petición original, palabra por palabra: "Necesito que sigas avanzando autónomamente. Moquea siempre que el servidor no esté listo, siempre que el backend no esté listo, tú moqueas basado en las specs que ya él tiene. De modo que cuando él esté listo podamos sincronizarlo. Pero necesito que continúes autónomamente, no te pares nunca."
L2. Registro tardío: el documento se escribe con el código ya hecho, porque la petición pedía no parar. Las specs reflejan lo implementado y comprobado.
L3. Decisiones del principal: posición en el mundo como `x`, `y` en casillas con decimales (`f32`), por la decisión 14 (movimiento libre), aunque la tabla de 02 todavía dice `tile_x`, `tile_y`. Los arrays llevan el número de elementos en un u8 (como mucho 255). No se añaden líneas nuevas a `golden.txt`, porque el test del servidor falla con paquetes que aún no sabe construir: se proponen a la sesión del servidor. "Cambiar de reino" vuelve al login guardando la cuenta, porque el cliente cierra la conexión con el authserver al entrar en el reino (R16).
L4. Pruebas observadas: 71 tests en verde; `tools/server.ps1 build` y `test` en verde con el `opcodes.hpp` nuevo; recorrido sin ventana: login → reino → selección → mundo (`world.entered`, guid 2, mapa 2) → `client.stopped` con código 0.
