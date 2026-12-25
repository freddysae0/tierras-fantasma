# Las ocho mazmorras

Diseño de cada mazmorra: qué se siente, por dónde se pasa y cómo pelea cada jefe. La trama está en [`../lore/historia.md`](../lore/historia.md); las normas de las copias (grupo, reaparición, botín), en el sistema 25 de [`../sistemas/`](../sistemas/); el formato de los guiones, en `server/data/s08_creatures/scripts/README.md`.

## Reglas comunes

1. **Una idea por mazmorra, enseñada tres veces.** El camino la enseña sin peligro, el primer jefe la usa sola, el segundo la mezcla con otra cosa y el tercero le da la vuelta.
2. **Se lee en pantalla.** Todo golpe grande tiene aviso en el suelo de 1,5 s o más y un grito del jefe la primera vez. Quien muere sabe por qué.
3. **Se puede con una sola persona.** Nada exige dos jugadores a la vez, ni un tanque o un sanador. En solitario salen menos esbirros y el área avisada nunca cubre toda la sala.
4. **15-25 minutos.** De 5 a 7 salas y de 20 a 35 enemigos además de los jefes. Los grupos son de 2 a 4.
5. **Sitio para respirar.** Antes de cada jefe hay un hueco sin enemigos donde se ve la sala.
6. **Una sala que no hace falta.** Cada mazmorra esconde un rincón opcional con un enemigo raro, un cofre o una historia.
7. **Tres jefes, tres siluetas.** Se distinguen a primera vista entre ellos y de sus esbirros.
8. **El daño que no se esquiva es flojo; el que se avisa, duele**: del 25 % al 45 % de la salud máxima (`damage_pct`). Nunca mata de un golpe a quien está entero.
9. **La furia llega tarde**: a los 6 minutos, para que nadie se quede atascado, no para meter prisa.
10. **Botín:** cada jefe da un objeto raro seguro entre 4-6 propios. El tercero, además, un 15 % de épico (en la 8, uno épico seguro).

## 1. La Nao sin Tripulación (10-14)
**Se siente:** un barco encallado en la arena que cruje como si navegara. Fuera hay playa; dentro, temporal.
**Idea: la inclinación.** La cubierta se vence hacia una banda y arrastra. Se anda en contra o se usa a favor.
**Recorrido:** el boquete del casco → bodega de lastre (ratas, agua hasta el tobillo) → sollado de las hamacas (ahogados que duermen: se pueden rodear) → pañol → escala → cubierta → castillo de popa. **Rincón:** la despensa cerrada, con la niña que no subió: solo su muñeca y una carta.

| Jefe | Pelea |
|---|---|
| **El Contramaestre Hinchado** (bodega) | Al 100 %: escupe agua en círculos sobre cada uno. Cada 20 s, "¡Escora!": empuja 4 s a una banda donde los barriles sueltos hacen daño. Al 40 %, revienta: anillo grande con hueco seguro pegado a él, y sigue, flaco y más rápido |
| **Las Tres Ratas del Pañol** (pañol) | Tres a la vez, con salud propia. La Gorda carga en línea, la Flaca llama ratas pequeñas, la Tuerta escupe a distancia. Cuando muere una, las otras aprenden su truco. El orden lo eliges tú |
| **El Piloto que No Soltó el Timón** (popa) | No se mueve del timón. Fase 1: gira el barco; el empuje cambia de dirección cada 12 s y las olas (líneas) barren la cubierta. Fase 2 (60 %): tres ahogados le sujetan y es invulnerable. Fase 3 (30 %): "¡Tierra!": empuje y olas juntos, siempre con una franja libre |

**Se encuentra:** el cuaderno de a bordo y el primer trozo de la Carta.

## 2. La Veta que Respira (18-22)
**Se siente:** una mina que es una garganta. Las antorchas se inclinan antes de cada bocanada.
**Idea: la respiración.** La mina inspira (atrae hacia el fondo) y espira grisú (daño fuera de los nichos). Al ritmo de una respiración dormida.
**Recorrido:** bocamina → galería de las jaulas (los canarios callan un segundo antes del gas) → cruce de vagonetas → vetas azules (cobolds) → cámara de las cicatrices de plata → el pulmón. **Rincón:** la galería tapiada: un minero que sigue picando y no sabe que lo dejaron dentro.

| Jefe | Pelea |
|---|---|
| **El Capataz Grisú** (cruce) | Un hombre de gas con casco. Exhala cada 22 s: hay que meterse en uno de los cuatro nichos (`safe`). Entre medias, chispazos en línea. Al 50 %, solo quedan dos nichos |
| **La Reina Cobalto** (vetas) | Cobold enorme en un trono de mineral. Se protege tras un escudo mientras vivan sus picadores. Clava cristales que se quedan en el suelo hasta el final: la sala se estrecha donde decidas llevarla |
| **El Pulmón de Plata** (fondo) | Está quieto: es la sala. Inspira (atrae al centro, donde hay un anillo de daño) y espira (daño menos en los nichos). Dos parásitos de plata salen en cada ciclo. Al 25 %, tose: respiraciones cortas y seguidas. No muere: se cura, y el gas se vuelve aire |

**Se encuentra:** el sello clavado en el pulmón. Sacarlo lo cura.

## 3. El Scriptorium Sumergido (26-30)
**Se siente:** una biblioteca bajo la marea, seca por dentro y en silencio. Las sombras de los peces pasan por el suelo.
**Idea: lo dibujado se pisa, lo borrado no.** La tinta se come el suelo a trozos y no vuelve.
**Recorrido:** la escalera de coral → sala de copistas (monjes de tinta que escriben sin mirar) → el índice de islas → el raspadero → capilla → la mesa del mapa. **Rincón:** el estante de los perdones, con cartas de quienes borraron y no durmieron más.

| Jefe | Pelea |
|---|---|
| **El Hermano Tintero** (copistas) | Un monje con el hábito lleno de tinta. Deja charcos bajo sus víctimas que duran toda la pelea. Vuelca el tintero en cono. Se aprende a colocar los charcos en los bordes |
| **La Errata** (índice) | Un error que se ha vuelto criatura. Cambia de forma cada 25 s: araña (persigue), pluma (líneas en cruz que giran) y mancha (se divide en tres). Lo que dice sale mal escrito |
| **El Prior del Raspador** (mesa) | Raspa el suelo por casillas, de fuera adentro, siguiendo el dibujo de una isla. Al 60 %, "Esta también sobraba": borra la mitad de la sala, avisada con 3 s. Al 30 %, solo queda pisable la isla del centro, y él se queda sin sitio donde borrar. Se escapa: queda su hábito vacío |

**Se encuentra:** el libro de las tierras borradas, con fechas y firmas.

## 4. El Vientre de Jasconius (34-38)
**Se siente:** caliente, vivo y triste. Es una ballena vieja, no un monstruo.
**Idea: el latido y la marea.** Cada latido empuja desde el centro; la marea ácida sube y baja, y deja islas de hueso.
**Recorrido:** la lengua (playa de pecios) → garganta con costillas → **la aldea de dentro** (sin enemigos: siete vecinos, un huerto, una posada) → estómago (marea) → cámara del corazón. **Rincón:** la barca de san Brandán, con el diario de la misa que dieron sobre el lomo.

| Jefe | Pelea |
|---|---|
| **El Percebe Rey** (garganta) | Pegado a la roca con siete percebes. Lanza chorros en línea que empujan. Se cierra (escudo) hasta que caen sus percebes pequeños |
| **Los Náufragos de san Brandán** (estómago) | Tres monjes muertos que creen que sigue siendo domingo. La marea sube por oleadas (`ping_pong`) y solo quedan secas las islas de hueso. Uno cura, otro toca la campana (anillos), otro bendice el suelo: su círculo de luz hace daño a los suyos también |
| **El Corazón Cansado** (corazón) | No es el enemigo: lo es la costra de Blanco que lo ahoga. Late cada 6 s (empuje); cada fase, más despacio, y al 20 % se para 8 s: silencio total, y el Blanco golpea la sala entera menos lo que hay pegado al corazón. Hay que refugiarse junto a él. Después late otra vez |

**Se encuentra:** la aldea, y una carta de Violante de hace un mes.

## 5. La Danza Macabra (42-46)
**Se siente:** una iglesia abierta de noche y música de rabel. Los muertos bailan bien.
**Idea: el compás.** Las losas seguras cambian cada compás. El patrón se repite: se aprende bailando.
**Recorrido:** cementerio → pórtico pintado (el mural se mueve) → cripta de los oficios (panadero, obispo, usurera, niño: cada uno baila a su manera) → claustro → la nave. **Rincón:** el músico que se cansó y quiere tocar otra cosa.

| Jefe | Pelea |
|---|---|
| **El Emperador y el Mendigo** (cripta) | Dos bailarines unidos: comparten el paso, no la salud. Si uno muere, el otro aguanta 20 s de luto furioso. El Emperador pega fuerte y lento; el Mendigo pone cepos en el suelo. Cada 20 s cambian de papel |
| **La Tarasca de Feria** (claustro) | Una bestia de cartón y ruedas con demasiadas patas. Embiste en línea y deja fuego. Al 50 % se le cae el disfraz: dentro hay seis porteadores, y se pelea con ellos |
| **La Muerte, que Pierde el Compás** (nave) | Losas seguras al compás, despacio. Al 70 %, más rápido; al 40 % se equivoca de paso (el patrón va al revés y lo dice: "Perdón. Otra vez."). No se la mata: al 5 % para la música, se sienta y te enseña su lista |

**Se encuentra:** la lista de la Muerte, con renglones en blanco.

## 6. El Reloj de Mayda (48-52)
**Se siente:** latón, vapor y segundos. Se oye el tictac desde la entrada, y se acelera.
**Idea: las agujas y las campanadas.** Las agujas barren la sala; cada campanada cambia una regla.
**Recorrido:** la puerta de las XII → engranajes que cruzan el pasillo → taller de los relojeros repetidos (el mismo hombre a tres edades) → carrillón → esfera. **Rincón:** el cuarto donde siempre son las cuatro y cuarto: quien entra se cura y oye una conversación que aún no ha tenido.

| Jefe | Pelea |
|---|---|
| **El Gallo de Bronce** (engranajes) | Canta (cono enorme, avisado), picotea a quien está lejos y pone huevos que se abren en polluelos de cuerda si no se rompen a tiempo |
| **Las Doce Campanadas** (carrillón) | Una campana con doce golpes. Cada 15 s suena una y manda una regla: fuego desde fuera, empuje, sombras, líneas en cruz… A la que hace doce, se queda muda y vulnerable 20 s |
| **El Relojero de Sí Mismo** (esfera) | De viejo, joven y niño, en ese orden. Viejo: dos agujas lentas. Joven (66 %): tres, y la minutera cambia de sentido. Niño (33 %): se para el tiempo (aviso largo, solo es seguro el rastro que deja la aguja) y pide que no lo dejes volver a empezar |

**Se encuentra:** la cuenta atrás, y que se puede retrasar.

## 7. La Séptima Ciudad (54-58)
**Se siente:** una ciudad perfecta sin nadie. Mesas puestas, velas encendidas, ninguna sombra.
**Idea: los tratos.** Cada obispo quita un pecado y deja otro: una regla que te acompaña toda la pelea, buena y mala a la vez.
**Recorrido:** puerta sin guardia → avenida de los cojos curados → refectorio → casas del cabildo → catedral. **Rincón:** el archivo de lo confesado: alguien ha tachado tu nombre.

| Jefe | Pelea |
|---|---|
| **El Obispo de la Gula y el Hambre** (refectorio) | Pone la mesa: círculos de comida que curan a quien esté dentro (a él también) y que se pudren a los 6 s. Cuando tiene hambre, atrae a todos hacia su boca (`toward`) y hay que alejarse |
| **Los Cuatro Mitrados** (cabildo) | Ira, Envidia, Pereza y Avaricia, uno por esquina. Solo uno es vulnerable cada vez; los otros aplican su regla desde su sitio (fuego, copias, charcos que frenan, suelo que quema si te quedas quieto). A los 20 s, turno del siguiente |
| **El Obispo que Olvidó su Pecado** (catedral) | Al principio no hace nada malo: cura, bendice, pregunta tu nombre. Con cada fase recuerda un poco. Al 50 % se borran los bancos y el suelo del fondo; al 20 % se acuerda (soberbia): la catedral entera es área menos el sitio donde se arrodilló. Muere pidiendo que lo escriban |

**Se encuentra:** el trato con el Blanco, y cómo se rompe.

## 8. El Corazón del Velo (60)
**Se siente:** la misma sala vista dos veces. De este lado, un taller de Mallorca con la ventana abierta; del otro, el mar en blanco.
**Idea: los dos lados.** La sala cambia de mundo cada 20 s: lo que en uno es suelo, en el otro es Blanco.
**Recorrido:** la costura (un puente que se dibuja al andar) → el taller de Violante → la sala de los nombres → la Carta. **Rincón:** la habitación de Blanca, con sus primeros dibujos.

| Jefe | Pelea |
|---|---|
| **El Prior, Raspado** (taller) | Lo que queda de él. Sus casillas borradas de la mazmorra 3, pero vuelven a dibujarse al cambiar de lado: hay que esperar en el borde correcto |
| **Los Nombres Perdidos** (nombres) | Ocho sombras, una por raza, que salen de dos en dos. Cada pareja usa el truco de su pueblo. Al caer, su nombre se queda escrito en el suelo y ese trozo pasa a ser seguro para lo que viene |
| **Violante y el Blanco** (Carta) | Fase 1: Violante sostiene el mapa y el Blanco habla con su voz; los dos lados se turnan. Fase 2 (65 %): el Blanco la suelta y ataca él: un borde recto que avanza. Fase 3 (35 %): todas las ideas, una por turno: escora, respiración, tinta, latido, compás, agujas. Fase 4 (10 %): no queda suelo salvo los ocho nombres; el Blanco se deshace mientras cada pueblo firma |

**Se encuentra:** el final. No se cierra ni se abre: se cose.

## Cómo han quedado al construirlas

Los datos mandan (`server/data/s25_dungeons/` y `s08_creatures/scripts/`). Aquí está lo que cambió frente al diseño de arriba y por qué.

| Mazmorra | Cambio |
|---|---|
| 1 · La Nao | Las tres ratas las manda la Tuerta, que es inmune mientras vivan las otras dos: solo se elige el orden de esas dos. En la última fase del Piloto, el empuje va a lo largo de las franjas para no meterte en una ola. El agua del Contramaestre quita un 30 %, no un 25 %: antes se le podía ganar sin esquivar. |
| 2 · La Veta | Los nichos seguros del Capataz se alternan en diagonal. Con el escudo, la Reina recibe el 10 % del daño, no cero. El Pulmón muere como cualquier criatura (la misión pide su muerte); que se cura lo cuenta su frase. Sus nichos miden 3,2 casillas de radio y avisan con 7 s (6,7 s al toser): están a 17 casillas del centro y andando no daba tiempo. |
| 3 · El Scriptorium | Cada charco del Tintero cae bajo un jugador al azar, no bajo todos. La Errata cambia de dibujo en cada fase (araña, pluma, borrón y pluma rota), solo en el cliente. El borrado de media sala avisa con 4 s. |
| 4 · Jasconius | El Percebe Rey también atrae, para enseñar a andar contra el empuje. La luz de Barinto no daña a los suyos; el abad recibe la mitad de daño mientras viva un hermano. El Corazón tiene un primer silencio, más flojo, al 60 %. |
| 5 · La Danza | El Emperador no baja del 55 % mientras viva el Mendigo, y el luto salta al 40 %. La Tarasca pierde a sus porteadores al 50 % y vuelve al 45 %. La Muerte muere para el motor; su frase aclara que no la has matado. |
| 6 · El Reloj | El Gallo «amanece» al 50 % y enseña a esquivar las agujas. Las campanadas suenan cada 9 s, no cada 15, para que quepan las doce. |
| 7 · La Séptima Ciudad | La Gula no se cura con la comida del suelo. De los Cuatro Mitrados manda la Avaricia, que hereda el golpe de cada uno que cae. |
| 8 · El Corazón | Las fases de la última pelea empiezan al 75 %, 48 % y 10 %, para que a una persona sola le dé tiempo a ver los turnos de las otras siete. |

**Cómo se ajustan los números.** `tf_dungeon_run` (`server/tools/dungeon_run/`) mete a personajes simulados en el servidor real, con los datos reales. Ven solo lo que manda el servidor, reaccionan tarde (0,5 s de media) y andan sin correr. Dice, por jefe, si se gana, cuánto dura y qué hizo daño. Ejemplo: `tf_dungeon_run --dungeon veta_que_respira --party solo --seeds 3`; con `--still 1` no esquivan. De esas peleas salen dos reglas: las criaturas que llama un jefe pegan poco y caen pronto, porque su daño no se puede esquivar; y lo que mata son las áreas avisadas.

El motor no permite leer objetos del decorado (cartas del estante de los perdones, diario de la barca): esas historias salen en los enemigos raros de los rincones y en sus objetos.
