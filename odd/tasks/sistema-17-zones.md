# Sistema 17 · Mundo, zonas y viaje (v0.1)
Implementa `IZones` (`server/src/game/core/contracts/s17_zones.hpp`) en `server/src/game/systems/s17_zones/`: zonas en datos, reglas por zona (JcJ, descanso, santuario), exploración, cambios de zona, insignia de hogar, teletransporte y casas de postas. Fuera: mapa grande y niebla del mapa (R11-R14), cementerios (R34-R38), barcos y monturas (v0.2), `/atascado`.
Rama: worktree-agent-a7485e370834fb4f1 (desde feature/esqueleto-del-servidor) · Runner de tests: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test` y `server/build/bin/tf_tests.exe zones`

## Specs
S1. Zonas en datos: "Definición en datos (server/data/s17_zones/): nombre, rango de niveles, dueño (facción o en disputa), santuario, zonas de descanso (posadas y capitales con un radio)". C5: "8 zonas iniciales en un único continente para la v0.1".
    Aceptación: `zones.json` con 8 zonas iniciales (una por raza) en el mapa 0, capitales, zonas de nivel y en disputa; el sistema no arranca con datos inválidos. Comprobación: tests `zones_data_*`.
S2. "zone_at: la región de ITerrain (sistema 22: TerrainInfo::region_id, provincias Voronoi). Mapea regiones a zonas con una tabla que el sistema 22 pueda alimentar; mientras no exista, rectángulos en datos."
    Aceptación: con región conocida manda la tabla; si no, el primer rectángulo que contiene la posición. Comprobación: `zones_zone_at_*`.
S3. "pvp_allowed según la decisión B7: zonas seguras en territorio propio y JcJ siempre activo en territorio en disputa desde nivel 10".
    Aceptación: solo entre facciones distintas, los dos en zona en disputa no santuario y los dos con nivel ≥ 10. Comprobación: `zones_pvp_*`.
S4. "exploración: al entrar en una región nueva se publica RegionDiscovered" y "cambios de zona: escucha EntityMoved, publica ZoneChanged y la persistes".
    Aceptación: `RegionDiscovered` una sola vez por región y personaje, `SMSG_EXPLORATION`; `ZoneChanged` + `SMSG_ZONE_CHANGED` al cambiar de zona; zona y regiones guardadas. Comprobación: `zones_exploration_*`, `zones_zone_change_*`, `zones_persistence_*`.
S5. "piedra o insignia de hogar: vincular en un posadero y usar con lanzamiento y enfriamiento de 1 h".
    Aceptación: `CMSG_BINDER_ACTIVATE` junto a un posadero liga la insignia (`SMSG_BIND_POINT`); `CMSG_USE_HEARTHSTONE` canaliza, se interrumpe con movimiento, daño o combate, teletransporta y deja la reutilización (valores en datos). Comprobación: `zones_hearth_*`.
S6. "teleport, que publica EntityMoved y usa IVisibility::relocate" y "SMSG_TELEPORT (nueva posición; coordina con el sistema 21: tras un teleport, el cliente recibe la posición y se reinicia la predicción)".
    Comprobación: `zones_teleport_*`.
S7. "casas de postas: rutas de vuelo entre puntos descubiertos con coste (IMoney); la ruta es un viaje programado por tramos y el jugador no controla el movimiento".
    Aceptación: `CMSG_TAXI_NODES` descubre la posta y lista destinos conocidos con precio; `CMSG_ACTIVATE_TAXI` cobra y mueve al personaje tramo a tramo; rechazos sin cobro. Comprobación: `zones_taxi_*`.
S8. "Persistencia: regiones descubiertas, punto de hogar y nodos de vuelo conocidos."
    Comprobación: `zones_persistence_*` (guardar y cargar con `CharacterStore`).
S9. Opcodes en `shared/protocol/opcodes/17-zones.json` (0x1100-0x11FF).
S10. Observabilidad: logs `zone.changed`, `region.discovered`, `hearth.used`, `travel.started`, `travel.arrived` (sin nombres de personaje) y métricas `regions_discovered_total`, `hearth_used_total`, `travel_trips_total`, `money_spent_travel_total`.

## Tasks
- T1 | S1-S2 | Datos de zonas, posadas y postas + carga y validación + zone_at · principal | hecho | commit: ver Log L5
- T2 | S9 | Opcodes 17-zones.json y regenerar | hecho | commit: ver Log L5
- T3 | S3-S4, S10 | pvp_allowed, descanso, cambios de zona y exploración | hecho | commit: ver Log L5
- T4 | S5-S6 | Insignia de hogar y teletransporte | hecho | commit: ver Log L5
- T5 | S7 | Casas de postas | hecho | commit: ver Log L5
- T6 | S8 | Persistencia (CharacterPart + migración) | hecho | commit: ver Log L5
- T7 | — | Spec actualizada y estado "implementado (v0.1)" | hecho | commit: ver Log L5

## Cambios fuera de mi sistema
- `contracts/s17_zones.hpp`: añadidos al final, con cuerpo por defecto (para no romper los falsos de otros sistemas): `map_region_to_zone(region_id, zone_id)` (lo puede alimentar el 22) e `is_traveling(player)` (el **21** debería ignorar la entrada de movimiento mientras sea verdadero; hoy ya funciona porque cada `relocate` vacía su cola). `region_discovered` (añadido por el 18) queda sobrescrito.
- `character_exploration` es del 04 (`04_001_experience.sql`): el 17 solo añade filas (`INSERT OR IGNORE`), al descubrir y en su `CharacterPart`. El 17 publica `RegionDiscovered` y el 04 da la experiencia.
- El cobro de las postas usa `MoneyReason::other`: añadir `travel` exigiría cambiar el enum `MoneyReasonCode` del 11. Petición al **11**: un motivo `travel` cuando convenga.
- Petición al **08**: no hay maestros de postas (`NpcFlag::flight_master`) en `creature_spawns.json`. Hace falta uno junto a cada capital, punto de inicio y Brecha (a menos de 12 casillas del punto de interés del 22) para poder usar las postas en el juego; el 17 responde también a `GOSSIP_ACTION_OPEN_FLIGHT_MASTER` y `GOSSIP_ACTION_BIND_HOME`.
- `docs/sistemas/decisiones-pendientes.md`: C5 pasa a decididas.

## Peticiones al cliente
- Opcodes nuevos 0x1101-0x110C (ver `shared/protocol/opcodes/17-zones.json`): nombre de zona al entrar (`SMSG_ZONE_CHANGED`), aviso de región descubierta (`SMSG_EXPLORATION`), diálogo del posadero (`CMSG_BINDER_ACTIVATE` → `SMSG_BIND_POINT`), botón de la insignia (`CMSG_USE_HEARTHSTONE` → `SMSG_HEARTHSTONE_RESULT`, barra de canalización de `seconds`), ventana del maestro de postas (`CMSG_TAXI_NODES` → `SMSG_TAXI_NODES`, `CMSG_ACTIVATE_TAXI` → `SMSG_TAXI_RESULT`).
- `SMSG_TELEPORT`: colocar al personaje en la posición recibida, vaciar el búfer de entradas pendientes y reiniciar la predicción (también al llegar de un viaje de postas).
- Durante un viaje de postas (`SMSG_TAXI_RESULT` con `TAXI_OK` hasta el `SMSG_TELEPORT` de llegada) el cliente no envía entradas de movimiento: el servidor mueve al personaje.

## Log
L1. Petición original, palabra por palabra: "=== TU SISTEMA: 17 · Mundo, zonas y viaje (docs/sistemas/17-mundo-zonas-y-viaje.md), carpeta s17_zones === Implementa IZones (contracts/s17_zones.hpp). **Zonas:** - Definición en datos (server/data/s17_zones/): nombre, rango de niveles, dueño (facción o en disputa), santuario, zonas de descanso (posadas y capitales con un radio). - zone_at: la región de ITerrain (sistema 22: TerrainInfo::region_id, provincias Voronoi). Mapea regiones a zonas con una tabla que el sistema 22 pueda alimentar; mientras no exista, rectángulos en datos. **Reglas por zona:** - pvp_allowed según la decisión B7: zonas seguras en territorio propio y JcJ siempre activo en territorio en disputa desde nivel 10; - exploración: al entrar en una región nueva se publica RegionDiscovered; - cambios de zona: escucha EntityMoved, publica ZoneChanged y la persistes. **Viaje:** - piedra o insignia de hogar: vincular en un posadero y usar con lanzamiento y enfriamiento de 1 h; - teleport, que publica EntityMoved y usa IVisibility::relocate; - casas de postas: rutas de vuelo entre puntos descubiertos con coste (IMoney); la ruta es un viaje programado por tramos y el jugador no controla el movimiento; - monturas, si la spec las pone en la v0.1. Decisión C5 (zonas iniciales): 8 zonas iniciales en un solo continente o 2 continentes. Elige 8 zonas iniciales en un único continente para la v0.1, que es lo más simple, y documéntalo. **Persistencia:** regiones descubiertas, punto de hogar y nodos de vuelo conocidos. **Opcodes** en shared/protocol/opcodes/17-zones.json (0x1100-0x11FF): SMSG_ZONE_CHANGED, SMSG_EXPLORATION (región descubierta), CMSG_BINDER_ACTIVATE, SMSG_BIND_POINT, CMSG_USE_HEARTHSTONE, SMSG_TELEPORT (nueva posición; coordina con el sistema 21: tras un teleport, el cliente recibe la posición y se reinicia la predicción), CMSG_TAXI_NODES, SMSG_TAXI_NODES y CMSG_ACTIVATE_TAXI." (Más las instrucciones generales del coordinador: proceso ODD, commits, compilar y probar, dependencias.)
L2. Decisiones:
  - **C5:** 8 zonas iniciales en un único continente (mapa 0). El Sello al oeste (Puerto Borondón y sus cuatro zonas iniciales), el Velo al este (Último Puerto y las suyas), zonas de nivel de cada facción y una franja en disputa en el centro. Las islas natales llegan en la v0.2.
  - **Enfriamiento de la insignia:** la petición dice 1 h y la spec (decisión 5) dice 30 minutos (como WoW desde 3.1). Contradicción: me quedo con la spec (10 s de canalización, 1800 s), y el valor está en `server/data/s17_zones/travel.json` para cambiarlo sin tocar código. Se avisa al coordinador.
  - **Casas de postas:** la spec las pone en la v0.2, pero la petición las pide; se hacen en la v0.1 (sin barcos). Las **monturas** son v0.2 en la spec: fuera.
  - **Nombres de opcodes:** los de la petición (`SMSG_ZONE_CHANGED`, `CMSG_TAXI_NODES`…), no los de la tabla de la spec; la spec se actualiza. Añadidos `SMSG_HEARTHSTONE_RESULT`, `SMSG_TAXI_RESULT` y `SMSG_TAXI_NODE_DISCOVERED` porque el cliente necesita saber el resultado.
  - **JcJ (B7):** solo en zonas en disputa (dueño `none`, no santuario), entre facciones distintas, con los dos personajes dentro de la zona y con nivel ≥ 10 (en datos). En territorio de una facción no hay JcJ para nadie.
  - **Región de exploración:** la `region_id` de `ITerrain`; si es 0 (aún sin el 22), la zona hace de región. El nivel que viaja en `RegionDiscovered` es el punto medio del rango de la zona.
  - **Reloj de la reutilización:** segundos Unix anclados al arrancar + reloj del mundo, guardados en la base de datos; así corre también desconectado y los tests pueden avanzar el tiempo.
  - **Postas sin IMoney instalado:** el viaje es gratis y se registra un aviso (no hay moneda que cobrar).
  - **Desconexión en viaje (R25):** al salir del mundo durante un viaje, el personaje se coloca en la posta de destino antes de guardarse.
L3. Pruebas: `server/build/bin/tf_tests.exe zones` y la suite completa con `tools/server.ps1 test`.
L4. Tras un corte por límite de uso, rebase sobre feature/esqueleto-del-servidor (ya con 01-13, 18, 21, 22 y 24) antes del primer commit. Cambios de diseño por lo que ya existía: posadas y postas salen de los puntos de interés del 22 (capitales, puntos de inicio, Brechas), no de coordenadas fijas, porque el mundo es generado; los datos traen `fallback_pois` para cuando el 22 no da ninguno. El posadero liga la insignia a su propia posición. Alcance de PNJ con `ICreatures::can_interact` (regla R18 del 08). `IVisibility::relocate` del 21 ya publica `EntityMoved`: el 17 lo detecta y solo lo publica él si nadie lo hizo (con la visibilidad simple del núcleo).
L5. Commits: `feat(protocol)` opcodes 0x11xx; `feat(zonas)` sistema completo con tests (las piezas dependen unas de otras: datos, reglas, hogar, postas y persistencia van juntas); `docs(zonas)` spec, decisiones y este documento.
