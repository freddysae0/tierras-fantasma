# Prueba de carga

Averigua **cuántos jugadores a la vez aguanta el worldserver** con jugadores de mentira: bots sin gráficos que hablan el protocolo de verdad.

```powershell
powershell -ExecutionPolicy Bypass -File tools/carga.ps1
```

Compila en Release si falta algún programa (por la cola de `turno.ps1`), monta sus propios servidores y deja `informe.md` y `resultado.json` en `server/out/carga/informes/<fecha>/`. Usa los puertos 7600 y 7601 y bases de datos nuevas: no toca ninguna partida abierta.

## Las piezas

| Pieza | Qué hace |
|---|---|
| [`tools/carga.ps1`](../../tools/carga.ps1) | El comando. Compila si hace falta y llama al siguiente |
| [`tools/carga.py`](../../tools/carga.py) | Arranca los servidores, prepara las cuentas, sube por escalones, mide, para y escribe el informe |
| [`server/tools/loadbots/`](../../server/tools/loadbots/) | `tf_loadbots`: los bots. Varios hilos, cada uno con su grupo de bots |
| `World.TickTraceFile` | Opción del worldserver, apagada por defecto: una línea por tick con lo que tarda cada parte |

## Qué hace un bot

1. Pide el pase al authserver por **HTTPS**, conecta por **ENet** y **cifra** la conexión, como el cliente.
2. Entra con su personaje (nivel 12, mitad de cada facción) y pide los trozos del mapa que no tiene.
3. **Anda:** una entrada cada 50 ms. Si se choca, prueba por otro lado.
4. **Pelea:** busca un objetivo, se acerca, ataca y lanza sus hechizos. Repartidos, contra criaturas; juntos, contra jugadores de la otra facción. Si muere, libera el espíritu y vuelve a por su cuerpo.
5. **Habla** cada 12-28 s: cuatro de cada cinco mensajes en voz alta y uno en General.
6. **Elige en las Brechas** cada 15-45 s.
7. Manda un **ping** cada segundo.

## Los dos escenarios

- **Repartidos:** cada bot en un cementerio distinto del mapa. Casi nadie se ve. Es lo que cuesta el mundo.
- **Juntos:** todos en un prado de una zona en disputa, a 7 casillas o menos del centro, peleándose. Todos se ven. Es lo que cuesta una multitud: la plaza el día de un vídeo o una pelea por una Brecha.

## Opciones

| Opción | Por defecto | Qué es |
|---|---|---|
| `-Compilar` | — | Compila aunque ya existan los programas |
| `--escenario` | `los-dos` | `repartidos`, `juntos` o `los-dos` |
| `--escalones` | `10,25,50,100,200` | Bots a la vez en cada escalón |
| `--segundos` | 5 | Lo que se mide en cada escalón. Para fiarse del p99, 30 o más |
| `--espera` | 30 | Segundos, como mucho, que espera en cada escalón a que otros programas dejen libre el ordenador |
| `--margen-mb` | 1000 | Memoria libre del ordenador por debajo de la cual para |
| `--sin-cifrar` | — | Sin cifrado, para saber cuánto cuesta |
| `--campana` | 0 | Minutos hasta que suene la campana de las Brechas. 0 = no suena |
| `--hilos` | 4 | Hilos de los bots |

## Cómo se lee el informe

- **Aguanta N jugadores:** el último escalón en el que entraron todos, no se cayó nadie el **p95 del tick** no pasó de 50 ms y el **p95 del movimiento** no pasó de 250 ms.
- **Tick:** solo el trabajo, sin la espera hasta el siguiente. `Ticks/s` tiene que ser casi 20 (Windows despierta el bucle algo tarde).
- **Movimiento:** desde que el bot manda una entrada hasta que el servidor la confirma. Es lo que nota quien juega. **Ping** es lo mismo sin simular nada.
- **Baja / sube:** por jugador, con las cabeceras de UDP e IP.
- **Núcleos:** cuántos usa el worldserver. El mundo va en un solo hilo: cerca de 1, está lleno.
- **CPU ajena** y **Fiable:** si otros programas gastan más del 25 % del procesador, o si los bots van tarde, la medida no vale. Mientras mide, el comando ocupa el turno de compilar C++ de `turno.ps1`. Los bots corren en la misma máquina que el servidor, así que compiten con él.

## Resultado (26/12/2026)

i5-10400F, Release, cifrado, 8 s por escalón. **Es una primera cifra, no la definitiva:** el ordenador estaba ocupado por otras sesiones y solo el escalón de 150 repartidos cumplió la condición de CPU ajena. Lo ajeno frena al servidor, así que en vacío debería salir igual o mejor.

| Escenario | Aguanta | Empieza a fallar | Por qué |
|---|---|---|---|
| Repartidos | **150** | 200 | El movimiento tarda 300 ms en confirmarse (tick p95 de 37 ms). Con 300, tick p95 de 79 ms |
| Juntos | **75** | 100 | Dudoso: una pasada lo aguantó (tick p95 de 38 ms) y otra no (59 ms) |

Repartidos, última pasada: 150 bots, tick p50 16,6, p95 19,1 y p99 21,2 ms; 268 kbit/s de bajada por jugador; 57 MB de memoria. Ningún bot se desconectó en los escalones medidos y la memoria no pasó de 63 MB: ni una cosa ni la otra son el límite. En una pasada descartada hubo un tick suelto de 563 ms con 50 bots, sin explicar.

El ancho de banda importa al elegir alojamiento: 100 jugadores juntos bajan unos 630 kbit/s cada uno, **63 Mbit/s** de subida para el servidor.

### El cuello de botella: un paquete cifrado por cada movimiento que ve cada jugador

- Enviar (`flush`) es el 71 % del tick con 200 repartidos y el 86 % con 100 juntos. Las criaturas no llegan a 2 ms.
- Más del 90 % de los paquetes son `SMSG_MOVE_UPDATE`: 70.000 por segundo con 100 juntos. Crecen con el cuadrado de la gente que se ve.
- Cada paquete cuesta unos 7 µs cifrado y unos 2 µs sin cifrar (`--sin-cifrar`). Con 100 juntos, el tick p95 baja de 38 a 13 ms sin cifrar. `PacketCipher::seal` genera un IV aleatorio, prepara la clave AES y calcula un HMAC en **cada** paquete, y le suma entre 53 y 68 bytes.

## Arreglos propuestos

Sin hacer. Por orden; cada uno con la prueba que diría si ha funcionado.

| # | Arreglo | Prueba |
|---|---|---|
| 1 | **Juntar los movimientos:** un solo paquete por jugador y tick con todos los que ve (opcode nuevo, cambia el cliente) | `--escenario juntos --escalones 100,200`: los paquetes por segundo bajan más de 10 veces y 200 juntos pasan |
| 2 | **Vaciar la cola de movimientos atrasados:** `apply_next_input` aplica uno por tick, así que un retraso ya no se recupera (hasta 10 × 50 ms). Aplicar dos por tick mientras haya atraso, sin permitir ir más deprisa de media | Test: 8 entradas de golpe y después una por tick; en 10 ticks la cola queda en 1 o menos. Y 200 repartidos con el movimiento p95 por debajo de 250 ms |
| 3 | **Preparar la clave AES una vez por sesión**, no por paquete. No cambia el protocolo | Los vectores de prueba del cifrado siguen iguales y `flush` baja con los mismos paquetes por segundo |
| 4 | **Contar paquetes sin crear textos:** `count_packet` monta cuatro cadenas por paquete; usar una tabla por opcode | Los mismos contadores y menos `flush` con `--sin-cifrar` |
| 5 | **Avisar menos de quien está lejos** (por ejemplo, 10 veces por segundo en vez de 20) | Paquetes por segundo en `juntos`, y mirar en el cliente que no va a saltos |

### Un fallo encontrado de paso: el authserver a veces no daba el pase (arreglado)

Con mucha gente entrando, `POST /v1/realm-ticket` responde a veces **500 sin escribir nada en el log**: 3 y 1 de 400 en dos preparaciones; en una prueba aparte, 7 de 480 con otro proceso escribiendo en `auth.db` y 0 de 100 sin él.

Causa más probable (el mecanismo está reproducido en SQLite; la excepción no se ha visto en el servidor): `AuthService::realm_ticket` tiene abierta la lectura de `realmlist` cuando inserta el pase. Si otro proceso escribe entre medias, SQLite devuelve `SQLITE_BUSY_SNAPSHOT` al momento, sin esperar el `busy_timeout`.

- **Arreglo, hecho:** la transacción se abre antes de leer, también al recuperar la cuenta, sancionar y cambiar el nivel de acceso. Cualquier excepción de una ruta queda en el log (`auth.route_failed`).
- **Prueba:** 480 pases con otro proceso escribiendo en `auth.db`: ni un 500. Al ser código de login, pasa por el verificador.

## Lo que no mide

- Una red de verdad: todo va por `127.0.0.1`, sin pérdidas ni retrasos.
- Grupos, comercio, misiones, botín y mazmorras.
- Otro procesador: los números son de este ordenador.
