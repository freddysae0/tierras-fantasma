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

## Lo que no mide

- Una red de verdad: todo va por `127.0.0.1`, sin pérdidas ni retrasos.
- Grupos, comercio, misiones, botín y mazmorras.
- Otro procesador: los números son de este ordenador.
