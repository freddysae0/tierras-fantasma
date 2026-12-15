# Bucle de calidad

Cómo un agente juega solo, encuentra lo que está mal y lo arregla hasta que el juego cumple el [criterio de calidad](criterio-de-calidad.md) (Q1-Q6). Se lanza con `/jugar` en Claude Code, o pidiéndole a cualquier agente que siga este documento.

## Las vueltas

1. **Jugar.**
   ```powershell
   powershell -ExecutionPolicy Bypass -File tools/jugar.ps1 -Compilar
   powershell -ExecutionPolicy Bypass -File tools/jugar.ps1 -Zonas
   ```
   La primera juega 10 minutos con cuenta y personaje nuevos. La segunda echa un vistazo a las 8 zonas iniciales.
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

## Reglas

- **Ningún arreglo toca la vara de medir.** No se relaja un criterio, un test ni el piloto automático para que algo pase.
- **Permiso para abrir ventanas:** quien lanza el bucle lo da al lanzarlo, solo para estas partidas.
- **Commits sí, push no.** Publicar lo pide la persona.
- **Si algo depende de una decisión de la persona** (lista "Pendiente de decidir" de `AGENTS.md`, cambiar el diseño), se apunta, se sigue con lo demás y se pregunta al final.
