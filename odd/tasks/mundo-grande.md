# Mundo grande
Un mundo del tamaño del de World of Warcraft, en 2D: continentes de cada facción, zonas enteras con su franja de nivel, caminos, barcos y misiones para subir del 1 al 60. Fuera: título, alojamiento de los servidores y acceso (pendientes de decidir en `AGENTS.md`).
Rama: `feature/mundo-grande` · Tests: `ctest` (servidor), `tools/client.ps1 test` (cliente), `tools/content/check.py`, `tools/world/atlas.py --check`.

## Specs
S1. "el mundo es muy pequeño […] World of Warcraft, en el que el mundo es bastante grande, pero este sería en 2D".
    Aceptación: el mundo mide 16384 × 16384 casillas (16 veces el anterior) y cruzar una zona de nivel cuesta minutos, no segundos. Comprobación: test del generador y `tf_worldmap`.
S2. "darle espacio a las facciones: tener sus ciudades, con sus territorios, con sus zonas para levelar".
    Aceptación: dos continentes del Sello y dos del Velo; cada raza tiene su zona inicial y su capital al lado, con sitio propio. Comprobación: test del atlas.
S3. "si caminas 10 m, sales de una zona de level 2 a una zona de level 8, lo cual no debería ser".
    Aceptación: cada zona es de una pieza; el nivel crece desde su entrada; entre dos provincias que se tocan nunca hay más de 11 niveles. Comprobación: `atlas.py --check`.
S4. "llegar de nivel 1 a nivel 60, con todas las misiones que hay en cada una de estas zonas, que debería haber bastante".
    Aceptación: al menos 25 misiones por zona inicial y 40 por zona de nivel; las dos facciones llegan a 60 en la partida simulada. Comprobación: `check.py` y `tf_playthrough`.
S5. "debe haber conexión entre" zonas.
    Aceptación: caminos entre los pueblos de cada continente, con puentes; todo lugar se alcanza a pie desde el puerto de su continente. Comprobación: `tf_worldmap --check`.
S6. "Debería haber sistema de barcos que te lleven a otros continentes".
    Aceptación: puertos con capitán y salidas con horario; el servidor decide el embarque y el viaje. Comprobación: tests de 17 y del cliente.
S7. "que sea posible acceder a cada zona, no importa de qué facción seas".
    Aceptación: desde el inicio de cada raza, a pie y en barco, se llega a todas las zonas. Comprobación: `tf_worldmap --check`.
S8. Los personajes que ya existen no se pierden: al cambiar de mundo aparecen en el inicio de su raza o en su capital. Comprobación: test de la migración.
S9. Observabilidad: el arranque registra tamaño del mundo, zonas, puertos, criaturas y tiempo; cada viaje en barco deja un evento con ruta y duración.

## Contratos
- `server/data/s22_worldgen/atlas.json` (lo escribe `tools/world/atlas.py`): 64 × 64 provincias, cada una de una zona o mar. Continentes: 1 San Borondón y 2 Hy-Brasil (Sello), 3 Antilia y 4 Thule (Velo), 5 Tierras Rasgadas (disputado), 6 Islas del Sudario.
- `server/data/s22_worldgen/roads.json` (lo escribe `tools/world/places.py`): polilíneas en casillas.
- `RegionInfo.zone_id`, `RegionInfo.continent_id` y `PointOfInterest.continent_id` mandan sobre cualquier cálculo por distancia.
- Lugar nuevo de tipo `port` (`port_<nombre>`).
- Zonas nuevas: 42 Prados de Frislanda, 44 Cumbres de la Escarcha (Sello); 43 Tundra de los Libres, 45 Fiordos de Buss (Velo); 46 Costa Franca, 47 Collados del Peregrino, 48 Selva de los Mapas (disputadas).
- Un mundo de otro tamaño que el del atlas (los de los tests) se genera como antes, solo con ruido.

## Tasks
- T1 | S1-S3 | Atlas y generador | hecho (falta su test en C++) | commit: el de este documento
- T2 | S5 | Lugares y caminos en el mundo nuevo | en curso | —
- T3 | S1, S4 | Criaturas y contenido de las 7 zonas nuevas | pendiente | —
- T4 | S6, S7, S9 | Barcos: protocolo, servidor y cliente | pendiente | —
- T5 | S4 | Más misiones por zona | pendiente | —
- T6 | S1 | Mapa del cliente al tamaño nuevo | pendiente | —
- T7 | S8 | Migración de personajes | pendiente | —
- T8 | todas | Rendimiento, partida del 1 al 60, suites enteras, docs 17 y 22 | pendiente | —

## Log
L1. Petición original, palabra por palabra: "Vale, hemos hecho un montón de cosas y lo veo genial, solo que veo que el mundo es muy pequeño. Piensa que lo que yo tengo en la mente es algo como World of Warcraft, en el que el mundo es bastante grande, pero este sería en 2D. Quisiera llevarlo a eso, a ese nivel de tamaño, para darle espacio a las facciones: tener sus ciudades, con sus territorios, con sus zonas para levelar, porque siento que ahora mismo, si caminas 10 m, sales de una zona de level 2 a una zona de level 8, lo cual no debería ser. Debería haber diferentes zonas con diferentes niveles. Un pensamiento: todas estas zonas pensadas para que el usuario pueda nivelar y llegar de nivel 1 a nivel 60, con todas las misiones que hay en cada una de estas zonas, que debería haber bastante. Piensa en que debe haber conexión entre horas. Debería haber sistema de barcos que te lleven a otros continentes. de forma que sea posible acceder a cada zona, no importa de qué facción seas. Si tienes alguna duda puedes ver cómo funciona World of Warcraft".
L2. Causa del salto de niveles: las zonas eran listas de regiones repartidas por el mapa y las capitales de las cuatro razas de cada facción estaban pegadas.
L3. Un solo mapa con mar entre continentes, no un mapa por continente: todo lo que supone el mapa 0 sigue valiendo.
