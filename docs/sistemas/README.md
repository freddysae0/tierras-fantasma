# Sistemas del juego: catálogo y specs

Todo lo que tiene que tener Tierras Fantasma (20 specs, 692 requisitos) para ser un MMO completo, tomando como referencia la estructura de World of Warcraft y de sus emuladores (TrinityCore, AzerothCore, CMaNGOS). Cada sistema tiene su **spec** en esta carpeta (formato en [`_plantilla.md`](_plantilla.md)): requisitos numerados, datos, mensajes cliente-servidor, reglas anti-trampas, observabilidad, casos de prueba y preguntas abiertas.

> **Las specs no son implementación.** Cuando se implemente un sistema, su trabajo se organiza con ODD ([`docs/proceso/odd.md`](../proceso/odd.md)): las specs de su documento de funcionalidad citan los requisitos de aquí.

**Lo que falta decidir** (contradicciones entre documentos y preguntas abiertas) está reunido en [`decisiones-pendientes.md`](decisiones-pendientes.md).

**Decisiones de base que todas las specs respetan** (ver [`AGENTS.md`](../../AGENTS.md)): servidor C++ con autoridad total; cliente Godot con login por **HTTPS** y juego por **ENet** con cifrado propio dentro del protocolo (23); **movimiento libre** (el terreno es de casillas de 32 × 32, pero las posiciones son continuas); mundo generado por semilla en el servidor; bases de datos `auth`, `characters` y `world`; contenido como datos; sin dinero real.

## Catálogo

| # | Sistema | Spec | Versión | Depende de |
|---|---|---|---|---|
| **Acceso** | | | | |
| 01 | Cuentas y acceso: registro, login, sesiones, reinos, niveles de acceso, baneos, RGPD | [01-cuentas-y-acceso.md](01-cuentas-y-acceso.md) | v0.1 | esqueleto del servidor |
| 02 | Personajes: lista, creación, borrado, entrada al mundo, salida, guardado | [02-personajes.md](02-personajes.md) | v0.1 | 01, 17 |
| **Personaje y combate** | | | | |
| 03 | Atributos y recursos: salud, maná, ira, energía según la clase | [03-atributos-y-recursos.md](03-atributos-y-recursos.md) | v0.1 | 02 |
| 04 | Experiencia y niveles | [04-experiencia-y-niveles.md](04-experiencia-y-niveles.md) | v0.1 | 03 |
| 05 | Combate en tiempo real | [05-combate.md](05-combate.md) | v0.1 | 03, 21 |
| 06 | Habilidades, talentos y auras | [06-habilidades-talentos-y-auras.md](06-habilidades-talentos-y-auras.md) | v0.1 (básico) · v0.2 (talentos) | 03, 05 |
| 07 | Muerte y resurrección | [07-muerte-y-resurreccion.md](07-muerte-y-resurreccion.md) | v0.1 | 05, 17 |
| 08 | Criaturas y PNJ: plantillas, aparición, IA, vendedores y entrenadores | [08-criaturas-y-pnj.md](08-criaturas-y-pnj.md) | v0.1 | 05, 17, 21 |
| **Objetos y economía** | | | | |
| 09 | Objetos: plantillas, instancias, calidad, vinculación, durabilidad | [09-objetos.md](09-objetos.md) | v0.1 | — |
| 10 | Inventario y equipo: ranuras, bolsas, banco, armas y armadura equipadas | [10-inventario-y-equipo.md](10-inventario-y-equipo.md) | v0.1 | 09, 02 |
| 11 | Moneda, vendedores, comercio, correo y mercado | [11-moneda-vendedores-y-comercio.md](11-moneda-vendedores-y-comercio.md) | v0.1 (moneda, vendedores) · v0.2 (comercio, correo) · v0.3 (mercado) | 10 |
| 12 | Botín | [12-botin.md](12-botin.md) | v0.1 | 08, 10 |
| 13 | Profesiones y fabricación | [13-profesiones-y-fabricacion.md](13-profesiones-y-fabricacion.md) | v0.1 (4 de partida) · v0.2 · v0.3 | 09, 10, 17 |
| **Social y mundo** | | | | |
| 14 | Chat | [14-chat.md](14-chat.md) | v0.1 | 02, 19 |
| 15 | Amigos, ignorados, grupos, bandas y hermandades | [15-social-grupos-y-hermandades.md](15-social-grupos-y-hermandades.md) | v0.1 (amigos, grupos) · v0.2 (hermandades) | 02 |
| 16 | Misiones y reputación | [16-misiones-y-reputacion.md](16-misiones-y-reputacion.md) | v0.2 | 04, 08, 10 |
| 17 | Mundo, zonas y viaje: zonas iniciales, capitales, mapa, posadas, viaje rápido, monturas | [17-mundo-zonas-y-viaje.md](17-mundo-zonas-y-viaje.md) | v0.1 (zonas, mapa) · v0.2 (viaje, monturas) | 22 |
| 18 | Brechas y JcJ: batallas cada 6 horas, honor | [18-brechas-y-jcj.md](18-brechas-y-jcj.md) | v0.1 | 02, 04, 05, 17 |
| 19 | GM y moderación: comandos, tickets, auditoría | [19-gm-y-moderacion.md](19-gm-y-moderacion.md) | v0.1 | 01 |
| 20 | Progresión extra: logros, títulos, clasificaciones, eventos (las mazmorras, en 25) | [20-progresion-extra.md](20-progresion-extra.md) | v0.3 y más adelante | varios |
| **Base técnica** (specs pendientes) | | | | |
| 21 | Movimiento y visibilidad en el servidor: simulación de entradas, colisiones, reconciliación, rejilla de celdas, radio de visión, envío por diferencias | [21-movimiento-y-visibilidad.md](21-movimiento-y-visibilidad.md) | v0.1 | esqueleto, 22 |
| 22 | Generación del mundo por semilla: capas, trozos de 64 × 64, envío al cliente, regiones, puntos de interés, cambios de los jugadores | [22-generacion-del-mundo.md](22-generacion-del-mundo.md) | v0.1 (un continente) · v0.2 (cambios de los jugadores) | esqueleto |
| 23 | Protocolo de red: transporte ENet, canales, cifrado, cabecera, catálogo de opcodes y versionado | pendiente (la parte compartida ya existe: [`shared/protocol/`](../../shared/)) | v0.1 | esqueleto |
| 24 | Persistencia: bases de datos, migraciones, guardado periódico y transacciones | [24-persistencia.md](24-persistencia.md) | v0.1 | esqueleto |
| 25 | Mazmorras: copias por grupo, jefes, puertas y ajuste al tamaño del grupo | [25-mazmorras.md](25-mazmorras.md) | v0.1 | 05, 07, 08, 12, 15, 17, 22 |
| 26 | Mascotas y ayudantes (cazador, brujo) | pendiente | v0.2 | 05, 06, 08 |

## Orden de implementación propuesto (v0.1)

Cada paso deja algo que se puede probar de punta a punta:

1. **Protocolo y conexión** (23): el cliente Godot se conecta por ENet y hace ping.
2. **Persistencia** (24) y **cuentas** (01): registrarse, entrar y ver la lista de reinos.
3. **Personajes** (02) con **atributos** (03): crear un personaje y entrar al mundo.
4. **Mundo por semilla** (22) y **movimiento y visibilidad** (21): moverse por un continente y ver a otros jugadores.
5. **Chat** (14) y **GM y moderación** (19): hablar y moderar desde el primer día con la comunidad.
6. **Objetos e inventario** (09, 10): ver y equipar armas y armadura.
7. **Criaturas** (08), **combate** (05), **habilidades básicas** (06), **muerte** (07), **experiencia** (04) y **botín** (12): el bucle de juego básico.
8. **Moneda y vendedores** (11) y las **4 profesiones de partida** (13).
9. **Brechas** (18): la primera batalla cada 6 horas.

## Fuera de la v0.1 (ya especificado para más adelante)
Talentos, comercio entre jugadores, correo, hermandades, misiones y reputación, viaje rápido y monturas (v0.2); mercado, las profesiones restantes, logros, títulos y clasificaciones (v0.3); eventos de mundo y temporadas (más adelante).
