# Sistemas del juego

Cada spec de [`docs/sistemas/`](../../../../docs/sistemas/) es un **sistema** con su propia carpeta. Las reglas de esta página permiten que 25 sistemas avancen en paralelo, en ramas distintas, y se unan sin pisarse.

## Qué es de cada sistema

Para el sistema `NN` (número de la spec) con nombre corto `nombre`:

| Qué | Dónde | Ejemplo (05 · combate) |
|---|---|---|
| Código | `server/src/game/systems/sNN_nombre/` | `s05_combat/` |
| Fábrica (obligatoria) | `sNN_nombre/system.cpp`, con `std::unique_ptr<tf::System> tf::systems::make_sNN_nombre()` | `make_s05_combat()` |
| Tests | `sNN_nombre/tests/*.cpp` (CMake los encuentra solo) | `s05_combat/tests/test_damage.cpp` |
| Opcodes | `shared/protocol/opcodes/NN-nombre.json`, rango `0xNN00-0xNNFF` | `05-combat.json`, `0x0500-0x05FF` |
| Tablas | `server/sql/<auth|characters>/NN_MMM_descripcion.sql` | `characters/05_001_combat.sql` |
| Contenido (datos) | `server/data/sNN_nombre/*.json` | `data/s05_combat/…` |
| Configuración | `server/config/worldserver.d/sNN_nombre.conf.dist` | claves `Combat.*` |
| Contrato (lo que otros sistemas pueden llamar) | `server/src/game/core/contracts/sNN_*.hpp` | `s05_combat.hpp` → `ICombat` |
| Documento ODD | `odd/tasks/sistema-NN-nombre.md` | |

Nombres de carpeta: `s01_accounts`, `s02_characters`, `s03_stats`, `s04_experience`, `s05_combat`, `s06_spells`, `s07_death`, `s08_creatures`, `s09_items`, `s10_inventory`, `s11_economy`, `s12_loot`, `s13_professions`, `s14_chat`, `s15_social`, `s16_quests`, `s17_zones`, `s18_breaches`, `s19_moderation`, `s20_progression`, `s21_movement`, `s22_worldgen`, `s23_network`, `s24_persistence` y `s25_dungeons`.

El sistema 01 vive sobre todo en `server/src/auth/` (el authserver HTTPS). Si necesita algo en el mundo, usa además `s01_accounts/`.

## Cómo se habla con los demás sistemas

- **Servicios (llamadas):** `world.services().get<IInventory>()`. Se pide **al usarlo**, nunca en `install()`. Devuelve `nullptr` si el sistema dueño no está instalado: compruébalo siempre. El dueño hace `world.services().provide<IInventory>(…)` en `install()`.
- **Eventos (hechos):** `world.events().publish(CreatureKilled{…})` y `subscribe<CreatureKilled>(…)`. Los eventos compartidos están en `game/core/game_events.hpp`.
- **Datos del personaje:** cada sistema guarda lo suyo en un **componente** (`player.get_or_add<MiEstado>()`), nunca en campos nuevos de `Player`. Se carga y se guarda con un `CharacterPart` registrado en `world.characters()`, en tablas propias.
- **Mensajes a cercanos:** `world.services().get<IVisibility>()->send_to_nearby(…)`. El núcleo trae una versión simple, que el 21 sustituye por la de rejillas.

## Reglas

1. **No toques carpetas ni archivos de otro sistema.** Si necesitas algo de otro, usa su contrato. Si al contrato le falta un método, **añádelo** al final del `.hpp` (nunca cambies ni borres uno existente), apúntalo en tu documento ODD en "Cambios fuera de mi sistema" y usa un falso en tus tests.
2. **El núcleo** (`game/core/`, `game/world.*`, `common/`) se toca lo mínimo, siempre añadiendo, y se apunta en el documento ODD. Los eventos nuevos compartidos van **al final** de `game_events.hpp`.
3. **Opcodes:** solo dentro de tu rango. Después ejecuta `python tools/protocol/gen.py`. No edites `opcodes.hpp` a mano. Los opcodes del núcleo (0x00xx) ya acordados con el cliente no se cambian sin avisar en el documento ODD.
4. **Contenido por datos:** nada de objetos, criaturas, hechizos o recetas escritos en el código.
5. **Tests primero** (ODD: rojo → verde → refactorizar) con `tests/support/test_world.hpp`:
   - `TestWorld({"s05_combat"})` instala tu sistema;
   - `connect()` y `spawn_player()` simulan un cliente;
   - `tick()` y `advance()` mueven el tiempo.

   Los servicios de otros sistemas se sustituyen por falsos con `tw.world().services().provide<…>(…)`.
6. **Todo en verde** antes de cada commit: `powershell -ExecutionPolicy Bypass -File tools/server.ps1 test`. Para ejecutar solo tus tests: `server/build/bin/tf_tests.exe <filtro>`.
7. **Logs y métricas** con `tf::log` y `tf::metrics()`, nunca datos personales ni textos de chat.
