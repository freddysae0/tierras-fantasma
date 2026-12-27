# client · el juego (Godot)

Proyecto Godot 4.7 en GDScript. Solo dibuja, anima, lee la entrada y enseña la interfaz: toda la lógica que importa la decide el servidor. La spec completa está en [`docs/arquitectura/cliente.md`](../docs/arquitectura/cliente.md).

**Estado (2026-12-08):** fases C0 a C5 hechas y C6-C7 en código: login y registro por HTTP, reinos, selección, creación y borrado de personajes, mundo por trozos con caché, movimiento libre con predicción, HUD (marcos, minimapa, chat, Brechas, personaje, equipo y mochila, opciones) y exportación a Windows (`client/build/windows/`). Probado contra los servidores reales hasta AUTH_OK; lo demás, contra el servidor simulado (`--mock`). Documentos ODD en `odd/tasks/cliente-*.md` y `esqueleto-del-cliente.md`.

## Uso (Windows, PowerShell)

| Comando | Qué hace | ¿Abre ventana? |
|---|---|---|
| `tools/client.ps1 check` | Importa el proyecto y comprueba que los opcodes generados están al día | No |
| `tools/client.ps1 test` | Ejecuta los tests (GUT) | No |
| `tools/client.ps1 run -- --mock` | Abre el juego con el servidor simulado | Sí |
| `tools/client.ps1 shots [carpeta]` | Abre el juego en el monitor principal, sin sonido, y guarda una captura de cada pantalla | Sí |
| `tools/client.ps1 taller` | Abre el taller (`dev/taller.gd`): jugadores, criaturas y jefes en pantalla. Un cambio en `data/*_cartoon.json` se ve al momento; uno en `cartoon/` se prueba y reabre la ventana donde estaba | Sí |

Antes de abrir una ventana, pregunta: el autor puede estar usando el ordenador.

Sin ventana y de punta a punta (la contraseña va en la variable de entorno, nunca en la línea de comandos):

```powershell
$env:TF_PASSWORD = 'prueba'; godot --headless --path client -- --mock --autologin=prueba --quit-after=3
```

Cuentas del servidor simulado (`dev/mock_server.gd`), todas con la contraseña `prueba`: `prueba` (entra), `suspendida` y `bloqueada` (para ver esos mensajes). Cinco fallos seguidos activan "Demasiados intentos".

Los logs del cliente están en `%APPDATA%\Godot\app_userdata\Tierras Fantasma\logs\` (un archivo JSON por línea y ejecución; se guardan los 5 últimos).

## Estructura

| Carpeta | Qué hay |
|---|---|
| `core/` | Autoloads `Log`, `Settings` y `Game`; logger JSON, ajustes, argumentos, textos |
| `net/` | `ByteBuffer`, `PacketCodec`, `PacketDispatcher`, `Transport` y `TransportEnet`; `opcodes.gd` **generado** por `tools/protocol/gen.py` (no se edita a mano) |
| `dev/` | Servidor y transporte simulados (`--mock`). No se exportan |
| `screens/` | Pantallas: `boot`, `login` (provisional) |
| `ui/` | Panel de depuración (`F3`) |
| `i18n/es.json` | Todos los textos del jugador; el código solo usa claves |
| `tests/` | Tests de GUT |
| `addons/gut/` | GUT 9.7.1 (MIT), solo para tests. No se exporta |

## Protocolo

Los opcodes salen de `shared/protocol/opcodes.json`. Después de cambiarlo: `python tools/protocol/gen.py`. Los tests comprueban que `client/net/opcodes.gd` está al día y que el cliente produce y lee exactamente los bytes de `shared/protocol/golden.txt`, igual que el servidor.

## Nota de licencias

GUT trae sus propias fuentes (Anonymous Pro, Courier Prime, Lobster Two) con licencia **OFL** para su panel del editor. Solo están en `addons/gut/`, que no se exporta: no llegan al juego.
