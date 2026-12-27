# Arquitectura del cliente

> **Estado (2026-12-08):** fases C0-C5 hechas, C6 y C7 en código (ver "Por fases"). Probado contra los servidores reales hasta entrar en el reino; el resto, contra el servidor simulado. · **Motor:** Godot 4.7.2 (instalado con winget, plantillas de exportación 4.7.2 incluidas) · **Lenguaje:** GDScript · **Depende de:** [`multijugador.md`](multijugador.md), [`../arte/guia-de-arte.md`](../arte/guia-de-arte.md), las specs de cada sistema en [`../sistemas/`](../sistemas/)

## Qué es

El cliente es el juego que se descarga (solo escritorio: ENet no funciona en el navegador). **Dibuja, anima, lee la entrada y enseña la interfaz. Nunca decide nada que importe.** Todo lo que cambia el estado del juego es una **petición** al servidor, que valida, decide y avisa.

Como en WoW, el cliente tiene dos mitades:
1. **Fuera del mundo (glue screens):** login, lista de reinos, selección y creación de personaje, pantalla de carga.
2. **Dentro del mundo:** el mapa (de casillas de 32 × 32, con movimiento libre por encima), los personajes, la interfaz (HUD) y las ventanas.

## Cómo lo hace WoW

- El cliente tiene los datos de contenido **en local** (los archivos DBC/DB2: razas, clases, hechizos, nombres) para pintar la interfaz sin preguntar, pero el servidor vuelve a validar todo.
- Las **pantallas previas** (`GlueXML`) están separadas de la interfaz del mundo (`FrameXML`). Al salir del mundo se vuelve a la selección de personaje sin cerrar el juego.
- El primer paquete al conectar lleva la **versión (build)** del cliente; si no coincide, el servidor no deja entrar.
- La cuenta se **recuerda** (solo el nombre), nunca la contraseña.
- Para borrar un personaje hay que **escribir una palabra** de confirmación.
- La interfaz es una colección de **marcos** (frames) independientes: jugador, objetivo, minimapa, chat, barras de acción, bolsas, errores en rojo arriba al centro. Las teclas se pueden cambiar.

Copiamos esos flujos y esa estructura; nunca su arte, sus nombres ni su código.

## Decisiones

| Tema | Decisión | Por qué |
|---|---|---|
| Resolución | Base lógica **960 × 540**, modo de estiramiento `canvas_items`, aspecto `expand`, escala **entera** | El mundo es vectorial y se dibuja a la resolución de la pantalla; la interfaz, también vectorial, a escala entera: los iconos antiguos son pixel art. A 1080p se ve a ×2; a 1440p, ×2 con más mundo visible (1280 × 720). Lo que ve cada jugador lo limita igualmente el radio de visión del servidor |
| Texturas | Filtro `nearest`, ajuste al píxel de transformaciones y vértices | Guía de arte |
| Mundo | Un `TileMapLayer` por trozo de 64 × 64 casillas y por capa (suelo, decoración) | Se cargan y descargan por trozos, igual que en el servidor |
| Entidades | Nodos con `y_sort` dentro de un contenedor común | Los personajes se tapan bien según su fila |
| Personajes | Capas LPC compuestas en tiempo real + **shader de intercambio de paleta** | Los tonos de piel de cada raza y los colores de pelo y ropa salen de una sola hoja en blanco |
| Login | El **authserver es HTTPS + JSON** (decisión de la persona, 2026-12-08; ver `01-cuentas-y-acceso.md`): `AuthApi` con `AuthApiHttp` (`HTTPRequest`) y una versión simulada. `/v1/register`, `/v1/logon`, `/v1/realms`, `/v1/realm-ticket`; el token de sesión vive solo en memoria y un 401 vuelve al login | En desarrollo, `http://127.0.0.1:7400` (solo loopback) |
| Red del mundo | **ENet** (`ENetConnection` de Godot) con el **worldserver**, cifrado con **DTLS**. Capa `Transport` con dos implementaciones: `transport_enet.gd` y una **simulada** (`mock`) para desarrollar y testear sin servidor. Canales: uno fiable y ordenado (login, chat, inventario…) y uno no fiable secuenciado (movimiento) | Decisión de la persona (2026-12-08). Las pantallas y los tests no esperan al servidor |
| Movimiento | **Libre** (no por casillas), en 8 direcciones con velocidad fija; el personaje LPC usa la más cercana de sus 4 direcciones de animación | Decisión de la persona (2026-12-08) |
| Protocolo | Opcodes `CMSG_*` / `SMSG_*` con la cabecera del servidor: opcode `u16` + longitud `u16`, little-endian | El mismo formato que `server/` (ver `odd/tasks/esqueleto-del-servidor.md`, S5) |
| Contenido | Razas, clases y textos se leen de **datos compartidos** con el servidor, nunca escritos en el código | Contenido por datos (`AGENTS.md`) |
| Textos | Todo lo que ve el jugador sale de `client/i18n/es.json` (`{"CLAVE": "Texto"}`), que se carga como traducción de Godot al arrancar; en el código y las escenas solo claves | Convención del proyecto: textos en español fuera del código. JSON y no CSV, porque Godot importa los CSV por su cuenta y deja archivos generados |
| Tests | **GUT** (Godot Unit Test, MIT), en modo sin ventana (`--headless`) | El runner de tests más usado de Godot; corre sin abrir ventana |
| Plataforma | Windows (después Linux y macOS si hace falta). Sin versión web | ENet no funciona en el navegador |

## Estructura de `client/`

```
client/
├── project.godot
├── addons/gut/                runner de tests (MIT) · se descarga con permiso
├── core/                      autoloads: Log, Settings, Game (estado global y cambio de pantallas)
├── net/
│   ├── transport.gd           interfaz común (connect, send, poll, señales)
│   ├── transport_enet.gd      ENetConnection + DTLS
│   ├── byte_buffer.gd         lectura y escritura little-endian, con límites
│   ├── packet.gd              cabecera opcode + longitud
│   ├── opcodes.gd             tabla de opcodes (generada, ver "Protocolo compartido")
│   └── handlers/              un manejador por grupo de opcodes (auth, personajes, mundo, chat…)
├── screens/                   login/ realm_list/ character_select/ character_create/ loading/ world/
├── world/                     chunk_cache.gd, chunk_view.gd, entity_manager.gd, camera, movimiento
├── audio/                     autoload Audio: música, fondos, efectos, voces y pasos (docs/arte/audio.md)
├── ambience/                  hora, luz del día, clima y vida pequeña; world_ambience.gd lo une todo
├── cartoon/                   las marionetas: Puppet, CharacterPuppet, CreaturePuppet, su lápiz (PuppetPen) y sus shaders
├── ui/
│   ├── theme/                 tokens.json → theme.tres (design system, vídeo 10)
│   ├── hud/                   unit_frame, target_frame, minimap, chat, xp_bar, action_bar, battle_panel, error_text
│   └── windows/               bolsas, personaje, profesiones, mapa, opciones, teclas, menú
├── dev/                       servidor y transporte simulados (--mock); export_presets.cfg los excluye
├── i18n/                      todos los textos del jugador (es.json) y las notas de los créditos en español
├── assets/                    lo exportado de art/: tilesets, sprites, LPC, fuente, sonido
├── tests/                     tests de GUT
└── CREDITOS.md                autores de todas las piezas LPC (obligatorio)
```

## Protocolo compartido

El cliente y el servidor tienen que hablar exactamente el mismo idioma. **Decidido (2026-12-08):** una sola fuente, `shared/protocol/opcodes.json` (opcode, nombre, dirección, estado de sesión en que se acepta, campos), y un script `tools/protocol/gen.py` que genera `server/src/common/opcodes.hpp` y `client/net/opcodes.gd`. Un test en cada lado comprueba que su archivo generado está al día. Igual para el contenido que el cliente necesita para pintar la interfaz (razas, clases, combinaciones permitidas): `shared/data/*.json`, leído por los dos.

## Los flujos

### Arranque
`boot` → lee los ajustes y los argumentos → abre el **login** (o entra solo con `--autologin`).

### Login
- El fondo (`Harbour`) es San Borondón al anochecer: la ciudad amurallada, la rasgadura en el cielo y un barco que llega. Según la leyenda la isla era un ser vivo: bajo el agua hay un ojo que mira al ratón, se cierra mientras se escribe una contraseña y se abre de golpe si hay un error. El dibujo sale de `tools/art/gen_harbour.py`; el barco, el ojo y las luces se mueven aparte.
- Las pantallas de antes del mundo ponen sus cosas en una hoja de 960 × 540 centrada (`MenuSheet`). Para verlas sin jugar: `res://dev/menus_review.tscn -- --mock --mute --shots=<carpeta>`.
- Campos de cuenta y contraseña; casilla "Recordar cuenta" (guarda solo el nombre en `user://settings.cfg`).
- Petición HTTPS al authserver (`POST /v1/logon`). Mientras espera: "Conectando…".
- Botón "Crear cuenta": los mismos campos más "Repite la contraseña" (`POST /v1/register`).
- El primer mensaje lleva la **versión del protocolo**. Si no coincide, el servidor responde y el cliente muestra "Hay una versión nueva del juego. Actualízalo para entrar."
- Errores con texto claro y sin decir cuál de los dos campos está mal: "Cuenta o contraseña incorrectas", "Demasiados intentos. Espera unos minutos.", "Esta cuenta está suspendida".
- La contraseña se borra de la memoria al enviarla. El token de sesión vive solo en memoria, nunca en disco ni en los logs.
- Enlace "Crear cuenta" (el registro con edad mínima y política de privacidad lo define la spec de cuentas).

### Lista de reinos
- Cada reino es una tarjeta (`RealmCard`) con su puerto, a oscuras si está fuera de línea. El borde de oro marca el recomendado. Detrás, el puerto de la entrada, más oscuro.
- Nombre, población (baja, media, alta, llena) y número de personajes del jugador en cada uno. Al principio solo hay uno, Brumaria; se recuerda el último elegido y se entra directo, como en WoW.
- Si el pase al reino se pierde (`status 0`), el cliente lo pide otra vez, una sola. Nunca pasa de 3 pases por minuto, el límite del servidor: antes de pasarse, enseña "Demasiados intentos".

### Selección de personaje
- Lista a la derecha (hasta 10, `CharacterCard`), con la cara de cada uno; los borrados, en gris y con los ojos cerrados. Del elegido se ve el retrato (`PortraitView`) y, al lado, cómo se ve en el mundo. Su nombre, nivel, raza, clase y bando salen en el cartel, bajo el cielo del Sello o la noche del Velo: la rasgadura cruza la pantalla al cambiar de bando.
- Botones: **Entrar al mundo**, **Crear personaje**, **Borrar personaje** (pide escribir `BORRAR`), **Cambiar de reino**, **Volver** (al login).
- Doble clic o Intro entra con el seleccionado. Se recuerda el último personaje usado.
- Si la lista no llega, el cliente la vuelve a pedir hasta tenerla, con 2,1 s entre peticiones: el servidor descarta sin avisar las que llegan a menos de 2 s de la última que atendió. Sin lista no se puede entrar.

### Creación de personaje
- El fondo (`SplitSky`) está partido por una rasgadura: a la izquierda el cielo del Sello, a la derecha la noche del Velo, cada uno con su lema. El bando elegido le gana terreno al otro.
- Cada raza es una ventana en arco con el retrato de uno de los suyos (`RaceCard`); la elegida se pone de oro. Su nombre y su historia salen en el cartel de arriba.
- Clases: solo las permitidas para esa raza; las demás duermen, con el párpado cerrado (`ClassSlot`), con un tooltip que explica por qué no (de `razas.md`).
- Aspecto con flechas (`LookPicker`; sin flechas si solo hay una opción): cuerpo, tono de piel, cara, peinado, color de pelo, barba. Todo cambia el retrato. Cada raza empieza con su aspecto más propio (`signature` en `data/portraits.json`). Botón **Aleatorio**.
- En el centro, el retrato (`PortraitView`), que respira y parpadea. Al lado, cómo se ve en el mundo, con la ropa de su clase; da un salto al cambiar de raza o de clase.
- Nombre: el cliente solo comprueba lo evidente (2 a 12 letras) para avisar antes; **el servidor decide** (único, filtro de palabras) y el cliente enseña su error tal cual.
- Todo va en una hoja de 960 × 540 centrada; en una ventana mayor solo crece el fondo. Para verla sin jugar: `res://dev/create_review.tscn -- --mock --mute --shots=<carpeta>`.
- Los botones grandes de color son `BigButton` (`ui/big_button.gd`); se usan solo para lo que importa en cada pantalla.

### Pantalla de carga
- `LoadingScreen` tapa el mundo al entrar y en cada **cambio de mapa** (viaje, mazmorra): nombre del sitio, una frase del mundo (`LOADING_LORE_*`), barra con los trozos listos alrededor y, a los 8 s, el aviso de que es el servidor el que tarda. Se va cuando está pintado el trozo que se pisa. Mientras está, el personaje no se mueve y los carteles esperan. El menú (`Esc`) queda por encima. Falta la ilustración de fondo.

### En el mundo
- **Trozos:** el servidor envía cada trozo de 64 × 64 casillas cuando el personaje se acerca. El cliente lo guarda en caché (`user://cache/chunks/<semilla>/<cx>_<cy>.bin`, con su versión) y no lo vuelve a pedir si la versión coincide. Se descargan de pantalla los que quedan lejos.
  - **Montarlos no para el juego:** leer la caché y los archivos y componer las casillas se hace en otros hilos (`ChunkPlan`, `TerrainArt`, `TextureQueue`). El hilo principal crea las texturas y monta los nodos, unos 2 ms por fotograma (6 al entrar). **Las texturas solo se crean en el hilo principal:** al crearlas desde otros, con el renderizador Compatibility, salían errores de "uninitialized RID". Cada trozo tiene su propio `TileSet`: con uno para todos, cada casilla nueva obligaba a Godot a rehacer el terreno entero.
  - **Muros y edificios sobre el suelo (`TerrainWalls`):** debajo de un edificio (`foundation`) se dibuja el suelo de al lado, y los `wall_*` van encima del suelo de cada lado, con altura. Por dónde se pasa lo siguen diciendo las esquinas reales.
  - **Objetos fijos (`WorldObjectView`):** cada uno se dibuja según `world_objects.json`. `WorldObjectDirector` hace lo que cambia con el tiempo y con el jugador: anima los que se ven, vuelve semitransparente lo que lo tapa y reparte 12 luces entre las más cercanas. Las luces siguen al `CanvasModulate` del mundo: cuanto más oscurece, más alumbran; sin él, están apagadas.
- **Entidades:** el servidor manda un bloque de **creación** cuando algo entra en el radio de visión, **actualizaciones** solo de los campos que cambian y un bloque de **destrucción** cuando sale. El cliente nunca inventa entidades. El dibujo de una criatura se pone cuando llega su plantilla; la figura provisional queda para las que no tienen arte.
- **Personajes y criaturas en pantalla:**
  - **Marionetas (`client/cartoon/`):** personajes y criaturas se dibujan por código. La CPU solo escribe la lista de piezas de la pose (`PuppetPen`), y `puppet.gdshader` les da forma sobre una malla que comparten todas. Lo que no se ve en pantalla no se calcula, y quien anda se recalcula hasta 30 veces por segundo (12 si está quieto, y en cada fotograma mientras gira). Al girar, nada aparece ni desaparece de golpe: lo que pasa de detrás del cuerpo a delante sale poco a poco (`PuppetPen`), y los brazos asoman desde la mano hasta el hombro (`limb_over`). `PuppetStage` reparte ese trabajo entre los núcleos y le pone un tope de 3 ms por fotograma: tu personaje y quien golpea van primero, y el resto se turna. Cada raza, clase y oficio está en `client/data/characters_cartoon.json`, y cada criatura en `creatures_cartoon.json`. Los objetos del mundo también son marionetas: `WorldObjectView.drawer_of` elige entre `SceneryPuppet` (naturaleza), `BuildingPuppet`, `LandmarkPuppet` (construcciones únicas), `PropPuppet` (muebles) y `DungeonPropPuppet`, cada una con sus fichas en `client/data/*_cartoon.json`. Todas las fichas se leen antes de preparar trozos en otros hilos (`WorldObjectView.prepare`). Para revisarlas, `client/dev/town_review.tscn` monta las ciudades del servidor (`TF_CITY=human,elf`) y saca capturas.
  - **Jefes (`client/cartoon/bosses/`):** cada jefe tiene su dibujo, una clase que hereda de `BossShape`, y su ficha por `entry` en `client/data/bosses_cartoon.json`. Con `phases`, el dibujo cambia según la fase que manda `SMSG_ENCOUNTER`; si el combate se reinicia, vuelve al primero. Se revisan todos con `client/dev/boss_review.tscn`. Para probarlos jugando está `client/dev/boss_sandbox.tscn`: el mundo de verdad con el servidor simulado, y teclas para cambiar de jefe, de fase, de raza y de clase.
  - **Cámara inclinada (`WorldTilt`, `MouseCamera`):** la cámara aplasta el suelo (zoom vertical 0,8) y lo que está de pie se estira lo mismo para compensarlo. Lo alto se inclina según lo lejos que está del centro (parallax, en el shader). La cámara se asoma hacia el ratón, con un tope. Solo es dibujo: posiciones, colisiones y clics son los de siempre.
  - **Sombras y luces:** todas las sombras van en un `CanvasGroup` entre el suelo y las unidades, así donde se cruzan no se oscurecen más. `UnitLights` reparte 4 luces entre los hechizos, bastones y fuegos fatuos que más brillan. La lava y el ácido no se apagan de noche: `WorldView` pasa la luz de la hora al shader del suelo (`CartoonGround.set_light`), que la compensa en los terrenos con `glows`. `SunVeil` da luz cálida arriba a la izquierda y oscurece un poco las esquinas.
  - **Andar:** las piernas dependen de los píxeles recorridos, no del tiempo, así los pies siguen al suelo andando, corriendo, nadando o persiguiendo. Lo que avanza cada criatura por ciclo es el `stride` de su ficha.
  - **Mirada:** `Gaze` mueve los ojos de cada marioneta (saltos rápidos, pausas y parpadeos irregulares) y `Attention`, desde `WorldView`, le dice qué le llama la atención: quien habla en voz alta (decir, gritar, gesto), quien se acerca o se mueve a menos de 6 casillas y, a tu personaje, su objetivo. Es solo aspecto: no viaja por la red. La ronda se reparte en 0,3 s y cada uno se compara con unos pocos, no con todos. Mientras parpadea o mueve los ojos, una marioneta quieta se redibuja a 30 por segundo.
  - **Pelear y morir:** `UnitAction` dice qué hace la unidad y por dónde va (golpe, hechizo, daño, muerte), y la marioneta calcula la pose; `UnitPoses` traduce los mensajes del servidor. Una unidad sin vida está muerta, aunque no llegue `SMSG_UNIT_DIED` (el servidor solo lo manda para jugadores). Si alguien anda, mandan las piernas y el golpe no se dibuja. Los muertos quedan tumbados y algo más oscuros que los vivos (`EntityView.DEAD_TINT`), con sus colores; igual los jugadores y tu propio cadáver.
  - **Golpe:** quien lo recibe se oscurece un instante, sin cambiar de color: un destello rojo convertía la ropa clara en piel.
  - **Agua:** el recorte de las piernas solo existe en el agua; en tierra no se recorta nada. En la orilla, la casilla es de tierra para el servidor, pero parte de su dibujo es agua: `WorldView.water_at` mezcla las cuatro esquinas igual que el dibujo, y quien pisa agua dibujada se hunde poco a poco, desde los pies hasta nadar. Las criaturas con cuerpo de persona (`kind: person` en su ficha) se hunden tanto como un personaje. Las ondas solo se dibujan sobre agua dibujada. Solo cambia el dibujo: la velocidad y por dónde se anda siguen con `is_water`. Los muertos tampoco se recortan: flotan enteros, con ondas alrededor.
  - **Dónde va cada nombre** (`NamePlacer`): encima de la cabeza, a la altura de cada dibujo (`Puppet.body_size`). Un nombre que pisaría a otro o la cara de alguien no se enseña; el del objetivo y el que está bajo el ratón se enseñan siempre y, si no caben, van bajo los pies o más arriba. Los números del combate saltan por encima de los nombres y se apartan de las caras. **Bajo los avisos de arriba no se escribe nada:** los números se apartan al lado más cercano del aviso, los nombres que no caben se ocultan mientras dura, y el del objetivo evita siempre el sitio donde salen los avisos, haya o no, para no moverse con ellos.
  - **Textos del mundo:** nombres y textos de combate usan las fuentes bitmap del juego, que ya llevan su contorno. El tema de la raíz no atraviesa un `Node2D`, así que cada `Label` del mundo lo recibe al entrar en el árbol.
  - **Botín:** un cadáver que puedes saquear lleva tres estrellas (`LootSparkle`) encima de su cuerpo; quien está delante del cadáver también las tapa. Tienen contorno oscuro para que se vean en cualquier suelo.
- **Qué es cada unidad para ti** (`UnitRelation.of`, la única función que lo decide): hostil, neutral, aliada o ninguna. De ahí salen el color del nombre, el del marco del objetivo, el de los puntos del minimapa y del mapa, y lo que hace el clic derecho.

  | Relación | Color | Quién |
  |---|---|---|
  | Hostil | Rojo (`relation_hostile`) | Criaturas que atacan primero; jugadores y PNJ de la otra facción, aunque la zona no deje atacarlos |
  | Neutral | Amarillo (`relation_neutral`) | Criaturas pasivas y defensivas |
  | Aliada | Verde (`relation_ally`) | Jugadores y PNJ de tu facción, y PNJ sin facción |
  | Ninguna | El del texto | Plantas, vetas y demás objetos |

  Si una criatura ataca primero lo dice el servidor (`disposition` en `SMSG_CREATURE_QUERY_RESPONSE`); hasta que llega su plantilla es neutral. Los colores de facción quedan para lo que habla de la facción: tu propio marco, la selección y la creación de personaje y las Brechas.
- **Ánima** (`GhostVeil`): toda la pantalla a medio blanco y negro y humo entre el mundo y la interfaz, con sombreadores propios; tu personaje, semitransparente como un solo dibujo. Va con el estado `GHOST`: empieza al liberar el espíritu, no al morir, y al resucitar no queda nada dibujándose. A otra ánima solo la ves siendo tú ánima (`is_ghost` en `SMSG_OBJECT_CREATE`).
- **Tu cadáver** (`OwnCorpse`): mientras eres ánima, tu cuerpo queda tumbado, con tu aspecto, donde dice `SMSG_CORPSE_LOCATION`. Es solo un dibujo, no una entidad del mundo: no se selecciona ni se ataca, y solo lo ves tú. El minimapa lo marca con una cruz; si queda fuera de su alcance, la cruz va al borde con una flecha en su dirección.
- **Movimiento libre:** WASD o flechas mueven en 8 direcciones (la diagonal, normalizada para no ir más rápido); clic en el suelo calcula una ruta en el cliente y la sigue con las mismas entradas que el teclado.
  - El cliente envía sus **entradas**, no su posición: dirección y número de secuencia, unas 20 veces por segundo (el ritmo del tick del servidor), por el canal no fiable.
  - **Predicción:** el cliente se mueve al momento con el mismo código de movimiento que el servidor.
  - **Reconciliación:** el servidor simula esas entradas con su tick, choca contra el terreno real (casillas no transitables y formas de colisión de los objetos) y devuelve la posición buena con la última secuencia procesada. El cliente parte de ella y vuelve a aplicar las entradas que el servidor aún no ha visto; si la diferencia es pequeña, la suaviza en unos fotogramas en vez de saltar. Al resucitar pasa lo mismo: `SMSG_RESURRECTED` trae la posición del servidor antes de aplicar las entradas que aún tiene en cola, así que se trata como una corrección y no como un teletransporte.
  - **Entre tick y tick:** el personaje se dibuja entre sus dos últimas posiciones, un tick por detrás, y avanza en cada fotograma. Lo que se envía y se reconcilia es la posición del tick.
  - **Empujes:** lo que empuja un jefe llega como más `SMSG_MOVE_ACK` con la última secuencia, también si estás quieto: se aceptan y se suavizan igual que una corrección.
  - **Sin ráfagas:** con 10 entradas sin respuesta (lo que cabe en la cola del servidor) el cliente espera, en vez de acumular más. Y nunca le llegan más de 30 por segundo (`Movement.MaxInputsPerSecond`), contando las que esperaban durante un parón: el servidor descarta las demás sin avisar.
  - **Los demás jugadores** se ven con las posiciones del servidor, **interpoladas** unos 100 ms por detrás, para que se muevan suaves aunque lleguen paquetes con retraso. Cada posición se coloca por su `server_tick`, no por cuándo llega.
  - **El mismo cálculo en los dos lados:** el movimiento (velocidad, colisión, deslizarse por las paredes) se describe una vez en la spec de movimiento y se implementa en C++ y en GDScript. Un archivo de casos compartido (entradas → posiciones esperadas) se ejecuta en los dos lados para demostrar que coinciden.
- **Clic derecho sobre una unidad:** ataca a las hostiles y neutrales vivas, también a jugadores; conversa con los PNJ aliados; al resto, solo lo selecciona. A un muerto o a un ánima no se le ataca, ni atacas tú si lo eres. Si el servidor no deja atacar a un jugador, con un golpe o con una habilidad, el aviso dice las condiciones: "Solo podéis luchar en una zona en disputa y con nivel 10 o más."
- **Acciones:** clic derecho (o `F`) sobre algo cercano envía "quiero interactuar con X". Lo que pasa (recolectar, hablar, fabricar) lo decide el servidor y lo describe la spec de cada sistema.
- **Salir:** el menú tiene "Volver a la selección de personaje" y "Salir del juego", como en WoW.

### Desconexión
- Si se cae la conexión: se vuelve al login con el aviso "Se ha perdido la conexión con el servidor". No hay reintento automático: queda como funcionalidad aparte. Si el servidor cierra la sesión porque se ha entrado desde otro sitio: "Se ha iniciado sesión con esta cuenta desde otro lugar".
- **Un hilo aparte atiende la conexión** (`TransportEnet.Link`): ENet solo contesta al servidor mientras alguien lo llama, y el servidor da por perdido a quien calla entre 5 y 10 s. Abrir el mundo con el ordenador cargado podía parar el hilo principal más que eso, y el juego se quedaba en "Cargando el mundo…". El hilo principal solo deja paquetes y, en `poll()`, recoge los que han llegado, en orden.
- **Conexión perdida:** si en 8 s no llega nada del servidor, ni siquiera las respuestas de ENet, se cierra con el motivo `no_answer`. El límite de ENet no basta: según los retrasos que haya medido, tarda hasta 50 s. Lo avisa `Game` en cualquier pantalla, también mientras se cambia de una a otra; solo la lista de reinos, hasta entrar en el reino, enseña sus propios mensajes.

### Plantillas de objetos y criaturas
- El cliente pregunta cada plantilla una vez (`QueryQueue`). El servidor contesta 20 por segundo de cada clase y calla las demás. Su segundo empieza cuando lee una pregunta, no cuando el cliente la envía, así que cada una ocupa sitio hasta un segundo después de su respuesta: nunca hay más de 20 en un segundo suyo.

## La interfaz (HUD) de la v0.1

Disposición tipo WoW, con arte propio. La idea es que **los márgenes están vivos**: los bordes de la pantalla son los de un manuscrito medieval y cada pieza es un personaje que, además, dice algo útil.

| Marco | Dónde | Qué enseña |
|---|---|---|
| Jugador | Arriba a la izquierda | Su retrato (`PortraitArt`, el de crear personaje), con la cabeza por fuera del marco y los ojos cerrados si ha muerto; nombre, nivel en su sello, salud y recurso. Con menos del 25 % de salud, suda; muerto, gris y con aureola |
| Objetivo | A su derecha | El jugador, PNJ o criatura seleccionado (clic o `Tab`). De un jugador, su retrato; de PNJ y criaturas, su propio dibujo (`UnitPortrait`); la figura provisional, solo si no tienen arte. Va al revés que el nuestro. Las criaturas hostiles y neutrales dicen cómo lo llevan ("Tranquilo", "Mosqueado", "Se arrepiente de todo", "Criando malvas") |
| Minimapa | Arriba a la derecha, redondo, con una serpiente marina enroscada | Terreno cercano, unidades a la vista con el color de su nombre (los jugadores, un rombo más grande; el resto, un punto), tu cadáver si eres ánima, y el nombre de la zona en su cartel |
| Campana (`BellView`) | Bajo el minimapa | **Cuenta atrás a la campana.** Duerme; abre un ojo a los 30 minutos, se despierta a los 5 y grita al sonar |
| Chat | Abajo a la izquierda | Pestañas General, Facción y Sistema; siempre líneas enteras; `Intro` para escribir; comandos `/f`, `/g`, `/s` |
| Barra de acciones | Abajo al centro | Habilidades. Cada hueco es un ojo: la que está en espera duerme bajo sus párpados, que se abren poco a poco, con los segundos encima. La espera global es solo un parpadeo |
| Experiencia (`XpBar`) | Debajo de la barra de acciones | Un caracol con lanza camina hacia el castillo del nivel siguiente. Nivel, progreso y descanso |
| Accesos (`ObjectButton`) | Abajo a la derecha | Cofre (más ventanas), yelmo (personaje), saco (bolsas), lágrima del Velo (Brecha), mapa y diario, cada uno con su tecla |
| Errores | Arriba al centro, en un cartel que sujeta un conejo (`Herald`), enfadado o contento | Lo que el servidor rechaza ("Estás demasiado lejos") |
| Panel de la Brecha (`BattleWindow`) | Ventana (`B`), un libro abierto | A la izquierda, el frente (`BreachMap`): una rasgadura con ojo si es del Velo, cosida con un sello si es del Sello; no está a escala. A la derecha, la elegida: dueño, qué se gana, cuántos de los nuestros van, contados con caras (`CrowdView`), y los botones de atacar y defender. La campana con la cuenta atrás va entre las páginas. El resultado y la crónica salen en el chat |
| Personaje (`CharacterWindow`) | Ventana (`C`) | Tu muñeco con las 17 casillas de equipo alrededor (la vacía enseña la silueta de lo que va ahí) y las estadísticas |
| Mochila (`BagsWindow`) | Ventana (`I`), un saco con ojos | Las 16 casillas, cuántas llevas ocupadas y el dinero. Se abre al lado de la de personaje y los objetos se arrastran de una a otra |

### Lo que cuelga de `WorldSystems`

`WorldSystems` crea y cierra los controladores que se añadieron después de la v0.1; `HudExtras` pone sus marcos y ventanas. Un archivo por ventana y por controlador.

| Pieza | Dónde | Qué hace |
|---|---|---|
| Seguimiento de misiones (`QuestTracker`) | Bajo el minimapa | Hasta 8 misiones con su progreso en vivo. La cabecera lo pliega; un clic abre el diario. El servidor solo manda el identificador y los contadores: los textos se recuerdan en `user://cache/quests.json` (`QuestTexts`); si faltan, se ve el contador sin nombre |
| Recompensa de la misión (`QuestRewards`) | Abajo en la ventana de misión, fija | Dinero, experiencia y objetos, los seguros y los que se eligen. El texto de la misión se desplaza encima; la recompensa y los botones no se mueven. Al entregar se marca un objeto y luego se completa |
| Marcas de misión (`MapMarks`) | Mapa y minimapa | Zona de cada objetivo pendiente (`SMSG_QUEST_AREAS`) y, al completarlo, a quién volver. Flecha en el borde del minimapa hacia lo más cercano. Quien da o recibe misiones lleva su signo: `!` disponible, `?` en curso (gris) y `?` entregable (dorado), también sobre su cabeza |
| Mapa grande | `M` | Zonas con su rango de nivel, coloreado según el nuestro (`PlacesState.level_token`), lugares conocidos con una forma por tipo, rueda para acercar y arrastre para moverse |
| Carteles (`Announcer`) | Arriba al centro, bajo los mensajes | Zona, ciudad, pueblo, aldea o mazmorra al entrar, lugar descubierto, nivel nuevo con lo que se gana, logro y lo que dice el jefe. De uno en uno; el jefe pasa delante |
| Áreas avisadas (`GroundZones`) | Sobre el suelo, bajo los personajes | Las cinco formas de `SMSG_GROUND_ZONE`. El aviso se llena durante `warn_ms`. El peligro lleva borde continuo, rayas y `!`; el sitio seguro, borde a trazos y una marca de visto: se distinguen sin el color |
| Marco de jefe (`BossFrame`) | Arriba, junto al minimapa | Salud, fase, tiempo y lanzamiento, mientras dura `SMSG_ENCOUNTER`. Lo que dice el jefe llega como un mensaje de chat suyo y sale también en grande |
| Grupo (`PartyFrames`) | Bajo tu marco | Compañeros; la salud, solo de los que están a la vista (el servidor no manda la de los demás) |
| Lanzamiento del objetivo (`UnitCastBar`) | Bajo su marco | Hechizo y progreso |
| Pistas (`Hints`) | Sobre la barra de acciones | Moverse, hablar, atacar y coger botín. Cada una sale cuando hace falta y no vuelve cuando ya se ha hecho. Se apagan en su botón o en Opciones |
| Ventanas | Teclas o botón "Más…" | Talentos, grupo, amigos, hermandad, profesiones, logros, fama, privacidad, comercio, correo y mazmorra. Clic derecho en el marco de un jugador aliado: susurrar, invitar al grupo o a la hermandad, comerciar, añadir o ignorar |
| Hermandad (`GuildWindow`) | `J` | Fundar, invitar, mensaje del día, miembros y rangos. Solo se ofrece lo que permite el rango. La invitación que llega se contesta en una pregunta |
| Fama (`FameWindow`) | `H` | Cuatro pestañas: títulos, reputación (y la facción vigilada), clasificaciones y estadísticas |
| Privacidad y canales (`PrivacyWindow`) | Botón "Más…" | Aparecer desconectado, clasificaciones, crónica y canales de chat. Las casillas enseñan lo que ha guardado el servidor |
| Facción vigilada (`WatchedFaction`) | Bajo el minimapa | Cuánto falta para el siguiente nivel de reputación |

**Combate (`CombatFx`):** los efectos salen de `client/data/fx.json` (escuela, hechizo o arma → arte de `client/assets/fx`). El número y el impacto de un hechizo que vuela esperan a que llegue. Color del número: rojo lo que recibes, dorado el crítico y, si no, el de su escuela. La cámara solo tiembla con un golpe del 15 % de tu salud o más, y se puede apagar. Al recibir un golpe, el muñeco se aclara un instante (`UnitAction.tint`, también las criaturas): un destello rojo confundía la ropa con la piel.

**Alturas sobre los pies (`OverFeet`):** a qué altura van los números de daño, los avisos de combate, los impactos y los nombres está en un solo archivo, y sigue la escala del cuerpo. El signo de misión (`QuestSign`) va justo encima del nombre.

**Señales para el sonido:** `UnitState.leveled_up` y `level_gained` · `CombatFx.landed` y `big_blow` · `SpellState.cast_started`, `cast_ended` y `unit_cast_changed` · `QuestController.quest_accepted`, `quest_completed` y `quest_rewarded` · `EncounterController.started`, `phase_changed`, `boss_defeated` y `reset` · `PlacesState.zone_changed` y `discovered` · `GroundZones.appeared` · `AchievementController.earned` · `ProfessionController.crafted` y `gathered` · `MailController.unread_changed` · `LoadingScreen.finished`.

**Datos generados:** `tools/protocol/gen.py` saca de los datos del servidor `zones.json`, `talents.json`, `professions.json` y `achievements.json` (y la escuela de cada hechizo en `spells.json`). Si cambian los del servidor, se vuelve a ejecutar.

Nombres sobre los personajes con el color de su relación contigo, tooltips al pasar el ratón y ventanas que se mueven y recuerdan su posición. Las ventanas son opacas y nunca pasan del tamaño de la pantalla: si no caben, se desplazan. Son de pergamino (`UiTheme.paper`): la letra va en tinta y los colores con significado usan su versión oscura (`UiTheme.on_paper`), con contraste de 4,5 o más. Se cierran con un sello de lacre, o con una rasgadura si eres del Velo (`SealButton`). La calidad de un objeto se ve por el color y por la forma de su marca: triángulo, rombo o estrella. La ventana de muerte va siempre encima de las demás, y el menú se coloca debajo de ella sin tocarla.

**Abrir una ventana no para el juego:** los iconos se leen del disco en otro hilo (`IconStore`), porque con el disco en frío cada uno tarda unos 12 ms; el mapa grande solo lee y pinta los trozos que caben en su ventana, también en otro hilo; y una ventana cerrada no se rehace con cada mensaje del servidor.

**Teclas por defecto** (todas se pueden cambiar en Opciones): WASD / flechas moverse (clic en el suelo para ir andando) · `Intro` chat · `B` Brecha · `I` bolsas · `C` personaje · `K` profesiones · `M` mapa · `P` habilidades · `L` diario · `N` talentos · `O` amigos · `Y` logros · `G` grupo · `J` hermandad · `H` fama · `Tab` siguiente objetivo · `Esc` cerrar ventana o menú · `F3` panel de depuración.

**Design system:** colores, espaciados y tipografías son **tokens** en `ui/theme/tokens.json`, que se convierten en un `Theme` de Godot. Ningún marco escribe un color a mano. Las formas con tinta (barras, sellos, párpados, carteles) las dibuja `Ink`; los personajes y objetos son SVG de `client/assets/ui/hud/`. Para ver el HUD en los momentos difíciles de alcanzar: `res://dev/hud_review.tscn -- --mock --mute --shots=<carpeta>` (con `windows` al final, solo las ventanas). El tema de la raíz no atraviesa un `CanvasLayer`: `Hud` se lo da a cada marco; las ventanas traen el suyo.

## Opciones del jugador
Pantalla completa o ventana, escala del píxel (×1 a ×4, automática por defecto), escala de la interfaz, sonido (encendido o apagado), volumen general, de música, de efectos y de ambiente, clima (encendido o apagado), temblor de la cámara, pistas para empezar, teclas, idioma (solo español al principio). Se guardan en `user://settings.cfg`.

## Día, noche y clima
Todo cuelga de un nodo, `WorldAmbience` (`client/ambience/`), que la pantalla del mundo añade una vez. Solo mira y escucha: no cambia nada del juego. Los datos están en `client/data/ambience.json`.

- **Hora:** el día del juego dura 24 horas y es la hora de Madrid, como en WoW la del reino. Sale de `SMSG_BATTLE_STATE`: `bell_at_utc - seconds_left` es la hora UTC del servidor. Hasta que llega ese mensaje se usa el reloj del ordenador. `hours_per_day` permite acortar el día.
- **Luz:** un `CanvasModulate` con los colores del día. Ninguna combinación de hora y clima baja de un mínimo (`DARKEST`), para que se pueda jugar de noche. La interfaz está en otro canvas, y los nombres, los números de combate y los avisos de misión usan un material sin sombreado (`DayNight.unlit()`): no se oscurecen.
- **Luces:** toda `PointLight2D` que sea hija directa de un objeto del mundo se enciende sola al oscurecer. Su `energy` es la de noche. Una luz que esté en otro sitio se apunta al grupo `night_lights`.
- **Mazmorras:** sin hora ni clima; la luz es el campo `light` de cada mazmorra.
- **Clima:** cambia cada 20 minutos y se calcula solo con la zona y la hora, así que todos ven lo mismo sin que el servidor mande nada. Las partículas se dibujan en una o dos llamadas y la niebla es un shader. Se apaga en Opciones.

## Arte y sonido que necesita el cliente

| Qué | De dónde | Para cuándo |
|---|---|---|
| Personajes (cuerpo, cabezas, pelo, ropa, animaciones) | Generador LPC con el filtro CC0 + CC-BY + OGA-BY | Creación de personaje |
| Terreno, naturaleza, pueblo, Brechas | Claude, pixel a pixel (`art/` + script de render) | Mundo |
| Marcos, botones, barras, retratos, iconos | Claude | Interfaz |
| Fuentes con todos los caracteres del español: **Baloo 2** para leer y **Grenze Gotisch** para los títulos (decisión de 2026-12-25; antes, dos fuentes bitmap propias) | Google Fonts, licencia OFL; créditos en `client/assets/font/CREDITOS.md` | Desde la primera pantalla |
| Música, ambientes y efectos | Claude, con un sintetizador propio (`tools/audio/`): sin grabaciones ni licencias ajenas. Ver [`audio.md`](../arte/audio.md) | Juego completo |

Hasta que exista el arte, el cliente usa **piezas provisionales** (cuadrados de color con su contorno) generadas por script, para no bloquear el código.

## Observabilidad y depuración

- **Logs** en JSON, una línea por evento, con el mismo formato que el servidor (`ts`, `level`, `service: "client"`, `event` y campos), en `user://logs/`, guardando los 5 últimos. Nunca contraseñas, tokens ni el texto del chat.
- **Latencia:** un ping cada 5 segundos; el valor se ve en el panel de depuración y junto al minimapa.
- **Panel `F3`:** FPS, ping, casilla y trozo actual, trozos en memoria, entidades visibles, paquetes por segundo en cada sentido, correcciones del servidor por minuto.
- **Eventos clave:** `client.started`, `net.connected`, `net.disconnected` (con motivo), `auth.login_result`, `world.entered`, `world.chunk_loaded` (con tiempo), `move.corrected`, `client.error`.
- **¿Juego parado o conexión muerta?** `net.main_thread_stalled` (con `ms`): el hilo principal ha estado 5 s o más sin recoger paquetes, pero la conexión sigue. `net.connection_lost` (con `silent_ms`): el servidor ha dejado de contestar.

## Modos de prueba (argumentos de arranque)

Para el curso, los tests y las capturas, sin tocar el juego a mano:

| Argumento | Qué hace |
|---|---|
| `--server=host:puerto` | Servidor al que conectarse (por defecto, el local) |
| `--mock` | Usa el servidor simulado: todo funciona sin servidor real. Decir `jefe` en el chat enseña una pelea con áreas avisadas, y la entrada de la mazmorra está en (60, 60) (`dev/mock_extra.gd`) |
| `--autologin=cuenta` | Entra solo; la contraseña se lee de la variable de entorno `TF_PASSWORD`, nunca del argumento |
| `--autochar=Nombre` | Entra al mundo con ese personaje |
| `--shots=carpeta` | Recorre las pantallas y guarda una captura de cada una |
| `--quit-after=N` | Se cierra tras N segundos |
| `--mute`, `--window-position=x,y` | Sin sonido y en el monitor principal (el que graba el autor) |

Antes de abrir una ventana del juego, **se pregunta** (`AGENTS.md`). Los tests de lógica corren sin ventana.

## Rendimiento (objetivo)
60 FPS a 1080p en el PC de referencia (RTX 3050) con 100 jugadores visibles; cargar un trozo cuesta menos de 2 ms de un fotograma; menos de 500 MB de memoria. Las mediciones no se hacen mientras el autor está jugando a otra cosa.

## Seguridad
- El cliente no guarda secretos: ni contraseña ni token en disco.
- Valida el certificado TLS del authserver (HTTPS) y el DTLS del worldserver. Única excepción, solo en desarrollo: si `--auth` es `http://` y el servidor está en `127.0.0.1`, se conecta sin cifrar (lo avisa en el log con `net.insecure_connection`).
- Todo lo que llega del servidor también se valida al leerlo: una longitud o un índice fuera de rango cierra la conexión con un error en el log, no rompe el juego.

## Lo que necesitamos instalar o descargar

| Qué | Estado |
|---|---|
| Godot 4.7.2 | Instalado |
| Plantillas de exportación 4.7.2 | Instaladas |
| GUT (tests, MIT) | Permiso dado (2026-12-08); se descarga del repositorio oficial al empezar C0, en `client/addons/gut/` |
| Python | Instalado (ya lo usa `tools/agentes/sync.py`); para el render del pixel art y el generador de opcodes |
| Fuentes | Baloo 2 y Grenze Gotisch (OFL), en `client/assets/font/` con su licencia |

## Por fases

| Fase | Qué incluye | Documento ODD |
|---|---|---|
| Fase | Qué incluye | Documento ODD | Estado |
|---|---|---|---|
| C0 · Esqueleto | Proyecto, estructura, ajustes de píxel, autoloads, logs, tests, argumentos, script de uso | [`esqueleto-del-cliente.md`](../../odd/tasks/esqueleto-del-cliente.md) | Hecho |
| C1 · Red | `ByteBuffer`, paquetes, opcodes generados, transporte simulado y ENet con DTLS | Mismo documento | Hecho |
| C2 · Cuentas y personajes | Login y registro por HTTP, reinos, selección, creación, borrado, entrar al mundo | [`cliente-cuentas-y-personajes.md`](../../odd/tasks/cliente-cuentas-y-personajes.md) | Hecho (real hasta AUTH_OK; personajes, simulados) |
| C3 · Mundo | Trozos con caché, terreno por esquinas, calcomanías, objetos, entidades por visibilidad, mapa grande | [`cliente-mundo-y-movimiento.md`](../../odd/tasks/cliente-mundo-y-movimiento.md) | Hecho (simulado) |
| C4 · Movimiento | Movimiento libre, predicción, reconciliación, interpolación, rutas A* al hacer clic, casos compartidos | Mismo documento | Hecho (simulado) |
| C5 · Interfaz v0.1 | Tokens, marcos, minimapa, errores, XP, chat, Brechas, personaje, equipo y mochila, opciones y teclas | [`cliente-interfaz.md`](../../odd/tasks/cliente-interfaz.md) | Hecho (simulado) |
| C6 · Personajes LPC | Composición de capas, cambio exacto de piel, rampas de pelo, animación de andar | — | Código hecho; faltan las hojas LPC (descargarlas necesita permiso) y `CREDITOS.md` |
| C7 · Exportación | Build de Windows (`client/build/windows/`, sin `dev/`, tests ni GUT) | — | Hecho y probado contra los servidores reales |

