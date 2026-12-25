# Mazmorras

> **Estado:** implementado en el servidor (v0.1), sin mazmorras del juego todavía. · **Versión del juego:** v0.1 · **Depende de:** combate (05), muerte (07), criaturas (08), botín (12), grupos (15), zonas (17), progresión extra (20, R22-R28), visibilidad (21) y generación del mundo (22)

## Qué es
Una mazmorra es un lugar cerrado, dibujado a mano, con enemigos, puertas y jefes. Cada grupo juega en su propia **copia**: no ve a los demás grupos ni les afecta. Se entra andando hasta su entrada en el continente. La puede jugar de una a cinco personas: los enemigos se ajustan al tamaño del grupo.

## Cómo lo hace WoW (y sus emuladores)
Las mazmorras son mapas aparte de los que se crea una copia por grupo. La copia guarda qué jefes han muerto y se cierra al rato de estar vacía. El líder puede reiniciarla si no queda nadie dentro. Quien deja el grupo tiene un minuto antes de salir. Hay un límite de copias nuevas por hora. Las puertas de la sala de un jefe se cierran durante el combate. Los emuladores separan la plantilla del mapa, que comparten todas las copias, de lo que vive en cada una.

## Decisiones para Tierras Fantasma
1. **Plantas hechas a mano.** `20-progresion-extra.md` proponía generarlas cada semana. Una planta dibujada permite encuentros pensados, y es lo que hace WoW.
2. **Una mazmorra es un archivo** de `server/data/s25_dungeons/`: planta, enemigos, jefes y puertas. Su formato está en el [README](../../server/data/s25_dungeons/README.md) de esa carpeta.
3. **La copia es del grupo**, o de la persona si va sola. Si quien va solo forma un grupo, su copia pasa al grupo. Si el grupo se deshace, se la queda quien era el líder; si no está dentro, quien lleve más tiempo.
4. **Bloques de mapas por mazmorra.** La mazmorra `N` usa los mapas `N × 1000` a `N × 1000 + 999`. El cliente guarda los trozos por mapa: así nunca mezcla dos mazmorras, aunque un mapa se reutilice.
5. **Al morir no hay espíritu.** Se vuelve con vida al principio, o al último jefe vencido. El cadáver no se recupera.
6. **Una puerta es un cambio de suelo.** El servidor cambia la planta de la copia y avisa del trozo nuevo: el cliente no necesita saber qué es una puerta.
7. **Sin JcJ dentro.** La zona de la mazmorra es un santuario.
8. **Fuera por ahora:** bandas, dificultades, ligaduras semanales y buscador de grupo.

## Requisitos

**Entrar y salir**
R1. A quien está a 3 casillas o menos de la entrada de su facción se le ofrece entrar, también si no tiene nivel. Al alejarse, la oferta se retira.
R2. Se entra en la copia del grupo (o en la propia); si no existe, se crea. Hace falta el nivel mínimo, estar vivo, fuera de combate y junto a la entrada.
R3. En una copia caben 5 personajes.
R4. Se sale a donde se estaba al entrar. No se puede en combate ni muerto.
R5. Quien deja de ser del grupo dueño de la copia sale a los 60 segundos, si no vuelve antes. Se le avisa por el chat de sistema. Un GM en modo GM puede quedarse.
R6. El líder puede reiniciar su copia si no hay nadie dentro: se cierra y la siguiente empieza de cero.

**Límites**
R7. Un personaje entra como mucho en 5 copias nuevas por hora (20, R25). Volver a una en la que ya ha estado no cuenta.
R8. Una copia sin nadie dentro se cierra a los 30 minutos (20, R26). Quien está desconectado no cuenta como dentro.
R9. Hay un máximo de copias abiertas (20, R27). Al llegar a él, quien pide entrar espera turno en la entrada; cuando le toca, se le vuelve a enviar la oferta y tiene 60 segundos. El chat de sistema le dice su puesto y cuándo le toca.

**Desconexión y reinicio**
R10. Quien se desconecta dentro vuelve a su copia si sigue abierta y sigue siendo suya. Si no, aparece en la entrada por la que pasó. Nunca en un mapa que no existe, tampoco tras reiniciar el servidor. Como último recurso, en el inicio de su raza.

**Dentro**
R11. Los jefes abren puertas al morir y no reaparecen mientras la copia siga abierta.
R12. A los 3 segundos de empezar el combate con un jefe se cierra su sala; se abre cuando termina. Quien está en el hueco de la puerta pasa dentro.
R13. Quien muere vuelve al principio, o al punto del último jefe vencido, con la mitad de la salud. Durante el combate con un jefe no se puede volver a su sala.
R14. La salud y el daño de cada criatura se ajustan al número de jugadores que hay dentro al empezar cada combate. Si durante el combate entra o vuelve alguien, suben al tamaño nuevo en un segundo como mucho y la criatura conserva su porcentaje de salud; si alguien se va, no bajan hasta que termina. El daño en porcentaje de la salud (`damage_pct` de los guiones de jefe) no lleva ese ajuste, sino uno propio y más suave (`mechanics`: 0,6, 0,7, 0,8, 0,9 y 1), para que la mecánica importe también a quien va solo. El daño fijo del mismo golpe sigue con el de su rango.
R15. La experiencia, las misiones y el botín funcionan como fuera (04, 12 y 16): la experiencia se reparte y la muerte cuenta para los miembros del grupo que estén vivos y cerca, en la misma copia.
R16. Dos copias de la misma mazmorra no se ven ni se afectan: ni criaturas, ni jugadores, ni chat cercano, ni puertas.

**Contenido**
R17. Una mazmorra que no se puede terminar no se abre: se comprueba al arrancar que se llega a todo y que las salas de los jefes se cierran.

## Datos
| Dónde | Qué |
|---|---|
| `server/data/s25_dungeons/<clave>.json` | Una mazmorra |
| `server/data/s25_dungeons/rules/group_size.json` | Ajuste de salud y daño de 1 a 5 jugadores, por rango, y del daño en porcentaje (`mechanics`) |
| `server/data/s25_dungeons/rules/texts.json` | Los avisos del chat de sistema |
| `characters.character_dungeon` | (`guid`, `copy_id`, `dungeon_id`, `exit_map`, `exit_x`, `exit_y`). Existe solo mientras el personaje está en una copia. |
| `characters.character_dungeon_entry` | (`guid`, `copy_id`, `entered_at`). Copias de la última hora, para R7. |

Las copias viven en memoria: un reinicio del servidor las cierra todas. `copy_id` no se repite nunca, tampoco entre reinicios, y así nadie vuelve a una copia ajena que reutilice su mapa.

La configuración está en `server/config/worldserver.d/s25_dungeons.conf.dist`.

## Mensajes cliente-servidor
| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `SMSG_DUNGEON_OFFER` | servidor → cliente | — | Mazmorra, niveles, jugadores dentro y jefes vencidos. `dungeon_id` 0: ya no está en la entrada | — |
| `CMSG_DUNGEON_ENTER` | cliente → servidor | `in_world` | `dungeon_id` | R2, R3, R7 y R9; ni viajando ni saliendo del juego |
| `CMSG_DUNGEON_LEAVE` | cliente → servidor | `in_world` | — | Está en una copia, vivo y fuera de combate |
| `CMSG_DUNGEON_RESET` | cliente → servidor | `in_world` | `dungeon_id` | La copia es suya, es el líder y no hay nadie dentro |
| `SMSG_DUNGEON_RESULT` | servidor → cliente | — | `dungeon_id` y `DungeonResult` | — |
| `SMSG_DUNGEON_STATE` | servidor → cliente | — | Jugadores dentro y jefes, con los vencidos. `dungeon_id` 0: ha salido | — |

El cambio de mapa va en `SMSG_TELEPORT` (17), y el suelo, en los mensajes de trozos (22). El contrato completo está en `shared/protocol/opcodes/25-dungeons.json`.

## Reglas de autoridad y anti-trampas
- El cliente solo pide entrar, salir o reiniciar. Nunca dice a qué copia ni a qué mapa va.
- La posición de la entrada y la distancia las calcula el servidor.
- Los trozos de una copia solo se envían a quien está en ella.
- El límite por hora se guarda con el personaje: desconectarse no lo borra.
- Las puertas las aplica el servidor al movimiento: un cliente modificado no pasa.

## Observabilidad
Eventos, sin nombres de personaje:
- `dungeon.loaded`, `dungeon.invalid` (`reason`).
- `dungeon.opened`, `dungeon.closed` (`reason`: `empty`, `reset` o `spawn_failed`; `bosses_killed`, `seconds`).
- `dungeon.entered`, `dungeon.taken_out` (`reason`: `left`, `not_in_group` o `closed`).
- `dungeon.boss_killed` (`group_size`, `fight_ms`), `dungeon.completed` (`group_size`, `deaths`, `seconds`).

Métricas: `dungeon.open_copies` y `dungeon.players_inside` (valores de ahora), `dungeon.copies_opened`, `dungeon.copies_closed`, `dungeon.bosses_killed`, `dungeon.completed`, `dungeon.deaths`, `dungeon.waiting` y `dungeon.enter_refused.<resultado>`.

## Casos de prueba
Los tests están en `server/src/game/systems/s25_dungeons/tests/` y, los del suelo de un mapa fijo, en `s22_worldgen/tests/test_static_maps.cpp`.

1. Oferta en la entrada propia, no en la de la otra facción; se retira al alejarse.
2. Cada motivo para no entrar.
3. Recorrido entero: entrar, vencer, recoger el botín y salir.
4. Dos grupos en dos copias: no se ven, no se oyen y los jefes de una no cambian la otra.
5. Sexto jugador, sexta copia en una hora y máximo de copias del servidor.
6. Cierre por estar vacía y reutilización de su mapa.
7. Desconexión dentro: vuelve a su copia, o a la entrada si se cerró o si el servidor se reinició.
8. Muerte antes y después del primer jefe, y con la sala cerrada.
9. Nadie se queda dentro de una puerta que se cierra.
10. Ajuste al tamaño del grupo.
11. Datos que no encajan: se rechazan con su motivo.
12. Un jefe con guion: sus invocados, áreas y empujes no salen de su copia, y tras morir el grupo empieza de cero.
13. Misión de matar a un jefe y recoger su botín dentro de una copia.
14. Un golpe del 35 % quita el 21 % a uno solo y el 24,5 % a dos. Una persona sola gana al jefe final si sale de las áreas y muere si se queda en ellas.

## Preguntas abiertas
- Al llegar al máximo de copias, el resultado es `DUNGEON_NOT_AVAILABLE`, el mismo que el de una mazmorra cerrada: solo lo distingue el aviso del chat. Un `DungeonResult` propio dejaría enseñarlo en la ventana de la entrada.
