# <Sistema>

> **Estado:** spec, sin implementar. · **Versión del juego:** v0.1 / v0.2 / v0.3 / más adelante · **Depende de:** <otros sistemas>

## Qué es
<2-4 frases: qué hace este sistema en Tierras Fantasma y qué ve el jugador.>

## Cómo lo hace WoW (y sus emuladores)
<Cómo funciona en World of Warcraft y cómo lo implementan TrinityCore / AzerothCore / CMaNGOS: conceptos, tablas de base de datos, mensajes cliente-servidor, reglas. Solo para aprender: nunca se copia su código.>

## Decisiones para Tierras Fantasma
<Qué copiamos, qué adaptamos (mundo 2D con terreno de casillas y movimiento libre, batallas por las Brechas cada 6 horas, lore de 1347, clases y razas propias) y qué dejamos fuera. Con el porqué.>

## Requisitos
R1. <Requisito verificable.>
R2. <…>

## Datos
<Qué se guarda y en qué base de datos (`auth`, `characters` o `world`), con las tablas y sus campos principales. El contenido fijo (plantillas) va en `world`; el estado del jugador, en `characters`.>

## Mensajes cliente-servidor
| Opcode | Dirección | Estado de sesión | Contenido | Validación del servidor |
|---|---|---|---|---|
| `CMSG_...` | cliente → servidor | `in_world` | <campos> | <qué comprueba antes de aceptar> |
| `SMSG_...` | servidor → cliente | — | <campos> | — |

## Reglas de autoridad y anti-trampas
<Qué nunca se acepta del cliente y cómo se valida. Casos de abuso conocidos (duplicar objetos, velocidad, spam).>

## Observabilidad
<Eventos anchos que emite (nombre y campos clave) y métricas. Sin datos personales.>

## Casos de prueba
<Los casos que deberán tener test cuando se implemente: normales, límites y abusos.>

## Preguntas abiertas
<Decisiones que son de la persona y aún no están tomadas.>
