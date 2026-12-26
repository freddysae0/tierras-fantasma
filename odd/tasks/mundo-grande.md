# Mundo grande
Un mundo del tamaño del de World of Warcraft, en 2D: continentes de cada facción, zonas enteras con su franja de nivel, caminos, barcos y misiones para subir del 1 al 60. Fuera: título, alojamiento de los servidores y acceso (pendientes de decidir en `AGENTS.md`).
Rama: `feature/mundo-grande` · Tests: `ctest` (servidor), `tools/client.ps1 test` (cliente), `tools/content/check.py`, `tools/world/atlas.py --check`.

## Specs
S1. "el mundo es muy pequeño […] World of Warcraft, en el que el mundo es bastante grande, pero este sería en 2D".
    Aceptación: el mundo mide 16384 × 16384 casillas (16 veces el anterior) y cruzar una zona de nivel cuesta minutos, no segundos. Comprobación: test del generador y `tf_worldmap`.
S2. "darle espacio a las facciones: tener sus ciudades, con sus territorios, con sus zonas para levelar".
    Aceptación: dos continentes del Sello y dos del Velo; cada raza tiene su zona inicial y su capital al lado, con sitio propio. Comprobación: test del atlas.
S3. "si caminas 10 m, sales de una zona de level 2 a una zona de level 8, lo cual no debería ser".
    Aceptación: cada zona es de una pieza; el nivel crece desde su entrada; dentro de una zona, 4 niveles como mucho entre provincias vecinas; solo se tocan por tierra zonas con franjas que se encuentran, y entre las demás hay un río. Comprobación: `atlas.py --check` y `test_atlas.cpp`.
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
- T1 | S1-S3 | Atlas, generador y ríos entre zonas de nivel lejano | hecho | `test_atlas.cpp`
- T2 | S5 | Lugares y caminos en el mundo nuevo | hecho | `tf_worldmap --check 1`
- T3 | S1, S4 | Criaturas y contenido de las 7 zonas nuevas | hecho | `check.py`
- T4 | S6, S7, S9 | Barcos: protocolo, servidor y cliente | hecho | `test_ships.cpp`, `test_ships.gd`
- T5 | S4 | Más misiones por zona (792 nuevas, 1368 en total) | hecho | `check.py`
- T6 | S1 | Mapa del cliente al tamaño nuevo | hecho | `test_world_chart.gd`
- T7 | S8 | Migración de personajes (`90_001_new_world.sql`) | hecho | `s02_new_world_brings_everyone_home_once`
- T8 | todas | Rendimiento, partida del 1 al 60, suites enteras | hecho | servidor 1.061 de 1.061; cliente 773 y 1 pendiente de antes; contenido 32; del 1 al 60 en 36-41 h con las dos facciones; `jugar.ps1 -Zonas` y `-Viaje`

## Log
L1. Petición original, palabra por palabra: "Vale, hemos hecho un montón de cosas y lo veo genial, solo que veo que el mundo es muy pequeño. Piensa que lo que yo tengo en la mente es algo como World of Warcraft, en el que el mundo es bastante grande, pero este sería en 2D. Quisiera llevarlo a eso, a ese nivel de tamaño, para darle espacio a las facciones: tener sus ciudades, con sus territorios, con sus zonas para levelar, porque siento que ahora mismo, si caminas 10 m, sales de una zona de level 2 a una zona de level 8, lo cual no debería ser. Debería haber diferentes zonas con diferentes niveles. Un pensamiento: todas estas zonas pensadas para que el usuario pueda nivelar y llegar de nivel 1 a nivel 60, con todas las misiones que hay en cada una de estas zonas, que debería haber bastante. Piensa en que debe haber conexión entre horas. Debería haber sistema de barcos que te lleven a otros continentes. de forma que sea posible acceder a cada zona, no importa de qué facción seas. Si tienes alguna duda puedes ver cómo funciona World of Warcraft".
L2. Causa del salto de niveles: las zonas eran listas de regiones repartidas por el mapa y las capitales de las cuatro razas de cada facción estaban pegadas.
L3. Un solo mapa con mar entre continentes, no un mapa por continente: todo lo que supone el mapa 0 sigue valiendo.
L4. Las pruebas en C++ usaban un mundo de 64 trozos, así que no veían el nuevo. Al pasarlas a 256 salieron tres fallos que ninguna otra comprobación veía: el sistema 17 no cargaba (el validador exigía `regions`), las Brechas de las batallas estaban en el mar, y 6 pares de zonas de nivel lejano se tocaban por tierra (25-33 junto a 38-46, por ejemplo). Lo último se arregla con un río profundo en la frontera.
L5. El mundo entero tiene 114.572 criaturas y poblarlo tardaba 31 s, porque preguntar por una sola casilla generaba su trozo de 64 × 64. Ahora se calcula solo esa casilla y tarda 5 s. En reposo el servidor usa un 2 % de un núcleo y unos 180 MB.
L6. Un enemigo con nombre a menos de 8,5 casillas de quien da la misión no ataca primero (`tools/content/relatos.py`, `keep_the_peace`): si no, hablar con el personaje era una pelea.
L7. Partida automática del 1 al 60: Sello (humano, clase 1) 38,1 h y 28 viajes en barco; Velo (raza 5, clase 1) 35,8 h y 22; raza 3 con la clase 7, 40,9 h y 25. El 88 % de la experiencia sale de misiones y ninguna se queda atascada. Viaje con el cliente real: de Lindes a Frislanda, 6.028 casillas, sin tirones.
