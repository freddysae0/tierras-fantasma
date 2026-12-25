# Tierras Fantasma (título provisional)

Un MMO 2D hecho en **Godot** (descargable para escritorio; sin versión web, porque la red es ENet), construido en directo a lo largo del curso Software Engineer Senior 2027 y jugado por la comunidad del canal. Mundo medieval, historia real y mitología que resulta ser verdad, sobre un mundo enorme generado por semillas.

> **Original de principio a fin:** las mecánicas son las clásicas del género (dos facciones, batallas cada pocas horas, crafteo, profesiones, clases y razas genéricas), pero el mundo, la historia, los nombres y el arte son nuestros.

Otros títulos posibles: **Año del Velo**, **Anno 1347**, **Los Mapas Fantasma**.

---

## El lore

### Lo que dice la historia
En **1347** la peste negra llega a Europa. En cuatro años mata a una de cada tres personas. Los cronistas hablan de señales: cometas, nieblas que no se levantan, barcos que vuelven del Atlántico sin tripulación.

Durante siglos, los cartógrafos medievales dibujaron en el océano **islas que no existían**: San Borondón frente a Canarias, la Antilia o isla de las Siete Ciudades, Hy-Brasil al oeste de Irlanda, Thule en el norte. Los marinos juraban haberlas visto. Los mapas las borraban y volvían a aparecer.

### Lo que no cuentan los libros
No fue solo una plaga. Entre nuestro mundo y el **Otro Mundo**, el de los álfar nórdicos, los sídhe irlandeses y el Annwn galés, siempre hubo una frontera: **el Velo**. En 1347 el Velo se rasga.

Por las rasgaduras vuelve todo lo que las leyendas contaban. Y en el Atlántico **emergen de verdad las islas de los mapas**, ahora como continentes enteros: las **Tierras Fantasma**. Los reinos de Castilla, Portugal, Aragón, Inglaterra o Francia mandan expediciones a reclamarlas. Pero allí no están solos.

### Cómo se encontraron las razas
Cada raza sale de una tradición real:

| Raza | De dónde viene (historia y leyenda real) | En Tierras Fantasma |
|---|---|---|
| **Humanos** | Los reinos europeos del siglo XIV | Colonos, caballeros y comerciantes que cruzan el Atlántico tras la peste |
| **Enanos** | Los kobolds de las minas de plata de Bohemia y el Harz (de ahí viene la palabra *cobalto*) | Mineros que abandonan las minas agotadas de Europa y buscan las vetas de las tierras nuevas |
| **Elfos** | Los álfar nórdicos y los Tuatha Dé Danann, que según la leyenda irlandesa se retiraron bajo las colinas | Vuelven por el Velo a las tierras que fueron suyas |
| **Gnomos** | Los espíritus de la tierra de la tradición alquimista | Alquimistas e ingenieros, obsesionados con estudiar el Velo |
| **Orcos** | Los *orcneas* que el poema anglosajón *Beowulf* cuenta entre los monstruos | Pueblos guerreros del Otro Mundo, liberados por las rasgaduras |
| **Trolls** | El folclore escandinavo, que los hacía de piedra al sol | Pueblo de las montañas y los fiordos del norte de las Tierras Fantasma |
| **Goblins** | El *gobelinus* que un cronista normando del siglo XII describió rondando Évreux | Buhoneros y contrabandistas entre los dos mundos |
| **No muertos** | Los aparecidos que las crónicas inglesas del siglo XII describen saliendo de sus tumbas, y los *draugr* nórdicos | Víctimas de la peste que el Velo devolvió. No eligieron volver |

### Las dos facciones
Ninguna es la mala. Las dos tienen razones.

| Facción | Razas | Qué quiere |
|---|---|---|
| **El Sello** | Humanos, Enanos, Elfos, Gnomos | **Cerrar el Velo** antes de que acabe con lo que queda de los reinos. Para ellos, cada rasgadura abierta es otra peste |
| **El Velo** | Orcos, Trolls, Goblins, No muertos | **Mantenerlo abierto.** Para ellos, el Otro Mundo es su casa, y cerrarlo sería borrarlos de la existencia |

Lo que se disputan son las **Brechas**: las rasgaduras del Velo repartidas por las Tierras Fantasma. Si el Sello controla una, la cierra y sus tierras se vuelven más seguras para sus colonos. Si la controla el Velo, la ensancha y su gente se hace más fuerte en esa región.

---

## El mundo: generado por semillas

El mundo es **enorme** y no se dibuja a mano: se genera a partir de una **semilla**, un número del que sale siempre exactamente el mismo mundo. **El servidor genera el terreno** y se lo envía al cliente por trozos cuando se acerca (una sola implementación del generador, validación del movimiento contra el terreno real y niebla de guerra de verdad; ver `docs/arquitectura/multijugador.md`). La base de datos solo guarda **lo que los jugadores cambian** (una mina agotada, un castillo conquistado).

### Cómo se genera, por capas
1. **Continentes:** ruido (simplex) con *domain warping* para costas irregulares. Cada continente lleva el nombre de una isla fantasma de los mapas medievales: **San Borondón**, **Antilia**, **Hy-Brasil**, **Thule**, **Frislanda**…
2. **Relieve, humedad y temperatura:** tres capas de ruido que, combinadas, dan los **biomas**: tundra, taiga, bosque templado, pantano, estepa, desierto, montaña, costa.
3. **Ríos:** siguen la pendiente desde las montañas hasta el mar.
4. **Regiones:** el territorio se divide en provincias (diagramas de Voronoi), cada una con su capital, aldeas, minas, bosques y, en algunas, una **Brecha**.
5. **Nombres:** generados con cadenas de Markov entrenadas con topónimos medievales reales de cada cultura (castellanos, gaélicos, nórdicos…), así cada región "suena" a algo.
6. **Recursos:** hierro, plata, piedra, madera, hierbas, repartidos según el bioma y el relieve.
7. **Facciones:** cada una empieza en un extremo del mundo, y las Brechas se colocan en la frontera para forzar el conflicto.

### Por trozos (chunks)
El mundo se divide en trozos de 64 × 64 casillas que se generan solo cuando alguien se acerca. Así puede ser tan grande como queramos (decenas de miles de casillas de lado) sin que el servidor genere ni guarde lo que nadie visita.

---

## Clases (10)

Los arquetipos clásicos del género. Como en WoW, cada raza solo puede ser de algunas clases, con su motivo en el lore (tabla completa en [`docs/lore/razas.md`](../lore/razas.md)); cada facción tiene acceso a las 10. Lo que hace cada una está pensado para las batallas por las Brechas.

| Clase | Papel | En batalla | Fuera de batalla |
|---|---|---|---|
| **Guerrero** | Ataque cuerpo a cuerpo | El ataque más alto | Resiste más en zonas peligrosas |
| **Paladín** | Defensa y curación | Mucha defensa; reduce las bajas de su bando | Puede bendecir equipo (más durabilidad) |
| **Cazador** | Ataque a distancia | Buen ataque sin exponerse tanto | Explora más rápido y encuentra zonas ocultas |
| **Pícaro** | Sabotaje | Antes de la campana, rebaja la defensa enemiga | Puede robar parte del botín al ganar |
| **Sacerdote** | Apoyo | Más experiencia y menos bajas para su grupo | Fabrica remedios y ungüentos |
| **Chamán** | Apoyo elemental | Refuerza la Brecha con tótems que suman defensa | Recupera energía más rápido en la naturaleza |
| **Mago** | Daño de área | Daña a varios defensores a la vez | Puede encantar objetos |
| **Brujo** | Desgaste | Debilita una Brecha enemiga durante varias batallas | Invoca un ayudante que recolecta por él |
| **Druida** | Híbrido | Elige antes de cada batalla si va de ataque o de defensa | Recolecta hierbas mejor que nadie |
| **Monje** | Equilibrio | Ataque y defensa medios, y nunca cae del todo | Su energía se recupera más rápido |

> Diez clases son muchas para equilibrar. Todas se resuelven con los mismos números (ataque, defensa y un efecto especial), así que se ajustan con los datos de cada batalla. La v0.1 puede salir con 4-5 y el resto llegar después.

## Razas y bonus

Bonus pequeños a propósito (5 %): la raza da personalidad, no decide quién gana. Cada raza tiene además una habilidad racial activa; su historia y sus clases están en [`docs/lore/razas.md`](../lore/razas.md).

| Raza | Facción | Bonus |
|---|---|---|
| Humanos | Sello | +5 % de experiencia |
| Enanos | Sello | +5 % de defensa en batalla |
| Elfos | Sello | +5 % de recolección de plantas |
| Gnomos | Sello | +5 % de éxito al fabricar |
| Orcos | Velo | +5 % de ataque en batalla |
| Trolls | Velo | +5 % de recuperación de energía |
| Goblins | Velo | +5 % al vender en el mercado |
| No muertos | Velo | +5 % de resistencia a las bajas |

## Profesiones

Como en WoW: **9 profesiones principales, de las que cada personaje elige 2**, y **3 secundarias que puede aprender cualquiera**. Todas son oficios reales del siglo XIV. Cada profesión sube de nivel con el uso y desbloquea recetas nuevas.

### Principales: recolección (3)

| Profesión | Qué obtiene | En la Edad Media |
|---|---|---|
| **Minería** | Hierro, cobre, estaño, plata, piedra, carbón y gemas en bruto | Las minas de plata de Bohemia y del Harz |
| **Herboristería** | Hierbas, setas, raíces, flores; en las Brechas, plantas del Otro Mundo | Los herbolarios de los monasterios |
| **Desuello** | Cueros, pieles y escamas de las criaturas cazadas | Curtidores y peleteros |

### Principales: fabricación (6)

| Profesión | Qué fabrica | Para quién | En la Edad Media |
|---|---|---|---|
| **Herrería** | Espadas, hachas, mazas, cotas de malla, armaduras de placas, escudos, herramientas | Guerreros, paladines | Gremio de herreros y armeros |
| **Marroquinería** | Armaduras de cuero, brigantinas, bolsas, carcajes, sillas de montar | Cazadores, pícaros, druidas, monjes, chamanes | Curtidores y talabarteros |
| **Sastrería** | Túnicas, capas, ropas de lino, lana y seda, bolsas de tela | Magos, sacerdotes, brujos | Tejedores; la seda llegaba por las rutas comerciales |
| **Alquimia** | Pociones, venenos, elixires, tinturas y **aceites para sellar o ensanchar Brechas** | Todos | Los alquimistas del siglo XIV |
| **Joyería** | Anillos, amuletos, broches; tallar y engarzar gemas en el equipo | Todos | Orfebres y plateros |
| **Escribanía** | Pergaminos de hechizos, mapas de zonas, sellos y glifos que mejoran habilidades | Todos | Copistas e iluminadores de los monasterios |
| **Ingeniería** | Máquinas de asedio para las batallas, trampas, cerraduras, catalejos y **pólvora** (muy rara) | Todos | En 1346, un año antes de la peste, se usaron cañones en la batalla de Crécy |

### Secundarias (todas, sin límite)

| Profesión | Qué da | En la Edad Media |
|---|---|---|
| **Cocina** | Comida con bonus temporales (más energía, más defensa…) | Cocinas de castillos y monasterios |
| **Pesca** | Pescado para cocinar, y algún hallazgo raro en el agua | Las pesquerías del Atlántico norte |
| **Primeros auxilios** | Vendas y ungüentos para curarse fuera de combate | Los barberos cirujanos |

### Cómo encajan entre sí

```
Minería ──► Herrería, Joyería, Ingeniería
Herboristería ──► Alquimia, Escribanía (tintas), Primeros auxilios
Desuello ──► Marroquinería, Escribanía (pergamino)
Sastrería ◄── tela que sueltan las criaturas humanoides
Pesca ──► Cocina
```

- **Ninguna clase puede fabricarlo todo**, y ninguna profesión de fabricación se basta sola: necesita materiales de otras. Obliga a comerciar y a cooperar dentro de la facción.
- **Cada tipo de armadura tiene su artesano:** placas (Herrería), cuero (Marroquinería) y tela (Sastrería), así que todas las clases dependen de alguien.
- **Las profesiones pesan en las batallas:** los aceites de Alquimia y las máquinas de asedio de Ingeniería suman ataque o defensa en las Brechas.
- Lo mágico del equipo viene de los encantamientos de los magos y de los glifos de la Escribanía, no de la tecnología. Todo lo demás es medieval de verdad: arcos largos, ballestas, cotas de malla, brigantinas, yelmos.

### Por versiones
- **v0.1:** Minería, Herboristería, Herrería y Alquimia (las 4 de partida).
- **v0.2:** Desuello, Marroquinería, Sastrería y las 3 secundarias.
- **v0.3:** Joyería, Escribanía e Ingeniería.

Cada profesión nueva puede ser un momento del curso: se construye con el agente siguiendo ODD (`docs/proceso/odd.md`).

## El ciclo de juego

**Entre batallas (6 horas):**
1. **Explorar** el mundo: cuanto más lejos de tu zona, más riesgo y mejor botín.
2. **Recolectar**, gastando **energía** que se recupera con el tiempo: quien juega 30 minutos al día puede competir con quien juega 8 horas.
3. **Fabricar** equipo y consumibles.
4. **Prepararte:** antes de la campana eliges **atacar** una Brecha enemiga o **defender** una de tu bando.

**La batalla (cada 6 horas):**
- El servidor resuelve todas las Brechas a la vez: suma ataque y defensa, aplica clases, equipo y bonus, más un poco de azar **con semilla** (cualquier batalla se puede volver a reproducir exactamente para investigar un bug o comprobar que no hubo trampa).
- Las Brechas con más ataque que defensa cambian de bando.
- Todos ganan experiencia y botín; más el bando ganador.
- Se publica la **crónica de la batalla**, escrita como una crónica medieval.

**Horario:** 00:00, 06:00, 12:00 y 18:00, hora de Madrid (decidido el 2026-12-08). Vive en configuración por si hay que ajustarlo.

## Progresión y social
- Experiencia, niveles y puntos para repartir en ataque, defensa y energía.
- Equipo por calidades (común, raro, épico).
- Clasificación por facción y general, por temporadas.
- Chat de facción y general, con filtro, reportes y expulsiones desde el primer día.
- Más adelante: órdenes (gremios) y mercado con moneda del juego. **Nunca con dinero real.**

---

## Por qué este juego es perfecto para el curso

| Mecánica | El problema real | Vídeo |
|---|---|---|
| Diseñar el mundo, las facciones y las reglas | Spec, DDD, decisiones de diseño | 2 |
| Generar el mundo con una semilla | Determinismo, generación por trozos, caché | 3 |
| Moverse por el mundo con otros jugadores | Tiempo real, ENet, tick del servidor, predicción y reconciliación | 3 |
| Batallas y botín | Que nadie haga trampas: servidor autoritativo | 4 |
| Inventario y fabricación | Transacciones; el exploit de duplicar objetos | 5 |
| Lanzamiento a la comunidad | Observabilidad, picos al publicar un vídeo | 6 |
| Una batalla que sale mal | Primer incidente y post-mortem | 7 |
| La batalla de las 18:00 con todos conectados | Escalar con estado, jobs programados | 8 |
| Misiones nuevas | ODD (Organic Driven Development) y tests primero con agentes | 9 |
| La interfaz | Design system y tokens | 10 |
| Actualizar entre batallas | Despliegue sin echar a nadie | 11 |
| Un cronista con IA que escribe la crónica de cada batalla | Productos con LLMs y prompt injection | 12 |

## Qué vamos a medir desde el día 1 (observabilidad)
- Jugadores activos al día y vuelta al día siguiente y a la semana.
- Participación en cada batalla, equilibrio entre facciones y qué clases ganan más.
- Economía: cuánta moneda se crea y se gasta (inflación o exploits).
- Técnicas: latencia, tiempo de generación de cada trozo de mundo, tiempo de resolución de una batalla, errores.

## Versiones
- **v0.1 (vídeos 2-6):** registro, elegir facción, raza y clase, un continente generado por semilla, las 4 profesiones de partida (Minería, Herboristería, Herrería, Alquimia), batalla cada 6 horas, experiencia y niveles hasta el 60 con las habilidades y talentos de las 10 clases, criaturas en todas las zonas, equipo por calidades (hasta raro), chat de facción.
- **v0.2:** Desuello, Marroquinería, Sastrería y las profesiones secundarias, más continentes.
- **v0.3:** Joyería, Escribanía e Ingeniería, mercado, misiones, la crónica con IA.
- **Más adelante:** órdenes, temporadas.

## Pendiente de decidir
- El título definitivo (comprobar que no lo usa otro juego).
- Si el acceso es abierto o solo para miembros del canal.
- Dónde se aloja y cuánto cuesta al mes.
