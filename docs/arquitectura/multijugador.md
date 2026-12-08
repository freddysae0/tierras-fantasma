# Arquitectura multijugador

> Estado: **diseño**, nada implementado. La arquitectura sigue la de los servidores de WoW; el estudio de los emuladores en los que nos basamos está en [`emuladores-wow.md`](emuladores-wow.md).

## Resumen

- **Cliente:** el juego, hecho en **Godot** (`client/`). Dibuja, anima, lee la entrada y enseña la interfaz. Nunca decide nada que importe.
- **Servidores:** propios, en **C++** (`server/`), con la autoridad sobre todo. Dos programas, como en WoW:
  - **authserver:** registro, login, contraseñas, sesiones y lista de reinos.
  - **worldserver:** el reino. Lista de personajes, creación y todo el juego.
- **Conexión:** protocolo propio con **opcodes** sobre **ENet** (`ENetConnection` de Godot en el cliente, ENet estándar en el servidor). Sin DTLS: la ENet estándar no habla el DTLS de Godot, así que el login va por HTTPS y el juego se cifra dentro del protocolo (AES-256-CBC + HMAC-SHA256 con claves derivadas del pase, ver [`23-protocolo-de-red.md`](../sistemas/23-protocolo-de-red.md)). El multijugador de alto nivel de Godot (RPCs, `MultiplayerSynchronizer`, `MultiplayerSpawner`) **no se usa**: solo funciona si el servidor también es Godot.

```
 Cliente Godot ──(1) login, TLS──► authserver ──► token de sesión + lista de reinos
      │
      └──(2) conexión con el token──► worldserver (un reino)
                                         ├── mapa: continente San Borondón  (hilo propio)
                                         ├── mapa: continente Antilia       (hilo propio)
                                         └── …
 Bases de datos: auth · characters · world   ·   job de batallas cada 6 h   ·   logs, métricas, trazas
```

## Cuentas y personajes (como en WoW)

**Una cuenta, varios personajes** (hasta 10 por reino), cada uno con su raza, clase, aspecto y nombre.

### El flujo
1. **Login** (cliente): usuario y contraseña viajan cifrados al **authserver**, que los compara con el hash guardado (Argon2) y devuelve un **token de sesión** firmado y de corta duración, más la **lista de reinos**.
2. **Lista de reinos:** al principio, uno solo ("Brumaria").
3. **Conexión al reino:** el cliente se conecta al **worldserver** y lo primero que envía es el token. Si no es válido, se cierra la conexión. Hasta entonces, esa sesión no puede hacer nada más.
4. **Selección de personaje:** el reino envía la lista de personajes de la cuenta. El jugador elige uno, crea uno nuevo o borra uno.
5. **Creación de personaje** (pantalla aparte, como en WoW):
   - **Raza**, y con ella la **facción** (Sello o Velo).
   - **Clase**, solo entre las permitidas para esa raza (tabla en [`docs/lore/razas.md`](../lore/razas.md)).
   - **Aspecto:** cuerpo, tono de piel, cara, peinado y color de pelo, barba, con las capas del generador LPC.
   - **Nombre:** único en el reino, de 2 a 12 letras, con filtro de palabras ofensivas.
   - Vista previa del personaje animado.
6. **Entrar en el mundo:** el personaje aparece en la zona inicial de su raza, con una pequeña introducción al lore, y los jugadores cercanos lo ven aparecer.

### Seguridad mínima desde el primer día
- Contraseñas con **Argon2**, nunca en texto plano ni en los logs.
- **TLS** en todas las conexiones.
- Límite de intentos de login por cuenta e IP.
- Un solo personaje conectado por cuenta: si entras desde otro sitio, se cierra la sesión anterior (como en WoW).
- Edad mínima y aceptación de la política de privacidad al registrarse (RGPD).

## Bases de datos (como en los emuladores de WoW)

| Base | Qué guarda | Quién la usa |
|---|---|---|
| **auth** | Cuentas, hashes de contraseñas, baneos, sesiones, reinos | authserver (y el worldserver para validar sesiones) |
| **characters** | Lo que cambia al jugar: personajes, inventarios, equipo, posiciones, profesiones, estado de las Brechas | worldserver |
| **world** | El contenido, que no cambia al jugar: plantillas de objetos, criaturas, recetas, misiones, botín, textos; y la semilla del mundo | worldserver (solo lectura) |

SQLite para empezar; PostgreSQL cuando haga falta. Las consultas van en hilos aparte para que el bucle del juego no espere nunca al disco. Lo que no puede quedar a medias (comercio, botín, fabricación) va en transacciones.

## El worldserver por dentro

- **Una sesión por conexión** con su cola de paquetes. Cada paquete lleva un **opcode** con su manejador y el estado en que se acepta (sin autenticar, eligiendo personaje, en el mundo). Lo que llega en el estado equivocado se descarta. Máximo de N paquetes por sesión y actualización.
- **Bucle con tick fijo** (unos 50 ms).
- **Un mapa por continente**, cada uno actualizado en su propio hilo.
- **Trozos de 64 × 64 casillas** generados por semilla en el servidor, que se cargan cuando un jugador se acerca y se descargan cuando se quedan vacíos. **Celdas** dentro de cada trozo para las búsquedas de "quién está cerca".
- **Visibilidad:** a cada jugador solo se le envía lo que está dentro de su radio de visión.
- **Envío por diferencias:** un bloque de creación cuando un objeto aparece, solo los campos cambiados después, y un bloque de destrucción cuando deja de verse.
- **Contenido por datos** (tablas o JSON), no por código: cambiar un objeto no exige recompilar.
- **Comandos de GM y consola** desde el principio, para moderar.

## El mundo por semilla

- **El servidor genera los trozos** a partir de la semilla y se los envía al cliente cuando se acerca; el cliente los guarda en caché (semilla + trozo + versión).
- Una sola implementación del generador (en C++), validación del movimiento contra el terreno real y niebla de guerra de verdad.
- La base de datos solo guarda los cambios de los jugadores sobre el mundo generado.

## Movimiento y acciones

- **Libre**, no por casillas (decisión de 2026-12-08). El cliente envía sus **entradas** (dirección y número de secuencia, unas 20 por segundo), no su posición.
- El cliente mueve a su personaje al momento (**predicción**); el servidor simula las entradas en su tick, choca contra el terreno real y devuelve la posición buena con la última secuencia procesada, y el cliente corrige (**reconciliación**). A los demás jugadores se les ve con la posición del servidor, interpolada.
- El cálculo del movimiento se implementa en C++ y en GDScript, y un archivo de casos compartido demuestra que los dos dan lo mismo. Detalle en [`cliente.md`](cliente.md).
- **Cualquier acción** (atacar, recolectar, fabricar, comerciar, hablar) sigue la misma regla: el cliente pide, el servidor valida y aplica, y el resultado llega a todos los que lo tienen a la vista.
- Nunca decide el cliente: inventario, experiencia, botín, resultado de una batalla, la hora de la campana.

## Las batallas cada 6 horas

No son tiempo real: son un **job programado** en el worldserver. A la hora de la campana lee las elecciones de todos (atacar o defender una Brecha), resuelve con azar con semilla (reproducible), guarda el resultado en una transacción y avisa a los clientes conectados. Lo que hay que preparar es el pico de conexiones justo antes de la campana.

## Stack del servidor (ligero: sin Boost ni dependencias enormes)

| Para qué | Librería | Licencia |
|---|---|---|
| Red | ENet | MIT |
| Base de datos | SQLite, y libpq (PostgreSQL) después | Dominio público / PostgreSQL |
| Contraseñas | Argon2 (implementación de referencia) | CC0 / Apache-2.0 |
| Logs | spdlog | MIT |
| JSON | nlohmann/json | MIT |
| Tests | doctest | MIT |
| Compilación | CMake + Build Tools de MSVC | — |

Observabilidad: logs estructurados, métricas y trazas desde el primer día.

## Escalado
- Al principio, un reino en un solo proceso, con un hilo por continente.
- Si crece, cada continente puede ir a su propia máquina y viajar entre continentes es un traspaso entre servidores. Todos confían en el mismo authserver.

## Pendiente de decidir
- **Comprobar pronto** que `ENetConnection` de Godot (que trae su propia versión de ENet) conecta con un servidor C++ que use ENet estándar.
- Dónde se alojan los servidores (un VPS basta al principio).
