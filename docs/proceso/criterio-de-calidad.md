# Criterio de calidad

**Lo que tiene que cumplir el juego para darlo por bueno.** Son los criterios de aceptación del autor. Valen para el juego entero, no para una funcionalidad: los de cada funcionalidad van en las `## Specs` de su documento en `odd/tasks/` (ver [odd.md](odd.md)).

## Las reglas

| Regla | Criterio |
|---|---|
| **Q1** | Se puede crear cuenta, crear personaje, entrar y jugar 10 minutos sin que nada se rompa. |
| **Q2** | Ninguna pantalla con texto cortado, solapado o en inglés. |
| **Q3** | Ningún sprite que falte, ni criaturas sin arte. |
| **Q4** | Las criaturas de la zona inicial son de su nivel. |
| **Q5** | Movimiento fluido, sin tirones visibles, a ping local. |
| **Q6** | Todos los tests en verde, tanto en el cliente como en el servidor. |

El juego está bien cuando se cumplen **las seis**. Solo el autor añade, quita o relaja una regla.

## Cómo se comprueba cada una

Esta parte concreta las reglas, no las amplía. Si choca con la tabla de arriba, manda la tabla.

### Q1 · Jugar 10 minutos
- **Cómo:** con authserver y worldserver reales, una cuenta nueva y un personaje nuevo. Se juega 10 minutos seguidos: andar, pelear, hablar con PNJ y abrir las ventanas.
- **Falla si:** algo se cierra, se bloquea, desconecta o deja de responder, o aparecen errores en los logs del cliente o de los servidores.
- **No vale como prueba:** hacerlo con `--mock`. El servidor simulado no demuestra que funcione el real.

### Q2 · Textos
- **Cómo:** mirar las capturas de `tools/client.ps1 shots` y, jugando, las ventanas que no salen en ellas.
- **Falla si:** un texto se corta, pisa a otro, está en inglés o enseña su clave (`LOGIN_SUBMIT`) en lugar del texto.
- **No vale como prueba:** `test_i18n.gd` por sí solo. Comprueba que las claves existen, no que el texto quepa ni que esté en español.

### Q3 · Arte
- **Cómo:** ver en el juego cada criatura, PNJ, objeto e icono que el jugador puede encontrarse, y cruzarlo con el [catálogo de assets](../arte/catalogo-de-assets.md).
- **Falla si:** sale un hueco, una textura vacía o una figura provisional.
- **No vale como prueba:** que no haya errores. Si falta el arte, el cliente dibuja una figura provisional (`mob_sprite.gd`, `lpc_character.gd`) y sigue como si nada.

### Q4 · Nivel de las criaturas
- **Cómo:** comparar el nivel de las criaturas que aparecen en las 8 zonas iniciales con el rango de su zona en `server/data/s17_zones/zones.json` (hoy, 1-10).
- **Falla si:** alguna criatura está fuera de ese rango. Los PNJ de servicio (vendedores, postas, sanadores) no cuentan: tienen nivel alto a propósito.
- **No vale como prueba:** mirar una sola zona inicial.

### Q5 · Movimiento
- **Cómo:** con el servidor real en el mismo ordenador, andar, correr, nadar y chocar con obstáculos, con el panel `F3` abierto (FPS, ping y correcciones del servidor por minuto).
- **Falla si:** se ve un tirón, un salto hacia atrás o una parada que el jugador no ha pedido, en el personaje propio o en los demás.
- **No vale como prueba:** que pasen los tests de reconciliación. Que sea fluido se juzga mirándolo.

### Q6 · Tests
- **Cómo:**
  ```powershell
  powershell -ExecutionPolicy Bypass -File tools/client.ps1 test
  powershell -ExecutionPolicy Bypass -File tools/server.ps1 test
  ```
- **Falla si:** hay un solo test en rojo en cualquiera de los dos.
- **No vale como prueba:** un verde conseguido borrando, saltando o relajando tests.

## Si eres un agente

- **Sin prueba no está cumplida.** Da cada regla como *cumple*, *no cumple* o *sin comprobar*, y enseña la prueba: salida del comando, captura o log. "Debería funcionar" es *sin comprobar*.
- **Di lo que no puedes juzgar.** Si no has visto el juego en marcha, Q1, Q2, Q3 y Q5 quedan *sin comprobar*.
- **Antes de abrir una ventana del juego, pregunta** (ver [`AGENTS.md`](../../AGENTS.md)).
- **Una regla que falla se informa.** Arreglarla, si no entra en lo que te han pedido, lo autoriza la persona.
