# Calidad del juego
Bucle de jugar, mirar, apuntar, arreglar y verificar hasta cumplir `docs/proceso/criterio-de-calidad.md` (Q1-Q6). Proceso en `docs/proceso/bucle-de-calidad.md`. Queda fuera el arte (`client/assets/`), que lleva Codex en `calidad-arte.md`.
Rama: feature/esqueleto-del-servidor · Tests: `tools/client.ps1 test` y `tools/server.ps1 test` · Partida: `tools/jugar.ps1`

## Specs
S1. "la idea sería que tú puedas dar la orden de jugar en cualquier momento, puedas jugar una sesión sin mí y detectar todo lo que está mal".
    Aceptación: un comando juega de principio a fin contra los servidores reales y deja capturas e informe. Comprobación: `tools/jugar.ps1` termina con código 0.
S2. "solo vas a parar cuando cumplas con los criterios de aceptación".
    Aceptación: un verificador independiente da *cumple* a Q1-Q6 en la misma versión. Comprobación: tabla de veredictos en el Log.

## Tasks
- T1 | S1 | Piloto automático, entorno aislado, proceso y orden `/jugar` · principal | en curso | commit: —
- T2 | S2 | Vueltas del bucle · principal, escritores y verificador | pendiente | commit: —

## Log
L1. Petición original, palabra por palabra: "Mira, tienes una herramienta dentro de las tools en la carpeta que se llama Shots. Está dentro del archivo del client.ps1. Y básicamente con esto puedes sacar capturas de cada pantalla. Así puedes ver lo que realmente está mal, feo o roto, y lo que realmente está bien. Entonces, la idea sería que tú puedas dar la orden de jugar en cualquier momento, puedas jugar una sesión sin mí y detectar todo lo que está mal. El bucle sería el siguiente: miras las capturas de todo lo que pasó una vez que ya le diste a jugar y estuviste jugando. Luego apuntas cada cosa fea, rota o que esté mal siguiendo el criterio de aceptación. Luego clasificas siguiendo el patrón de diseño ODD, que es el que tenemos en el repo. Básicamente lo que se pueda, o sea, lo pequeño se arregla directo, lo grande se documenta y se arregla mediante SSD. Para arreglar cualquier cosa que veas que esté rota, haces test primero y luego commit pequeño. Luego, el verificador debería volver a mirar. ¿Cumple la vara de medir? Si no, vuelve hacia el punto 1, que sería revisar las capturas. Quiero que te encargues de crear el bucle, el loop. Los criterios de aceptación los tienes arriba, lo acabas de crear tú. Puedes usar mi computadora, todo lo que tú quieras. Y solo vas a parar cuando cumplas con los criterios de aceptación. Ahora, para hacer este trabajo vamos a usar subagentes. Vamos a tener un subagente para el servidor, un subagente para el cliente y uno para el arte. Pero este del arte se va a encargar Codex. Así que tú no te preocupes por ese."
L2. Línea base (2026-12-15, 1c78bd1): cliente, 122 de 126 tests pasan, 2 fallan (alias de Python de la Microsoft Store; movimiento v2) y 2 pendientes. Los dos fallos se arreglan con `py` y al fusionar `feature/esqueleto-del-cliente`.
