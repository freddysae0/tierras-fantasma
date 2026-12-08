# Esqueleto del cliente
Fases C0 y C1 de [`docs/arquitectura/cliente.md`](../../docs/arquitectura/cliente.md): el proyecto Godot en `client/`, con su estructura, ajustes de pixel art, logs, tests, argumentos de arranque, la capa de red independiente del transporte y un servidor simulado con el que llegar a una pantalla de login provisional. Fuera de alcance: el movimiento (C4), las pantallas de verdad (C2), el mundo (C3) y el arte.
Rama: feature/esqueleto-del-cliente · Runner de tests: `tools/client.ps1 test` (GUT sin ventana: `godot --headless --path client -s addons/gut/gut_cmdln.gd -gexit`)

## Specs
S1. Estructura: "Vamos a comenzar a hacer el cliente con todo lo que esto conlleva". Proyecto Godot 4.7 en `client/` con las carpetas de `cliente.md` (core, net, screens, world, characters, ui, i18n, assets, tests).
    Aceptación: `godot --headless --path client --quit` abre el proyecto sin errores ni avisos. Comprobación: `tools/client.ps1 check`.
S2. Ajustes de píxel: base 960 × 540, estiramiento `viewport`, aspecto `expand`, escala entera, filtro `nearest`, ajuste al píxel.
    Aceptación: los valores están en `project.godot`; un test lee los ajustes del proyecto y los comprueba.
S3. Autoloads: `Log` (JSON por línea con `ts`, `level`, `service: "client"`, `event` y campos, en `user://logs/`, 5 archivos como máximo), `Settings` (`user://settings.cfg` con valores por defecto) y `Game` (estado y cambio de pantallas).
    Aceptación: tests del formato JSON (escapado incluido), de la rotación y de los valores por defecto de los ajustes. Nunca se escribe una contraseña o un token: test que lo comprueba con los campos marcados como sensibles.
S4. Textos fuera del código: `client/i18n/es.json` cargado como traducción al arrancar; las pantallas usan claves.
    Aceptación: test que recorre las escenas y falla si una etiqueta tiene texto escrito que no es una clave.
S5. Paquetes y opcodes, con el mismo formato que el servidor (`esqueleto-del-servidor.md`, S5): `ByteBuffer` little-endian para enteros u8/u16/u32/u64/i32, flotantes y textos UTF-8 con longitud; cabecera opcode u16 + longitud u16.
    Aceptación: tests de ida y vuelta, lecturas fuera de límites rechazadas, cabeceras inválidas o longitudes mayores que el paquete rechazadas. Y un test con bytes fijos que también pasa en el servidor (mismos bytes, mismo resultado).
S6. Transporte: interfaz `Transport` (conectar, enviar, `poll`, señales de conectado, desconectado con motivo y paquete recibido) y su implementación simulada `transport_mock.gd`, que responde a un login de prueba. El mock (en `client/dev/`) queda fuera de la exportación.
    Aceptación: tests del despacho de paquetes por opcode y estado (aceptado, descartado por estado, opcode desconocido) usando el mock; el filtro de exportación excluye `dev/`.
S6b. Transporte ENet: "quiero Net, no quiero WebSocket". `transport_enet.gd` con `ENetConnection`, cifrado DTLS, canal fiable y ordenado para casi todo y no fiable secuenciado para el movimiento; desconexión con motivo.
    Aceptación: test que levanta un host ENet local en Godot, conecta, intercambia un paquete por cada canal y se desconecta. La prueba contra el servidor C++ con ENet estándar queda apuntada para cuando el servidor tenga red.
S7. Arranque y argumentos: `--mock`, `--server`, `--autologin` (contraseña desde `TF_PASSWORD`), `--quit-after`, `--mute`, `--window-position`, `--shots`.
    Aceptación: tests del lector de argumentos; con `--mock --autologin=prueba --quit-after=3` el log muestra `client.started`, `auth.login_result` con `ok: true` y `client.stopped`.
S8. Pantalla de login provisional (sin arte): cuenta, contraseña, "Recordar cuenta", botón Entrar, mensajes de error de `cliente.md`, conectada al mock.
    Aceptación: test de la lógica de la pantalla con el mock (éxito, error de credenciales, demasiados intentos). Captura con `--shots` **solo con permiso para abrir una ventana**.
S9. Observabilidad: eventos `client.started`, `client.stopped`, `net.connected`, `net.disconnected`, `auth.login_result`, `client.error`; panel `F3` con FPS y paquetes por segundo.
    Aceptación: los tests de S6-S8 comprueban que se emiten los eventos con sus campos.
S10. Script de uso: `tools/client.ps1` con `check`, `test`, `run` y `shots`, que encuentra el Godot instalado con winget.
    Aceptación: los cuatro comandos funcionan desde una terminal normal de PowerShell.

## Tasks
- T0 | — | Decisiones de la persona: ENet (L5), opcodes compartidos y permiso para GUT (L6), fuente (L7) | hecho | commit: —
- T1 | S1, S2, S10 | principal: proyecto Godot, carpetas, ajustes de píxel, `tools/client.ps1`, GUT en `addons/` | hecho | commit: 34aa4d0
- T2 | S3, S4 | principal: autoloads Log, Settings y Game; traducciones (tests primero) | hecho | commit: 22e3ed6
- T3 | S5, S6, S6b | principal: ByteBuffer, paquetes, opcodes generados, Transport, mock y ENet con DTLS; test de bytes de `golden.txt` compartido con el servidor | hecho | commit: 80093c5
- T4 | S7, S8, S9 | principal: arranque, argumentos, login provisional, eventos y panel F3 | hecho | commit: 6ae913c (capturas: ver L12)
- T5 | S1-S10 | principal: tests en verde, ejecución con `--mock` sin ventana; actualizar `client/README.md`, `AGENTS.md` y `docs/` | hecho | commit: eb1736b

## Log
L1. Petición original, palabra por palabra: "Vale, para tierras fantasmas. Vamos a comenzar a hacer el cliente con todo lo que esto conlleva. Definimos la spec primero y todo lo que vamos a necesitar."
L2. Decisión del principal: el cliente completo son varias funcionalidades grandes. La spec general vive en `docs/arquitectura/cliente.md` (fases C0-C7) y este documento cubre solo C0 y C1, igual que el servidor empezó por su esqueleto.
L3. Comprobado: Godot 4.7.2 instalado con winget y plantillas de exportación 4.7.2 en `%APPDATA%\Godot\export_templates`.
L4. La carpeta está en la rama `feature/esqueleto-del-servidor`, con trabajo del servidor sin commitear de otra sesión. No se cambia de rama ni se hace commit hasta que el servidor esté commiteado.
L5. Corrección de la persona, palabra por palabra: "El movimiento no será por casillas, el movimiento será bastante libre. Y quiero Net, no quiero WebSocket." ("Net" = ENet). Se actualizan `cliente.md`, `multijugador.md`, `idea.md` y `AGENTS.md`. Sin versión web.
L6. Respuesta de la persona, palabra por palabra: "Sí, parallels opcodes usa un archivo compartido. Sí, te doy permiso para descargar el add-on de test." Se decide la fuente única `shared/protocol/opcodes.json` con generador para C++ y GDScript, y la descarga de GUT. Se avisa a la sesión del servidor.
L7. Respuesta de la persona sobre la fuente, palabra por palabra: "Que la dibuje Claude". No se permite OFL. La fuente bitmap propia es trabajo de arte; este esqueleto usa la fuente por defecto de Godot hasta que exista.
L8. Implementación en la rama `feature/esqueleto-del-cliente`, en un worktree (`.claude/worktrees/cliente`) para no tocar la carpeta de la sesión del servidor. Se trae el protocolo compartido con un merge de `feature/esqueleto-del-servidor` (5752b04) y se añade el destino `client/net/opcodes.gd` a `tools/protocol/gen.py`.
L9. Decisiones del principal: textos en `es.json` en lugar de `es.csv` (Godot importa los CSV por su cuenta y deja archivos generados); el mock vive en `client/dev/` y se carga por ruta, para que la exportación pueda excluirlo sin romper nada; `export_presets.cfg` y los `.import` pasan a subirse (Godot recomienda versionar los `.import`; el preset no lleva secretos); el cierre local de la conexión (`local_close`) se distingue del cierre del servidor (`server_closed`), porque al salir del juego aparecía un login fallido falso en el log.
L10. GUT 9.7.1 (MIT) descargado del repositorio oficial (`bitwes/Gut`). Trae fuentes OFL para su panel del editor; viven solo en `addons/gut/`, que no se exporta. Se avisa a la persona.
L11. Pruebas observadas: `tools/client.ps1 test` → 56 tests, 56 en verde (incluida una conexión ENet real con DTLS y certificado autofirmado contra un host local). `TF_PASSWORD=prueba godot --headless --path client -- --mock --autologin=prueba --quit-after=3` → `client.started`, `ui.screen_changed`, `net.connected`, `auth.login_result` (`ok: true`), `net.disconnected` (`local_close`), `client.stopped` (`exit_code: 0`). Sin comprobar: la captura con `--shots` y el panel F3 en pantalla, porque abren una ventana; y la conexión con el authserver C++, que aún no tiene red.
L12. Con permiso de la persona ("Sí, ábrelo"): `tools/client.ps1 shots` abre el juego en el segundo monitor (detectado solo), sin sonido y sin quitar el foco (`override.cfg` temporal con `no_focus`), y guarda `login.png` y `login_f3.png` en `client/build/shots/` (ignorado en git). Se ven los textos traducidos, el aviso "Servidor simulado" y el panel F3 con FPS 182, ping "—" y paquetes por segundo. La espera antes de la captura del panel pasa de 1 a 2 segundos: con 1 segundo el contador de FPS todavía marcaba 1.
