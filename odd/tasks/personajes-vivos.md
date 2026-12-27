# Personajes vivos

Que los personajes cartoon (`client/cartoon/`) se vean bien en cada fotograma y parezcan vivos cuando no hacen nada. Solo cliente y solo aspecto: nada de esto viaja por la red ni cambia el servidor.

## Specs

- **S1** «a veces las armas, los bastones de los jugadores, se ven como por detrás del brazo», «hay cosas que deberían estar por delante y se ven por detrás» y al revés. Aceptación: andando en las 8 direcciones, con las 10 clases, el brazo cercano no tapa su arma, el escudo no salta de lado en cada paso y nada de detrás de la cabeza se pinta encima. Prueba: `test_puppet_layers.gd` y las hojas de `dev/walk_film.tscn`.
- **S2** «El pelo se ve un poco raro y bugueado, la barba también. A veces la boca está por detrás de la barba y no se ve». Aceptación: el pelo largo cuelga por la espalda, la barba no asoma por detrás, la boca se ve con cualquier barba. Misma prueba.
- **S3** «Los ojos son algo que está bastante raro. Quisiera que estuviesen más animados, que interactuasen con el ambiente, que pestañeen a menudo». Aceptación: el parpadeo es frecuente, irregular y con cierre y apertura (a veces doble), no un corte; la pupila se mueve dentro del ojo; en el mundo miran a lo que hay cerca (objetivo, quien se acerca, quien habla) y, si no hay nada, vagan. Los ojos no se deforman ni se salen de la cara en ninguna de las 8 direcciones.
- **S4** «La animación del idle del personaje, sin hacer nada, podría estar un poco más currada»: «el personaje sin hacer nada», «el personaje mira hacia los lados», «se estira», «hace una cuclilla» «y así, con 7, 8 tipos de animaciones más que los personajes puedan realizar aleatoriamente cuando entran en idle». Aceptación: además de la respiración, mirar a los lados, estirarse y la cuclilla, 7 u 8 gestos más; salen al azar, sin repetir el último y sin que un grupo los haga a la vez; andar, pegar, lanzar, recibir un golpe o morir los corta al momento y sin salto.
- **S5** Rendimiento: una multitud quieta no gasta más que una andando. `PuppetStage` sigue repartiendo las poses, y ninguna pasa de `PuppetPen.MAX_PARTS`.

## Tasks

T1 | S1-S2 | Orden de las piezas, pelo y barba (`_draw_*` de `character_puppet.gd`) | principal | en curso

T2 | S3, S5 | Ojos: `client/cartoon/gaze.gd`, `puppet.gd` y quién llama la atención en el mundo | escritor, rama `feature/ojos-vivos` | en curso

T3 | S4, S5 | Gestos en reposo: `client/cartoon/idle_gesture.gd` y su enganche en `build()` | escritor, rama `feature/gestos-en-reposo` | en curso

T4 | S1-S5 | Unir, revisar las hojas fotograma a fotograma y dejarlo en el taller | principal | pendiente

## Log

L1 «Mira, hay cosas graves pasando. A veces las armas, los bastones de los jugadores, se ven como por detrás del brazo. Quisiera que hagas una prueba: tomes esta misma escena, la hagas screenshot a cada fotograma de un jugador caminando en diferentes direcciones. Puedes poner a diferentes jugadores con diferentes armas para que tú examines realmente la calidad porque hay cosas que deberían estar por delante y se ven por detrás. Hay cosas que deberían estar por detrás y se ven por delante del jugador. El pelo se ve un poco raro y bugueado, la barba también. A veces la boca está por detrás de la barba y no se ve.»

L2 «Los ojos son algo que está bastante raro. Quisiera que estuvieses más animado, que interactuasen con el ambiente, que pestañeen a menudo. La animación del idle del personaje, sin hacer nada, podría estar un poco más currada. Podríamos tener diferentes tipos de animaciones así: el personaje sin hacer nada; el personaje mira hacia los lados; se estira; hace una cuclilla. Y así, con 7, 8 tipos de animaciones más que los personajes puedan realizar aleatoriamente cuando entran en idle. Reparte esto en sub agente por favor.»

L3 Primera filmación: 880 fotogramas (10 clases, 8 direcciones, 11 por ciclo). Fallos: la manga tapa el arma cercana; el brillo del bastón se pinta sobre la cara; el pelo largo y la trenza cuelgan por delante del pecho; la barba asoma por la espalda; con barba no hay boca; el nudo de cinta y pañuelo sale en la frente; el escudo cambia de lado en cada paso; la oreja cercana queda tras la cabeza; trozos de piel sueltos entre mechones; manos medio transparentes; la capa es un globo.
