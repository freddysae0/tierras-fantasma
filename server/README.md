# server · authserver y worldserver (C++)

Dos programas, como en WoW:

- **authserver:** registro, login, sesiones y lista de reinos.
- **worldserver:** el reino; personajes y todo el juego.

C++20 con CMake y las Build Tools de MSVC. Ligero: sin Boost ni dependencias grandes. Diseño completo en [`docs/arquitectura/multijugador.md`](../docs/arquitectura/multijugador.md); specs de cada sistema en [`docs/sistemas/`](../docs/sistemas/).

**Estado:** esqueleto. Los dos servidores arrancan, cargan su configuración, emiten logs estructurados y se apagan limpiamente; el worldserver corre su bucle a tick fijo. Todavía no hay red (será ENet con DTLS) ni base de datos.

## Compilar, probar y ejecutar (Windows)

Necesitas las Build Tools de Visual Studio con C++ (incluyen CMake y Ninja). El script carga su entorno solo:

```powershell
powershell -ExecutionPolicy Bypass -File tools/server.ps1 build
powershell -ExecutionPolicy Bypass -File tools/server.ps1 test
powershell -ExecutionPolicy Bypass -File tools/server.ps1 run worldserver
powershell -ExecutionPolicy Bypass -File tools/server.ps1 run authserver --run-seconds 5
```

- Los ejecutables quedan en `server/build/bin/`, junto a `worldserver.conf.dist` y `authserver.conf.dist`.
- Para cambiar la configuración, copia el `.conf.dist` como `.conf` en esa carpeta (o en `server/config/`) y edítalo; los `.conf` no se suben a git.
- `--run-seconds N` para que se apague solo; `--config <archivo>` para usar otro archivo.
- Para compilar en Release: `$env:TF_BUILD_TYPE='Release'` antes del comando.

## Jugar el juego entero sin cliente

`tf_playthrough` monta el mundo con todos los sistemas y los datos reales y juega con un personaje, con los mismos mensajes que el cliente: habla, acepta, mata, recoge, se equipa, aprende y entrega, del nivel 1 al 60 y hasta el final de la historia.

```powershell
server/build/bin/tf_playthrough.exe --race 6 --class 3 --branch 1 --seed 1 --until 60 --hours 200 --trace 1
```

- `--from N` empieza en ese nivel, vestido con equipo corriente, con sus hechizos y las misiones anteriores hechas: para mirar un tramo sin repetir los demás.
- `--branch` elige la salida de los dilemas (0 la primera, 1 la segunda); `--trace 1` escribe cada decisión en la salida de errores.
- Salida: una fila por nivel (horas de juego, % de experiencia por misiones, muertes, misiones), un resumen y las misiones que no se pudieron aceptar, completar o entregar, con el motivo. Código 1 si no llega al nivel pedido o al final de la historia.
- **Lo que acelera:** los viajes largos (cuenta el tiempo que habría tardado y aparece cerca) y las mazmorras (todo cae de un golpe; solo cuenta el tiempo: sus peleas tienen sus propias pruebas). Tras seis muertes seguidas en el mismo sitio lo saca de allí y lo apunta. El combate, el botín, la experiencia, el dinero y las misiones son siempre los del servidor.
- Para las simulaciones largas, compila con `$env:TF_BUILD_TYPE='RelWithDebInfo'`. `tests/test_playthrough.cpp` pasa en la suite los diez primeros niveles, con una raza de cada bando.

## Estructura

```
server/
├── CMakeLists.txt
├── config/                 *.conf.dist (configuración por defecto)
├── src/
│   ├── common/             tf_common: código compartido
│   │   ├── app             arranque: argumentos, configuración y logs
│   │   ├── log             logs estructurados (una línea JSON por evento)
│   │   ├── config          lector de archivos .conf
│   │   ├── metrics         contadores en memoria
│   │   ├── byte_buffer     lectura y escritura binaria little-endian
│   │   ├── opcodes         identificadores de mensajes (CMSG_*, SMSG_*)
│   │   ├── packet          cabecera de paquete (opcode + longitud)
│   │   ├── session         sesión por cliente y tabla de manejadores por estado
│   │   ├── tick            planificación del tick fijo y estadísticas
│   │   └── shutdown        apagado limpio con Ctrl+C
│   ├── authserver/         main del authserver
│   └── worldserver/        main y bucle del mundo (World)
└── tests/                  tests unitarios (mini framework propio, tf_test.hpp)
```

## Logs

Una línea JSON por evento, con `ts`, `level`, `service`, `event` y campos. Por ejemplo:

```json
{"ts":"2026-12-08T06:26:29.684Z","level":"info","service":"worldserver","event":"world.tick_summary","ticks":60,"tick_ms":50,"avg_us":5,"max_us":76,"overruns":0,"max_wake_delay_us":16627,"sessions":0}
```

`max_wake_delay_us` es cuánto tarda el sistema operativo en despertar el bucle (en Windows, unos 15 ms por la granularidad del temporizador); no cuenta como trabajo del tick.
