# Bucle de calidad

Cómo un agente juega solo, encuentra lo que está mal y lo arregla hasta que el juego cumple el [criterio de calidad](criterio-de-calidad.md) (Q1-Q6). Se lanza con `/jugar` en Claude Code, o pidiéndole a cualquier agente que siga este documento.

## Las vueltas

1. **Jugar.**
   ```powershell
   powershell -ExecutionPolicy Bypass -File tools/jugar.ps1 -Compilar
   powershell -ExecutionPolicy Bypass -File tools/jugar.ps1 -Zonas
   powershell -ExecutionPolicy Bypass -File tools/jugar.ps1 -Multijugador
   ```
   La primera juega 10 minutos con cuenta y personaje nuevos. La segunda echa un vistazo a las 8 zonas iniciales. La tercera juega con [tres clientes a la vez](#la-partida-multijugador).
2. **Mirar.** Abrir **todas** las capturas (`py tools/hojas.py <carpeta>` las junta de cuatro en cuatro, a tamaño real) y leer `report.json` y los logs. El informe ayuda a encontrar fallos; no sustituye a mirar.
3. **Apuntar.** Cada cosa fea, rota o que incumple una regla es una spec `S#` en [`odd/tasks/calidad-del-juego.md`](../../odd/tasks/calidad-del-juego.md), con su regla (Q#), la captura o el log que lo prueba y de quién es.
4. **Clasificar** según [ODD](odd.md). Pequeño: se arregla directo. Grande: se documentan sus specs antes de tocar el código.
5. **Arreglar**, primero el test que falla y luego el cambio mínimo. Un commit pequeño por arreglo.
6. **Verificar.** Pasar todos los tests, volver a jugar y dar un veredicto por regla. El verificador es otro agente, no quien hizo el arreglo.
7. **¿Cumple las seis?** Si no, se vuelve al paso 1 con una partida nueva. Si sí, se acaba.

## Quién hace qué

| Parte | Quién | Qué archivos |
|---|---|---|
| Jugar, mirar, apuntar, clasificar y hacer los commits | Agente principal | `odd/tasks/calidad-del-juego.md`, `client/dev/`, `tools/` |
| Servidor | Subagente `escritor` | `server/` |
| Cliente | Subagente `escritor` | `client/`, menos `client/assets/` |
| Arte | Codex | `client/assets/` y sus generadores; su documento es [`calidad-arte.md`](../../odd/tasks/calidad-arte.md) |
| Veredicto | Subagente `verificador` | Ninguno: solo lee y ejecuta |

Un fallo de arte se apunta para Codex y no se arregla aquí. Un cambio del protocolo (`shared/`) toca a los dos lados: lo reparte el agente principal.

## Qué hace `tools/jugar.ps1`

- Arranca su **propio** authserver y worldserver (puertos 7500 y 7501) con bases de datos nuevas. No toca los servidores abiertos ni las cuentas, los ajustes o los logs del jugador.
- Abre el cliente en el monitor principal, sin sonido y sin quitar el foco.
- El piloto automático (`client/dev/auto_player.gd`) pulsa los botones y las teclas de verdad: se registra, crea personaje, entra, abre todas las ventanas, habla con los PNJ, pelea, saquea, muere, nada, explora, sale y vuelve a entrar.
- Deja en `client/build/partidas/<fecha>/` las capturas numeradas, los logs y `report.json`:

| Campo | Qué dice | Regla |
|---|---|---|
| `problems` | Botones que no responden, ventanas que no se abren, combates que no acaban | Q1 |
| `ui_problems` | Textos cortados, fuera de su sitio, solapados, en inglés o con la clave a la vista | Q2 |
| `entities` | Todo lo visto: nivel mínimo y máximo, y si se dibujó sin su arte | Q3, Q4 |
| `motion` | Fotogramas largos, quietos o hacia atrás al andar, saltos y correcciones del servidor | Q5 |

## La partida multijugador

`-Multijugador` abre tres clientes reales contra el mismo servidor: A y B, del Sello, y C, del Velo. Cada uno se registra y crea su personaje por el camino normal, y los tres siguen el mismo guion:

1. **Zona inicial.** A y B se ven con su nombre, raza y aspecto. El clic derecho de A sobre B no ataca.
2. **Territorio seguro.** A y C son de nivel 12, pero el ataque se rechaza, con aviso.
3. **Tierras Rasgadas.** Los tres se ven en el mundo, en el minimapa y en el mapa.
4. **Andar.** A anda y corre; B y C miden si lo ven sin saltos ni parones.
5. **Combate.** A ataca a C con clic derecho y con una habilidad, y C se defiende. Uno muere y los otros ven el cuerpo; vuelve como ánima, que los vivos no ven, y al resucitar lo ven otra vez.
6. **Aliados.** A no puede atacar a B en la zona en disputa.
7. **Irse.** B sale y vuelve con nivel 9: C no puede atacarlo. A se aleja y C se desconecta: dejan de verse.

Cómo funciona:

- El guion está en `client/dev/group_player.gd`. Los clientes se esperan con archivos en `sync/` (`<paso>.<quién>.json`), no con pausas a ojo. Los botones se pulsan cuando se pueden pulsar. Si uno de los tres no llega a entrar, la partida acaba y la consola dice quién.
- `tools/multijugador.py` abre los clientes y prepara el nivel y el sitio en la base de datos de la partida, con los personajes fuera del mundo. El servidor no tiene ningún atajo.
- Los clics son eventos de ratón que pasan por la interfaz. No mueven el puntero de quien usa el ordenador.
- El color se lee de lo que se dibuja: el texto del nombre y los puntos de la captura.
- Si falta memoria para tres ventanas, B juega sin ella y no deja capturas: lo que se mira en la imagen queda "sin comprobar".
- `-Social` (en vez de `-Multijugador`) abre solo dos clientes, A y B, y prueba con los botones de las ventanas la hermandad, la fama, la privacidad, los canales y la facción vigilada (`client/dev/social_player.gd`).
- `-AtaquePorProtocolo` es para ensayar: si el clic no ataca, se lo pide al servidor. El informe apunta igual que el clic falló.

Deja una carpeta por cliente (`A/`, `B/`, `C/`) con sus capturas y su `report.json`, y un `report.json` común con `checks`: paso, spec, quién lo mira, qué, y si se cumple (`true`, `false` o `null` si no se pudo comprobar). Una comprobación que falla no para la partida ni cambia el código de salida: hay que leerlas.

Con `-Viaje`, un solo cliente crea un personaje, lo dejamos en un muelle (`tools/al_muelle.py`) y toma el primer barco: habla con el capitán, embarca, cruza a otro continente, desembarca y echa a andar. El informe dice por dónde pasa y si hay tirones. Dura unos 3 minutos.

Con `-Botin` en vez de `-Multijugador`, los tres son del Sello, hacen grupo y se reparten el botín de ocho criaturas: los cuatro modos, nadie contesta, irse, volver a tiempo y salir del grupo (`client/dev/loot_player.gd`). Las criaturas usan una copia de los datos en la que siempre sueltan algo que sortear (`tools/partida_botin.py`). Al final se cuentan los objetos en la base de datos, y si falta o sobra uno la partida falla. Dura unos 6 minutos.

Tests: `py -m unittest discover -s tools/tests` y los del cliente.

## Reglas

- **Ningún arreglo toca la vara de medir.** No se relaja un criterio, un test ni el piloto automático para que algo pase.
- **Permiso para abrir ventanas:** quien lanza el bucle lo da al lanzarlo, solo para estas partidas.
- **Commits sí, push no.** Publicar lo pide la persona.
- **Si algo depende de una decisión de la persona** (lista "Pendiente de decidir" de `AGENTS.md`, cambiar el diseño), se apunta, se sigue con lo demás y se pregunta al final.
