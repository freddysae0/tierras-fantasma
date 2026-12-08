# Aprender de los emuladores de WoW

Estudio (sin implementar nada todavía) de cómo están hechos los servidores que imitan al de World of Warcraft, para diseñar el servidor C++ de Tierras Fantasma.

## Los proyectos

| Proyecto | Lenguaje | Licencia | Nota |
|---|---|---|---|
| **TrinityCore** | C++ | GPL-2.0 | El más conocido; varias versiones del juego |
| **AzerothCore** | C++ | GPL-2.0 (las partes nuevas, AGPL-3.0 según algunos forks: comprobar en el repo oficial) | Derivado de TrinityCore, muy modular |
| **CMaNGOS** | C++ | GPL-2.0 o posterior | Rama de MaNGOS, el original |
| **vMaNGOS** | C++ | GPL-2.0 | Centrado en la versión clásica |

> **Aprendemos de ellos, no copiamos su código.** Las ideas y la arquitectura no tienen copyright, pero su código es GPL o AGPL: si copiáramos trozos, todo nuestro servidor tendría que publicarse con esa licencia. Encaja con la regla del proyecto de evitar licencias que obliguen. Leemos, entendemos y escribimos lo nuestro.

## La arquitectura que comparten

### 1. Dos programas: `authserver` y `worldserver`
- **authserver** (en MaNGOS, *realmd*): recibe la primera conexión, comprueba usuario y contraseña y devuelve la **lista de reinos**. WoW usa el protocolo SRP6, que comprueba la contraseña sin que viaje nunca por la red.
- **worldserver** (en MaNGOS, *mangosd*): el reino. Vuelve a comprobar la sesión que dio el authserver y lleva todo el juego.
- **Para nosotros:** es exactamente lo que ya diseñamos (Auth + reino). Podemos hacer los dos en C++.

### 2. Tres bases de datos separadas
- **auth:** cuentas, contraseñas, baneos, reinos.
- **characters:** todo lo que cambia mientras se juega (personajes, inventarios, posiciones, misiones en curso).
- **world:** el **contenido**, que no cambia al jugar (plantillas de objetos, criaturas, misiones, botín, textos).
- **Para nosotros:** la separación entre *estado del jugador* y *contenido del juego* es oro. El contenido se puede editar, versionar y probar sin tocar a los jugadores. Y nuestro mundo por semilla encaja como parte de "world": la semilla más las tablas de contenido.

### 3. Una sesión por conexión y una tabla de "opcodes"
- Cada cliente conectado tiene un objeto **WorldSession** con su cola de paquetes.
- Cada mensaje del protocolo tiene un número (**opcode**: moverse, usar objeto, hablar…) y un **manejador**. La tabla dice además en qué estado tiene que estar el jugador para que se acepte (sin login, autenticado, eligiendo personaje, dentro del mundo). Si llega en el estado equivocado, se descarta.
- Cada actualización procesa como mucho N paquetes por sesión, para que un cliente que inunda de mensajes no frene a los demás.
- **Para nosotros:** el mismo patrón, que además es muy fácil de leer y de testear: un enum de opcodes, una tabla de manejadores y validación del estado.

### 4. El bucle principal y los mapas en paralelo
- El servidor corre un bucle con un *tick* fijo (del orden de 50 ms). En cada vuelta actualiza el mundo: sesiones, temporizadores, eventos.
- Cada **mapa** (un continente, una mazmorra) es independiente y se actualiza en su propio hilo de un *pool* de trabajadores. Así el servidor aprovecha todos los núcleos.
- Algunos mensajes se pueden procesar dentro del hilo del mapa y otros deben ir al hilo principal; la tabla de opcodes lo indica.
- **Para nosotros:** un mapa por continente de las Tierras Fantasma, cada uno en su hilo. Más adelante, el mismo corte sirve para repartir continentes entre varias máquinas.

### 5. Grids y celdas: cargar y ver solo lo que está cerca
- Cada mapa se divide en una rejilla de **grids** (64 × 64 en WoW), y cada grid en **celdas**.
- Un grid **se carga cuando un jugador se acerca y se descarga cuando se queda vacío** un rato. Es la misma idea que nuestros trozos de mundo generados por semilla.
- Las búsquedas de "quién está cerca" (para combate, chat de zona, visibilidad) solo recorren las celdas vecinas.
- **Visibilidad:** a cada jugador solo se le envían los objetos dentro de su distancia de visión. Las actualizaciones de visibilidad de cada grid se reparten en el tiempo con un desfase aleatorio, para que no se disparen todas a la vez.
- **Para nosotros:** trozos de 64 × 64 casillas como unidad de carga, celdas para las búsquedas cercanas y un radio de visión.

### 6. Enviar solo lo que cambia
- Cuando un objeto aparece, el cliente recibe un bloque de **creación** con todo su estado; después, solo bloques de **actualización** con los campos que han cambiado (una máscara de bits indica cuáles), y un bloque de **destrucción** cuando deja de verse.
- **Para nosotros:** estado por objeto con marcas de "cambiado" y envío por diferencias. Es lo que hace que el tráfico sea pequeño aunque haya mucha gente.

### 7. Base de datos asíncrona
- Las consultas van a un **pool de hilos** dedicado, con consultas preparadas, para que el bucle del juego nunca espere al disco.
- Los personajes se guardan periódicamente y al desconectarse, no en cada acción.
- **Para nosotros:** igual, y con transacciones en lo que no puede quedar a medias (comercio, botín, fabricación). Es justo el vídeo del exploit de duplicar objetos.

### 8. Contenido por datos y scripts
- Gran parte del comportamiento (IA de criaturas, misiones, diálogos) se define **en tablas de la base de datos** (SmartAI en TrinityCore), sin recompilar. Lo complejo se escribe en scripts C++, y existe un motor de Lua (Eluna) para extenderlo.
- **Para nosotros:** contenido en datos (JSON o tablas) desde el principio. Recompilar el servidor para cambiar un objeto sería un desastre para un juego que evoluciona cada semana con la comunidad.

### 9. Herramientas de administración
- Consola del servidor y **comandos de GM** dentro del juego (teletransportar, expulsar, dar objetos), archivo de configuración y logs por categorías.
- **Para nosotros:** comandos de GM y consola desde el día 1, que con una comunidad en vivo hacen falta para moderar.

### 10. Lo que hacen peor (y aprendemos de ello)
- Su protección contra trampas de movimiento es históricamente débil, porque el cliente original de WoW envía su posición. Nosotros controlamos el cliente: el servidor valida cada paso desde el principio.
- Son bases de código enormes, con mucha deuda técnica. Nuestro servidor debe quedarse pequeño y legible: es material del curso.

---

## El servidor C++ que tendría sentido para nosotros

**Ligero, porque no hay espacio en disco:** nada de Boost ni de dependencias enormes. Librerías pequeñas, la mayoría de un solo archivo o muy compactas:

| Para qué | Librería | Licencia |
|---|---|---|
| Red | ENet (UDP fiable) o una librería de WebSocket si hay versión web | MIT |
| Base de datos | SQLite al principio, libpq (Postgres) después | Dominio público / PostgreSQL |
| Contraseñas | Argon2 (implementación de referencia) | CC0 / Apache-2.0 |
| Logs | spdlog | MIT |
| JSON (contenido y configuración) | nlohmann/json | MIT |
| Tests | doctest | MIT |
| Compilación | CMake + las Build Tools de MSVC que ya tienes instaladas | — |

Todas son de licencia permisiva: no obligan a nada.

## Lo que cambia en el cliente Godot (importante)

El multijugador de alto nivel de Godot (RPCs, `MultiplayerSynchronizer`, `MultiplayerSpawner`) **solo funciona si el servidor también es Godot**: su protocolo interno no está pensado para hablar con otro programa. Con un servidor C++ propio:

- El cliente usa **la capa de red de bajo nivel de Godot**: `ENetConnection` (o `WebSocketPeer` si hay versión web) y paquetes en `PackedByteArray` con nuestros opcodes.
- Es exactamente como funciona WoW: un protocolo propio, con opcodes, entre el cliente y el servidor.
- **A comprobar pronto:** Godot incluye su propia versión de ENet. Hay que hacer una prueba mínima de conexión con un servidor C++ que use ENet estándar (mismo número de canales, misma compresión, sin el DTLS propio de Godot) antes de dar la decisión por cerrada.

**Alternativa** si se quiere mantener el multijugador de alto nivel de Godot: escribir la lógica pesada del servidor en C++ como **GDExtension** dentro de un servidor Godot sin ventana. Se conservan los RPCs de Godot y el rendimiento de C++ en lo crítico, pero se aleja de la arquitectura de WoW y obliga a compilar los bindings de Godot.

## Fuentes
- [Glosario de la wiki de desarrollo de WotLK (authserver, worldserver, realmd, mangosd)](https://wotlkdev.github.io/wiki/glossary)
- [Core Network: cómo se registran los manejadores de opcodes](https://wotlkdev.github.io/wiki/theory/core_network)
- [TrinityCore: código de WorldSession (procesado de paquetes por estado)](https://www.trinitycore.net/d6/da7/worldsession_8cpp_source)
- [TrinityCore: NGrid (temporizadores de visibilidad por grid)](https://trinitycore.net/d1/de5/ngrid_8cpp_source)
- [Foro de TrinityCore: el sistema de grids](https://talk.trinitycore.org/t/grid-system/30188)
- [AzerothCore: clase WorldSession](https://www.azerothcore.org/doxygen/d8/d74/classWorldSession.html)
- [AzerothCore: OpcodeHandler](https://www.azerothcore.org/doxygen/da/d15/classOpcodeHandler.html)
- [Repositorio oficial de AzerothCore](https://github.com/azerothcore/azerothcore-wotlk/)
- [Comparativa entre cores (sogladev)](https://sogladev.github.io/articles/cross-core-comparison)
- [Documentación de ENetConnection en Godot](https://docs.godotengine.org/en/4.5/classes/class_enetconnection.html)
