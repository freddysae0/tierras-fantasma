# Movimiento y visibilidad

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 · **Depende de:** esqueleto del servidor, 22 (terreno: `ITerrain::is_walkable`), 02 (entrada al mundo y aspecto), 08 (criaturas), 17 (teletransportes)

## Qué es
El servidor decide dónde está cada cosa del mundo y quién la ve. El jugador manda solo **entradas** (hacia dónde quiere ir); el servidor las simula con la misma regla que el cliente, choca contra el terreno y le devuelve la posición buena. A cada jugador solo le llega lo que tiene dentro de su **radio de visión**: un bloque de creación cuando algo entra, posiciones mientras se mueve y un bloque de destrucción cuando sale.

## Cómo lo hace WoW (y sus emuladores)
Resumen de [`referencia-azerothcore-trinitycore.md`](../arquitectura/referencia-azerothcore-trinitycore.md), sección 1:
- **El cliente manda su posición y el servidor se la cree.** TrinityCore 3.3.5 limpia banderas imposibles y reenvía el movimiento a los cercanos, pero no comprueba velocidad ni distancia. AzerothCore deja el antitrampas para un módulo externo.
- **Criaturas:** una pila de generadores de movimiento (perseguir, volver a casa, huir…) que lanzan *splines*; el servidor avanza su copia en cada tic.
- **Rejillas y celdas:** el mapa se divide en rejillas (unidad de carga) y celdas (unidad de consulta). Los objetos viven en contenedores por celda y se recorren con visitantes.
- **Distancia de visión** configurable por tipo de mapa (100 yardas en continentes).
- **Solo se envía lo que cambia.** Cada jugador guarda el conjunto de objetos que su cliente conoce: creación completa al entrar en rango, destrucción al salir, y en medio solo los campos cambiados, una vez por tic.
- **La visibilidad se recalcula por lotes** (cada segundo por defecto), no en cada tic.

## Decisiones para Tierras Fantasma
1. **Entradas, no posiciones** (mejoramos a TC y AC). El cliente manda `CMSG_MOVE_INPUT` con una secuencia y una de 9 direcciones. El servidor nunca acepta una posición del cliente.
2. **Una regla de movimiento, dos implementaciones.** La de C++ (servidor) y la de GDScript (`client/world/movement.gd`, `Movement.step`) son gemelas. `shared/protocol/movement_cases.json` lo demuestra en los dos lados con una tolerancia de 0,0001 casillas.
3. **Rejilla de celdas** de 16 × 16 casillas (4 × 4 celdas por trozo de 64 × 64 del sistema 22) para las consultas de "quién está cerca". El trozo sigue siendo la unidad de carga del terreno (22).
4. **Radio de visión de 40 casillas** con un margen de salida de 2: algo entra al estar a 40 o menos y sale al pasar de 42. El margen evita que una entidad parpadee en el borde. 40 casillas cubren de sobra la pantalla más grande (1280 × 720 lógicos = 40 × 22,5 casillas).
5. **Visibilidad por lotes cada 250 ms**, configurable. Al entrar al mundo, al aparecer o desaparecer algo y tras un teletransporte se recalcula al momento para esa entidad.
6. **Las entradas del cliente (`CMSG_MOVE_INPUT`) van por el canal fiable**: una entrada perdida es una corrección segura, y ENet descarta paquetes no fiables cuando detecta congestión (justo en combate, con más tráfico y tics lentos). **Creación y destrucción por el canal fiable; posiciones (`SMSG_MOVE_UPDATE`) y confirmaciones normales (`SMSG_MOVE_ACK`) por el no fiable**, que descarta lo viejo. La confirmación tras un teletransporte va por el fiable: si se perdiera, el cliente se quedaría en el sitio viejo.
7. **La velocidad la pone el servidor:** 4 casillas/s los jugadores y 2 las criaturas por defecto (configurable). Otros sistemas la cambian con `IMovement::set_speed`; las auras del 06 la multiplican (`MOD_SPEED_PCT`, nunca por debajo del 10 %) y la dejan en 0 si el jugador está aturdido, inmovilizado, dormido, incapacitado o con miedo; el cliente la recibe en cada `SMSG_MOVE_ACK` y en `SMSG_OBJECT_CREATE`.
8. **Movimientos del servidor** (teletransportes del 17, criaturas del 08) con `IVisibility::relocate`, que actualiza la rejilla, publica `EntityMoved` y avisa a los que lo ven.
9. **Un solo hilo:** todo corre en el hilo del mundo, en su tic de 50 ms (decisión 5 de la referencia).
10. **Dirección de mirada en el protocolo:** 0 abajo, 1 izquierda, 2 derecha, 3 arriba, como `SMSG_LOGIN_VERIFY_WORLD` y `Movement.facing_for` del cliente. El `enum Facing` del núcleo usa otros valores (sur 0, oeste 1, norte 2, este 3), así que se traduce con `facing_to_wire` y `facing_from_wire` (`entity.hpp`).

Fuera de la v0.1: formas de colisión de los objetos (árboles, rocas), entidades sigilosas o invisibles (05, 06), cambios de velocidad enviados a los que miran (hoy solo en la creación), compresión de paquetes, splines de criaturas en un paquete (08 las mueve con `relocate` tic a tic), varios hilos por mapa.

## Requisitos

### Regla de movimiento
R1. Un paso dura un tic (0,05 s). Direcciones: 0 quieto; 1-8 = N, NE, E, SE, S, SO, O, NO (la y crece hacia abajo). Las diagonales usan 0,70710678 en cada eje, como el cliente.
R2. El desplazamiento es `dirección × velocidad × 0,05`. Primero se intenta el eje x y después el y, cada uno por separado: si el eje no cabe, se queda como estaba y el otro sigue (deslizarse por las paredes).
R3. Una posición cabe si las 4 esquinas de la caja de los pies (±0,3 en x, ±0,15 en y) caen en casillas andables. La casilla `(floor(x), floor(y))` es andable según `ITerrain::is_walkable(map, x, y)` del sistema 22.
R4. Los casos de `shared/protocol/movement_cases.json` dan la posición esperada con una tolerancia de 0,0001.

### Entradas y confirmación
R5. `CMSG_MOVE_INPUT` solo se acepta `in_world`, con un personaje en el mundo y una dirección de 0 a 8; si no, se descarta y se cuenta.
R6. La secuencia solo puede avanzar: una entrada con secuencia igual o menor que la última recibida se descarta (repetida, desordenada o reenviada).
R7. Las entradas van a una cola por jugador. En cada tic se aplica **una sola** entrada, la más vieja, en orden.
R8. Como mucho se aceptan 4 entradas por jugador y tic; las demás se descartan. La cola guarda como mucho 10 (medio segundo); si se llena, se tira la más vieja.
R9. Tras aplicar una entrada se envía `SMSG_MOVE_ACK` con su secuencia, la posición resultante y la velocidad actual. Con ella predice el cliente: una ralentización o un acelerón (06) cuesta una sola corrección, la de la primera entrada. La velocidad 0 (inmovilizado, aturdido…) también cuenta: el cliente deja de avanzar.
R10. Sin entradas en la cola el personaje no se mueve (no se repite la última dirección): el cliente manda la parada una sola vez y, si se pierde, el servidor no lo deja andando solo.
R11. La dirección de mirada sale de la dirección: N arriba, S abajo, NE/E/SE derecha, SO/O/NO izquierda; quieto la conserva.

### Visibilidad
R12. Cada entidad del mundo que se sigue (jugadores al entrar, criaturas y objetos al aparecer) está en una celda de 16 × 16 casillas de su mapa. `players_near` y `entities_near` consultan solo las celdas que toca el radio.
R13. Cada jugador tiene el conjunto de entidades que su cliente conoce.
R14. Al recibir `PlayerEnteredWorld`, el jugador recibe primero su propio `SMSG_OBJECT_CREATE` y después el de todo lo que tiene en el radio; los jugadores cercanos reciben el suyo. El sistema 02 publica el evento justo después de enviar `SMSG_LOGIN_VERIFY_WORLD`.
R15. Algo entra en el conjunto (y se envía `SMSG_OBJECT_CREATE`) al estar a 40 casillas o menos del jugador, en el mismo mapa; sale (y se envía `SMSG_OBJECT_DESTROY`) al pasar de 42, al cambiar de mapa o al desaparecer. Con cada `SMSG_OBJECT_CREATE` se publica `EntityShown`, para que otros sistemas envíen el estado que solo viaja cuando cambia (03: salud y recurso).
R15b. Un ánima (07) solo la ven otras ánimas: los vivos dejan de verla en el momento en que libera el espíritu y vuelven a verla al resucitar (`IVisibility::refresh`).
R16. La visibilidad se recalcula para cada jugador cada 250 ms, repartidos entre los tics del intervalo para que no caigan todos en el mismo, y al momento para quien entra al mundo, aparece, desaparece o salta lejos.
R17. En cada tic, cada entidad que se ha movido, ha girado o ha cambiado entre andar y estar quieta envía **un** `SMSG_MOVE_UPDATE` a cada jugador que la conoce (nunca a sí misma: ella recibe `SMSG_MOVE_ACK`), por el canal no fiable, con el número de tic del servidor. Solo se miran las que se han movido, no todas (métrica `movement.entities_checked`).
R18. Un jugador que lleva 5 tics sin entradas pasa a quieto para los demás (por si se pierde la parada).
R19. Al recibir `PlayerLeavingWorld` o `EntityDespawned`, los que la conocían reciben `SMSG_OBJECT_DESTROY` y deja la rejilla. Una entidad que desaparece del mundo sin aviso se destruye igual en el siguiente lote: cada 250 ms se comparan las cuentas y solo si no cuadran se recorre todo (y cada 10 s, por si dos fallos se compensan).
R20. `relocate(entidad, destino)` mueve una entidad desde el servidor: actualiza su celda, publica `EntityMoved` y la marca como movida. Si salta más de una celda o cambia de mapa, recalcula su visibilidad al momento. Si es un jugador, vacía su cola de entradas y le envía `SMSG_MOVE_ACK` por el canal fiable con la secuencia más alta recibida y la nueva posición.
R20b. `IMovement::carry(jugador, dx, dy)` lo mueve sin teletransportarlo (suelos que arrastran y golpes que despiden, 08): respeta el terreno, resbala por las paredes y no toca su cola de entradas. Publica `EntityMoved` con `carried`, que no cancela lanzamientos. Si en ese tic no hay entrada que confirmar, se le envía un `SMSG_MOVE_ACK` con la última secuencia aplicada: sin confirmar mientras dura y uno fiable al acabar. **El cliente tiene que aceptar un ACK con la misma secuencia que el anterior.**
R21. El movimiento de un jugador por entradas también publica `EntityMoved` (una vez por tic, solo si la posición cambia): 05 cancela lanzamientos, 17 detecta cambios de zona y 22 envía trozos.
R22. `send_to_nearby(origen, paquete, incluirse)` envía a los jugadores que conocen al origen (y a él mismo si es jugador e `incluirse`). Si el origen no se sigue, usa los jugadores a 40 casillas.

### Datos de la creación
R23. `SMSG_OBJECT_CREATE` lleva:
- de un jugador: tipo `OBJECT_PLAYER`, nombre, nivel, facción, raza, clase y los 6 campos de aspecto (componente `Appearance`, que rellena 02);
- de una criatura: `OBJECT_NPC` si tiene banderas de PNJ (08) y `OBJECT_CREATURE` si no, `template_id` = entrada de la plantilla, nombre de la plantilla (08), nivel y los 6 campos de aspecto de la plantilla (a cero si no es un PNJ). La raza va a 0: el cliente dibuja un orco si es del Velo y un humano si no;
- de cualquier entidad con el componente `ObjectDisplay` (por ejemplo, los nodos de recolección del 13): lo que diga ese componente.

Siempre lleva la posición, la dirección de mirada, la velocidad en casillas por segundo e `is_ghost` (1 si es un ánima: su salud también es 0, y sin esto parecería un cadáver).

## Datos
Nada en base de datos: la posición la guarda 02 (`characters.map_id`, `position_x`, `position_y`) y el contenido de las criaturas es de 08. Configuración en `server/config/worldserver.d/s21_movement.conf.dist`:

| Clave | Por defecto | Qué es |
|---|---|---|
| `Movement.PlayerSpeed` | 4.0 | Casillas por segundo de un jugador |
| `Movement.CreatureSpeed` | 2.0 | Casillas por segundo de una criatura |
| `Movement.MaxInputsPerSecond` | 30 | Entradas aceptadas por jugador y segundo (ventana de 1 s, no por tic: tras un tic lento llegan juntas entradas de dos fotogramas). Solo se aplica una por tic |
| `Movement.MaxQueuedInputs` | 10 | Tamaño de la cola de entradas |
| `Movement.IdleTicks` | 5 | Tics sin entradas para pasar a quieto |
| `Visibility.Radius` | 40 | Radio de visión en casillas |
| `Visibility.LeaveMargin` | 2 | Margen de salida en casillas |
| `Visibility.CellSize` | 16 | Lado de una celda en casillas |
| `Visibility.UpdateIntervalMs` | 250 | Cada cuánto se recalcula la visibilidad |

## Mensajes cliente-servidor
Acordados con el cliente Godot (`shared/protocol/opcodes.json`).

| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_MOVE_INPUT` 0x0070 | cliente → servidor (**canal 0, fiable**; el servidor acepta los dos) | `in_world` | `sequence` u32, `direction` u8 | Personaje en el mundo y no cadáver, dirección 0-8, secuencia mayor que la última, máximo 30 por segundo (R5-R8) |
| `SMSG_MOVE_ACK` 0x0071 | servidor → cliente (canal 1; canal 0 tras un teletransporte) | — | `sequence`, `x`, `y`, `speed` | — |
| `SMSG_OBJECT_CREATE` 0x0060 | servidor → cliente (canal 0) | — | `guid`, `type` (`ObjectType`), `template_id`, `name`, `level`, `faction`, `race_id`, `class_id`, `body_type`, `skin_tone`, `head`, `hair_style`, `hair_color`, `beard`, `x`, `y`, `facing`, `speed`, `is_ghost` | — |
| `SMSG_OBJECT_DESTROY` 0x0061 | servidor → cliente (canal 0) | — | `guid` | — |
| `SMSG_MOVE_UPDATE` 0x0062 | servidor → cliente (canal 1) | — | `guid`, `x`, `y`, `facing`, `moving`, `server_tick` | — |

## Reglas de autoridad y anti-trampas
- **Nunca se acepta una posición del cliente**: solo direcciones. La velocidad es del servidor.
- **Hack de velocidad:** mandar más entradas no sirve: se aplica una por tic, se aceptan 4 por tic y la cola se recorta a 10.
- **Repetición o reordenación de paquetes:** la secuencia solo avanza (R6).
- **Atravesar paredes:** el servidor choca contra el terreno real (22). El cliente puede predecir mal, pero su posición buena es siempre la del `SMSG_MOVE_ACK`.
- **Ver lo que no toca:** a cada cliente solo le llega lo que está en su radio (y nada de otros mapas).

## Observabilidad
Métricas (contadores de `tf::metrics()`):
- `movement.inputs_applied`;
- `movement.inputs_rejected` (dirección inválida o sin personaje);
- `movement.inputs_out_of_order` (secuencia que no avanza);
- `movement.inputs_rate_limited` (más de 30 por segundo);
- `movement.queue_overflow` (cola llena);
- `movement.relocations`;
- `visibility.creates`, `visibility.destroys` y `visibility.batches`.

Un pico de `inputs_rate_limited` o de `inputs_out_of_order` en un solo jugador indica un cliente modificado o una red muy mala. Sin datos personales ni posiciones en los logs.

## Casos de prueba
1. Los 7 casos de `movement_cases.json`, con tolerancia de 0,0001.
2. Una entrada al este: `SMSG_MOVE_ACK` con su secuencia, x + 0,2 y velocidad 4.
3. Tres entradas en un tic: se aplica una por tic, en orden, con tres confirmaciones en tres tics.
4. Secuencia repetida o menor: se descarta, sin confirmación.
5. Dirección 9: se descarta.
6. Diez entradas en un tic: se aceptan 4.
7. Sin entradas: no se mueve (ni repite la última dirección).
8. Entrar al mundo: el primer paquete es el propio `SMSG_OBJECT_CREATE`; después, el de un jugador cercano, que a su vez recibe el del recién llegado.
9. Un jugador a 41 casillas no se ve; acercarse a 40 lo crea; alejarse a 41 no lo destruye; a 43, sí.
10. Otro mapa: no se ve aunque tenga las mismas coordenadas.
11. Un jugador que anda: los que lo ven reciben un `SMSG_MOVE_UPDATE` por tic por el canal no fiable; él no lo recibe. Al pararse, uno con `moving` = 0.
12. `PlayerLeavingWorld` y `EntityDespawned`: `SMSG_OBJECT_DESTROY` a los que lo veían.
13. `relocate` de una criatura: publica `EntityMoved` y los que la ven reciben `SMSG_MOVE_UPDATE`; de un jugador lejos: le llegan las creaciones y destrucciones al momento y un `SMSG_MOVE_ACK` fiable.
14. Una criatura aparecida (`EntitySpawned`) se crea con su plantilla y `OBJECT_NPC` u `OBJECT_CREATURE`.
15. `players_near` y `entities_near` con la rejilla dan lo mismo que una búsqueda completa.

## Preguntas abiertas
Ninguna que sea de la persona. El radio de 40 casillas y la frecuencia de 250 ms se ajustarán con pruebas reales de rendimiento.

## Movimiento v2: correr y nadar (2026-12-08, pedido por Freddy al jugar)

- **Correr:** `CMSG_MOVE_INPUT` lleva al final `flags` u8 (bit 0 = correr, con Shift). En tierra, la velocidad del tic se multiplica por **1,6**. El servidor acepta el paquete sin ese byte (clientes antiguos) y entonces se anda.
- **Agua:** si la casilla bajo el centro de la posición al empezar el tic es agua nadable (sus 4 esquinas son terrenos con `"swim": true` en `shared/data/terrain.json`: `water_shallow` y `water_swamp`), la velocidad se multiplica por **0,5** y no se corre. El agua profunda (`water_deep`) sigue sin poder pisarse: es el mar abierto alrededor de las islas.
- El resto de la regla no cambia (eje a eje, caja de pies). `SMSG_MOVE_ACK` lleva la velocidad efectiva del tic.
- Los casos están en la sección `proposed_v2` de `shared/protocol/movement_cases.json`; servidor y cliente los pasan.
