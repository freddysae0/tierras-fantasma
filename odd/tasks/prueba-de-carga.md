# Prueba de carga: cuántos jugadores aguanta el worldserver
Un programa de bots sin gráficos y un comando que sube por escalones hasta encontrar el límite. Mide y propone; **no optimiza todavía**.
Rama: `claude/youthful-ishizaka-1f5be7` · Tests: `ctest` del servidor (`loadbots_*`, `tick_trace_*`) y `py -m unittest discover -s tools/tests`. Cómo se usa y cómo se lee: [`docs/arquitectura/prueba-de-carga.md`](../../docs/arquitectura/prueba-de-carga.md).

## Specs
S1. "Los bots inician sesión de verdad (HTTPS + ENet + cifrado), se mueven, pelean, hablan por el chat y eligen en las Brechas."
    Aceptación: el informe cuenta entradas al mundo, movimientos confirmados, ataques, hechizos, muertes, mensajes y elecciones aceptadas. Comprobación: contadores de `resultado.json`.
S2. "Reutiliza `server/src/common/net/` y los opcodes generados; nada de dependencias grandes."
    Aceptación: `tf_loadbots` solo enlaza con `tf_common`; el orquestador usa solo la biblioteca estándar de Python.
S3. "Mide tick (p50, p95, p99), memoria, ancho de banda por jugador, latencia y desconexiones, con jugadores repartidos y con todos en el mismo sitio."
    Aceptación: las cinco medidas salen en `informe.md` por cada escalón y en los dos escenarios.
S4. "Usa siempre base de datos y puertos propios de prueba, nunca los de la partida del autor, y solo servidores locales."
    Aceptación: puertos 7600 y 7601, carpeta nueva en cada prueba; `tf_loadbots` rechaza cualquier dirección que no sea de este ordenador. Comprobación: `test_its_ports_are_not_those_of_a_real_game` y ejecutarlo con otra dirección.
S5. "Sube por escalones (10, 25, 50, 100, 200…) y para si la memoria del PC baja de un margen seguro."
    Aceptación: con un margen imposible no empieza; durante la prueba lo mira cada medio segundo.
S6. "La prueba corta dura un minuto; la larga, solo cuando haga falta para fiarse del dato."
S7. "Hecho = un comando en `tools/`, un informe con el límite medido y el cuello de botella principal, y documentación. No optimices todavía: propón los arreglos con su prueba."
S8. Observabilidad: `World.TickTraceFile` escribe una línea por tick (total y partes: `poll`, `sessions`, `systems`, `db`, `flush`). Apagado por defecto. Comprobación: `tick_trace_is_off_until_opened_and_writes_one_line_per_tick`.

## Tasks
- T1 | S1-S2, S4 | `tf_loadbots`: los bots (`server/tools/loadbots/`) · principal | hecho | commit: 5fc3fcc2
- T2 | S3, S8 | Traza de ticks del servidor y tráfico del cliente ENet · principal | hecho | commit: 6f7f8c5c
- T3 | S3-S6 | `tools/carga.ps1` y `tools/carga.py` · principal | hecho | commit: el que añade este documento
- T4 | S3, S7 | Medir, informe con el límite y el cuello de botella, y propuestas · principal | hecho; repetir con el PC libre | commit: el que añade el resultado

## Log
L1. Petición original, palabra por palabra (de la sesión que coordina, 25/12/2026): "Crea un programa de bots sin gráficos que averigüe cuántos jugadores aguanta el worldserver. `tools/multijugador.py` solo prueba con tres clientes de Godot.
Los bots inician sesión de verdad (HTTPS + ENet + cifrado), se mueven, pelean, hablan por el chat y eligen en las Brechas. Reutiliza `server/src/common/net/` y los opcodes generados; nada de dependencias grandes. Mide tick (p50, p95, p99), memoria, ancho de banda por jugador, latencia y desconexiones, con jugadores repartidos y con todos en el mismo sitio.
Usa siempre base de datos y puertos propios de prueba, nunca los de la partida del autor, y solo servidores locales. Sube por escalones (10, 25, 50, 100, 200…) y para si la memoria del PC baja de un margen seguro. La prueba corta dura un minuto; la larga, solo cuando haga falta para fiarse del dato.
Hecho = un comando en `tools/`, un informe con el límite medido y el cuello de botella principal, y documentación. No optimices todavía: propón los arreglos con su prueba. Lee `AGENTS.md` y `docs/proceso/odd.md`. Commits pequeños; sin push ni PR."
L2. La rama salía de `main`; se fusionó `jc/integracion` (83ba2b2) con un merge normal, acordado con la sesión que coordina.
L3. Mientras mide, `carga.ps1` ocupa el turno de compilar C++ y cada escalón espera a que el PC se calme; si otros programas gastan más del 25 % de la CPU, el escalón sale como no fiable.
L4. Batería completa en Release: 8 de 9 grupos. Falló `dungeon_alone_with_the_gear_of_the_level` (1,04 frente a un máximo de 1,0), que depende del azar: repetido 6 veces, pasó las 6. Es anterior a esta rama y no se toca aquí.
L5. El límite incluye también el retraso del movimiento (p95 de 250 ms): 200 repartidos cumplían el tick pero tardaban medio segundo en moverse.
L6. Resultado y propuestas en `prueba-de-carga.md`. Casi todos los escalones salieron no fiables por otras sesiones: falta una pasada con el PC libre.
L7. Fallo del authserver al dar el pase (500 sin log): documentado con su prueba, sin arreglar.
