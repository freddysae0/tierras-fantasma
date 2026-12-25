# Habilidades, talentos y auras

> **Estado:** implementado (v0.1). · **Versión del juego:** v0.1 (libro de habilidades, entrenadores, auras, rendimientos decrecientes en JcJ, habilidades raciales, talentos) / v0.2 (mascotas y ayudantes, formas del druida) · **Depende de:** [03 · Atributos y recursos](03-atributos-y-recursos.md), [04 · Experiencia y niveles](04-experiencia-y-niveles.md), [05 · Combate](05-combate.md), [07 · Muerte y resurrección](07-muerte-y-resurreccion.md), [08 · Criaturas y PNJ](08-criaturas-y-pnj.md) (entrenadores), objetos ([09](09-objetos.md)), moneda y vendedores (`11-moneda-vendedores-y-comercio.md`), [`razas.md`](../lore/razas.md) (habilidades raciales)

## Qué es
Todo lo que un personaje puede hacer además de dar golpes con el arma: las **habilidades** de su clase (que aprende en el entrenador al subir de nivel y coloca en su barra de acciones), su **habilidad racial**, los **talentos** que elige cada diez niveles y las **auras** que dejan las habilidades: bufos, perjuicios, daño y curación en el tiempo, controles (aturdir, inmovilizar, silenciar, miedo, sueño) y escudos. El jugador ve el libro de habilidades, la ventana de talentos y los iconos de aura sobre los marcos del jugador y del objetivo.

## Cómo lo hace WoW (y sus emuladores)

- **Todo es un hechizo.** En los emuladores, cada habilidad, aura, talento, habilidad racial e incluso cada efecto de objeto es una fila de **Spell.dbc** (el archivo de datos del cliente), que el servidor carga y puede sobrescribir con la tabla `spell_dbc` de `world`. Cada hechizo tiene, entre otros: `Category` (enfriamiento compartido), `Dispel` (tipo de disipación), `Mechanic` (aturdimiento, raíz…, para inmunidades y rendimientos decrecientes), `Attributes`, `CastingTimeIndex`, `RecoveryTime` y `CategoryRecoveryTime` (enfriamientos), `StartRecoveryCategory` y `StartRecoveryTime` (GCD), `InterruptFlags` y `AuraInterruptFlags` (qué interrumpe el lanzamiento y qué quita el aura), `ProcFlags`, `ProcChance` y `ProcCharges` (activaciones), `SpellLevel`, `BaseLevel` y `MaxLevel` (escalado por nivel), `DurationIndex`, `PowerType` y `ManaCost`, `RangeIndex`, `Speed` (proyectil), `StackAmount` (acumulaciones), `SchoolMask`, `SpellFamilyName` y hasta **tres efectos** (`Effect`, `EffectBasePoints`, `EffectDieSides`, `EffectApplyAuraName`, `EffectAmplitude` = periodo del tic, `EffectImplicitTargetA`, `EffectRadiusIndex`).
- **Efectos y auras.** Un efecto puede hacer daño, curar, dar recurso, interrumpir, disipar, invocar, resucitar… o **aplicar un aura**. El aura es un estado con duración sobre una unidad, de un tipo (`SPELL_AURA_PERIODIC_DAMAGE`, `MOD_STAT`, `MOD_DECREASE_SPEED`, `MOD_STUN`, `SCHOOL_ABSORB`…) y con unos puntos.
- **Reglas de las auras.** La misma aura del mismo lanzador se refresca (o acumula hasta `StackAmount`); los efectos periódicos de lanzadores distintos conviven; muchos bufos del mismo tipo no se suman (solo cuenta el más fuerte). Los tipos de disipación son magia, maldición, enfermedad y veneno. En la clásica, un objetivo tenía un límite de 16 perjuicios y 32 bufos. El servidor guarda las auras del personaje al desconectar (`character_aura`, con el tiempo restante).
- **Rendimientos decrecientes.** En JcJ, aplicar varias veces controles de la misma categoría en poco tiempo reduce su duración al 100 %, 50 %, 25 % y después inmunidad; se reinicia a los 15-20 s sin recibir otro.
- **Aprendizaje.** Los entrenadores de clase (`npcflag` de entrenador, tabla `npc_trainer` en los emuladores) venden las habilidades por nivel y moneda; en la clásica, cada pocos niveles llega un **rango** nuevo de la misma habilidad (Rango 1, Rango 2…), que es otro hechizo.
- **Talentos.** Desde el nivel 10, un punto por nivel (71 a nivel 80 en Wrath), a repartir en tres ramas por clase de 11 filas; la última de cada rama exige 51 puntos en ella. Cambiarlos cuesta moneda creciente en el entrenador. En Cataclysm bajó a 41 puntos y en Mists of Pandaria pasó a **una fila cada 15 niveles con 3 opciones**.
- **Habilidades raciales.** Una o varias por raza (pasivas y una activa con enfriamiento largo), que el personaje tiene desde el nivel 1.

## Decisiones para Tierras Fantasma

1. **Todo es un hechizo, en datos.** Habilidades de clase, raciales, talentos, efectos de consumibles, habilidades de criaturas y auras: una fila de `world.spell_template` con hasta **3 efectos** en `world.spell_effect`. Es la estructura de WoW, escrita por nosotros y en tablas legibles (sin índices a otros archivos: tiempos y alcances en milisegundos y casillas directamente).
2. **Sin rangos.** Una habilidad escala sola con el nivel: `valor = base + por_nivel × (min(nivel, nivel_max) − nivel_hechizo)`, como los `RealPointsPerLevel` de WoW. Diez clases con rangos multiplicarían las filas por cinco y la interfaz se llenaría de duplicados.
3. **Aprendizaje en el entrenador** de clase, por moneda, sin pasar nunca más de 5 niveles sin nada nuevo (lo comprueba `tools/content/check.py`). Las habilidades de nivel 1 vienen aprendidas. Es el ritmo de WoW (un motivo para volver a la ciudad) con menos visitas, porque son menos niveles.
4. **Libro por clase:** unas **20 habilidades por clase hasta el nivel 60** (la v0.1 las trae todas; las del 21 al 59, en la sección "Del 21 al 60") (más el ataque automático), con nombres propios. La lista de esta spec es la de partida; su ajuste numérico se hace en datos.
5. **Talentos sencillos, al estilo de Mists of Pandaria:** **6 filas** (niveles 10, 20, 30, 40, 50 y 60: una cada 10, la versión a nivel 60 de las filas cada 15 de Mists), **3 opciones por fila**, se elige una. Cada opción es un hechizo (pasivo o activo). Se cambian **gratis** en una zona de descanso (posada o capital), fuera de combate, con 30 s de espera entre cambios. Es fácil de entender, de equilibrar (18 opciones por clase en vez de cientos) y de explicar en un vídeo. Deja fuera el "árbol con 71 puntos", que pide un equilibrio imposible para diez clases.
6. **Auras con reglas fijas y pocas:** tipos limitados (tabla "Tipos de aura"), refresco y acumulación como WoW, grupos exclusivos para que bufos del mismo tipo no se sumen, y límite de **32 auras** por unidad (las de control y las del propio jugador tienen prioridad).
7. **Tipos de disipación con lore:** Magia, Maldición, Veneno y **Peste** (en lugar de "enfermedad": en 1347 no puede ser de otra manera).
8. **Rendimientos decrecientes en JcJ desde la v0.1**, porque hay JcJ en territorio en disputa (05): categorías aturdir, inmovilizar, miedo, incapacitar (sueño y metamorfosis) y silencio; 100 % → 50 % → 25 % → inmune; se reinicia a los 18 s. Además, ningún control dura más de 8 s sobre un jugador. Contra criaturas no hay rendimientos decrecientes salvo en jefes (inmunes a casi todo, 08).
9. **Instantánea al aplicar:** los efectos periódicos calculan su valor por tic al aplicarse, con los atributos del lanzador en ese momento (como WoW clásico). Es más fácil de razonar y de probar.
10. **Las auras se pausan fuera de línea:** al desconectar se guardan las de más de 30 s restantes con su tiempo restante, y al volver siguen igual. Las de control y las de combate no se guardan.
11. **Mascotas y ayudantes** (compañero del cazador, ayudante del brujo, que según `idea.md` recolecta por él): fuera de la v0.1. Necesitan su propia spec (IA, barra de mascota, guardado). Las habilidades que los invocan se reservan en la lista.
12. **Barra de acciones en el servidor:** la disposición de la barra se guarda en `characters` (como `character_action` de WoW), para que se conserve entre ordenadores.

### Escuelas, efectos y tipos de aura

Escuelas: las de [05](05-combate.md) (Física, Fuego, Escarcha, Naturaleza, Sagrada, Sombra, Velo).

**Efectos** (`spell_effect.effect_type`): `SCHOOL_DAMAGE`, `WEAPON_DAMAGE` (daño de arma + puntos o %), `HEAL`, `APPLY_AURA`, `APPLY_AREA_AURA` (grupo en un radio), `ENERGIZE` (dar recurso), `ADD_SECONDARY` (Ventaja o Temple), `SPEND_SECONDARY` (remate: multiplica por los puntos), `INTERRUPT`, `DISPEL`, `THREAT`, `TAUNT`, `CHARGE` (moverse hasta el objetivo), `LEAP` (desplazamiento en la dirección de mirada, con colisión contra el terreno), `RESURRECT`, `SUMMON` (v0.2), `LEARN_SPELL`, `TRIGGER_SPELL`, `SCRIPT` (gancho con nombre para lo raro, siempre que se pueda evitar).

**Tipos de aura** (`aura_type`):
| Grupo | Tipos |
|---|---|
| Periódicos | `PERIODIC_DAMAGE`, `PERIODIC_HEAL`, `PERIODIC_ENERGIZE`, `PERIODIC_LEECH` (roba salud) |
| Modificadores | `MOD_STAT`, `MOD_STAT_PCT`, `MOD_ARMOR_PCT`, `MOD_RESISTANCE`, `MOD_DAMAGE_DONE_PCT`, `MOD_DAMAGE_TAKEN_PCT`, `MOD_HEALING_DONE_PCT`, `MOD_ATTACK_POWER`, `MOD_SPELL_POWER`, `MOD_CRIT_PCT`, `MOD_HASTE_PCT`, `MOD_SPEED_PCT` (positivo o negativo), `MOD_THREAT_PCT`, `MOD_POWER_REGEN_PCT`, `MOD_MAX_HEALTH` |
| Defensa | `ABSORB` (escudo con puntos, por escuela), `SCHOOL_IMMUNITY`, `MECHANIC_IMMUNITY`, `DAMAGE_REFLECT_FLAT` (daña al que golpea) |
| Control | `STUN`, `ROOT`, `SILENCE`, `FEAR` (huye en dirección aleatoria), `SLEEP` (se rompe con daño), `INCAPACITATE` (se rompe con daño), `PACIFY` (no ataca) |
| Estado | `STEALTH`, `INVISIBILITY`, `DETECT_STEALTH`, `STANCE` (postura o forma: cambia recurso y habilidades), `PROC_TRIGGER_SPELL` (al golpear, al recibir golpe… con probabilidad y cargas; ver "Efectos que saltan solos"), `CHEAT_DEATH` (el siguiente golpe mortal deja con 1 de salud, gasta el aura y lanza su `trigger_spell_id`) |

### Efectos que saltan solos (`PROC_TRIGGER_SPELL`)
Con ellos se hacen casi todos los talentos que cambian cómo se juega. Campos del efecto:
- `proc_on`: `HIT` (haces daño), `SWING` (un ataque automático tuyo hace daño), `HIT_TAKEN` (te golpean), `CAST` (terminas un hechizo) o `KILL` (das el golpe de gracia).
- `proc_spell_id`: solo con ese hechizo. Sin él, los tics de daño periódico no cuentan; con él, sí.
- `proc_chance_pct` (100 si falta) y `proc_cooldown_ms`.
- `trigger_spell_id`: lo que lanza, gratis. Si es para enemigos, va contra el del golpe; si no, contra el dueño del aura. Puede faltar si el aura tiene `proc_charges`: entonces solo gasta la carga ("tu siguiente golpe hace un 40 % más").
- Lo que lanza un efecto no hace saltar otros (salvo `KILL`), así que dos auras no se pueden responder sin fin.
- `CAST` se mira después de los efectos del hechizo: ayuda al siguiente, no al que lo provocó.

### Cómo crece un hechizo
`valor = base + por_nivel × niveles + sp_coef × (Intelecto + poder con hechizos) + attack_power_coef × poder de ataque` (el de distancia, si es un cazador). La celeridad acorta el lanzamiento: `tiempo / (1 + celeridad)`. Los `MOD_DAMAGE_*_PCT` los aplica solo el 05, una vez, a todo el daño; `MOD_HEALING_DONE_PCT` cuenta también para la curación en el tiempo.

### Reglas de aplicación de auras
- **Mismo hechizo, mismo lanzador, mismo objetivo:** refresca la duración; si tiene `max_stacks > 1`, suma una acumulación (hasta el máximo) y refresca.
- **Mismo hechizo, distinto lanzador:** los perjuicios periódicos conviven (cada uno el suyo); los bufos y los perjuicios no periódicos se sustituyen.
- **Grupo exclusivo** (`exclusive_group`): dentro del grupo solo actúa el más fuerte; si llega uno más débil, se rechaza; si llega uno más fuerte, sustituye al anterior.
- **Límite de 32 auras:** si se llena, la nueva sustituye al aura no de control más antigua de otro lanzador. Las de muerte y resurrección (07) nunca se quitan por límite.
- **Se quitan:** al acabar la duración; al ser disipadas (tipo de disipación); por `aura_interrupt_flags` (recibir daño, atacar, lanzar, moverse, entrar en combate…); al morir, salvo `persists_through_death`; al cancelarlas el propio jugador si son beneficiosas y `cancellable`.
- **Tic periódico:** cada `period_ms`; el primero al cumplirse el primer periodo. Si el aura se refresca, el tic en curso no se pierde.
- **Miedo:** la unidad huye con movimiento simulado por el servidor (dirección aleatoria, sin atravesar terreno), y el cliente no puede moverla. Se rompe tras recibir daño igual al 10 % de su salud máxima.

## Del 21 al 60
Son habilidades nuevas, no rangos (decisión 2): cada una releva o acompaña a una de las primeras. Cuestan unos `10 × nivel²` cornados. Datos: `spells/<clase>_60.json` y `texts_es/clases_60.json`; ids `<clase>·1000 + 100-120`.

| Clase | Instructor (nivel y habilidad) |
|---|---|
| Guerrero | 16 Afirmar los pies · 21 Tajo de portillo · 23 Hendir la guardia · 27 Segar · 31 Aguantar la embestida · 35 Herida abierta · 39 Sangre por ira · 43 Contragolpe · 47 Estandarte clavado · 51 Echar abajo la puerta · 55 Grito de los que quedan · 59 Última mesnada |
| Paladín | 21 Golpe de reliquia · 23 Imposición mayor · 27 Suelo consagrado · 31 Bendición de fuerza · 35 Expulsar · 39 Escudo de promesas · 43 Sentencia · 47 Quitar el mal · 51 Hábito y coraza · 55 Martillo que no perdona · 59 Voto cumplido |
| Cazador | 15 Por piernas · 21 Disparo cargado · 23 Flecha de abrojos · 27 Lluvia de virotes · 31 Cepo · 35 Ojo de cetrero · 39 Disparo rápido · 43 Hacerse el muerto · 47 Consejo del montero · 51 Tiro de gracia · 55 Red de tres nudos · 59 Montería mayor |
| Pícaro | 15 Apretar los dientes · 21 Puñalada de callejón · 23 Rajar · 27 Tierra a los ojos · 31 Hacer el quite · 35 Hoja untada · 39 Abanico de cuchillos · 43 Prisa de ladrón · 47 Punto débil · 51 Salir por la ventana · 55 Corte de bolsa y cuello · 59 Noche sin luna |
| Sacerdote | 21 Reprensión · 23 Plegaria larga · 27 Remordimiento · 31 Entereza · 35 Amparo mayor · 39 Luz de vigilia · 43 Responso · 47 Quitar la sombra · 51 Letanía · 55 Día de cólera · 59 Manos abiertas |
| Chamán | 16 Barrizal · 21 Rayo de cantera · 23 Agua de los antiguos · 27 Sacudida de tierra · 31 Tótem de aire vivo · 35 Brasa enterrada · 39 Manantial · 43 Arma de basalto · 47 Cadena de truenos · 51 Raíz de montaña · 55 Lluvia mansa · 59 Que hablen los antepasados |
| Mago | 16 Mojar la pluma · 21 Lengua de fuego · 23 Carámbano · 27 Cristalera rota · 31 Cálculo exacto · 35 Pared de tinta · 39 Rescoldos · 43 Paso traducido · 47 Granizada de Toledo · 51 Vaciar el tintero · 55 Fórmula sin despejar · 59 Manuscrito prohibido |
| Brujo | 15 Marca del deudor · 21 Saeta de medianoche · 23 Gangrena · 27 Beber el alma · 31 Piel prestada · 35 Maldición de los huesos · 39 Fuego de pozo · 43 Pacto de medianoche · 47 Peste negra · 51 Espanto mayor · 55 Cobrar la deuda · 59 Contrato firmado |
| Druida | 16 Zarpa de rama · 21 Zarza · 23 Savia mayor · 27 Claro de luna · 31 Marca del bosque · 35 Piel de alcornoque · 39 Brote doble · 43 Enjambre de avispas · 47 Ira del bosque · 51 Tranquilidad · 55 Temporal · 59 Solsticio |
| Monje | 21 Palma de campana · 23 Puño de las siete horas · 27 Codo y rodilla · 31 Ayuno de tres días · 35 Cuerpo de granito · 39 Patada de molino · 43 Maitines · 47 Mil gotas · 51 Dedo en la llaga · 55 Silencio de clausura · 59 Toque de ánimas |

Talentos de las filas nuevas (ids `<clase>·1000 + 500 + fila·10 + columna`; sus efectos ocultos, `<clase>·1000 + 909-951`):

| Clase | Nivel 30: aguantar | Nivel 40: moverse | Nivel 50: el estilo de daño o cura | Nivel 60: la gran habilidad |
|---|---|---|---|---|
| Guerrero | Botín de guerra / No es mi hora / Costra | A por el siguiente / Romper el paso / Zancada de victoria | Ritmo de siega / Golpe de vuelta / Todo o nada | Baile de hierro / Torre humana / Cobrarse la cuenta |
| Paladín | Penitencia / Manos juntas / Espaldar bendito | Cabalgada / Mano que libera / Al encuentro del mal | Fuego de altar / Manos de enfermero / Sentencia justa | Procesión / Juramento de sangre / Aquí no se pasa |
| Cazador | Pieza cobrada / Piel curtida / Caldo de monte | Salto atrás / Virote de plomo / Paso de corzo | Tiro preparado / Segunda flecha / Foco de caza | Cielo negro de flechas / Uno solo / Coto cerrado |
| Pícaro | Registrar los bolsillos / Cuerpo de goma / Trago de reserva | Aparecer detrás / Piernas / Muñecas sueltas | Ventaja de oficio / Veneno de fondo / Rematar barato | Mil cortes / La sombra se queda / Coartada |
| Sacerdote | Consuelo / Hoy no / Piel de cirio | Pies descalzos / Paso del fiel / Dejadme pasar | Remordimiento vivo / Vocación / Eco de la homilía | Misa de campaña / La sombra del púlpito / Asilo |
| Chamán | Escudo de musgo / Tótem de piedra de afilar / Volver del barro | Forma de viento / Suelo que agarra / Viento para todos | Trueno que vuelve / Piedra candente / Marea que vuelve | Tormenta de la cumbre / Fuente de los abuelos / Piel de menhir |
| Mago | Hielo reflejo / Bloque de hielo / Aprender del muerto | Pie de página / Salir del texto / Suelo helado | Página encendida / Frío y calor / Chispas sueltas | El cometa de 1347 / Invierno de bolsillo / Leer del revés |
| Brujo | Alma suelta / Sangre espesa / Que pague otro | Puerta trasera / Huir hacia delante / Barro del otro lado | Hambre de sombra / Contagio / Sin red | La cosecha / Noche de ánimas / Prestar el cuerpo |
| Druida | Resina / Oso por dentro / Abono | Pies de liebre / Raíces curiosas / Sendero que se abre | Luna llena / Semilla / Rocío | El bosque anda / Primavera / Luna de los lobos |
| Monje | Último aliento / Respirar entre golpes / Junco | Caminar sobre tejas / Patada voladora / Pies ligeros | Temple heredado / Octava campanada / Codo suelto | Quinientos golpes / Montaña sentada / Vaciar el cuenco |

**Habilidades de criatura** (`spells/60_creatures.json`, ids 60000-60039): crecen con el nivel de quien las usa y se asignan en el campo `spells` de su plantilla (08).

**Sin hacer todavía en el motor:** `SUMMON`, `SCRIPT`, `STANCE` y `DETECT_STEALTH`. Si un hechizo de los datos cita uno, el servidor no arranca y dice cuál (`SpellBook::validate`), para que no falle en silencio. `tools/content/check.py` avisa de lo mismo.

### Hechizos de objetos
Lo que hace un objeto al usarlo (09) es un hechizo cuyo `spell_id` es su `use_effect_id`. Están en `spells/90_items.json` (textos en `texts_es/objetos.json`), ids 100-199.
- **Atributo `ITEM`:** nunca critica ni hace saltar efectos `CAST`. Llevan también `PHYSICAL` (el silencio no impide beber una poción), van sin GCD y son siempre instantáneos, porque el objeto se gasta en ese momento.
- **Atributo `SITTING`** (comida y bebida): al lanzarlo te sientas, y el aura se acaba en cuanto te levantas. Se puede comer y beber a la vez.
- **Grupos exclusivos** `elixir` y `aceite`: entre objetos manda el último que usas, no el más fuerte (dan cosas distintas y el objeto ya se ha gastado).

| Objeto | Efecto |
|---|---|
| Comida / bebida | Salud / maná en 24 s, un tic cada 3 s. Fuera de combate. Se corta al levantarse, moverse, recibir daño o entrar en combate |
| Poción de sangría / de vigor | Salud al momento / maná (o 40 de ira, energía o foco). Comparten 2 min de espera |
| Venda y ungüento | Salud en 8 s, a uno mismo o a un aliado al lado. Se corta si el herido se mueve o recibe daño. Una por minuto |
| Elixir | Armadura, agilidad, intelecto o aguante 30 min. El de la calma, inmunidad al miedo 2 min (espera de 10 min) |
| Aceite de afilar | Poder de ataque y con hechizos 30 min |

### Inmunidad a mecánicas
`MECHANIC_IMMUNITY` lleva una lista (`mechanics`). Al aplicarse quita los perjuicios de esas mecánicas, y mientras dura no entra ninguno nuevo. La mecánica de un perjuicio es la suya (`mechanic`) más la de sus auras: una ralentización (`MOD_SPEED_PCT` negativo) cuenta como `SLOW` aunque no lo diga.

### Quién ve a quien se esconde
Las criaturas, según las reglas de "Sigilo" del [08](08-criaturas-y-pnj.md). Los demás jugadores todavía ven a quien está en sigilo (R18 pendiente en el 21).

## Libro de habilidades por clase (lista de partida)

Columnas: nivel, nombre, coste, lanzamiento (I = instantáneo), alcance (M = cuerpo a cuerpo, C = 4, Me = 8, L = 10 casillas), enfriamiento y efecto. Los números (daño, duración) son de partida y viven en datos.

### Guerrero (ira)
| Nv | Habilidad | Coste | Lanz. | Alc. | Enfr. | Efecto |
|---|---|---|---|---|---|---|
| 1 | Tajo | 12 ira | I | M | — | Daño de arma + bonificación plana |
| 1 | Postura de combate | — | I | — | 1 s | Postura por defecto (sin modificadores) |
| 3 | Grito de mesnada | 10 ira | I | 8 (grupo) | — | +PA al grupo 2 min (grupo exclusivo "grito") |
| 5 | Carga | — | I | 2-8 | 15 s | `CHARGE` al objetivo, aturde 1 s, +15 ira. Solo fuera de combate |
| 7 | Desjarretar | 8 ira | I | M | — | Ralentiza un 50 % 10 s |
| 9 | Golpe de pomo | 10 ira | I | M | 12 s | Interrumpe (bloqueo de escuela 4 s) |
| 11 | Postura de baluarte | — | I | — | 1 s | −10 % daño recibido, −10 % daño hecho, amenaza ×1,5 |
| 13 | Provocar | — | I | C | 8 s | `TAUNT` (05) |
| 19 | Remate | 15-30 ira | I | M | — | Solo si el objetivo tiene menos del 20 % de salud; gasta toda la ira hasta 30 y pega más cuanta más gasta |
| 23 | Remolino de acero | 25 ira | I | 1,5 radio | 10 s | Daño de arma a todos los enemigos alrededor |

### Paladín (maná)
| Nv | Habilidad | Coste | Lanz. | Alc. | Enfr. | Efecto |
|---|---|---|---|---|---|---|
| 1 | Golpe consagrado | 8 % maná base | I | M | 6 s | Daño de arma + daño Sagrado |
| 1 | Imposición de reliquia | 20 % maná base | 2,5 s | Me | — | Cura a un aliado |
| 3 | Aura de la orden | — | I | 10 (grupo) | — | Aura activa mientras quiera: +armadura al grupo (una sola aura de paladín a la vez) |
| 5 | Juicio | 6 % | I | C | 8 s | Daño Sagrado a distancia corta |
| 9 | Martillo de la orden | 5 % | I | C | 60 s | Aturde 4 s |
| 11 | Juramento protector | 10 % | I | Me | — | +Aguante a un aliado 30 min (grupo exclusivo "aguante") |
| 13 | Retorno de los fieles | 60 % | 10 s | Me | — | Resucita a un aliado muerto fuera de combate (07) |
| 17 | Escudo de fe | 3 % | I | — | 5 min | Inmune a todo daño 8 s; no puede atacar; −50 % velocidad de ataque |
| 21 | Bendecir equipo | 15 % | 5 s | — | 1 h | Fuera de combate: +10 % durabilidad máxima a un objeto, una vez por objeto ([09](09-objetos.md)) |
| 25 | Suelo consagrado | 25 % | I | radio 3 | 15 s | Daño Sagrado periódico en el suelo bajo el paladín, 8 s |

### Cazador (foco)
| Nv | Habilidad | Coste | Lanz. | Alc. | Enfr. | Efecto |
|---|---|---|---|---|---|---|
| 1 | Disparo automático | — | I | L | — | Ataque automático a distancia |
| 1 | Disparo certero | 25 foco | I | L | 6 s | Daño de arma a distancia + bonificación |
| 3 | Marca del montero | 10 foco | I | L | — | Perjuicio 30 s: el cazador le hace +5 % de daño y lo ve aunque entre en sigilo |
| 5 | Paso de montero | — | — | — | — | Pasiva: +10 % de velocidad fuera de combate (`idea.md`: "explora más rápido") |
| 7 | Disparo de conmoción | 15 foco | I | L | 12 s | Ralentiza un 50 % 4 s |
| 9 | Disparo firme | — | 1,5 s | L | — | Daño pequeño y +15 foco |
| 11 | Cepo | 20 foco | I | punto, C | 30 s | Coloca una trampa: el primer enemigo que la pisa queda inmovilizado 8 s |
| 15 | Fingir muerte | — | I | — | 30 s | Sale de todas las tablas de amenaza; se rompe al moverse |
| 19 | Ráfaga de virotes | 40 foco | I | radio 2, L | 10 s | Daño de arma a todos los enemigos en el área |
| 23 | Compañero de caza | — | 10 s | — | — | Invoca a su compañero animal (v0.2, mascotas) |

### Pícaro (energía + Ventaja)
| Nv | Habilidad | Coste | Lanz. | Alc. | Enfr. | Efecto |
|---|---|---|---|---|---|---|
| 1 | Puñalada | 40 energía | I | M | — | Daño de arma, +1 Ventaja |
| 1 | Sigilo | — | I | — | 10 s | `STEALTH`: −30 % velocidad; se rompe al atacar, lanzar o recibir daño. Solo fuera de combate |
| 3 | Destripar | 35 energía | I | M | — | Remate: daño × puntos de Ventaja (1-5), los gasta |
| 5 | Puñalada trasera | 60 energía | I | M, detrás | — | Daño de arma alto, +1 Ventaja |
| 7 | Golpe en la sien | 40 energía | I | M | — | Solo en sigilo: aturde 4 s, +2 Ventaja |
| 9 | Patada | 25 energía | I | M | 10 s | Interrumpe |
| 11 | Envenenar arma | — | 3 s | — | — | Aplica un veneno de Alquimia al arma 1 h: cada golpe tiene un 20 % de aplicar su perjuicio |
| 15 | Esfumarse | — | I | — | 3 min | Entra en sigilo aunque esté en combate y sale de las tablas de amenaza |
| 19 | Tajo en los tendones | 25 energía | I | M | — | Remate: ralentiza un 70 % durante 1 s por punto de Ventaja |
| 23 | Abrir cerraduras | — | 5 s | M | — | Abre cofres y puertas cerradas del mundo según su nivel |

### Sacerdote (maná)
| Nv | Habilidad | Coste | Lanz. | Alc. | Enfr. | Efecto |
|---|---|---|---|---|---|---|
| 1 | Plegaria de alivio | 18 % | 2,5 s | Me | — | Cura a un aliado |
| 1 | Castigo | 9 % | 2 s | Me | — | Daño Sagrado |
| 3 | Palabra de amparo | 20 % | I | Me | 4 s | `ABSORB` 30 s; el objetivo no puede recibir otra en 15 s ("Alma agotada") |
| 5 | Bálsamo | 15 % | I | Me | — | `PERIODIC_HEAL` 15 s |
| 7 | Tormento | 12 % | I | Me | — | `PERIODIC_DAMAGE` Sombra 18 s |
| 9 | Purificar | 10 % | I | Me | — | Disipa una Magia (perjuicio de enemigo o bufo de enemigo) o una Peste |
| 13 | Volver a la vida | 60 % | 10 s | Me | — | Resucita a un aliado fuera de combate (07) |
| 15 | Clamor | 15 % | I | radio 2 | 30 s | Miedo 4 s a los enemigos alrededor |
| 19 | Plegaria comunal | 40 % | 3 s | radio 8 (grupo) | — | Cura a todo el grupo cercano |
| 23 | Voluntad del claustro | 20 % | I | Me (grupo) | — | +Espíritu al grupo 30 min (grupo exclusivo "espíritu") |

### Chamán (maná)
| Nv | Habilidad | Coste | Lanz. | Alc. | Enfr. | Efecto |
|---|---|---|---|---|---|---|
| 1 | Chispa de la roca | 10 % | 2 s | Me | — | Daño de Naturaleza |
| 1 | Agua de manantial | 20 % | 3 s | Me | — | Cura a un aliado |
| 3 | Golpe de piedra | 8 % | I | M | 8 s | Daño de arma + daño de Naturaleza |
| 5 | Tótem de roca viva | 10 % | I | radio 6 | — | Coloca un tótem (unidad de 5 de salud) que da +armadura al grupo cercano 2 min. Un tótem de tierra a la vez |
| 7 | Mordisco de escarcha | 12 % | I | Me | 6 s | Daño de Escarcha y ralentiza un 50 % 8 s |
| 9 | Grito del espíritu | 6 % | I | C | 12 s | Interrumpe |
| 13 | Llamada a los ancestros | 60 % | 10 s | Me | — | Resucita a un aliado fuera de combate (07) |
| 15 | Tótem de brasas | 15 % | I | radio 4 | — | Tótem de fuego: daño de Fuego al enemigo más cercano cada 2 s, 30 s. Un tótem de fuego a la vez |
| 19 | Escudo de esquirlas | 8 % | I | — | — | `DAMAGE_REFLECT_FLAT` 10 min: 3 cargas, daña de Naturaleza al que le golpea |
| 23 | Cadena de espíritus | 30 % | 2,5 s | Me | — | Cura a un aliado y salta a 2 más (−30 % cada salto, radio 4) |

### Mago (maná)
| Nv | Habilidad | Coste | Lanz. | Alc. | Enfr. | Efecto |
|---|---|---|---|---|---|---|
| 1 | Saeta ígnea | 12 % | 2,5 s | Me | — | Daño de Fuego (proyectil) |
| 1 | Esquirla de escarcha | 10 % | 2 s | Me | — | Daño de Escarcha y ralentiza un 40 % 5 s |
| 3 | Velo protector | 15 % | I | — | 20 s | `ABSORB` que gasta maná en lugar de salud (2 de maná por punto) |
| 5 | Estallido del Velo | 18 % | I | radio 2,5 | — | Daño de Velo a todos los enemigos alrededor del mago |
| 7 | Escarcha en los pies | 10 % | I | radio 2,5 | 25 s | Inmoviliza 8 s a los enemigos alrededor (se rompe con daño fuerte) |
| 9 | Palabra de cierre | 9 % | I | Me | 24 s | Interrumpe (bloqueo de escuela 4 s) |
| 13 | Encantamiento de liebre | 12 % | 1,5 s | Me | — | `INCAPACITATE` 20 s: convierte al objetivo en liebre (humanoides y bestias); se rompe con daño. Un objetivo a la vez |
| 15 | Encantar objeto | 10 % | 5 s | — | — | Fuera de combate: aplica un encantamiento conocido a un objeto (`idea.md`; detalles en `13-profesiones-y-fabricacion.md` y [09](09-objetos.md), v0.3) |
| 19 | Lluvia de brasas | 35 % | canal. 6 s | radio 2,5, L | — | Daño de Fuego en un área elegida cada segundo |
| 23 | Salto entre la niebla | 12 % | I | — | 15 s | `LEAP` 5 casillas en la dirección de mirada y se libra de inmovilizaciones |

### Brujo (maná)
| Nv | Habilidad | Coste | Lanz. | Alc. | Enfr. | Efecto |
|---|---|---|---|---|---|---|
| 1 | Saeta negra | 12 % | 2,5 s | Me | — | Daño de Sombra |
| 1 | Podredumbre | 9 % | I | Me | — | `PERIODIC_DAMAGE` Sombra 15 s |
| 3 | Pacto de sangre | 10 % de salud máx. | I | — | — | Convierte salud en maná (`ENERGIZE`) |
| 5 | Maldición del desgaste | 6 % | I | Me | — | Maldición 2 min: −10 % de daño hecho (una maldición del brujo por objetivo) |
| 7 | Espanto | 12 % | 1,5 s | Me | — | Miedo 10 s a un objetivo |
| 9 | Drenar vida | 15 % | canal. 5 s | Me | — | `PERIODIC_LEECH`: daña y cura al brujo lo mismo |
| 13 | Ancla del alma | 40 % | 3 s | Me | 30 min | Aura 30 min en un aliado: al morir, puede resucitar donde murió con el 30 % de salud (07) |
| 15 | Lluvia de ceniza | 30 % | canal. 6 s | radio 2,5, L | — | Daño de Fuego en un área elegida |
| 19 | Maldición de la herrumbre | 8 % | I | Me | — | Maldición 2 min: −20 % de armadura |
| 23 | Invocar familiar | 25 % | 6 s | — | — | Invoca un ayudante del Otro Mundo (v0.2: combate; `idea.md`: recolecta por él) |

### Druida (maná; ira en oso, energía y Ventaja en lince)
| Nv | Habilidad | Coste | Lanz. | Alc. | Enfr. | Efecto |
|---|---|---|---|---|---|---|
| 1 | Espina | 10 % | 2 s | Me | — | Daño de Naturaleza |
| 1 | Savia | 20 % | 2,5 s | Me | — | Cura a un aliado |
| 3 | Raíces | 10 % | 1,5 s | Me | — | Inmoviliza 15 s (se rompe con daño fuerte) |
| 5 | Brote | 15 % | I | Me | — | `PERIODIC_HEAL` 12 s |
| 7 | Luz de luna | 12 % | I | Me | — | Daño de Naturaleza y `PERIODIC_DAMAGE` 12 s |
| 9 | Forma de oso | 5 % | I | — | 1,5 s | `STANCE`: ira, +armadura, +Aguante, amenaza ×1,5; habilidades de oso (v0.2) |
| 13 | Despertar | 60 % | 10 s | Me | — | Resucita a un aliado fuera de combate (07) |
| 15 | Forma de lince | 5 % | I | — | 1,5 s | `STANCE`: energía y Ventaja, +velocidad, sigilo de lince; habilidades de lince (v0.2) |
| 19 | Renacer | 80 % | 2 s | Me | 20 min | Resucita a un aliado **en combate** con el 20 % de salud |
| 23 | Remolino de hojas | 25 % | canal. 4 s | radio 3 | 30 s | Daño de Naturaleza alrededor y empuja (`LEAP` de los enemigos hacia fuera, con colisión) |

Pasiva de clase: **Mano del herbolario** (+10 % de hierbas al recolectar; `idea.md`: "recolecta hierbas mejor que nadie"; la aplica `13-profesiones-y-fabricacion.md`).

### Monje (energía + Temple)
| Nv | Habilidad | Coste | Lanz. | Alc. | Enfr. | Efecto |
|---|---|---|---|---|---|---|
| 1 | Golpe de palma | 40 energía | I | M | — | Daño de arma, +1 Temple |
| 1 | Postura del roble | — | I | — | 1 s | Postura por defecto |
| 3 | Puño de la quietud | 30 energía | I | M | — | Remate: daño × Temple (1-4), lo gasta |
| 5 | Patada en arco | 45 energía | I | radio 1,5 | — | Daño a todos los enemigos alrededor, +1 Temple |
| 7 | Paso de viento | 20 energía | I | — | 20 s | `LEAP` 6 casillas |
| 9 | Golpe a la garganta | 25 energía | I | M | 15 s | Interrumpe |
| 11 | Postura de la piedra | — | I | — | 1 s | −15 % daño recibido, amenaza ×1,5 (los Pacientes trolls) |
| 15 | Respiración del claustro | 2 Temple | I | — | 30 s | Se cura un 25 % de su salud en 6 s |
| 19 | Barrido | 30 energía | I | radio 1,5 | 45 s | Aturde 3 s a los enemigos alrededor |
| 21 | Último aliento | — | — | — | 3 min | Pasiva: `CHEAT_DEATH`; un golpe mortal lo deja con 1 de salud y lo cura un 20 % en 4 s (`idea.md`: "nunca cae del todo") |

### Habilidades raciales (de [`razas.md`](../lore/razas.md))
Se tienen desde el nivel 1, no se pagan al entrenador y no comparten enfriamiento con las de clase. En las batallas por las Brechas, la regla "una vez por batalla" la aplica el sistema de batallas, no este.

| Raza | Habilidad | Tipo | Efecto en el mundo | Enfr. |
|---|---|---|---|---|
| Humanos | Voluntad del superviviente | Activa | Se libra de aturdimientos, miedos y sueños | 2 min |
| Enanos | Piel de piedra | Activa | −30 % de daño recibido 8 s | 2 min |
| Elfos | Paso entre la niebla | Activa | `INVISIBILITY` 10 s; solo fuera de combate; se rompe al actuar | 2 min |
| Gnomos | Mente inquieta | Activa | Se libra de inmovilizaciones y ralentizaciones y gana +30 % de velocidad 4 s | 2 min |
| Orcos | Furia de Thule | Activa | +10 % de daño hecho 12 s | 2 min |
| Trolls | Regeneración | Activa | Regenera un 3 % de su salud máxima por segundo durante 10 s, también en combate | 3 min |
| Goblins | Buen precio | Activa (ver pregunta abierta 3) | 10 min de precios un 10 % mejores con vendedores | 1 h |
| No muertos | Voluntad del ahogado | Activa | Se libra de miedos y sueños | 2 min |

Las **pasivas** del 5 % las aplica cada sistema: experiencia (04), recolección y fabricación (13), mercado (11), energía de recolección (03) y Brechas.

### Talentos (sistema)
- **Seis filas** que se desbloquean en los niveles 10, 20, 30, 40, 50 y 60 (decisión 5 y R7). Tres opciones por fila. Una elegida por fila.
- Cada opción es un hechizo de `spell_template` (pasivo o activo). Si es activo, aparece en el libro.
- **Cambiar:** solo en zona de descanso, fuera de combate, con 30 s entre cambios y gratis. Al cambiar, se quitan las auras y enfriamientos del talento anterior.
- **Tipos de fila** (para que las tres opciones de cada fila compitan entre sí): 10 recurso, 20 control, 30 supervivencia, 40 movilidad, 50 daño o curación, 60 gran habilidad. La v0.1 trae las 6 filas de las 10 clases (tabla en "Del 21 al 60").

Ejemplo (Guerrero):
(Ejemplos de la propuesta inicial, con los niveles antiguos; los datos reales están en `server/data/s06_spells/spells/`.)

| Fila (nivel) | Opción A | Opción B | Opción C |
|---|---|---|---|
| 5 · movilidad | Carga en combate (Carga se puede usar en combate, enfriamiento 20 s) | Paso firme (inmune a ralentizaciones 6 s, enfr. 30 s) | Zancada de mesnada (+10 % velocidad permanente) |
| 10 · recurso | Ira contenida (la ira no baja fuera de combate durante 15 s) | Sangre caliente (+20 % ira al recibir daño) | Golpe certero (Tajo cuesta 3 ira menos) |
| 15 · supervivencia | Segundo aliento (regenera un 2 % de salud por segundo con menos del 35 %) | Último bastión (activa: +30 % salud máx. 15 s, enfr. 3 min) | Sed de sangre (Tajo cura un 2 % de salud) |
| 20 · control | Grito intimidatorio (miedo 4 s en radio 2) | Golpe atronador (ralentiza un 30 % en radio 2) | Pomo pesado (Golpe de pomo también aturde 1 s) |
| 25 · daño | Furia del veterano (+5 % crítico) | Hoja doble (los remates golpean a un segundo objetivo cercano) | Ensañamiento (+10 % daño contra objetivos con menos del 35 %) |
| 30 · gran habilidad | Avatar de batalla (+20 % daño 20 s, enfr. 3 min) | Muralla (−40 % daño recibido 10 s, enfr. 3 min) | Torbellino de la mesnada (Remolino de acero sin enfriamiento 6 s, enfr. 2 min) |

Ejemplo (Mago):
| Fila (nivel) | Opción A | Opción B | Opción C |
|---|---|---|---|
| 5 · movilidad | Salto doble (Salto entre la niebla con 2 cargas; se aprende antes si se elige) | Caída lenta de escarcha (+20 % velocidad 3 s tras Esquirla) | Paso de la bruma (los lanzamientos de Fuego no se cancelan al moverse los primeros 0,5 s) |
| 10 · recurso | Mente clara (+15 % regeneración de maná por Espíritu) | Eco arcano (los críticos devuelven un 30 % del coste) | Conservación (−10 % coste de todo) |
| 15 · supervivencia | Bloque de hielo (inmune 6 s, no actúa, enfr. 4 min) | Velo reforzado (Velo protector absorbe un 30 % más) | Escarcha reactiva (al recibir un golpe cuerpo a cuerpo, 20 % de ralentizar al atacante) |
| 20 · control | Anillo de escarcha (área que inmoviliza a quien la cruza, 10 s) | Ráfaga del Velo (empuja 3 casillas en cono) | Liebre doble (Encantamiento de liebre a 2 objetivos) |
| 25 · daño | Combustión (+50 % crítico de Fuego 10 s, enfr. 2 min) | Escarcha profunda (Esquirla congela 2 s con el 3.er impacto) | Sobrecarga del Velo (+15 % daño de Velo) |
| 30 · gran habilidad | Meteorito de Toledo (gran daño de Fuego en área tras 3 s, enfr. 1 min) | Tormenta de escarcha (canal. 8 s, área grande) | Tiempo detenido (reinicia los enfriamientos, enfr. 5 min) |

El resto de clases se rellenan con la misma plantilla de filas en un documento de contenido (pregunta abierta 4).

## Requisitos

R1. Cada habilidad, aura, talento, habilidad racial, efecto de consumible y habilidad de criatura es una fila de `world.spell_template` con 1-3 filas en `world.spell_effect`; añadir o cambiar una no exige recompilar el servidor.
R2. Al arrancar, el servidor valida todos los hechizos (referencias a efectos, auras, escuelas, alcances y hechizos disparados existentes; sin ciclos de `TRIGGER_SPELL`) y no arranca si alguno es inválido.
R3. El valor de un efecto es `base + por_nivel × (min(nivel_lanzador, nivel_max) − nivel_hechizo)`, más la parte de PA o PH según su coeficiente (05), más una tirada uniforme en `[0, dado]`.
R4. Un personaje solo puede lanzar hechizos que figuran en `characters.character_spell` (o que le da su talento, raza, postura u objeto equipado en ese momento).
R5. El entrenador solo enseña hechizos de su clase, de nivel igual o inferior al del personaje, que no conozca ya, y cobra exactamente el coste de `npc_trainer_spell` en una transacción; sin moneda suficiente, falla sin cambios. "Su clase" es la del entrenador o, si enseña a todas (el instructor de armas de las aldeas), la de quien le habla.
R6. Al entrar en el mundo con un personaje nuevo, este conoce las habilidades de nivel 1 de su clase y su habilidad racial.
R7. Los talentos se desbloquean en los niveles 10, 20, 30, 40, 50 y 60; en cada fila desbloqueada el personaje puede tener como mucho una opción elegida.
R8. Elegir o cambiar un talento solo se acepta fuera de combate, en zona de descanso, con la fila desbloqueada y 30 s después del cambio anterior; al cambiar, se quitan las auras, enfriamientos y hechizos del talento anterior en el mismo tic.
R9. Las auras siguen las reglas de la sección "Reglas de aplicación de auras": refresco, acumulación hasta `max_stacks`, convivencia de periódicos de distintos lanzadores, grupos exclusivos y límite de 32 por unidad.
R10. Un efecto periódico calcula su valor por tic al aplicarse y hace su primer tic al cumplirse el primer periodo; el número de tics es `duración / periodo`.
R11. Al morir se quitan todas las auras salvo las marcadas `persists_through_death`.
R12. Un jugador solo puede cancelar sus auras beneficiosas marcadas `cancellable`.
R13. La disipación quita auras del tipo indicado (Magia, Maldición, Veneno, Peste), de una en una, empezando por la más reciente, y solo beneficiosas de enemigos o perjudiciales de aliados.
R14. En JcJ, los controles siguen rendimientos decrecientes por categoría (100 %, 50 %, 25 %, inmune; reinicio a los 18 s) y ninguno dura más de 8 s sobre un jugador.
R15. `SLEEP` e `INCAPACITATE` se rompen con cualquier daño; `FEAR` y `ROOT` con daño acumulado igual o superior al 10 % de la salud máxima (salvo que el hechizo diga otra cosa).
R16. Una unidad aturdida, con miedo, dormida o incapacitada no puede moverse, atacar ni lanzar (salvo hechizos marcados "se puede usar controlado", como las raciales de librarse); inmovilizada no puede moverse; silenciada no puede lanzar hechizos (sí habilidades físicas); pacificada no puede atacar.
R17. Durante un `FEAR`, el servidor mueve a la unidad e ignora sus entradas de movimiento.
R18. `STEALTH` e `INVISIBILITY` hacen que el servidor no envíe la unidad a quien no la detecta (05, R24); se rompen según sus `aura_interrupt_flags`.
R19. Las auras de más de 30 s restantes que no sean de control ni de combate se guardan al desconectar con su tiempo restante y se restauran igual al volver.
R20. El servidor envía a cada cliente las auras visibles de las unidades que ve (todas las propias; de las demás, las no marcadas `hidden`) y cada cambio de aura una sola vez.
R21. Las habilidades raciales se tienen desde el nivel 1 y no comparten enfriamiento con las de clase.
R22. La disposición de la barra de acciones se guarda en el servidor; el servidor acepta en ella solo hechizos conocidos, objetos que el personaje tiene o macros vacías (v0.1: sin macros).
R23. Los textos (nombres, descripciones) de hechizos, talentos y auras viven en `spell_template_locale`, no en el código.

## Datos

### `world`
**`spell_template`**: PK `spell_id`.
| Campo | Notas |
|---|---|
| `spell_id`, `name_key`, `description_key`, `icon` | |
| `class_id`, `spell_family` | Clase dueña (0 = ninguna) y familia (para que los talentos modifiquen "todos los hechizos de Fuego del mago") |
| `school_mask` | Escuelas de 05 |
| `spell_level`, `max_level` | Escalado (R3) |
| `power_type`, `power_cost`, `power_cost_pct_base`, `health_cost_pct`, `secondary_cost` | Coste |
| `cast_time_ms`, `channel_ms` | 0 = instantáneo |
| `gcd_ms`, `gcd_category` | 0 = fuera del GCD |
| `cooldown_ms`, `category_id`, `category_cooldown_ms` | |
| `range_id`, `min_range`, `requires_behind`, `requires_stance`, `requires_stealth`, `requires_shield`, `requires_target_health_below_pct` | Requisitos |
| `target_type` | `SELF`, `ENEMY`, `ALLY`, `ANY_UNIT`, `POINT`, `DEAD_ALLY` |
| `projectile_speed` | Casillas/s; 0 = instantáneo |
| `interrupt_flags` | `ON_MOVE`, `ON_PUSHBACK`, `ON_INTERRUPT` |
| `attributes` | Máscara: `PASSIVE`, `HIDDEN`, `CANCELLABLE`, `NOT_IN_COMBAT`, `USABLE_WHILE_CONTROLLED`, `CAST_WHILE_MOVING`, `NO_PUSHBACK`, `IGNORE_ARMOR`, `PERSISTS_THROUGH_DEATH`, `NEGATIVE`, `BREAKS_STEALTH`, `PHYSICAL`, `ITEM`, `SITTING` |
| `dispel_type` | `NONE`, `MAGIC`, `CURSE`, `POISON`, `PLAGUE` |
| `mechanic` | `STUN`, `ROOT`, `FEAR`, `INCAPACITATE`, `SILENCE`, `SLOW`… (inmunidades y rendimientos decrecientes) |
| `duration_ms`, `max_stacks`, `exclusive_group`, `aura_interrupt_flags` | Para los que aplican aura |
| `proc_flags`, `proc_chance_pct`, `proc_charges`, `proc_cooldown_ms` | Para los de activación |
| `threat_mult`, `threat_flat` | |
| `min_game_version` | Para no cargar lo de versiones futuras |

**`spell_effect`**: PK (`spell_id`, `effect_index` 0-2).
| Campo | Notas |
|---|---|
| `effect_type` | Lista de "Efectos" |
| `aura_type` | Si es `APPLY_AURA` |
| `base_points`, `die_sides`, `points_per_level` | R3 |
| `ap_coef`, `sp_coef` | Coeficientes de PA y PH |
| `period_ms` | Periódicos |
| `target` | `TARGET`, `CASTER`, `AREA_AROUND_CASTER`, `AREA_AROUND_TARGET`, `AREA_AT_POINT`, `CONE`, `PARTY_IN_RADIUS`, `CHAIN` |
| `radius`, `chain_targets`, `max_targets` | Área (casillas, decimales) |
| `misc_value` | Estadística, escuela, mecánica o recurso según el tipo |
| `trigger_spell_id` | Para `TRIGGER_SPELL` y activaciones |

**`spell_template_locale`**: `spell_id`, `locale`, `name`, `description`.

**`npc_trainer_spell`**: PK (`trainer_id`, `spell_id`); `cost_copper`, `required_level`, `required_spell_id`. (El PNJ entrenador apunta a su `trainer_id` desde `creature_template`, 08; si esa lista no existe, el servidor no arranca.)

**`spell_learn_on_create`**: `class_id`, `race_id` (0 = todas), `spell_id`. (Habilidades de nivel 1 y raciales.)

**`talent_template`**: PK (`class_id`, `row`, `column`); `spell_id`, `unlock_level` (5…30).

**`diminishing_return_config`**: `mechanic`, `category`, `reset_ms` (18.000), `pvp_max_duration_ms` (8.000).

### `characters`
**`character_spell`**: PK (`character_guid`, `spell_id`); `learned_at`, `source` (`TRAINER`, `CREATE`, `QUEST`, `ITEM`).

**`character_talent`**: PK (`character_guid`, `row`); `column`, `chosen_at`.

**`character_aura`**: PK (`character_guid`, `caster_guid`, `spell_id`); `stacks`, `remaining_ms`, `amount_per_effect` (los valores calculados al aplicar), `applied_at`.

**`character_cooldown`**: PK (`character_guid`, `kind`, `id`); `kind` es `SPELL` o `CATEGORY` (la espera compartida, como la de las pociones) y `ready_at`, la hora real a la que acaba. Solo los que duran más de 30 s (05, decisión 20). Al entrar, el cliente los recibe en `SMSG_SPELLBOOK`; los compartidos, uno por cada hechizo de la categoría.

**`character_action`**: PK (`character_guid`, `button` 0-47); `action_type` (`SPELL`, `ITEM`), `action_id`.

En **`characters`**: `talent_changed_at` (para los 30 s).

## Mensajes cliente-servidor

| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `SMSG_INITIAL_SPELLS` | servidor → cliente | `in_world` | Hechizos conocidos, enfriamientos activos | — (al entrar) |
| `CMSG_TRAINER_LIST` | cliente → servidor | `in_world` | `npc_guid` | El PNJ existe, es entrenador de la clase del personaje o de todas, está a alcance de interacción (08) y vivo; límite 2 por segundo |
| `SMSG_TRAINER_LIST` | servidor → cliente | — | Lista de `spell_id`, `cost`, `required_level`, estado (aprendible, nivel insuficiente, ya conocido) | — |
| `CMSG_TRAINER_BUY_SPELL` | cliente → servidor | `in_world` | `npc_guid`, `spell_id` | Lo del listado + R5, en una transacción (moneda y `character_spell`) |
| `SMSG_TRAINER_BUY_RESULT` | servidor → cliente | — | `spell_id`, `result` (`OK`, `NOT_ENOUGH_MONEY`, `LEVEL_TOO_LOW`, `ALREADY_KNOWN`, `NOT_AVAILABLE`) | — |
| `SMSG_LEARNED_SPELL` / `SMSG_REMOVED_SPELL` | servidor → cliente | — | `spell_id` | — |
| `CMSG_LEARN_TALENT` | cliente → servidor | `in_world` | `row`, `column` | R7 y R8 |
| `SMSG_TALENTS_INFO` | servidor → cliente | — | Filas desbloqueadas, elección de cada fila, `next_change_allowed_at` | — |
| `CMSG_CANCEL_AURA` | cliente → servidor | `in_world` | `spell_id` | El aura existe sobre el propio personaje y es beneficiosa y `cancellable` (R12) |
| `SMSG_AURA_UPDATE` | servidor → cliente | — | `unit_guid`, `slot`, `spell_id`, `caster_guid`, `stacks`, `duration_ms`, `remaining_ms`, `flags` (o borrado del hueco) | — (R20) |
| `SMSG_AURA_UPDATE_ALL` | servidor → cliente | — | Todas las auras visibles de una unidad | — (al entrar en visión) |
| `SMSG_PERIODIC_AURA_LOG` | servidor → cliente | — | `target_guid`, `caster_guid`, `spell_id`, `aura_type`, `amount`, `overkill/overheal`, `absorbed`, `resisted`, `crit` | — |
| `SMSG_DISPEL_LOG` | servidor → cliente | — | `caster_guid`, `target_guid`, `dispel_spell_id`, lista de `spell_id` quitados | — |
| `CMSG_SET_ACTION_BUTTON` | cliente → servidor | `in_world` | `button`, `action_type`, `action_id` | Botón 0-47; hechizo conocido u objeto que tiene; límite 20 por segundo |
| `SMSG_ACTION_BUTTONS` | servidor → cliente | — | Los 48 botones | — (al entrar) |

El lanzamiento usa `CMSG_CAST_SPELL` de [05](05-combate.md).

## Reglas de autoridad y anti-trampas
- **Hechizos que no se conocen:** el servidor comprueba `character_spell` (y talentos, raza, postura, objeto) en cada lanzamiento; un `spell_id` de otra clase o de criatura se rechaza con `NOT_KNOWN` y se cuenta.
- **Duraciones, valores y tics** los calcula el servidor. El cliente solo dibuja la cuenta atrás que le manda el servidor.
- **Cancelar perjuicios:** solo se cancelan auras propias beneficiosas y cancelables (R12).
- **Abuso de cambio de talentos** en mitad de un combate o antes de cada pelea: solo en zona de descanso y fuera de combate, con 30 s de espera (R8).
- **Encadenar controles en JcJ:** rendimientos decrecientes y tope de 8 s (R14).
- **Entrenador a distancia o de otra clase:** comprobación de alcance de interacción, clase y nivel (R5); compra en transacción para que no se pueda pagar dos veces ni aprender sin pagar.
- **Barra de acciones con hechizos ajenos:** el servidor valida cada botón (R22); aun así, una barra manipulada no permite lanzar nada (R4).
- **Sigilo:** el servidor no envía unidades no detectadas; un cliente modificado no puede "ver" pícaros ocultos.

## Observabilidad
- `spell.learned`: `character_id`, `spell_id`, `source`, `cost`.
- `talent.changed`: `character_id`, `class`, `row`, `from`, `to`.
- `aura.limit_reached` (aviso): `unit_id`, `spell_id` desplazado.
- `content.spell_invalid` (error al arrancar): `spell_id`, `problem`.
- `spell.not_known_attempt`: `character_id`, `spell_id` (señal de cliente modificado).
- Métricas: `spell_cast_total{class,spell_id}` (para saber qué se usa y qué sobra), `talent_pick_ratio{class,row,column}` (si una opción supera el 70 % en su fila, está desequilibrada), `aura_active_count` por mapa, `aura_tick_duration_us`, `dr_immune_total{category}`, `dispel_total{dispel_type}`.

## Casos de prueba
1. Personaje nuevo de cada clase: conoce exactamente las habilidades de nivel 1 de su clase y su racial.
2. Escalado: Saeta ígnea con `base 20`, `por_nivel 3`, `nivel_hechizo 1`, `nivel_max 30` lanzada a nivel 10: `20 + 27 = 47` (+ dado + PH × coef).
3. Comprar en el entrenador sin moneda: `NOT_ENOUGH_MONEY`, ni moneda ni hechizo cambian. Con moneda: ambos cambian en la misma transacción.
4. Comprar una habilidad de nivel 11 a nivel 10: `LEVEL_TOO_LOW`.
5. Lanzar un `spell_id` de otra clase con un cliente modificado: `NOT_KNOWN` y evento `spell.not_known_attempt`.
6. Talento de la fila de nivel 15 a nivel 14: rechazado. Cambiar un talento fuera de zona de descanso o en combate: rechazado. Dos cambios en 10 s: el segundo, rechazado.
7. Al cambiar del talento "Último bastión" a otro con el aura activa: el aura desaparece en el mismo tic.
8. Tormento (18 s, periodo 3 s): exactamente 6 tics; el primero a los 3 s. Refrescarlo a los 10 s: el tic de los 12 s no se pierde y la duración vuelve a 18 s.
9. Dos sacerdotes aplican Tormento al mismo objetivo: conviven los dos.
10. Dos bufos del grupo exclusivo "aguante" de distinta fuerza: solo actúa el más fuerte; el débil se rechaza si llega después.
11. Aura con `max_stacks = 3`: cuatro aplicaciones dejan 3 acumulaciones con la duración refrescada.
12. Unidad con 32 auras recibe una nueva: sustituye a la no de control más antigua de otro lanzador.
13. Sueño roto por 1 de daño; miedo sobre una unidad de 1.000 de salud se rompe al acumular 100 de daño.
14. Rendimientos decrecientes: tres aturdimientos de 4 s en 10 s sobre un jugador: 4 s, 2 s, 1 s; el cuarto, inmune. A los 18 s sin aturdimientos, vuelve a 4 s. Contra una criatura normal: siempre 4 s.
15. Control de 15 s sobre un jugador: dura 8 s.
16. Morir con un bufo normal y con "Debilidad del retorno": el bufo se va; la debilidad se mantiene (`persists_through_death`).
17. Desconectar con un bufo de 20 min al que le quedan 12 min: al volver, quedan 12 min. Un aturdimiento no se guarda.
18. Cancelar un perjuicio propio con `CMSG_CANCEL_AURA`: rechazado.
19. Purificar sobre un aliado con dos perjuicios de Magia: quita el más reciente.
20. Pícaro en sigilo cerca de otro jugador sin detección: el otro cliente no recibe la unidad; al atacar, el sigilo se rompe y la unidad aparece.
21. Racial humana durante un aturdimiento: se puede usar (`USABLE_WHILE_CONTROLLED`) y quita el aturdimiento.
22. Hechizo con `TRIGGER_SPELL` en ciclo (A dispara B, B dispara A): el servidor no arranca (R2).
23. Botón de la barra con un hechizo desconocido: rechazado.

## Implementación v0.1 (decisiones)

Código en `server/src/game/systems/s06_spells/`; documento ODD en [`odd/tasks/sistema-06-spells.md`](../../odd/tasks/sistema-06-spells.md).

- **Datos en JSON, no en tablas de `world`:** `server/data/s06_spells/spells/*.json` (un archivo por clase y otro de raciales; cada hechizo con sus efectos dentro y los talentos de la clase), `trainers.json` (`npc_trainer_spell`) y `texts_es.json` (`spell_template_locale`). Los nombres de efectos, auras, escuelas y atributos van en texto (`"SCHOOL_DAMAGE"`, `"VEIL"`…). `learn_on_create` sustituye a la tabla `spell_learn_on_create`. Al arrancar se valida todo (R2) y cualquier problema impide arrancar.
- **Identificadores:** clase × 1000 + n (Guerrero 1001…, Monje 10001…); talentos clase × 1000 + 500 + fila × 10 + columna; hechizos auxiliares clase × 1000 + 900 + n; raciales 20000 + raza. Clases 1-10 y razas 1-8 en el orden de `02-personajes.md`.
- **Efecto y aura nuevos:** `DISPEL_MECHANIC` (quita auras por mecánica: raciales de librarse) y `DUMMY` (aura marcador sin efecto propio: Alma agotada, Buen precio). Atributo nuevo `PHYSICAL` (el silencio no la bloquea).
- **Un solo instructor de armas por aldea**, en vez de uno por clase como en WoW: en `trainers.json`, un entrenador con `class_id: 0` y sin `spells` (104 en el Sello, 114 en el Velo) enseña a cada uno la lista de su clase (las de 1 a 10). Al arrancar se comprueba que ninguna lista de clase está vacía y que, si hay un entrenador así, todas las clases con hechizos tienen la suya.
- **El entrenador** es el `trainer_id` de `CreatureInfo` (08); solo atiende a quien `ICreatures::can_interact` permite (08, R18: vivo, de su facción o neutral y a 4 casillas como mucho), también al pedir la lista o comprar sin pasar por el menú. Moneda y hechizo cambian juntos en memoria y llegan a la base de datos en el mismo guardado (una transacción del `CharacterStore`).
- **Coeficientes:** mientras 05 no exponga PA y PH, `ap_coef` multiplica la Fuerza y `sp_coef` el Intelecto del lanzador. La Ventaja y el Temple se guardan en 06 hasta que 03 los exponga en `IUnitStats` (tras la mezcla, pasar a `modify_secondary_power`).
- **Escudos y daño:** `ICombat::deal_damage` debe llamar a `ISpells::absorb_damage` tras la mitigación; sin 05, 06 aplica escudos y salud él mismo. El daño rompe sueño e incapacitación, y miedo y raíz al llegar al 10 % de la salud máxima, escuchando `DamageDealt`.
- **Criatura que evade (08, R11):** un hechizo dañino contra ella da `SPELL_FAILED_IMMUNE`, también si empezó a evadir durante el lanzamiento. Los de área la dejan fuera. Al empezar a evadir pierde las auras dañinas que llevaba, así que los daños periódicos no la matan ni la siguen a casa.
- **Inmunidad a los controles (08, R16):** se decide en un solo sitio, `Spells::immune_mechanics(unidad)`, que `resists_aura` consulta al validar el lanzamiento y en `add_aura`, por donde pasan todas las auras. Un aura con un control al que es inmune no se pone. Si solo sobra la ralentización, se pone lo demás. Un hechizo que no hace nada más da `SPELL_FAILED_IMMUNE` antes de empezar, sin coste. Cuenta el efecto del aura, no el campo `mechanic`. Lo que se lanza uno a sí mismo se pone siempre. Métrica `spells.control_immune`.
- **Empujones (`EntityMoved` con `carried`, 08 y 21):** no cancelan un lanzamiento; andar, sí.
- **Hechizo hostil sin daño contra una criatura:** suma 0 de amenaza a su lanzador (`ICombat::add_threat`), así que los dos entran en combate y la criatura reacciona (08), aunque el aura no llegue a ponerse.
- **Rendimientos decrecientes:** solo si lanzador y objetivo son jugadores; el tope de 8 s se aplica a cualquier control sobre un jugador.
- **Talentos:** la espera de 30 s cuenta desde el último cambio o elección y no se guarda al desconectar (`talent_changed_at` vive en memoria). Las opciones pasivas se aplican como auras permanentes; las activas aparecen en el libro.
- **Opcodes:** `SMSG_SPELLBOOK` hace de `SMSG_INITIAL_SPELLS` y de `SMSG_LEARNED_SPELL` (se reenvía entero); `SMSG_TALENTS` hace de `SMSG_TALENTS_INFO` con un `result`; `SMSG_SPELL_FAILED` sustituye a `SMSG_CAST_RESULT` e `SMSG_SPELL_INTERRUPTED` de 05; `SMSG_COOLDOWN` a `SMSG_COOLDOWN_START`.
- **Fuera de la v0.1:** canalizaciones (Drenar vida es un aura de 5 s), retroceso del lanzamiento, cola de 400 ms, trampas, tótems como unidades (son auras de grupo), posturas y formas, sigilo filtrado en la red (lo hace 21 con `control_flags`), barra de acciones (`character_action`, `CMSG_SET_ACTION_BUTTON`), `SMSG_PERIODIC_AURA_LOG`, `SMSG_DISPEL_LOG` y las habilidades de nivel 21 o más.

## Preguntas abiertas
1. **Talentos al estilo Mists of Pandaria (6 filas × 3 opciones)** en lugar del árbol de puntos de la WoW clásica que imitan los emuladores. ¿Se acepta? Es la decisión que más se aparta de "imitar Wrath".
2. **Cambiar talentos gratis** en zona de descanso o con coste creciente en moneda (sumidero de economía, como la WoW clásica)?
3. **Buen precio (goblins)** es "activa" en `razas.md` pero su efecto es de precios, que suena a pasiva, y la pasiva ya es "+5 % al vender". Se propone: activa de 10 minutos con un 10 % mejor de precios y enfriamiento de 1 hora. ¿Se acepta o se replantea (por ejemplo, una activa de combate como el resto)?
4. **Contenido de las 10 clases:** esta spec deja la lista de partida de habilidades y los talentos de dos clases. ¿Se hace un documento de contenido por clase (`docs/contenido/clases/`) o se escribe directamente en datos?
5. **Mascotas y ayudantes** (cazador y brujo): ¿entran en la v0.2 con su propia spec? El ayudante del brujo que "recolecta por él" (`idea.md`) toca también la economía y la energía de recolección.
6. **Nombres:** los nombres de habilidades de esta spec son propuestas. ¿Los revisa la persona o se dejan como están?

## Fuentes
- [AzerothCore wiki: `spell_dbc`](https://www.azerothcore.org/wiki/spell_dbc)
- [AzerothCore Eluna: `Unit:GetPowerType`](https://www.azerothcore.org/pages/eluna/Unit/GetPowerType.html)
- [Warcraft Wiki: Global cooldown](https://warcraft.wiki.gg/wiki/Global_cooldown)
- [Warcraft Wiki: Talent](https://warcraft.wiki.gg/wiki/Talent)
- [Warcraft Wiki: Talent point](https://warcraft.wiki.gg/wiki/Talent_point)
- [WoWWiki (Fandom): Talent](https://wowwiki.fandom.com/el/wiki/Talent)
- [Warcraft Wiki: Threat (provocaciones y reducción de amenaza)](https://warcraft.wiki.gg/wiki/Threat)
- [Warcraft Wiki: Attack table](https://warcraft.wiki.gg/wiki/Attack_table)
- [Warcraft Wiki: Resurrection sickness](https://warcraft.wiki.gg/wiki/Resurrection_sickness)
