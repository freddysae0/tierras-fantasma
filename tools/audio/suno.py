"""Every piece of music of the game and the prompt to make it in Suno.

    py tools/audio/suno.py     writes docs/arte/musica-suno.md

Three rounds, because each Suno plan has a number of downloads a month: with
the first one, no place of the game is left without music.
"""
import dataclasses
from pathlib import Path

DOC = Path(__file__).resolve().parents[2] / "docs" / "arte" / "musica-suno.md"

# What makes all of them sound like the same game.
SOUND = ("original fantasy MMO game soundtrack, medieval 14th century acoustic ensemble, modal folk melody, warm analog recording, "
         "intimate room, dynamic but never overpowering, instrumental")
EXCLUDE = "lead vocals, lyrics, rap, synthesizer, EDM, electronic drums, drum kit, electric guitar, saxophone, dubstep, pop, trailer braams, fade out"
# The theme of the Veil: 1 5 | 4 3 4 5.
THEME = "main motif leaps up a fifth then steps down two notes and climbs back (D A G F G A)"
LOOP = "[Instrumental]\n[Intro: %s]\n[Theme A]\n[Theme B]\n[Break: %s]\n[Theme A, fuller]\n[Outro: returns to the intro texture]"

ROUNDS = {1: "Ronda 1: con esto suena todo el juego", 2: "Ronda 2: capitales, mazmorras y momentos", 3: "Ronda 3: un tema propio para cada zona"}


@dataclasses.dataclass(frozen=True)
class Song:
    round: int
    file: str  # client/assets/audio/music/<file>.ogg
    title: str
    where: str
    key: str
    bpm: int
    style: str
    intro: str
    rest: str
    theme: bool = False  # whether it quotes the theme of the Veil

    def prompt(self):
        return ", ".join([self.style] + ([THEME] if self.theme else []) + ["%s, %d BPM" % (self.key, self.bpm), SOUND])

    def structure(self):
        return LOOP % (self.intro, self.rest)


R = Song
SONGS = [
    # --- round 1 -------------------------------------------------------------
    R(1, "menu", "El Velo se rasga", "Pantalla de inicio, reinos y personajes", "D dorian", 76, "nostalgic and mysterious main theme, solo lute opening, then wooden flute, then viols, small choir humming oohs and frame drum, sea fog at dawn, vast ocean, wonder with a hint of dread", "solo lute, lots of silence", "lone flute over a drone", True),
    R(1, "create", "La hoja en blanco", "Creación de personaje", "D dorian", 84, "gentle curious waltz-like piece, harp arpeggios and quill-light plucked psaltery, soft recorder, hopeful, a story about to be written, very light percussion", "harp alone", "psaltery alone", True),
    R(1, "city_human", "Puerto Borondón", "Capital humana (y las del Sello hasta tener la suya)", "F mixolydian", 92, "stately harbour city pavane, shawms and sackbuts in the distance, lute, church bells, tabor, proud and sunny, market square by the sea", "bells and tabor", "lute duet"),
    R(1, "city_orc", "Gorthul", "Capital orca (y las del Velo hasta tener la suya)", "D phrygian", 88, "heavy tribal war city, huge frame drums in 3+3+2, hurdy-gurdy drone, low wordless male choir, bone flutes, anvils, proud not evil, volcanic ash", "drums alone", "hurdy-gurdy alone"),
    R(1, "inn", "La jarra y el fuego", "Posadas del Sello", "G mixolydian", 116, "cheerful tavern jig in 6/8, hurdy-gurdy, wooden whistle, fiddle, tambourine, hand claps, warm fireplace, friends after the road, slightly tipsy", "whistle and foot taps", "claps and fiddle"),
    R(1, "coast", "Isla en el horizonte", "Costas", "G mixolydian", 98, "flowing sea shanty without words in 6/8, wooden flute, harp like waves, fiddle, soft tabor, salty wind, open horizon, optimistic travel", "harp waves", "flute alone"),
    R(1, "forest", "Lo que habita el bosque", "Bosques", "E dorian", 98, "calm enchanted forest in 3/4, recorder and celtic harp answering each other, soft viola da gamba, sunlight through leaves, something is watching but kindly", "harp drops", "harp and birds-like recorder"),
    R(1, "mountain", "La trompa y el eco", "Montañas y nieve", "A aeolian", 70, "vast cold mountains, long natural horn call answered by a distant horn, sparse lute, low viols, big slow war drum, lonely and majestic, long reverb valley", "horn call and echo", "wind-like viols"),
    R(1, "moor", "Páramo adentro", "Páramos y estepas", "D aeolian", 66, "sparse melancholic moor, solo low whistle over a soft drone, few lute notes, much silence between phrases, grey sky, long walk alone", "drone and wind", "silence and single lute notes"),
    R(1, "marsh", "Cinco pasos en el barro", "Marismas", "E phrygian", 108, "limping swamp piece in 5/4, muted hurdy-gurdy, prepared dulcimer, wooden frogs guiro, low viol pizzicato, murky, crooked, slightly comic and uneasy", "dulcimer limp", "frogs guiro and drum"),
    R(1, "desert", "La sed y el laúd", "Desiertos", "A phrygian dominant", 104, "Al-Andalus desert caravan, oud lead, riq and darbuka, ney flute, qanun ornaments, heat haze, dignified, medieval Andalusian nawba influence", "oud taqsim", "percussion alone"),
    R(1, "rift", "Donde se rasga el mundo", "Tierras Rasgadas y Brechas", "C phrygian", 58, "otherworldly and beautiful, bowed psaltery, detuned bells, wordless female choir in clusters, deep drone, reversed-like swells played acoustically, reality torn open, sacred and wrong", "breathing drone and one bell", "choir cluster", True),
    R(1, "night", "Luces de posada lejos", "Noche en cualquier zona", "B aeolian", 60, "quiet night lullaby, solo harp and soft clarinet-like chalumeau, crickets mood, embers, safe but alone, extremely gentle, almost ambient", "single harp notes", "chalumeau alone"),
    R(1, "dungeon_deep", "Escalera abajo", "Mazmorras sin tema propio", "C aeolian", 54, "dark dungeon ambience with music, low monk drone humming, rare plucked bass lute, scraped metal, distant answering voice from below, claustrophobic, slow tension", "monks drone", "silence and scrape"),
    R(1, "dungeon_dance", "La danza de todos", "La Danza Macabra", "D minor harmonic", 112, "danse macabre in 3/4, frantic rebec fiddle, rattling bones percussion, small bells, wheezing portative organ, witty and sinister, the dead dance better than you", "rebec tuning, then three notes", "bones alone"),
    R(1, "boss", "Nadie sale de la sala", "Jefes", "D phrygian", 148, "intense boss battle, galloping lutes, war drums, shawms screaming the theme, low strings ostinato, wordless choir stabs, heroic danger, relentless, clear pulse", "war drums build", "drums and choir stabs", True),
    R(1, "battle", "Las seis en punto", "Batalla por una Brecha", "G aeolian", 132, "large scale medieval battle march, massed frame drums, natural trumpets, horns, viols in fast ostinato, two armies, epic yet acoustic, urgency of a great bell", "one great bell, then drums", "trumpets call and answer", True),
    R(1, "victory", "La campana calla", "Batalla ganada o jefe final vencido", "D mixolydian", 100, "triumphant return, horns and bells, full ensemble, joyful tabor, choir ahs, tears of relief, main theme finally in major", "bells", "horns alone", True),
    R(1, "defeat", "Volveremos", "Batalla perdida", "D aeolian", 60, "noble defeat, solo viola da gamba, slow drum of a retreating army, low humming choir, sorrow without despair, ends looking up", "drum far away", "viol alone", True),
    R(1, "boss_final", "Violante y el Blanco", "Jefe final, en el Corazón del Velo", "D dorian to phrygian", 140, "final boss, two themes fighting: tender harp lullaby against furious drums and dissonant choir, bells, shawms, everything built from the main motif, tragic and enormous", "harp lullaby broken by drums", "lullaby alone, heartbreaking", True),
    # --- round 2 -------------------------------------------------------------
    R(2, "city_dwarf", "Hondaveta", "Capital enana", "G dorian", 84, "underground dwarven city, tuned anvils in rhythm, bass viols, deep humming male choir, dulcimer, proud craftsmen, warm forges in huge stone halls", "anvils", "choir hum"),
    R(2, "city_elf", "Tír na Ceo", "Capital elfa", "E lydian", 72, "ancient elven city in the mist, wire-strung celtic harp, airy wooden flute, glass-like bells, soft female choir ahs, homecoming after centuries, elegant and a little sad", "harp in mist", "bells and breath"),
    R(2, "city_gnome", "Alambique", "Capital gnoma", "C lydian", 120, "clockwork alchemist city, pizzicato, wooden xylophone, small bells, bassoon-like dulcian, ticking percussion, bubbling playful counterpoint, clever and busy", "ticking", "dulcian joke solo"),
    R(2, "city_troll", "Sol Caído", "Capital troll", "A dorian pentatonic", 68, "northern cave city of trolls, tagelharpa bowed lyre, throat-like low hum, big skin drums, birch horn, ice and firelight, slow ancient dignity", "tagelharpa drone", "birch horn"),
    R(2, "city_goblin", "Las Siete", "Capital goblin", "D harmonic minor", 128, "goblin smuggler port, off-beat plucked cittern, clarinet-like chalumeau, squeaky fiddle, coins and crates percussion, cheeky, crooked bargain, night market", "coins rhythm", "chalumeau haggling with fiddle"),
    R(2, "city_undead", "Último Puerto", "Capital no muerta", "F# aeolian", 64, "city of those who came back from the plague, slow portative organ, glassy bowed psaltery, soft tolling bell, tender rather than scary, people learning to live again", "tolling bell", "organ alone"),
    R(2, "inn_veil", "Caldo para todos", "Posadas del Velo", "A dorian", 108, "rough friendly tavern of monsters, stomping frame drum, jaw harp, hurdy-gurdy, low group humming, laughter energy, big soup pot, heavier than a human jig", "stomps", "jaw harp"),
    R(2, "dungeon_ship", "La Nao sin Tripulación", "Mazmorra 1", "D aeolian", 72, "ghost ship still sailing, creaking rhythm, concertina-like portative organ, low fiddle, sea shanty decayed and slow, ship bell, storm outside the hull", "hull creak and bell", "broken shanty on organ"),
    R(2, "dungeon_mine", "La Veta que Respira", "Mazmorra 2", "B phrygian", 63, "breathing mine, drone that inhales and exhales in long swells, distant pickaxe rhythm, metallic cobalt bells, bass lute, held breath tension", "breath swells", "pickaxe alone"),
    R(2, "dungeon_scriptorium", "El Scriptorium Sumergido", "Mazmorra 3", "G dorian", 69, "drowned library, gregorian-like wordless monks far away, scratching rhythm like quills, water-muffled harp, bowed psaltery, erased maps, scholarly melancholy", "quill scratches", "muffled harp"),
    R(2, "dungeon_whale", "El Vientre de Jasconius", "Mazmorra 4", "Eb aeolian", 52, "inside a living whale, slow heartbeat drum, long whale-like glissandi on bass viol, warm wet darkness, small accordion-like organ of a village within, awe and pity", "heartbeat", "whale glissando duet"),
    R(2, "dungeon_clock", "El Reloj de Mayda", "Mazmorra 6", "A minor", 120, "giant clock fortress, strict tick tock ostinato, tuned bells, hammered dulcimer canon, melody played forwards then backwards, precise, obsessive, time running out", "tick tock alone", "everything stops, one tick"),
    R(2, "dungeon_cathedral", "La Séptima Ciudad", "Mazmorra 7", "D dorian", 66, "perfect holy city with no shadows, pipe organ too beautiful, boy-choir style wordless ahs, one wrong note that returns, golden and suffocating", "organ chorale", "the wrong note alone"),
    R(2, "dungeon_heart", "El Corazón del Velo", "Mazmorra 8", "D dorian", 60, "the last place, the main menu theme slowed and fragmented, half in light harp and half in dark choir, stitching rhythm, fragile, end of the story near", "theme one note at a time", "harp and choir trade notes", True),
    R(2, "breach_eve", "Antes de la campana", "Los minutos previos a la batalla", "G aeolian", 88, "gathering before battle, heartbeat drum, low viols slowly rising, soldiers humming, held tension that never resolves, torches at dusk", "heartbeat drum", "humming soldiers", True),
    R(2, "elite", "Con esto no contabas", "Criaturas raras y jefes de zona", "E phrygian", 136, "short aggressive hunt music, driving lute riff, frame drums, wild fiddle, dangerous but smaller than a boss, fun", "lute riff", "drums and fiddle hits"),
    R(2, "ghost", "Al otro lado", "Al morir, siendo fantasma", "D dorian", 48, "weightless afterlife ambient, main theme heard from behind a wall, glass harmonica-like bowed bells, breathy choir, no percussion, peaceful and distant", "bowed bells", "almost silence", True),
    R(2, "lament", "Los que no eligieron volver", "Escenas tristes de la historia", "F aeolian", 56, "intimate lament, solo viola da gamba and harp, plague year 1348, letters never delivered, restrained, one long crescendo", "viol alone", "harp alone"),
    R(2, "credits", "Los que lo jugamos", "Créditos", "D mixolydian", 104, "medley of the whole adventure, begins with tavern fiddle, grows to full ensemble with bells, grateful and warm, ends on solo lute", "fiddle solo", "lute remembers the first notes", True),
    R(2, "trailer", "Anno 1347", "Tráiler y vídeos del canal", "D dorian", 90, "three act trailer music with acoustic medieval instruments, quiet lute and narration space, rising drums and choir, huge final statement of the theme, sudden silence, last single bell", "lute with space for a voice", "total silence, then all", True),
    # --- round 3 -------------------------------------------------------------
    R(3, "zone_01", "Campos del Desembarco", "Zona inicial humana", "G mixolydian", 100, "first morning in a new land, light flute and lute, marching tabor, colonists unloading ships, innocent hope", "lute strum", "flute alone"),
    R(3, "zone_02", "Valle de los Fundidores", "Zona inicial enana", "C mixolydian", 96, "work song of a mountain valley without words, dulcimer, hammers on rock, low horn, sturdy and good humoured", "hammers", "horn call"),
    R(3, "zone_03", "Bosques de la Primera Niebla", "Zona inicial elfa", "A lydian", 74, "young misty forest, harp harmonics, two recorders in canon, soft breath, returning to a home nobody remembers", "harp harmonics", "canon of recorders"),
    R(3, "zone_04", "Talleres de Alambique", "Zona inicial gnoma", "F lydian", 124, "apprentice workshop, bouncy pizzicato, wooden clicks, small pipe, experiments that almost explode, comic pauses", "wooden clicks", "comic pause and pop"),
    R(3, "zone_05", "Valle de las Cadenas Rotas", "Zona inicial orca", "E dorian", 94, "newly freed people, broken chain percussion, frame drums, bone flute with a proud simple melody, raw hope under ash", "chains", "bone flute"),
    R(3, "zone_06", "Pinares de Buss", "Zona inicial troll", "D aeolian pentatonic", 78, "snowy pine woods, tagelharpa, kantele plucked, soft skin drum, childlike and old at once, breath in cold air", "kantele", "tagelharpa alone"),
    R(3, "zone_07", "Muelles de la Primera Ciudad", "Zona inicial goblin", "G dorian", 122, "sneaky dockside, plucked cittern, barrels percussion, short whistle phrases, mischievous, learn to cheat politely", "barrels", "whistle and cittern chase"),
    R(3, "zone_08", "Cementerios de Último Puerto", "Zona inicial no muerta", "C# aeolian", 62, "waking up in your own grave, hesitant psaltery, soft bell, warm low viol arrives like a friend, dark humour, tender", "hesitant psaltery", "bell"),
    R(3, "zone_20", "Marcas del Concilio", "Nivel 9-18, Sello", "D mixolydian", 96, "borderlands road, steady walking tabor, lute and fiddle, oath and duty, banners in wind", "walking tabor", "fiddle alone"),
    R(3, "zone_21", "Costas del Juramento", "Nivel 9-18, Velo", "A dorian", 92, "dark shore where an oath was sworn, slow rowing drum, low whistle, hurdy-gurdy, solemn brotherhood", "rowing drum", "low whistle"),
    R(3, "zone_22", "Sierra de la Plata Negra", "Nivel 17-26, Sello", "B aeolian", 80, "cursed silver mountains, glinting dulcimer, cold horn, bass viol, greed and beauty", "dulcimer glints", "horn"),
    R(3, "zone_23", "Marismas de los Remeros", "Nivel 17-26, Velo", "F phrygian", 84, "foggy marsh crossed by rowers, oar rhythm in 5/4, chalumeau, low hum, lanterns over water", "oars", "chalumeau in fog"),
    R(3, "zone_24", "Costa de los Calafates", "Nivel 25-33, Sello", "D mixolydian", 110, "shipbuilders coast, mallets on wood rhythm, bright fiddle, wooden flute, honest labour, big sails", "mallets", "fiddle"),
    R(3, "zone_25", "Estepa de los Tratos", "Nivel 25-33, Velo", "E dorian", 118, "wide steppe of merchants, riding rhythm, plucked long-neck lute, jaw harp, wind, freedom and suspicion", "riding rhythm", "jaw harp"),
    R(3, "zone_26", "Bosque de Mag Mell", "Nivel 32-40, Sello", "G lydian", 76, "paradise forest from irish myth, harp cascade, wordless female voice far away, golden light, too pleasant to leave", "harp cascade", "far voice"),
    R(3, "zone_27", "Bosques de Piedra", "Nivel 32-40, Velo", "C dorian", 70, "petrified forest, lithophone stone chimes, low skin drums, birch horn, time stopped, mossy silence", "stone chimes", "horn"),
    R(3, "zone_28", "Páramos de la Vigilia", "Nivel alto, Sello", "F# aeolian", 64, "night watch on the moor, lone fiddle, distant bell every few bars, drone, soldiers who do not sleep", "distant bell", "fiddle alone"),
    R(3, "zone_29", "Confín de los Relojes", "Nivel alto, Sello", "A minor", 92, "land where clocks disagree, two overlapping rhythms, plucked psaltery, small bells slightly out of phase, elegant unease", "two ticks out of phase", "one clock stops"),
    R(3, "zone_40", "Islas del Sudario", "Nivel alto", "Eb aeolian", 60, "shrouded islands, foghorn-like low horn, glassy psaltery, slow waves of viols, boats without crew", "low horn in fog", "psaltery"),
    R(3, "zone_31", "Riberas de Antilia", "Nivel alto, Velo", "D phrygian dominant", 96, "lost iberian shores, vihuela, hand clapping palmas, medieval cantiga melody, faded golden city, longing", "vihuela", "palmas alone"),
    R(3, "zone_33", "Colmillos de Thule", "Nivel alto, Velo", "B aeolian", 72, "arctic fangs, tagelharpa, huge distant drum, ice-crack percussion, humming men, brutal and beautiful cold", "ice cracks", "humming men"),
    R(3, "zone_41", "Arenas del Fin del Mapa", "Nivel alto, Velo", "C phrygian dominant", 84, "desert where the map ends, solo oud with long pauses, ney, frame drum fading, the melody loses notes as if erased", "oud", "erased melody"),
    R(3, "zone_30", "Tierras Rasgadas", "En disputa", "C phrygian", 78, "war-torn land with rifts, military drums far away, bowed psaltery, theme of the Veil in fragments, danger from two sides", "far drums", "psaltery", True),
    R(3, "zone_32", "Bosque Partido", "En disputa", "E dorian", 82, "forest split in two worlds, the harp melody answered by its dark mirror on low viol, ambush tension, beautiful and broken", "harp then mirror", "both at once"),
    R(3, "zone_34", "Desierto de la Sed", "En disputa", "A phrygian dominant", 112, "contested desert, war darbuka, oud ostinato, shawm like a mirage, skirmish under the sun", "darbuka", "shawm mirage"),
    R(3, "zone_36", "Cima del Velo", "En disputa", "D dorian", 90, "summit storm at the end of the world, horns against wind, drums like thunder, choir holding one note, last climb, main theme almost complete", "wind and one horn", "choir holds one note", True),
]


def songs():
    """For the page: everything ready to copy."""
    return [{"round": s.round, "round_title": ROUNDS[s.round], "file": s.file, "title": s.title, "where": s.where, "style": s.prompt(),
             "structure": s.structure(), "exclude": EXCLUDE} for s in SONGS]


def document():
    out = ["""# Música: prompts para Suno

Generado por `tools/audio/suno.py`; no lo edites a mano. Son **%d temas** en tres rondas. Es más cómodo copiarlos desde la página de elegir sonidos (`py tools/audio/audition.py serve`, pestaña Música).

## Antes de empezar

- **Hace falta un plan de pago.** El gratuito no da derechos comerciales, y el juego sale en un canal. Suno liga esos derechos a las canciones **descargadas** mientras estás suscrito, y nombra los videojuegos entre los usos permitidos ([ayuda de Suno](https://help.suno.com/en/articles/9601665)).
- **Las descargas tienen tope al mes:** 20 en Pro, 60 en Premier y 120 en Platinum ([precios](https://suno.com/pricing), consultado el 2026-12-25). Por eso van por rondas: escucha todo lo que quieras y descarga solo la elegida. La ronda 1 son %d.
- **Sin confirmar:** si las condiciones dejan tener los archivos en un repositorio público. Compruébalo antes de subirlos.

## Cómo se hace cada tema

1. Modo personalizado, instrumental. Pega **Style** en el estilo, **Structure** en la letra y **Exclude** en los estilos excluidos.
2. Los temas marcados con ♪ llevan el **tema del Velo** (re, la, sol, fa, sol, la). Para que de verdad se reconozca, sube como referencia `client/assets/audio/music/menu.ogg`, que es nuestro y ya lo toca, y pide una versión (*cover*).
3. Genera varias y quédate con la que no canse a la tercera vuelta: suena en bucle mientras se juega.
4. Guárdala como `client/assets/audio/music/<archivo>`. El corte del bucle y el volumen los ajusto yo.

**Exclude (igual en todos):**

```
%s
```
""" % (len(SONGS), sum(s.round == 1 for s in SONGS), EXCLUDE)]
    for number, title in ROUNDS.items():
        out.append("## %s\n" % title)
        for s in (s for s in SONGS if s.round == number):
            out.append("### %s%s\n\n%s · archivo `%s`\n\n**Style**\n\n```\n%s\n```\n\n**Structure**\n\n```\n%s\n```\n"
                       % (s.title, " ♪" if s.theme else "", s.where, s.file, s.prompt(), s.structure()))
    return "\n".join(out)


if __name__ == "__main__":
    assert len({s.file for s in SONGS}) == len(SONGS)
    longest = max(len(s.prompt()) for s in SONGS)
    assert longest <= 1000, longest
    DOC.parent.mkdir(parents=True, exist_ok=True)
    DOC.write_text(document(), encoding="utf-8", newline="\n")
    print("%d temas, el más largo %d letras" % (len(SONGS), longest))
