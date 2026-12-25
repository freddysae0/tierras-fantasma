# Combate

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 (combate contra criaturas, ataque automático, habilidades, tabla de ataque, armadura, amenaza, JcJ por zonas) / v0.2 (duelos). Los rendimientos decrecientes de control en JcJ van en la v0.1 ([06](06-habilidades-talentos-y-auras.md)) · **Depende de:** movimiento libre y mundo (`17-mundo-zonas-y-viaje.md`, [`multijugador.md`](../arquitectura/multijugador.md), [`cliente.md`](../arquitectura/cliente.md)), [03 · Atributos y recursos](03-atributos-y-recursos.md), [06 · Habilidades, talentos y auras](06-habilidades-talentos-y-auras.md), [07 · Muerte y resurrección](07-muerte-y-resurreccion.md), [08 · Criaturas y PNJ](08-criaturas-y-pnj.md), objetos ([09](09-objetos.md)) e inventario y equipo (`10-inventario-y-equipo.md`), social y grupos (`15-social-grupos-y-hermandades.md`)

## Qué es
El combate en tiempo real del mundo abierto: contra criaturas y, en las zonas que lo permiten, contra jugadores del otro bando. Los personajes se mueven **libremente** (8 direcciones, posición continua) sobre un terreno de casillas; las distancias se miden en casillas como unidad. El jugador selecciona un objetivo, activa el ataque automático y usa habilidades desde su barra. El servidor decide si llega, si acierta, cuánto daño hace y quién tiene la atención de cada criatura. No tiene nada que ver con las **batallas por las Brechas** cada 6 horas, que se resuelven por lotes en un job aparte.

## Cómo lo hace WoW (y sus emuladores)

- **Objetivo y ataque automático.** El jugador selecciona un objetivo (`CMSG_SET_SELECTION`) y empieza a atacar (`CMSG_ATTACKSWING`); el servidor golpea cada `velocidad del arma` mientras el objetivo esté a alcance cuerpo a cuerpo (unas 5 yardas más los radios de combate de ambos) y delante del atacante, y responde con `SMSG_ATTACKSTART` y un `SMSG_ATTACKERSTATEUPDATE` por golpe. Si el objetivo no está a alcance, el servidor manda un error de "fuera de alcance" y no golpea.
- **Tabla de ataque de una sola tirada** (cuerpo a cuerpo y distancia): el servidor tira un número y lo compara con una tabla ordenada: fallo, esquiva, parada, golpe de refilón, bloqueo, crítico, golpe aplastante y golpe normal. Las primeras entradas tienen prioridad. Los ataques a distancia no se pueden parar ni bloquear. Los golpes de refilón (jugador contra criatura al menos 4 niveles mayor) y aplastantes (criatura contra jugador, al menos 4 niveles mayor) solo existen con diferencia de nivel.
- **Hechizos de dos tiradas:** primero si acierta (los hechizos de curación siempre aciertan) y después si es crítico. Los hechizos de criaturas no son críticos.
- **Crítico:** los ataques físicos hacen el doble de daño.
- **Armadura:** reduce solo el daño físico. Para atacantes de nivel 1-59, `reducción = armadura / (armadura + 400 + 85 × nivel_atacante)`, con un tope del 75 %.
- **Escuelas de daño:** física, sagrada, fuego, naturaleza, escarcha, sombra y arcana (`dmgschool` en `creature_template`, `SchoolMask` en los hechizos). Las mágicas se reducen con resistencias.
- **GCD (tiempo de reutilización global):** casi todas las habilidades lanzan un GCD de 1,5 s; pícaros y druidas felinos usan 1 s. Desde el parche 2.4 la celeridad acorta el GCD de 1,5 s hasta un mínimo de 1 s. Hay habilidades fuera del GCD. En Spell.dbc, `StartRecoveryCategory` (133 = GCD normal) y `StartRecoveryTime` definen el GCD de cada hechizo; `RecoveryTime` y `CategoryRecoveryTime`, sus enfriamientos propios y compartidos.
- **Lanzamiento e interrupciones:** los hechizos con tiempo de lanzamiento se cancelan al moverse; recibir daño retrasa el lanzamiento (*pushback*); `InterruptFlags` define qué lo interrumpe. Las interrupciones de jugadores además bloquean la escuela durante unos segundos.
- **Amenaza (aggro):** cada criatura tiene su **tabla de amenaza**. El daño da 1 de amenaza por punto; la curación, 0,5 por punto, repartida entre las criaturas que están en combate con el sanador. Para quitarle la atención al objetivo actual hay que superar su amenaza un 10 % estando cuerpo a cuerpo o un 30 % a distancia. Las posturas defensivas multiplican la amenaza; las provocaciones fuerzan el objetivo; hay habilidades que la reducen o la borran. Una criatura agresiva ataca sola a quien entra en su **radio de agresión**, unas 20 yardas a igual nivel y ±1 yarda por nivel de diferencia.
- **JcJ en el mundo:** en los reinos "normales" de WoW, el JcJ en el mundo es voluntario (bandera de JcJ) salvo en territorio enemigo y en zonas en disputa; los guardias de las ciudades atacan al enemigo marcado.

## Decisiones para Tierras Fantasma

### Geometría continua (movimiento libre)
El movimiento es libre (decisión de 2026-12-08): las unidades tienen una **posición continua** en unidades de mundo, donde **1 unidad = 1 casilla de 32 × 32 píxeles**. El cliente envía entradas (dirección y secuencia), el servidor simula, choca contra el terreno y reconcilia ([`cliente.md`](../arquitectura/cliente.md), "En el mundo"). El combate usa siempre la **posición simulada por el servidor**. El terreno y los trozos de 64 × 64 siguen siendo casillas.

1. **Radio de combate:** cada unidad es un círculo con radio `combat_radius` (en casillas): jugadores 0,35; criaturas según su plantilla (pequeñas 0,3, humanas 0,35, grandes 0,8, enormes 1,2; ver [08](08-criaturas-y-pnj.md)). Es el equivalente del "combat reach" de WoW.
2. **Distancia de combate** entre dos unidades: de borde a borde, `d = |pA − pB| − rA − rB` (mínimo 0). Hacia una posición del suelo (hechizos de área): `|pA − punto|`.
3. **Cuerpo a cuerpo:** `d ≤ 0,8` casillas (`melee_reach`). Como cuenta los radios, a una criatura grande se le pega desde más lejos, igual que en WoW.
4. **Alcances con nombre** (en los datos de cada habilidad, medidos con la distancia de combate): `MELEE` (0,8), `SHORT` (4), `MEDIUM` (8), `LONG` (10). Algunos tienen alcance mínimo (por ejemplo, una carga: 2). La vista del cliente es de unas 30 × 17 casillas: con 10 de alcance el objetivo casi siempre está en pantalla.
5. **Margen por movimiento:** al **terminar** un lanzamiento (y en cada golpe del ataque automático contra un objetivo que se mueve) se vuelve a comprobar el alcance con **+1 casilla** de margen (+0,5 en cuerpo a cuerpo). Al empezar, sin margen.
6. **Línea de visión:** el segmento entre los centros de las dos unidades se recorre casilla a casilla (algoritmo DDA, que visita todas las casillas que toca el segmento) y falla si toca una casilla con `blocks_los` (muros, roca alta, árboles grandes; lo marca el generador del mundo) o una forma de colisión de objeto marcada así. El cuerpo a cuerpo no la comprueba salvo que el segmento cruce un muro (no se pega a través de una pared fina).
7. **Orientación:** el servidor guarda un **vector de mirada continuo**: la dirección de la última entrada de movimiento (8 direcciones) o, al atacar o lanzar, la dirección hacia el objetivo. Las animaciones LPC usan 4 direcciones, derivadas de ese vector en el cliente. **No se exige mirar al objetivo** (el servidor gira a la unidad al atacar), pero el vector decide **frente y espalda**: un atacante está *detrás* si `mirada_def · (pAtq − pDef) < 0` (está en los 180° traseros del defensor). Desde detrás no hay parada ni bloqueo, y algunas habilidades del pícaro lo exigen.
8. **Áreas:** círculo de radio *r* alrededor de un centro (una unidad o un punto del suelo): una unidad entra si `|centro − p| ≤ r + su radio`. Cono frontal de 90° y longitud *l* sobre el vector de mirada del lanzador: entra si está a `≤ l + su radio` y su centro forma un ángulo `≤ 45°` con la mirada. Siempre con línea de visión desde el centro del área.
9. **Proyectiles:** los que tienen velocidad (casillas por segundo) se resuelven al lanzarse (acierto, crítico) y se aplican al llegar (`tiempo = distancia / velocidad`), persiguiendo al objetivo, como WoW. Si el objetivo muere antes, se pierden. No chocan con otras unidades por el camino.
10. **Moverse** a efectos de combate: el servidor considera que una unidad se mueve si en el último tic simulado su posición cambió más de 0,05 casillas (una entrada de dirección distinta de cero que no choca contra una pared).

### Ataque y daño
9. **Ataque automático** con el arma: cada `velocidad_arma / (1 + celeridad)`; si en ese momento el objetivo no está a alcance, el golpe espera (no se pierde el temporizador) y el cliente recibe un error limitado a uno por segundo. Cazador: disparo automático a alcance `LONG`. Los lanzadores con varita (v0.2) disparan a `MEDIUM`.
10. **Daño de arma:** `aleatorio(min, max) + PA / 14 × velocidad_arma`. Las habilidades usan una velocidad normalizada (daga 1,7; una mano 2,4; dos manos 3,3) para que la elección de arma no rompa el equilibrio, como hace WoW. Mano secundaria: ×0,5.
11. **Daño de hechizo:** `aleatorio(base_min, base_max) + coef × PH`. Coeficiente por defecto: `tiempo_lanzamiento / 3,5` (mínimo 1,5 / 3,5 para instantáneos) en los directos y `duración / 15` en los periódicos; cada hechizo puede fijarlo en sus datos.
12. **Escuelas** (máscara de bits): Física (1), Fuego (2), Escarcha (4), Naturaleza (8), Sagrada (16), Sombra (32) y **Velo** (64). El Velo sustituye a la arcana: es la magia del Otro Mundo, la de los magos de Toledo y la de las Brechas.
13. **Tabla de ataque físico (una tirada)**, en este orden: **fallo, esquiva, parada, bloqueo, crítico, golpe normal**. Sin golpes de refilón ni aplastantes en la v0.1: con diferencia de nivel ya se ajustan fallo, esquiva y crítico, y es más fácil de explicar y de probar.

| Resultado | Probabilidad | Notas |
|---|---|---|
| Fallo | `5 % + 1 % × max(0, nivel_def − nivel_atq) − precisión`; +15 % con dos armas en el ataque automático. Mínimo 0 % (con dos armas, 0 % solo en las habilidades) | |
| Esquiva | `esquiva_def + 0,5 % × (nivel_def − nivel_atq)` | Criaturas: 5 % base |
| Parada | `parada_def + 0,5 % × (nivel_def − nivel_atq)` | Solo de frente, si el defensor puede parar; nunca a distancia. Criaturas humanoides: 5 % |
| Bloqueo | `bloqueo_def` | Solo de frente, con escudo; nunca a distancia. Resta el valor de bloqueo al daño |
| Crítico | `crítico_atq − 1 % × max(0, nivel_def − nivel_atq)` | ×2 |
| Golpe normal | El resto | |

14. **Hechizos (dos tiradas):** acierto con `fallo = 4 % + 1 % por nivel que el defensor supere al atacante (hasta +3) y +2 % por nivel a partir de ahí`, con tope del 20 %, menos la precisión de hechizos (mínimo 1 %). No se esquivan, paran ni bloquean. Si acierta, crítico con `crítico_hechizo`, ×1,5. Las curaciones siempre aciertan y critican ×1,5. Los hechizos de criaturas no critican.
15. **Armadura** (solo daño físico): `reducción = A / (A + 400 + 85 × nivel_atacante)`, tope 75 %. Los efectos que "ignoran armadura" la saltan.
16. **Resistencias** (escuelas mágicas): reducción **media determinista** `min(75 %, 0,75 × R / (5 × nivel_atacante))`. WoW reparte el daño resistido en tramos al azar; nosotros usamos el valor medio: el mismo resultado a la larga, más fácil de probar y sin rachas injustas.
17. **Orden del cálculo de un golpe:** daño bruto → crítico → bloqueo → armadura o resistencia → modificadores en % de daño hecho (atacante) y recibido (defensor) → absorciones (escudos, 06) → salud. Se redondea hacia abajo una sola vez al final, mínimo 1 si el golpe acierta y no queda absorbido entero.

### Tiempos
18. **GCD:** 1,5 s por defecto; **1,0 s** para las habilidades de energía (pícaro, monje, druida en forma de lince). La celeridad reduce el GCD de 1,5 s hasta un mínimo de 1,0 s; no afecta al de 1,0 s. Cada habilidad puede declararse "fuera del GCD".
19. **Cola de acciones:** si el cliente pide una habilidad en los últimos **400 ms** del GCD o de un lanzamiento, el servidor la guarda (una sola; la nueva sustituye a la anterior) y la lanza al terminar. Compensa la latencia sin dar ventaja (el servidor nunca la adelanta).
20. **Enfriamientos:** por habilidad (`cooldown_ms`) y por categoría compartida (`category_cooldown_ms`). Los que duran más de 30 s se guardan al desconectar con la hora real a la que acaban: el tiempo fuera del juego también cuenta.
21. **Lanzamiento:** las habilidades con tiempo de lanzamiento o canalizadas se cancelan si el lanzador **se mueve** (decisión 10 de la geometría). Un lanzamiento no se puede empezar en movimiento.
22. **Retraso por daño (pushback):** cada golpe recibido durante un lanzamiento lo retrasa 0,5 s, como mucho 2 veces por lanzamiento. En una canalización, cada golpe le quita 0,5 s a lo que queda, como mucho 2 veces. Hay habilidades y talentos que lo evitan.
23. **Interrupción:** las habilidades de interrumpir cortan el lanzamiento y **bloquean la escuela** de lo que se lanzaba durante 4 s (3 s contra jugadores en JcJ). El silencio (aura, 06) impide cualquier hechizo, pero no las habilidades físicas.

### Combate, amenaza y derecho de botín
24. **En combate:** una unidad entra en combate al hacer o recibir daño, una acción hostil, o al entrar en la tabla de amenaza de una criatura. Un jugador sale de combate cuando no está en ninguna tabla de amenaza **y** no ha hecho ni recibido una acción hostil en los últimos **5 s** (`out_of_combat_ms`; decisión de la implementación v0.1, antes 6 s). Curar o beneficiar a alguien en combate te mete en las tablas de las criaturas que lo combaten.
25. **Amenaza como WoW:** 1 por punto de daño; 0,5 por punto de curación efectiva, repartida entre las criaturas en combate con el curado; las auras beneficiosas y algunas habilidades dan una amenaza fija repartida igual. Posturas o formas de defensa: ×1,5. Entrar en el radio de agresión añade al jugador con amenaza 0 (la criatura lo ataca porque es el único). Cambio de objetivo: hay que superar al actual un **10 %** a alcance `MELEE` o un **30 %** más lejos. **Provocar:** iguala tu amenaza con la más alta y obliga a la criatura a atacarte 3 s. Las habilidades de reducir amenaza la multiplican por su factor; las de "desvanecerse" sacan al jugador de la tabla.
26. **Radio de agresión** (distancia continua de combate, en casillas): `clamp(6 + (nivel_criatura − nivel_jugador) / 2, 2, 12)`, solo con línea de visión. El servidor lo comprueba como mucho cada 250 ms por criatura, con la rejilla de celdas del mapa. Las criaturas grises para el jugador no lo atacan por proximidad (como en WoW, pierden interés).
27. **Derecho de botín ("tag"):** el primer jugador (o su grupo) que hace daño o una acción hostil a una criatura se lo queda. Solo él recibe experiencia (04) y botín (`12-botin.md`). Si la criatura evade y vuelve a su sitio (08), el derecho se borra.

### JcJ fuera de las Brechas (decisión propuesta)
28. **Por zonas, como un reino "normal" de WoW:**
    - **Territorio propio** (zonas iniciales, capitales y regiones de tu facción): no puedes ser atacado salvo que te marques.
    - **Territorio en disputa** (regiones con Brecha y la franja de frontera entre facciones, que marca el generador): JcJ **siempre activo** para todos de nivel 10 o más.
    - **Territorio enemigo:** al entrar quedas marcado.
    - **Bandera voluntaria:** cualquiera puede marcarse con un comando. La marca dura mientras siga en territorio en disputa o enemigo y 5 minutos después de salir (o de su última acción JcJ).
    - **Protección de novato:** por debajo de nivel 10 nunca te marca la zona (solo la bandera voluntaria o atacar a un jugador marcado).
    - **Guardias** de capitales y aldeas atacan a los jugadores marcados del otro bando (08).
    - Matar a un jugador **no da experiencia ni botín** (04), y morir a manos de un jugador **no gasta durabilidad** ([09](09-objetos.md), [07](07-muerte-y-resurreccion.md)). El **honor** por muertes JcJ lo define `18-brechas-y-jcj.md`.
    - Sin fuego amigo. Sin JcJ dentro de la propia facción salvo **duelos** (v0.2, con aceptación).

### Implementación v0.1 (decisiones)
- Opcodes en `shared/protocol/opcodes/05-combat.json` (0x0500-0x0507). Los nombres siguen la tabla de mensajes de abajo: `CMSG_ATTACK_START` sustituye a `CMSG_ATTACK_SWING` y `SMSG_DAMAGE_LOG` a `SMSG_ATTACKER_STATE_UPDATE`.
- Constantes en `server/data/s05_combat/combat_config.json`; semilla del generador en `Combat.RandomSeed` (`server/config/worldserver.d/s05_combat.conf.dist`).
- Hechos en v0.1: selección, ataque automático (cuerpo a cuerpo y disparo con arma a distancia), alcance de borde a borde con margen si el objetivo se mueve, tabla de ataque de una tirada, armadura, estado de combate (5 s), amenaza (daño, curación, 10 %/30 %), tap y JcJ por zona con protección de novato (ambos de nivel ≥ 10, facciones distintas e `IZones::pvp_allowed`).
- **Críticos de las habilidades:** los tira el 06 al aplicar el daño o la cura directos de un jugador. Con el crítico de hechizos, ×1,5; si el daño es físico, con el crítico cuerpo a cuerpo (o a distancia, el cazador), ×2. No critican las criaturas, los objetos ni los tics. `SMSG_DAMAGE_LOG` lo marca (`critical` y `HIT_CRIT`). Las curas no tienen mensaje de registro: solo se nota en la cantidad.
- **Resistencias (decisión 16):** `deal_damage` las aplica al daño mágico con `DerivedStats::resistances` de la víctima. Hoy las dan las auras `MOD_RESISTANCE`; ningún objeto las trae todavía.
- Las auras `MOD_THREAT_PCT` (posturas) multiplican la amenaza que hace su dueño. Una celeridad negativa (una maldición) alarga el tiempo entre golpes, con tope en −75 %.
- Pendiente: habilidades, GCD, cola, lanzamientos e interrupciones (06), el fallo de los hechizos (decisión 14), línea de visión, bandera JcJ voluntaria (`CMSG_TOGGLE_PVP`), dos armas, `SMSG_THREAT_UPDATE`, desconexión en combate (20 s) y los eventos `combat.encounter_end`.
- Criaturas contra jugadores: sin facción (monstruos) son atacables por todos; con facción, solo por la contraria. A la plañidera (`SPIRIT_HEALER`, 07) y a los buzones (`MAILBOX`, 11) no los puede atacar nadie: `SWING_CANT_ATTACK` al golpear y `SPELL_FAILED_BAD_TARGET` con un hechizo hostil; los de área los dejan fuera.
- **Criatura que evade (08, R11):** es inmune. Ni daño, ni amenaza, ni derecho de botín, y nadie entra en combate por intentarlo. Pedir el ataque da `SWING_CANT_ATTACK`; un ataque automático en marcha se para con ese mismo aviso y hay que volver a pedirlo.

## Requisitos

R1. El servidor calcula todas las distancias, alcances, líneas de visión, frentes y espaldas con las posiciones que él mismo ha validado; ignora cualquier posición, distancia u orientación que envíe el cliente.
R2. Las posiciones son continuas (1 unidad = 1 casilla) y la distancia de combate es de borde a borde, `|pA − pB| − rA − rB`; los alcances con nombre valen 0,8 (`MELEE`), 4, 8 y 10 casillas y, como los radios de combate, se leen de datos.
R3. Un lanzamiento solo empieza si el objetivo está dentro del alcance sin margen y con línea de visión; al terminar se vuelve a comprobar con +1 casilla de margen (+0,5 en `MELEE`) y línea de visión. Si falla, el lanzamiento se cancela sin gastar recurso ni activar enfriamiento (sí el GCD).
R4. El ataque automático golpea cada `velocidad_arma / (1 + celeridad)` mientras haya objetivo válido; si el objetivo no está a alcance en el instante del golpe, el golpe se aplaza hasta que lo esté, sin acumular golpes.
R5. Cada golpe físico se resuelve con **una sola tirada** contra la tabla de la decisión 13, en ese orden; parada y bloqueo solo si el atacante no está detrás y el ataque no es a distancia.
R6. Cada hechizo ofensivo se resuelve con dos tiradas (acierto y crítico) según la decisión 14; las curaciones no tiran acierto.
R7. El crítico físico multiplica el daño ×2; el de hechizos y curaciones, ×1,5.
R8. La armadura reduce solo el daño físico con la fórmula de la decisión 15 y tope del 75 %; las resistencias reducen el daño de su escuela con la fórmula de la decisión 16 y tope del 75 %.
R9. El daño se calcula en el orden de la decisión 17 y el resultado de un golpe que acierta y no queda absorbido entero es como mínimo 1.
R10. El GCD es de 1,5 s (1,0 s para habilidades de energía), reducible por celeridad hasta 1,0 s; una habilidad pedida durante el GCD fuera de la ventana de cola se rechaza con `GCD_ACTIVE`.
R11. El servidor guarda como mucho una acción en cola por personaje, pedida en los últimos 400 ms del GCD o del lanzamiento en curso, y la ejecuta al acabar, volviendo a validarla entera.
R12. Los enfriamientos por habilidad y por categoría los guarda y comprueba el servidor; los de más de 30 s se persisten en `characters.character_spell_cooldown`.
R13. Moverse (más de 0,05 casillas en un tic simulado) cancela los lanzamientos y canalizaciones en curso, salvo las habilidades marcadas como "se puede lanzar en movimiento".
R14. Cada golpe recibido durante un lanzamiento lo retrasa 0,5 s (canalización: −0,5 s de lo que queda), como mucho 2 veces por lanzamiento.
R15. Una interrupción cancela el lanzamiento y bloquea la escuela del hechizo interrumpido durante 4 s (3 s si lanzador y objetivo son jugadores).
R16. Cada criatura mantiene una tabla de amenaza con las reglas de la decisión 25; cambia de objetivo solo si alguien supera al actual en un 10 % (a `MELEE`) o un 30 % (más lejos), o por provocación.
R17. Una criatura agresiva ataca al jugador que entra en su radio de agresión (decisión 26) con línea de visión, salvo que la criatura sea gris para ese jugador.
R18. El derecho de botín se asigna al primer jugador o grupo que hace daño o una acción hostil a la criatura, y se borra si la criatura evade. El grupo se guarda en ese momento: quien lo deja después pierde el derecho.
R19. Un jugador sale de combate cuando no está en ninguna tabla de amenaza y lleva 5 s sin acciones hostiles; el servidor avisa con `SMSG_COMBAT_STATE`.
R20. Un jugador solo puede dañar a otro si ambos son de facciones distintas, el defensor está marcado para JcJ (zona o bandera) y ninguno está en una zona segura; o si están en un duelo aceptado (v0.2). Esto se mira al atacar: el daño periódico ya aplicado sigue hasta acabarse aunque la víctima cruce a una zona donde no se puede luchar, y puede matarla, como en WoW (decidido el 2026-12-16).
R21. La zona marca automáticamente a los personajes de nivel 10 o más en territorio en disputa y a cualquiera en territorio enemigo; la marca dura 5 minutos tras salir o tras la última acción JcJ.
R22. Matar a un jugador no da experiencia ni botín, y la muerte por un jugador no gasta durabilidad.
R23. El servidor solo envía resultados de combate a los jugadores que tienen a atacante o defensor en su radio de visión.
R24. Un jugador no puede seleccionar ni atacar a una unidad que no ve (sigilo, invisibilidad, fuera del radio de visión).
R25. Cada sesión puede pedir como mucho 10 lanzamientos y 4 cambios de objetivo por segundo; lo que exceda se descarta y se cuenta.
R26. Todas las constantes de este documento (5 %, 0,5 %, 400 ms, 0,5 s de retraso, 10 % y 30 %, ×1,5, radios, alcances) viven en datos o configuración.

## Datos

### `world`
**`combat_config`**: clave-valor con las constantes (`base_melee_miss_pct`, `dual_wield_miss_pct`, `level_diff_miss_pct`, `level_diff_avoid_pct`, `spell_base_miss_pct`, `spell_miss_cap_pct`, `phys_crit_mult` 2, `spell_crit_mult` 1,5, `armor_k1` 400, `armor_k2` 85, `armor_cap` 0,75, `resist_k` 5, `gcd_default_ms` 1500, `gcd_energy_ms` 1000, `gcd_min_ms` 1000, `spell_queue_window_ms` 400, `pushback_ms` 500, `pushback_max` 2, `interrupt_lockout_ms` 4000, `interrupt_lockout_pvp_ms` 3000, `threat_melee_pct` 110, `threat_ranged_pct` 130, `heal_threat_mult` 0,5, `aggro_base_tiles` 6, `aggro_min` 2, `aggro_max` 12, `out_of_combat_pvp_ms` 6000, `pvp_flag_linger_ms` 300000, `pvp_novice_level` 10).

**`spell_range`**: `range_id`, `name` (`MELEE`, `SHORT`, `MEDIUM`, `LONG`), `min_range`, `max_range` (casillas, decimales).

El radio de combate de las criaturas está en `creature_template.combat_radius` ([08](08-criaturas-y-pnj.md)); el de los jugadores, en `combat_config.player_combat_radius` (0,35), junto con `melee_reach` (0,8), `range_leeway` (1,0) y `melee_leeway` (0,5).

**`weapon_normalized_speed`**: `weapon_subclass`, `speed_ms` (daga 1700, una mano 2400, dos manos 3300, a distancia 2800).

Los datos de cada habilidad (coste, tiempo de lanzamiento, alcance, escuela, GCD, enfriamientos, banderas de interrupción) están en `spell_template` ([06](06-habilidades-talentos-y-auras.md)). Las casillas con `blocks_los` y las zonas de JcJ (`pvp_zone_type` por región: propio, disputa, enemigo, seguro) las genera el mundo (`17-mundo-zonas-y-viaje.md`).

### `characters`
**`character_spell_cooldown`**: PK (`character_guid`, `spell_id`); `category_id`, `expires_at` (UTC, ms). Solo enfriamientos de más de 30 s.

En **`characters`**: `pvp_flag_until` (timestamp o NULL), `pvp_voluntary` (bool).

Las tablas de amenaza, los temporizadores de golpe, el GCD y la cola de acciones son **estado en memoria** del mapa; no se guardan.

## Mensajes cliente-servidor

| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_SET_SELECTION` | cliente → servidor | `in_world` | `target_guid` (o 0) | La unidad existe y el jugador la ve; límite 4 por segundo. Solo cambia la selección (no ataca) |
| `CMSG_ATTACK_START` | cliente → servidor | `in_world` | `target_guid`, `ranged` (1 = disparo automático) | Vivo, no controlado (aturdido, miedo, pacificado); objetivo visible, vivo y atacable (facción, JcJ de R20); tiene arma o lucha desarmado. No comprueba alcance al empezar (el golpe espera, R4) |
| `CMSG_ATTACK_STOP` | cliente → servidor | `in_world` | — | Siempre aceptado |
| `SMSG_ATTACK_START` / `SMSG_ATTACK_STOP` | servidor → cliente | — | `attacker_guid`, `victim_guid` | — (a los que ven al atacante) |
| `SMSG_DAMAGE_LOG` | servidor → cliente | — | `attacker_guid`, `victim_guid`, `spell_id` (0 = ataque automático), `amount`, `school`, `hit_result` (MISS, DODGE, PARRY, BLOCK, CRIT, NORMAL), `critical`, `blocked`, `overkill` | — (a los que ven al atacante; también para el daño que el 06 aplica con `ICombat::deal_damage`) |
| `SMSG_ATTACK_SWING_ERROR` | servidor → cliente | — | `reason` (`NOT_IN_RANGE`, `DEAD_TARGET`, `CANT_ATTACK`, `NO_RANGED_WEAPON`; `NO_LOS` cuando haya línea de visión) | — (1 por segundo como mucho) |
| `CMSG_CAST_SPELL` | cliente → servidor | `in_world` | `cast_id` (contador del cliente), `spell_id`, `target_guid` o `target_point` (x, y continuos) | Ver la lista "Validación de un lanzamiento" |
| `SMSG_CAST_RESULT` | servidor → cliente | — | `cast_id`, `result` (OK o motivo: `NOT_KNOWN`, `GCD_ACTIVE`, `ON_COOLDOWN`, `NO_POWER`, `OUT_OF_RANGE`, `NO_LOS`, `BAD_TARGET`, `MOVING`, `CONTROLLED`, `SILENCED`, `SCHOOL_LOCKED`, `WRONG_FORM`, `QUEUED`) | — |
| `SMSG_SPELL_START` | servidor → cliente | — | `caster_guid`, `spell_id`, `target`, `cast_time_ms` | — (a los que ven al lanzador) |
| `SMSG_SPELL_GO` | servidor → cliente | — | `caster_guid`, `spell_id`, lista de `hit_targets`, lista de `miss_targets` con motivo, `travel_ms` | — |
| `SMSG_SPELL_DELAYED` | servidor → cliente | — | `caster_guid`, `delay_ms` | — |
| `SMSG_SPELL_INTERRUPTED` | servidor → cliente | — | `caster_guid`, `spell_id`, `reason` (`MOVED`, `INTERRUPTED`, `CANCELLED`, `TARGET_LOST`), `lockout_ms` | — |
| `CMSG_CANCEL_CAST` | cliente → servidor | `in_world` | `spell_id` | Solo si ese hechizo se está lanzando o canalizando |
| `SMSG_SPELL_DAMAGE_LOG` / `SMSG_SPELL_HEAL_LOG` | servidor → cliente | — | `caster_guid`, `target_guid`, `spell_id`, `school`, `amount`, `crit`, `absorbed`, `resisted`, `overheal`/`overkill` | — |
| `SMSG_COOLDOWN_START` | servidor → cliente | — | `spell_id`, `duration_ms`, `category_id`, `gcd_ms` | — |
| `SMSG_THREAT_UPDATE` | servidor → cliente | — | `creature_guid`, hasta 5 entradas (`guid`, `threat_pct`) | — (solo a jugadores en esa tabla de amenaza, como mucho cada 500 ms) |
| `SMSG_THREAT_CLEAR` | servidor → cliente | — | `creature_guid` | — |
| `SMSG_COMBAT_STATE` | servidor → cliente | — | `in_combat` (bool) | — |
| `CMSG_TOGGLE_PVP` | cliente → servidor | `in_world` | `enable` | Desactivar solo si la zona no lo fuerza y han pasado 5 minutos desde la última acción JcJ; límite 1 por segundo |
| `SMSG_PVP_STATE` | servidor → cliente | — | `guid`, `flagged`, `until` | — (al propio jugador y a los que lo ven) |

### Validación de un lanzamiento (`CMSG_CAST_SPELL`)
1. Estado de sesión `in_world`, personaje vivo (salvo habilidades de muerto) y dentro del límite de R25.
2. Conoce el hechizo (`character_spell`, 06) y cumple su forma o postura.
3. No está aturdido, con miedo, dormido ni (si es un hechizo) silenciado o con la escuela bloqueada.
4. GCD y enfriamientos libres; si queda menos de 400 ms, va a la cola (`QUEUED`).
5. Si tiene tiempo de lanzamiento: el lanzador no se está moviendo según la simulación del servidor (decisión 10).
6. Recurso suficiente (calculado por el servidor en ese instante) y componentes en el inventario.
7. Objetivo: existe, lo ve, está vivo (o muerto si es una resurrección), es del tipo correcto (hostil, amistoso, uno mismo, punto del suelo) y, si es hostil y jugador, cumple R20.
8. Alcance y línea de visión (R3). Si el hechizo es de área sobre un punto del suelo, el punto está a alcance, es transitable y tiene línea de visión.
9. Al terminar el lanzamiento: se repiten 3, 6, 7 y 8 (con margen). Solo entonces se gasta el recurso y empieza el enfriamiento.

## Reglas de autoridad y anti-trampas
- **El cliente solo pide** "seleccionar", "atacar", "lanzar", "cancelar". El daño, el resultado de la tirada, los tiempos y los enfriamientos los decide el servidor con su propio reloj y su generador aleatorio (por mapa, nunca expuesto al cliente).
- **Hack de velocidad de ataque:** el temporizador de golpes es del servidor; enviar `CMSG_ATTACK_SWING` repetido no golpea más (solo reinicia el objetivo si es otro).
- **Hack de alcance:** distancias con posiciones validadas por el servidor (R1). El margen solo se aplica al terminar, nunca al empezar.
- **Hack de enfriamiento y lanzamiento instantáneo:** el servidor rechaza lo que llegue antes de tiempo; la cola de 400 ms nunca adelanta la ejecución.
- **Lanzar a través de muros:** línea de visión en el servidor (R3).
- **Atacar lo que no se ve:** el servidor no envía al cliente las unidades en sigilo o invisibles (salvo detección), y rechaza seleccionarlas (R24). Así un cliente modificado no puede ni saber que están.
- **Inundar de peticiones:** límite por sesión (R25) y el límite general de paquetes por actualización del worldserver.
- **Evitar la muerte desconectando:** el personaje sigue en el mundo hasta 20 s después de desconectar si estaba en combate (como WoW), y puede morir.
- **Bots:** se miden los tiempos de reacción (desde `SMSG_SPELL_START` de una criatura hasta la interrupción) y la regularidad entre pulsaciones; valores imposibles generan un aviso para los GM (`19-gm-y-moderacion.md`), nunca un baneo automático.
- **"Pull" de criaturas a otros jugadores** (llevar una manada a un novato): las criaturas evaden por distancia a su sitio (08), y los guardias no se pueden atraer fuera de su zona.

## Observabilidad
- `combat.encounter_end` (al morir o evadir una criatura de rango élite o superior, y al morir un jugador): `encounter_id`, `map`, `region_id`, `creature_entry` o `pvp`, `duration_ms`, `participants` (número), `damage_by_class` (agregado), `healing_by_class`, `deaths`, `result` (`KILL`, `EVADE`, `WIPE`).
- `spell.cast_rejected` (muestreado): `character_id`, `spell_id`, `reason`. Un aumento brusco de `OUT_OF_RANGE` o `NO_LOS` indica desfase cliente-servidor o trampas.
- `combat.rate_limited`: `character_id`, `opcode`, `dropped`.
- `pvp.kill`: `killer_id`, `victim_id`, `region_id`, `zone_type`, `level_diff`. Base para detectar acoso a jugadores de nivel bajo.
- `combat.suspicious_timing`: `character_id`, `metric`, `value`.
- Métricas: histograma `dps{class,level_band}`, `hps{class,level_band}`, `crit_rate_observed{class}` (comparada con la teórica), `time_to_kill_seconds{rank,level_diff}`, `cast_rejected_total{reason}`, `spell_queue_used_total`, `threat_switch_total`, `players_in_combat`, `pvp_kills_total{zone_type}`, coste del tic de combate por mapa (`combat_tick_us`).

## Casos de prueba
1. Dos jugadores (radio 0,35) con los centros a 1,50 casillas: distancia de combate 0,80 → a alcance `MELEE`. A 1,51: fuera. Contra una criatura grande (radio 0,8), a alcance hasta 1,95 entre centros, también en diagonal.
2. Hechizo `MEDIUM` contra un objetivo de radio 0,35 con el lanzador a 8,70 casillas de centro a centro: distancia de combate 8,00 → se acepta; a 8,71 → `OUT_OF_RANGE`.
3. El objetivo se aleja 0,9 casillas durante un lanzamiento de 2 s: con margen (+1) se completa; si se aleja 1,2, se cancela y no gasta recurso.
3b. Línea de visión: un segmento que solo roza la esquina de una casilla con `blocks_los` falla (DDA visita esa casilla); el mismo segmento desplazado 0,01 casillas sin tocarla pasa.
3c. Espalda: defensor mirando al este; atacante al oeste (producto escalar negativo) → detrás, sin parada ni bloqueo; atacante justo al norte (producto 0) → de frente.
4. Línea de visión cortada por un muro: `NO_LOS` al empezar; si el objetivo se esconde tras el muro durante el lanzamiento, se cancela al terminar.
5. Tabla de ataque: con una semilla fija del generador, 100.000 golpes de un personaje de nivel 10 contra una criatura de nivel 12 con 5 % de esquiva y parada: fallo ≈ 7 %, esquiva ≈ 6 %, parada ≈ 6 %, crítico ≈ (crit − 2 %), dentro de ±0,5 %.
6. Atacante detrás del defensor: ninguna parada ni bloqueo en 10.000 golpes.
7. Ataque a distancia: nunca parada ni bloqueo.
8. Curación: nunca falla. Hechizo contra criatura 5 niveles mayor: fallo = 4 + 3 + 2 × 2 = 11 %.
9. Armadura 1.000 contra atacante de nivel 20: `1000 / (1000 + 400 + 1700) = 32,3 %`. Armadura enorme: tope 75 %.
10. Resistencia 50 contra atacante de nivel 10: `0,75 × 50 / 50 = 75 %` (tope). Resistencia 20: 30 %.
11. Golpe de 100, crítico, contra armadura del 30 % con escudo de 50: `100 × 2 = 200 → 140 → 90`.
12. GCD: habilidad pedida a 1,0 s del inicio del GCD de 1,5 s: rechazada (`GCD_ACTIVE`); a 1,2 s: en cola (`QUEUED`) y lanzada a 1,5 s exactos.
13. Celeridad del 60 %: GCD = max(1,0; 1,5 / 1,6) = 1,0 s. Pícaro con celeridad: GCD 1,0 s.
14. Moverse (una entrada que desplaza al lanzador 0,2 casillas) con un lanzamiento de 2,5 s a medias: `SMSG_SPELL_INTERRUPTED(MOVED)`, sin gasto de recurso.
15. Tres golpes durante un lanzamiento de 2 s: termina a los 3 s (solo 2 retrasos).
16. Interrumpir un hechizo de Fuego: el lanzador no puede lanzar Fuego en 4 s pero sí Escarcha.
17. Amenaza: el tanque tiene 1.000; un mago a 8 casillas con 1.250 no se la quita; con 1.301, sí. Un pícaro cuerpo a cuerpo con 1.101, sí.
18. Curar 1.000 con dos criaturas en combate con el curado: +250 de amenaza en cada una.
19. Radio de agresión: criatura de nivel 14 y jugador de 10 → 8 casillas de distancia de combate; jugador gris para la criatura → no ataca.
20. Derecho de botín: A golpea primero, B mata: la experiencia y el botín son de A. La criatura evade: el derecho se borra. Igual si A abre con un hechizo hostil sin daño (raíz, miedo, interrupción…); si la criatura es inmune, no hay derecho.
21. JcJ: jugador de nivel 9 en territorio en disputa: no marcado y no atacable; se marca voluntariamente: atacable. Jugador de 15 en territorio en disputa: marcado; sale y a los 5 minutos deja de estarlo.
22. Atacar a un jugador de tu facción sin duelo: `CANT_ATTACK`.
23. Seleccionar a un pícaro en sigilo no detectado: la selección se rechaza; el cliente nunca recibió su guid.
24. 50 `CMSG_CAST_SPELL` en un segundo: se procesan 10, el resto se descarta y se emite `combat.rate_limited`.
25. Desconectar en combate: el personaje sigue 20 s en el mundo y la criatura sigue atacándolo.
26. Proyectil con velocidad 10 casillas/s a 8 casillas: el daño llega a los 800 ms; si el objetivo muere antes, el proyectil se pierde.

## Preguntas abiertas
1. **JcJ fuera de las Brechas:** se propone el modelo por zonas de la decisión 28 (seguro en lo propio, siempre activo en territorio en disputa desde nivel 10, bandera voluntaria). ¿Se prefiere JcJ libre en todo el mundo (como un reino JcJ de WoW) o ningún JcJ fuera de las Brechas?
2. **JcJ del mundo y Brechas:** el honor por muertes lo propone `18-brechas-y-jcj.md` (y allí se pregunta si se quiere). ¿Debe además el JcJ del mundo influir en las batallas por las Brechas (por ejemplo, controlar la región en disputa antes de la campana)?
3. **Golpes de refilón y aplastantes:** se dejan fuera de la v0.1. ¿Se añaden cuando haya jefes de nivel alto?
4. **Orientación:** se propone no exigir mirar al objetivo. ¿Se acepta, aunque el pícaro y el frente/espalda pierdan algo de profundidad?
5. **Duelos** (v0.2): ¿solo en zonas seguras o en cualquier sitio?

## Fuentes
- [Warcraft Wiki: Attack table](https://warcraft.wiki.gg/wiki/Attack_table)
- [Warcraft Wiki: Armor](https://warcraft.wiki.gg/wiki/Armor)
- [Warcraft Wiki: Critical strike](https://warcraft.wiki.gg/wiki/Critical_strike)
- [Warcraft Wiki: Global cooldown](https://warcraft.wiki.gg/wiki/Global_cooldown)
- [Warcraft Wiki: Threat](https://warcraft.wiki.gg/wiki/Threat)
- [Warcraft Wiki: Aggro radius](https://warcraft.wiki.gg/wiki/Aggro_radius)
- [Warcraft Wiki: Leash](https://warcraft.wiki.gg/wiki/leash)
- [Warcraft Wiki: Out of combat](https://warcraft.wiki.gg/wiki/Out_of_combat)
- [AzerothCore wiki: `spell_dbc` (RecoveryTime, StartRecoveryCategory, InterruptFlags, SchoolMask…)](https://www.azerothcore.org/wiki/spell_dbc)
- [AzerothCore wiki: `creature_template` (`dmgschool`, `BaseAttackTime`)](https://www.azerothcore.org/wiki/creature_template)
- [AzerothCore: clase WorldSession (manejadores por opcode)](https://www.azerothcore.org/doxygen/d8/d74/classWorldSession.html)
- [Allakhazam: Rage (golpes, velocidad de arma)](https://wow.allakhazam.com/wiki/Rage_(WoW))
