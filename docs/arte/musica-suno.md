# Música: prompts para Suno

Generado por `tools/audio/suno.py`; no lo edites a mano. Son **66 temas** en tres rondas. Es más cómodo copiarlos desde la página de elegir sonidos (`py tools/audio/audition.py serve`, pestaña Música).

## Antes de empezar

- **Hace falta un plan de pago.** El gratuito no da derechos comerciales, y el juego sale en un canal. Suno liga esos derechos a las canciones **descargadas** mientras estás suscrito, y nombra los videojuegos entre los usos permitidos ([ayuda de Suno](https://help.suno.com/en/articles/9601665)).
- **Las descargas tienen tope al mes:** 20 en Pro, 60 en Premier y 120 en Platinum ([precios](https://suno.com/pricing), consultado el 2026-12-25). Por eso van por rondas: escucha todo lo que quieras y descarga solo la elegida. La ronda 1 son 20.
- **Sin confirmar:** si las condiciones dejan tener los archivos en un repositorio público. Compruébalo antes de subirlos.

## Cómo se hace cada tema

1. Modo personalizado, instrumental. Pega **Style** en el estilo, **Structure** en la letra y **Exclude** en los estilos excluidos.
2. Los temas marcados con ♪ llevan el **tema del Velo** (re, la, sol, fa, sol, la). Para que de verdad se reconozca, sube como referencia `client/assets/audio/music/menu.ogg`, que es nuestro y ya lo toca, y pide una versión (*cover*).
3. Genera varias y quédate con la que no canse a la tercera vuelta: suena en bucle mientras se juega.
4. Guárdala como `client/assets/audio/music/<archivo>`. El corte del bucle y el volumen los ajusto yo.

**Exclude (igual en todos):**

```
lead vocals, lyrics, rap, synthesizer, EDM, electronic drums, drum kit, electric guitar, saxophone, dubstep, pop, trailer braams, fade out
```

## Ronda 1: con esto suena todo el juego

### El Velo se rasga ♪

Pantalla de inicio, reinos y personajes · archivo `menu`

**Style**

```
nostalgic and mysterious main theme, solo lute opening, then wooden flute, then viols, small choir humming oohs and frame drum, sea fog at dawn, vast ocean, wonder with a hint of dread, main motif leaps up a fifth then steps down two notes and climbs back (D A G F G A), D dorian, 76 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: solo lute, lots of silence]
[Theme A]
[Theme B]
[Break: lone flute over a drone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### La hoja en blanco ♪

Creación de personaje · archivo `create`

**Style**

```
gentle curious waltz-like piece, harp arpeggios and quill-light plucked psaltery, soft recorder, hopeful, a story about to be written, very light percussion, main motif leaps up a fifth then steps down two notes and climbs back (D A G F G A), D dorian, 84 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: harp alone]
[Theme A]
[Theme B]
[Break: psaltery alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Puerto Borondón

Capital humana (y las del Sello hasta tener la suya) · archivo `city_human`

**Style**

```
stately harbour city pavane, shawms and sackbuts in the distance, lute, church bells, tabor, proud and sunny, market square by the sea, F mixolydian, 92 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: bells and tabor]
[Theme A]
[Theme B]
[Break: lute duet]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Gorthul

Capital orca (y las del Velo hasta tener la suya) · archivo `city_orc`

**Style**

```
heavy tribal war city, huge frame drums in 3+3+2, hurdy-gurdy drone, low wordless male choir, bone flutes, anvils, proud not evil, volcanic ash, D phrygian, 88 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: drums alone]
[Theme A]
[Theme B]
[Break: hurdy-gurdy alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### La jarra y el fuego

Posadas del Sello · archivo `inn`

**Style**

```
cheerful tavern jig in 6/8, hurdy-gurdy, wooden whistle, fiddle, tambourine, hand claps, warm fireplace, friends after the road, slightly tipsy, G mixolydian, 116 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: whistle and foot taps]
[Theme A]
[Theme B]
[Break: claps and fiddle]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Isla en el horizonte

Costas · archivo `coast`

**Style**

```
flowing sea shanty without words in 6/8, wooden flute, harp like waves, fiddle, soft tabor, salty wind, open horizon, optimistic travel, G mixolydian, 98 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: harp waves]
[Theme A]
[Theme B]
[Break: flute alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Lo que habita el bosque

Bosques · archivo `forest`

**Style**

```
calm enchanted forest in 3/4, recorder and celtic harp answering each other, soft viola da gamba, sunlight through leaves, something is watching but kindly, E dorian, 98 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: harp drops]
[Theme A]
[Theme B]
[Break: harp and birds-like recorder]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### La trompa y el eco

Montañas y nieve · archivo `mountain`

**Style**

```
vast cold mountains, long natural horn call answered by a distant horn, sparse lute, low viols, big slow war drum, lonely and majestic, long reverb valley, A aeolian, 70 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: horn call and echo]
[Theme A]
[Theme B]
[Break: wind-like viols]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Páramo adentro

Páramos y estepas · archivo `moor`

**Style**

```
sparse melancholic moor, solo low whistle over a soft drone, few lute notes, much silence between phrases, grey sky, long walk alone, D aeolian, 66 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: drone and wind]
[Theme A]
[Theme B]
[Break: silence and single lute notes]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Cinco pasos en el barro

Marismas · archivo `marsh`

**Style**

```
limping swamp piece in 5/4, muted hurdy-gurdy, prepared dulcimer, wooden frogs guiro, low viol pizzicato, murky, crooked, slightly comic and uneasy, E phrygian, 108 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: dulcimer limp]
[Theme A]
[Theme B]
[Break: frogs guiro and drum]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### La sed y el laúd

Desiertos · archivo `desert`

**Style**

```
Al-Andalus desert caravan, oud lead, riq and darbuka, ney flute, qanun ornaments, heat haze, dignified, medieval Andalusian nawba influence, A phrygian dominant, 104 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: oud taqsim]
[Theme A]
[Theme B]
[Break: percussion alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Donde se rasga el mundo ♪

Tierras Rasgadas y Brechas · archivo `rift`

**Style**

```
otherworldly and beautiful, bowed psaltery, detuned bells, wordless female choir in clusters, deep drone, reversed-like swells played acoustically, reality torn open, sacred and wrong, main motif leaps up a fifth then steps down two notes and climbs back (D A G F G A), C phrygian, 58 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: breathing drone and one bell]
[Theme A]
[Theme B]
[Break: choir cluster]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Luces de posada lejos

Noche en cualquier zona · archivo `night`

**Style**

```
quiet night lullaby, solo harp and soft clarinet-like chalumeau, crickets mood, embers, safe but alone, extremely gentle, almost ambient, B aeolian, 60 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: single harp notes]
[Theme A]
[Theme B]
[Break: chalumeau alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Escalera abajo

Mazmorras sin tema propio · archivo `dungeon_deep`

**Style**

```
dark dungeon ambience with music, low monk drone humming, rare plucked bass lute, scraped metal, distant answering voice from below, claustrophobic, slow tension, C aeolian, 54 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: monks drone]
[Theme A]
[Theme B]
[Break: silence and scrape]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### La danza de todos

La Danza Macabra · archivo `dungeon_dance`

**Style**

```
danse macabre in 3/4, frantic rebec fiddle, rattling bones percussion, small bells, wheezing portative organ, witty and sinister, the dead dance better than you, D minor harmonic, 112 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: rebec tuning, then three notes]
[Theme A]
[Theme B]
[Break: bones alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Nadie sale de la sala ♪

Jefes · archivo `boss`

**Style**

```
intense boss battle, galloping lutes, war drums, shawms screaming the theme, low strings ostinato, wordless choir stabs, heroic danger, relentless, clear pulse, main motif leaps up a fifth then steps down two notes and climbs back (D A G F G A), D phrygian, 148 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: war drums build]
[Theme A]
[Theme B]
[Break: drums and choir stabs]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Las seis en punto ♪

Batalla por una Brecha · archivo `battle`

**Style**

```
large scale medieval battle march, massed frame drums, natural trumpets, horns, viols in fast ostinato, two armies, epic yet acoustic, urgency of a great bell, main motif leaps up a fifth then steps down two notes and climbs back (D A G F G A), G aeolian, 132 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: one great bell, then drums]
[Theme A]
[Theme B]
[Break: trumpets call and answer]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### La campana calla ♪

Batalla ganada o jefe final vencido · archivo `victory`

**Style**

```
triumphant return, horns and bells, full ensemble, joyful tabor, choir ahs, tears of relief, main theme finally in major, main motif leaps up a fifth then steps down two notes and climbs back (D A G F G A), D mixolydian, 100 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: bells]
[Theme A]
[Theme B]
[Break: horns alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Volveremos ♪

Batalla perdida · archivo `defeat`

**Style**

```
noble defeat, solo viola da gamba, slow drum of a retreating army, low humming choir, sorrow without despair, ends looking up, main motif leaps up a fifth then steps down two notes and climbs back (D A G F G A), D aeolian, 60 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: drum far away]
[Theme A]
[Theme B]
[Break: viol alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Violante y el Blanco ♪

Jefe final, en el Corazón del Velo · archivo `boss_final`

**Style**

```
final boss, two themes fighting: tender harp lullaby against furious drums and dissonant choir, bells, shawms, everything built from the main motif, tragic and enormous, main motif leaps up a fifth then steps down two notes and climbs back (D A G F G A), D dorian to phrygian, 140 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: harp lullaby broken by drums]
[Theme A]
[Theme B]
[Break: lullaby alone, heartbreaking]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

## Ronda 2: capitales, mazmorras y momentos

### Hondaveta

Capital enana · archivo `city_dwarf`

**Style**

```
underground dwarven city, tuned anvils in rhythm, bass viols, deep humming male choir, dulcimer, proud craftsmen, warm forges in huge stone halls, G dorian, 84 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: anvils]
[Theme A]
[Theme B]
[Break: choir hum]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Tír na Ceo

Capital elfa · archivo `city_elf`

**Style**

```
ancient elven city in the mist, wire-strung celtic harp, airy wooden flute, glass-like bells, soft female choir ahs, homecoming after centuries, elegant and a little sad, E lydian, 72 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: harp in mist]
[Theme A]
[Theme B]
[Break: bells and breath]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Alambique

Capital gnoma · archivo `city_gnome`

**Style**

```
clockwork alchemist city, pizzicato, wooden xylophone, small bells, bassoon-like dulcian, ticking percussion, bubbling playful counterpoint, clever and busy, C lydian, 120 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: ticking]
[Theme A]
[Theme B]
[Break: dulcian joke solo]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Sol Caído

Capital troll · archivo `city_troll`

**Style**

```
northern cave city of trolls, tagelharpa bowed lyre, throat-like low hum, big skin drums, birch horn, ice and firelight, slow ancient dignity, A dorian pentatonic, 68 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: tagelharpa drone]
[Theme A]
[Theme B]
[Break: birch horn]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Las Siete

Capital goblin · archivo `city_goblin`

**Style**

```
goblin smuggler port, off-beat plucked cittern, clarinet-like chalumeau, squeaky fiddle, coins and crates percussion, cheeky, crooked bargain, night market, D harmonic minor, 128 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: coins rhythm]
[Theme A]
[Theme B]
[Break: chalumeau haggling with fiddle]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Último Puerto

Capital no muerta · archivo `city_undead`

**Style**

```
city of those who came back from the plague, slow portative organ, glassy bowed psaltery, soft tolling bell, tender rather than scary, people learning to live again, F# aeolian, 64 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: tolling bell]
[Theme A]
[Theme B]
[Break: organ alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Caldo para todos

Posadas del Velo · archivo `inn_veil`

**Style**

```
rough friendly tavern of monsters, stomping frame drum, jaw harp, hurdy-gurdy, low group humming, laughter energy, big soup pot, heavier than a human jig, A dorian, 108 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: stomps]
[Theme A]
[Theme B]
[Break: jaw harp]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### La Nao sin Tripulación

Mazmorra 1 · archivo `dungeon_ship`

**Style**

```
ghost ship still sailing, creaking rhythm, concertina-like portative organ, low fiddle, sea shanty decayed and slow, ship bell, storm outside the hull, D aeolian, 72 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: hull creak and bell]
[Theme A]
[Theme B]
[Break: broken shanty on organ]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### La Veta que Respira

Mazmorra 2 · archivo `dungeon_mine`

**Style**

```
breathing mine, drone that inhales and exhales in long swells, distant pickaxe rhythm, metallic cobalt bells, bass lute, held breath tension, B phrygian, 63 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: breath swells]
[Theme A]
[Theme B]
[Break: pickaxe alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### El Scriptorium Sumergido

Mazmorra 3 · archivo `dungeon_scriptorium`

**Style**

```
drowned library, gregorian-like wordless monks far away, scratching rhythm like quills, water-muffled harp, bowed psaltery, erased maps, scholarly melancholy, G dorian, 69 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: quill scratches]
[Theme A]
[Theme B]
[Break: muffled harp]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### El Vientre de Jasconius

Mazmorra 4 · archivo `dungeon_whale`

**Style**

```
inside a living whale, slow heartbeat drum, long whale-like glissandi on bass viol, warm wet darkness, small accordion-like organ of a village within, awe and pity, Eb aeolian, 52 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: heartbeat]
[Theme A]
[Theme B]
[Break: whale glissando duet]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### El Reloj de Mayda

Mazmorra 6 · archivo `dungeon_clock`

**Style**

```
giant clock fortress, strict tick tock ostinato, tuned bells, hammered dulcimer canon, melody played forwards then backwards, precise, obsessive, time running out, A minor, 120 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: tick tock alone]
[Theme A]
[Theme B]
[Break: everything stops, one tick]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### La Séptima Ciudad

Mazmorra 7 · archivo `dungeon_cathedral`

**Style**

```
perfect holy city with no shadows, pipe organ too beautiful, boy-choir style wordless ahs, one wrong note that returns, golden and suffocating, D dorian, 66 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: organ chorale]
[Theme A]
[Theme B]
[Break: the wrong note alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### El Corazón del Velo ♪

Mazmorra 8 · archivo `dungeon_heart`

**Style**

```
the last place, the main menu theme slowed and fragmented, half in light harp and half in dark choir, stitching rhythm, fragile, end of the story near, main motif leaps up a fifth then steps down two notes and climbs back (D A G F G A), D dorian, 60 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: theme one note at a time]
[Theme A]
[Theme B]
[Break: harp and choir trade notes]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Antes de la campana ♪

Los minutos previos a la batalla · archivo `breach_eve`

**Style**

```
gathering before battle, heartbeat drum, low viols slowly rising, soldiers humming, held tension that never resolves, torches at dusk, main motif leaps up a fifth then steps down two notes and climbs back (D A G F G A), G aeolian, 88 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: heartbeat drum]
[Theme A]
[Theme B]
[Break: humming soldiers]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Con esto no contabas

Criaturas raras y jefes de zona · archivo `elite`

**Style**

```
short aggressive hunt music, driving lute riff, frame drums, wild fiddle, dangerous but smaller than a boss, fun, E phrygian, 136 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: lute riff]
[Theme A]
[Theme B]
[Break: drums and fiddle hits]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Al otro lado ♪

Al morir, siendo fantasma · archivo `ghost`

**Style**

```
weightless afterlife ambient, main theme heard from behind a wall, glass harmonica-like bowed bells, breathy choir, no percussion, peaceful and distant, main motif leaps up a fifth then steps down two notes and climbs back (D A G F G A), D dorian, 48 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: bowed bells]
[Theme A]
[Theme B]
[Break: almost silence]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Los que no eligieron volver

Escenas tristes de la historia · archivo `lament`

**Style**

```
intimate lament, solo viola da gamba and harp, plague year 1348, letters never delivered, restrained, one long crescendo, F aeolian, 56 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: viol alone]
[Theme A]
[Theme B]
[Break: harp alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Los que lo jugamos ♪

Créditos · archivo `credits`

**Style**

```
medley of the whole adventure, begins with tavern fiddle, grows to full ensemble with bells, grateful and warm, ends on solo lute, main motif leaps up a fifth then steps down two notes and climbs back (D A G F G A), D mixolydian, 104 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: fiddle solo]
[Theme A]
[Theme B]
[Break: lute remembers the first notes]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Anno 1347 ♪

Tráiler y vídeos del canal · archivo `trailer`

**Style**

```
three act trailer music with acoustic medieval instruments, quiet lute and narration space, rising drums and choir, huge final statement of the theme, sudden silence, last single bell, main motif leaps up a fifth then steps down two notes and climbs back (D A G F G A), D dorian, 90 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: lute with space for a voice]
[Theme A]
[Theme B]
[Break: total silence, then all]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

## Ronda 3: un tema propio para cada zona

### Campos del Desembarco

Zona inicial humana · archivo `zone_01`

**Style**

```
first morning in a new land, light flute and lute, marching tabor, colonists unloading ships, innocent hope, G mixolydian, 100 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: lute strum]
[Theme A]
[Theme B]
[Break: flute alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Valle de los Fundidores

Zona inicial enana · archivo `zone_02`

**Style**

```
work song of a mountain valley without words, dulcimer, hammers on rock, low horn, sturdy and good humoured, C mixolydian, 96 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: hammers]
[Theme A]
[Theme B]
[Break: horn call]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Bosques de la Primera Niebla

Zona inicial elfa · archivo `zone_03`

**Style**

```
young misty forest, harp harmonics, two recorders in canon, soft breath, returning to a home nobody remembers, A lydian, 74 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: harp harmonics]
[Theme A]
[Theme B]
[Break: canon of recorders]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Talleres de Alambique

Zona inicial gnoma · archivo `zone_04`

**Style**

```
apprentice workshop, bouncy pizzicato, wooden clicks, small pipe, experiments that almost explode, comic pauses, F lydian, 124 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: wooden clicks]
[Theme A]
[Theme B]
[Break: comic pause and pop]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Valle de las Cadenas Rotas

Zona inicial orca · archivo `zone_05`

**Style**

```
newly freed people, broken chain percussion, frame drums, bone flute with a proud simple melody, raw hope under ash, E dorian, 94 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: chains]
[Theme A]
[Theme B]
[Break: bone flute]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Pinares de Buss

Zona inicial troll · archivo `zone_06`

**Style**

```
snowy pine woods, tagelharpa, kantele plucked, soft skin drum, childlike and old at once, breath in cold air, D aeolian pentatonic, 78 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: kantele]
[Theme A]
[Theme B]
[Break: tagelharpa alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Muelles de la Primera Ciudad

Zona inicial goblin · archivo `zone_07`

**Style**

```
sneaky dockside, plucked cittern, barrels percussion, short whistle phrases, mischievous, learn to cheat politely, G dorian, 122 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: barrels]
[Theme A]
[Theme B]
[Break: whistle and cittern chase]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Cementerios de Último Puerto

Zona inicial no muerta · archivo `zone_08`

**Style**

```
waking up in your own grave, hesitant psaltery, soft bell, warm low viol arrives like a friend, dark humour, tender, C# aeolian, 62 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: hesitant psaltery]
[Theme A]
[Theme B]
[Break: bell]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Marcas del Concilio

Nivel 9-18, Sello · archivo `zone_20`

**Style**

```
borderlands road, steady walking tabor, lute and fiddle, oath and duty, banners in wind, D mixolydian, 96 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: walking tabor]
[Theme A]
[Theme B]
[Break: fiddle alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Costas del Juramento

Nivel 9-18, Velo · archivo `zone_21`

**Style**

```
dark shore where an oath was sworn, slow rowing drum, low whistle, hurdy-gurdy, solemn brotherhood, A dorian, 92 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: rowing drum]
[Theme A]
[Theme B]
[Break: low whistle]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Sierra de la Plata Negra

Nivel 17-26, Sello · archivo `zone_22`

**Style**

```
cursed silver mountains, glinting dulcimer, cold horn, bass viol, greed and beauty, B aeolian, 80 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: dulcimer glints]
[Theme A]
[Theme B]
[Break: horn]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Marismas de los Remeros

Nivel 17-26, Velo · archivo `zone_23`

**Style**

```
foggy marsh crossed by rowers, oar rhythm in 5/4, chalumeau, low hum, lanterns over water, F phrygian, 84 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: oars]
[Theme A]
[Theme B]
[Break: chalumeau in fog]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Costa de los Calafates

Nivel 25-33, Sello · archivo `zone_24`

**Style**

```
shipbuilders coast, mallets on wood rhythm, bright fiddle, wooden flute, honest labour, big sails, D mixolydian, 110 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: mallets]
[Theme A]
[Theme B]
[Break: fiddle]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Estepa de los Tratos

Nivel 25-33, Velo · archivo `zone_25`

**Style**

```
wide steppe of merchants, riding rhythm, plucked long-neck lute, jaw harp, wind, freedom and suspicion, E dorian, 118 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: riding rhythm]
[Theme A]
[Theme B]
[Break: jaw harp]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Bosque de Mag Mell

Nivel 32-40, Sello · archivo `zone_26`

**Style**

```
paradise forest from irish myth, harp cascade, wordless female voice far away, golden light, too pleasant to leave, G lydian, 76 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: harp cascade]
[Theme A]
[Theme B]
[Break: far voice]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Bosques de Piedra

Nivel 32-40, Velo · archivo `zone_27`

**Style**

```
petrified forest, lithophone stone chimes, low skin drums, birch horn, time stopped, mossy silence, C dorian, 70 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: stone chimes]
[Theme A]
[Theme B]
[Break: horn]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Páramos de la Vigilia

Nivel alto, Sello · archivo `zone_28`

**Style**

```
night watch on the moor, lone fiddle, distant bell every few bars, drone, soldiers who do not sleep, F# aeolian, 64 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: distant bell]
[Theme A]
[Theme B]
[Break: fiddle alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Confín de los Relojes

Nivel alto, Sello · archivo `zone_29`

**Style**

```
land where clocks disagree, two overlapping rhythms, plucked psaltery, small bells slightly out of phase, elegant unease, A minor, 92 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: two ticks out of phase]
[Theme A]
[Theme B]
[Break: one clock stops]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Islas del Sudario

Nivel alto · archivo `zone_40`

**Style**

```
shrouded islands, foghorn-like low horn, glassy psaltery, slow waves of viols, boats without crew, Eb aeolian, 60 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: low horn in fog]
[Theme A]
[Theme B]
[Break: psaltery]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Riberas de Antilia

Nivel alto, Velo · archivo `zone_31`

**Style**

```
lost iberian shores, vihuela, hand clapping palmas, medieval cantiga melody, faded golden city, longing, D phrygian dominant, 96 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: vihuela]
[Theme A]
[Theme B]
[Break: palmas alone]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Colmillos de Thule

Nivel alto, Velo · archivo `zone_33`

**Style**

```
arctic fangs, tagelharpa, huge distant drum, ice-crack percussion, humming men, brutal and beautiful cold, B aeolian, 72 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: ice cracks]
[Theme A]
[Theme B]
[Break: humming men]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Arenas del Fin del Mapa

Nivel alto, Velo · archivo `zone_41`

**Style**

```
desert where the map ends, solo oud with long pauses, ney, frame drum fading, the melody loses notes as if erased, C phrygian dominant, 84 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: oud]
[Theme A]
[Theme B]
[Break: erased melody]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Tierras Rasgadas ♪

En disputa · archivo `zone_30`

**Style**

```
war-torn land with rifts, military drums far away, bowed psaltery, theme of the Veil in fragments, danger from two sides, main motif leaps up a fifth then steps down two notes and climbs back (D A G F G A), C phrygian, 78 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: far drums]
[Theme A]
[Theme B]
[Break: psaltery]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Bosque Partido

En disputa · archivo `zone_32`

**Style**

```
forest split in two worlds, the harp melody answered by its dark mirror on low viol, ambush tension, beautiful and broken, E dorian, 82 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: harp then mirror]
[Theme A]
[Theme B]
[Break: both at once]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Desierto de la Sed

En disputa · archivo `zone_34`

**Style**

```
contested desert, war darbuka, oud ostinato, shawm like a mirage, skirmish under the sun, A phrygian dominant, 112 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: darbuka]
[Theme A]
[Theme B]
[Break: shawm mirage]
[Theme A, fuller]
[Outro: returns to the intro texture]
```

### Cima del Velo ♪

En disputa · archivo `zone_36`

**Style**

```
summit storm at the end of the world, horns against wind, drums like thunder, choir holding one note, last climb, main theme almost complete, main motif leaps up a fifth then steps down two notes and climbs back (D A G F G A), D dorian, 90 BPM, original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, intimate room, dynamic but never overpowering, instrumental
```

**Structure**

```
[Instrumental]
[Intro: wind and one horn]
[Theme A]
[Theme B]
[Break: choir holds one note]
[Theme A, fuller]
[Outro: returns to the intro texture]
```
