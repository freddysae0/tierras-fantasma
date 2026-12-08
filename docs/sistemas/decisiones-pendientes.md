# Decisiones pendientes de las specs

Lo que las specs de `docs/sistemas/` no pueden cerrar solas. Cada spec tiene su propia sección "Preguntas abiertas" con más detalle; aquí está lo importante, ordenado por urgencia. **Cuando se decida algo, se apunta la decisión en la spec y se borra de esta lista.**

## 1. Contradicciones entre documentos (hay que elegir una versión)

| # | Contradicción | Dónde | Propuesta |
|---|---|---|---|
| C1 | "Energía" significa dos cosas: el recurso de recolección (idea.md: bonus de trolls, chamanes, monjes) y el recurso de combate del pícaro y el monje | `idea.md`, `03-atributos-y-recursos.md` | Renombrar la de recolección: "Jornada" o "Vigor" |
| C2 | idea.md dice que al subir de nivel se reparten puntos en ataque, defensa y energía; las specs hacen crecer los atributos solos por tablas, como WoW | `idea.md`, `03`, `04` | Quitar el reparto; la personalización viene de los talentos |
| C3 | Bonus goblin: idea.md da "+5 % al vender en el mercado"; razas.md da esa pasiva y además una activa "Buen precio" | `idea.md`, `razas.md`, `11` | Pasiva: pagan la mitad de comisión en el mercado (un +5 % crearía moneda de la nada). Activa: 10 minutos de precios un 10 % mejores con vendedores, enfriamiento de 1 hora |
| C4 | Calidades de objeto: idea.md dice "común, raro, épico"; las specs usan cinco (chatarra, común, poco común, raro, épico) | `idea.md`, `09` | Las cinco; chatarra, común y poco común en v0.1, raro y épico en v0.2 |
| C5 | La v0.1 tiene un solo continente, pero cada raza tiene su isla natal y su zona inicial | `idea.md`, `razas.md`, `17` | Decidir: 8 zonas iniciales en un único continente en v0.1, o 2 continentes (uno por facción) |
| C6 | Nombre de los gremios: "órdenes" (idea.md), "orden (hermandad)" (02), "hermandad" (15, 19) | varios | Elegir uno y unificar |
| C7 | Alcance para hablar con PNJ: 4 casillas (10, 11) y 3 casillas (16, 17) | `10`, `11`, `16`, `17` | 4 en todas |
| C9 | Atributos de los objetos: 09 usa los de `idea.md` (ataque, defensa, energía, vida, crítico, recuperación) y 03 los de WoW (fuerza, agilidad, aguante, intelecto, espíritu, puntuaciones). Hoy hay un puente en `ItemsService::stat_bonuses` | `09`, `03` | Pasar el catálogo de 09 a los atributos de 03, como WoW |
| C8 | Pérdida de durabilidad al resucitar con la plañidera (25 %) no está en la spec de objetos (que solo recoge el 10 % por muerte) | `07`, `09` | Añadirla a 09 |

## 2. Decisiones de base (bloquean la v0.1)

| # | Pregunta | Propuesta de las specs |
|---|---|---|
| B3 | **Cómo proteger a menores** sin guardar su fecha de nacimiento (la edad mínima ya está decidida: 14) | Marca de "cuenta protegida": solo susurros de amigos mutuos, grupo y hermandad |
| B4 | **Correo electrónico obligatorio** en la v0.1 (recuperar cuenta; exige un proveedor de correo) | Opcional en v0.1; recuperación manual por un administrador |
| B5 | **Registro desde el cliente o desde una web** (ligado a si el acceso es solo para miembros del canal) | Desde el cliente |
| B7 | **JcJ fuera de las Brechas** | Zonas seguras en territorio propio; JcJ siempre activo en territorio en disputa desde nivel 10 |
| B8 | **Una cuenta con personajes de las dos facciones** | Sí, aunque permite pasar información de un bando a otro antes de la campana |
| B9 | **Idioma entre facciones** | Como WoW: la otra facción no entiende decir, gritar ni emotes libres; sin susurros entre facciones |
| B10 | **Nombres de la moneda** | Dobla (oro), real (plata) y cornado (cobre); 1 dobla = 100 reales = 10.000 cornados |

## 3. Diseño de sistemas (se pueden decidir más adelante)

- **Talentos:** 6 filas × 3 opciones (estilo Mists of Pandaria) en vez de un árbol grande. ¿Cambiarlos gratis o con coste? (06)
- **Formas del druida:** LPC no trae oso ni lince; dibujarlas, aplazarlas o druida sin formas. (06)
- **Cazador con foco** en vez de maná. (03)
- **Bonus raciales de batalla** (enanos, orcos, no muertos): solo en las Brechas. (03, 18)
- **Muerte:** debilidad por resurrección de hasta 10 minutos (clásica) o 1 minuto (actual). (07)
- **Experiencia por Brecha:** 8 % de un nivel si gana tu bando y 5 % si pierde. (04, 18)
- **Brechas:** solo atacables las del frente; exigir 10 minutos conectado en las últimas 24 h para cobrar; bonus a la facción pequeña; encargos con tope del 10 % de influencia. (18)
- **Honor por matar jugadores en el mundo abierto** (riesgo de acoso) y rangos de JcJ. (18)
- **Durabilidad en las Brechas:** perder un 5 %, nada, o solo el bando perdedor. (09, 18)
- **Fabricación:** 75 % de éxito base, tope del 98 %, perder la mitad de los materiales al fallar; bonus gnomo de +5 puntos o +5 % relativo; ¿obra maestra? (13)
- **Equipo medieval:** sin munición (los carcajes sin función), objeto a distancia del paladín, varitas u hondas. (09, 10)
- **Correo y mercado:** retraso de 1 hora entre cuentas, contra reembolso, ¿mercado neutral entre facciones? (11)
- **Amigos:** ver la conexión de un amigo solo si os tenéis añadidos los dos (protección de menores). (15)
- **Registro de moderación del chat:** 30 días, en una base de datos aparte, leído solo con un reporte o ticket. (14, 19)
- **Protocolo de seguridad infantil** ante reportes graves y quién modera. (19)
- **Crónica de batalla:** solo dentro del juego o también en web y vídeos (con permiso de los jugadores). (18)
- **Mundo:** criaturas por trozo (12-20), jefes del mundo, ciclo de día y noche. (08)
- **Nombres por confirmar:** niveles de reputación (Proscrito a Leyenda), insignia de hogar, casas de postas, plañidera, monturas por raza, comandos de GM en español (`.ir`, `.traer`), atajos de chat (`/g` gritar, `/h` hermandad).

## 4. Specs que faltan
- **Mascotas y ayudantes** (cazador y brujo), para la v0.2.

## Decididas (2026-12-08)
- **Nivel máximo 60**, con la curva de experiencia de WoW clásico (04). Armadura de mejora a nivel 40 (09), talentos cada 10 niveles (06).
- **Las 10 clases desde la v0.1** (02).
- **Edad mínima como Blizzard:** la de consentimiento digital; 14 en España, para todos, configurable (01).
- **Brechas a las 00:00, 06:00, 12:00 y 18:00, hora de Madrid** (18, idea.md).
- **Login por HTTPS y juego por ENet** (01, 23).
- Specs de base técnica escritas: 21 movimiento y visibilidad, 22 generación del mundo, 23 protocolo de red, 24 persistencia.
