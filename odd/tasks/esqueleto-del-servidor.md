# Esqueleto del servidor
Estructura inicial de `server/` (C++20, CMake, MSVC) y primeros pasos que funcionan en local: authserver y worldserver arrancan, el worldserver corre su bucle con tick fijo, todo emite logs estructurados y hay tests. Fuera de alcance: transporte de red (en ese momento sin decidir; después, el 2026-12-08, se decidió ENet con DTLS), base de datos y librerías externas (pendiente de autorizar su descarga).
Rama: feature/esqueleto-del-servidor · Runner de tests: `ctest --test-dir server/build --output-on-failure` (a través de `tools/server.ps1 test`)

## Specs
S1. Estructura: "empieces con el plan para, para estructurar el servidor". Proyecto CMake en `server/` con una librería común (`tf_common`), dos ejecutables (`authserver`, `worldserver`) y un ejecutable de tests, siguiendo la separación authserver/worldserver de `docs/arquitectura/multijugador.md`.
    Aceptación: `cmake` configura y compila los tres objetivos con MSVC sin avisos de nivel /W4 tratados como errores en el código propio. Comprobación: `tools/server.ps1 build`.
S2. Arranque en local: "que lo corras en local una vez que lo tengas". Los dos servidores arrancan con su archivo de configuración, informan de que están listos y se apagan limpiamente con Ctrl+C o tras `--run-seconds N`.
    Aceptación: el log muestra `server.started` y `server.stopped` con código de salida 0. Comprobación: `tools/server.ps1 run worldserver -- --run-seconds 3`.
S3. Bucle del mundo: tick fijo (50 ms por defecto, configurable) que mide cuánto dura cada tick, avisa si se pasa del presupuesto y no acumula retraso.
    Aceptación: tests del reloj del bucle; en ejecución, eventos `world.tick_summary` periódicos con número de ticks, duración media y máxima, y ticks pasados de tiempo.
S4. Configuración estilo `.conf` (como los emuladores de WoW): `server/config/*.conf.dist` versionados; el `.conf` local se ignora en git. Clave = valor, comentarios con `#`, tipos texto, entero y booleano, con valores por defecto.
    Aceptación: tests del lector (valores, comentarios, espacios, claves ausentes, valores inválidos).
S5. Paquetes y opcodes (independientes del transporte): un `ByteBuffer` para leer y escribir enteros y textos en little-endian, una cabecera de paquete (opcode u16 + longitud u16) y un enum de opcodes.
    Aceptación: tests de ida y vuelta, lecturas fuera de límites rechazadas, cabeceras inválidas rechazadas.
S6. Sesiones y tabla de manejadores (patrón WorldSession de los emuladores): cada opcode tiene su manejador y el estado de sesión en que se acepta (`unauthenticated`, `authenticated`, `in_world`); lo que llega en otro estado se descarta y se registra; máximo de paquetes procesados por sesión y actualización.
    Aceptación: tests que comprueban aceptación por estado, descarte, opcode desconocido y el límite por actualización.
S7. Observabilidad: logs en JSON, un objeto por línea, con `ts`, `level`, `service`, `event` y campos; contadores y duraciones en memoria resumidos periódicamente en el log.
    Aceptación: tests del formato JSON (escapado incluido) y de que el descarte de un paquete emite su evento.
S8. Script de uso en Windows: `tools/server.ps1` con `configure`, `build`, `test` y `run`, que carga el entorno de MSVC solo.
    Aceptación: los cuatro comandos funcionan desde una terminal normal de PowerShell.

## Tasks
- T1 | S1, S8 | principal: CMakeLists, estructura de carpetas, script tools/server.ps1 | hecho | commit: 94aa46d
- T2 | S4, S7 | principal: configuración y logs estructurados (tests primero) | hecho | commit: 94aa46d
- T3 | S5, S6 | principal: ByteBuffer, paquetes, opcodes, sesiones y tabla de manejadores (tests primero) | hecho | commit: 94aa46d
- T4 | S2, S3 | principal: bucle del worldserver, arranque y apagado de los dos servidores | hecho | commit: 94aa46d
- T5 | S1-S8 | principal: compilar, pasar tests y ejecutar en local; actualizar docs | hecho | commit: f7e280c

## Log
L1. Petición original, palabra por palabra: "Vale, necesito entonces que empieces con el plan para, para estructurar el servidor. Y que lo corras en local una vez que lo tengas. Luego de que termines con la estructuración y primeros pasos en el servidor, pues necesitaría ya tener las cuentas o tener al menos las specs. Vamos primero a definir las specs para todo esto del sistema de usuario. [...] Repito, hacemos specs."
L2. Decisión del principal: sin dependencias externas en este primer paso, porque descargarlas requiere autorización explícita de la persona y el transporte de red está pendiente de decidir. Los tests usan un mini framework propio (`tests/tf_test.hpp`) hasta que se autorice doctest.
L3. Herramientas verificadas: Build Tools de Visual Studio 18 (MSVC 19.52.37029), CMake 4.3.1 y Ninja incluidos; 48,6 GB libres.
L4. ROJO observado antes de implementar: la configuración de CMake falla porque no existen los fuentes que prueban los tests. VERDE: compilación limpia con MSVC /W4 /WX y `ctest`: 29 tests, 29 pasan (byte_buffer 5, config 5, log 4, packet 4, session 7, tick 4).
L5. Ejecución en local: `tools/server.ps1 run worldserver --run-seconds 3` → `config.loaded`, `server.started` (realm Brumaria, tick 50 ms), `world.tick_summary` con 60 ticks en 3 s y 0 pasados de tiempo, `server.stopped`, código 0. `tools/server.ps1 run authserver --run-seconds 2` → arranca y para con código 0. Corregidos por el camino: (1) la duración del tick incluía el retraso del sistema al despertar el bucle (16,6 ms en Windows): ahora el trabajo se mide desde que despierta (5 µs de media) y el retraso va aparte en `max_wake_delay_us`; (2) PowerShell interpretaba `--` como parámetro: los argumentos del servidor se pasan sin separador.
L6. Sin verificar: el apagado con Ctrl+C real (se probó la salida por `--run-seconds`; el manejador de SIGINT está instalado pero no se ha enviado la señal desde las herramientas).
L7. AGENTS.md no se actualiza en esta tarea porque otra sesión lo tiene modificado sin commit; queda pendiente cambiar ahí el estado de `server/` (ya no está vacío).
L8. Decisiones de Freddy transmitidas por la sesión "Cliente para tierras fantasmas" (2026-12-08): red con ENet (DTLS), movimiento libre y opcodes en un archivo compartido. Ampliación del esqueleto: `shared/protocol/opcodes.json` como fuente única, `tools/protocol/gen.py` genera `server/src/common/opcodes.hpp` (con `--check` en CTest), `shared/protocol/golden.txt` con bytes de referencia comunes a servidor y cliente, tipo `f32`, enums compartidos y los opcodes del login del authserver. Commits a46604b y 5752b04; 34 tests unitarios y el test de generado al día en verde, y comprobado que `--check` falla ante una edición a mano.
