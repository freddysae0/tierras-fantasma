# Personajes vivos

Que los personajes cartoon (`client/cartoon/`) se vean bien en cada fotograma y parezcan vivos cuando no hacen nada. Solo cliente y solo aspecto: nada de esto viaja por la red ni cambia el servidor.

## Specs

- **S1** «a veces las armas, los bastones de los jugadores, se ven como por detrás del brazo», «hay cosas que deberían estar por delante y se ven por detrás» y al revés. Aceptación: andando en las 8 direcciones, con las 10 clases, el brazo cercano no tapa su arma, el escudo no salta de lado en cada paso y nada de detrás de la cabeza se pinta encima. Prueba: `test_puppet_layers.gd` y las hojas de `dev/walk_film.tscn`.
- **S2** «El pelo se ve un poco raro y bugueado, la barba también. A veces la boca está por detrás de la barba y no se ve». Aceptación: el pelo largo cuelga por la espalda, la barba no asoma por detrás, la boca se ve con cualquier barba. Misma prueba.
- **S3** «Los ojos son algo que está bastante raro. Quisiera que estuviesen más animados, que interactuasen con el ambiente, que pestañeen a menudo». Aceptación: el parpadeo es frecuente, irregular y con cierre y apertura (a veces doble), no un corte; la pupila se mueve dentro del ojo; en el mundo miran a lo que hay cerca (objetivo, quien se acerca, quien habla) y, si no hay nada, vagan. Los ojos no se deforman ni se salen de la cara en ninguna de las 8 direcciones.
- **S4** «La animación del idle del personaje, sin hacer nada, podría estar un poco más currada»: «el personaje sin hacer nada», «el personaje mira hacia los lados», «se estira», «hace una cuclilla» «y así, con 7, 8 tipos de animaciones más que los personajes puedan realizar aleatoriamente cuando entran en idle». Aceptación: además de la respiración, mirar a los lados, estirarse y la cuclilla, 7 u 8 gestos más; salen al azar, sin repetir el último y sin que un grupo los haga a la vez; andar, pegar, lanzar, recibir un golpe o morir los corta al momento y sin salto.
- **S5** Rendimiento: una multitud quieta no gasta más que una andando. `PuppetStage` sigue repartiendo las poses, y ninguna pasa de `PuppetPen.MAX_PARTS`.
- **S6** «la nariz que me llevan parece de puerco. Podrías adaptarla a la cara de él» (enano, gnomo, trol y goblin). Aceptación: cada una con su forma, del color de su piel, sin contorno de hocico.
- **S7** Gnomo y goblin: «una línea entre el pelo del frente y el pelo de atrás, cuando los miras de cara». Aceptación: el flequillo llega al pelo de atrás en todas las razas y peinados.
- **S8** «la cara ocupa ahora mismo un tercio de toda la cabeza». Aceptación: de frente, los rasgos (de las cejas a la boca) ocupan al menos la mitad del alto de la cabeza, y se leen a tamaño de juego.
- **S9** «que puedas elegir la boca del personaje, puedas elegir los ojos y las cejas» «cuando lo creas». Aceptación: la creación ofrece 6 ojos, 6 cejas y 6 bocas; el servidor los valida, los guarda y los envía a los demás. Los personajes que ya existen siguen funcionando, con la opción 0.
- **S10** «que no siempre tengas que estar sonriendo», «expresiones faciales expresivas». Aceptación: en reposo, cada uno tiene la boca que eligió (la 0 no sonríe) y la cara cambia con lo que pasa: atacar, lanzar, recibir un golpe, morir, poca vida, victoria y los gestos en reposo.

## Tasks

T1 | S1-S2 | Orden de las piezas, pelo y barba (`_draw_*` de `character_puppet.gd`) | principal | hecha

T2 | S3, S5 | Ojos: `client/cartoon/gaze.gd`, `puppet.gd` y quién llama la atención en el mundo | escritor, rama `feature/ojos-vivos` | hecha y unida

T3 | S4, S5 | Gestos en reposo: `client/cartoon/idle_gesture.gd` y su enganche en `build()` | escritor, rama `feature/gestos-en-reposo` | hecha y unida

T5 | S9 | Ojos, cejas y boca en `shared/`, servidor, base de datos y pantalla de creación | escritor, rama `feature/elegir-la-cara`; después, verificador (base de datos y protocolo) | en curso

T6 | S6-S8, S10 | Dibujo de la cara grande, las opciones y las expresiones | principal, después de T2 | hecho: S6, S7, S8 y expresiones; faltan los estados del mundo: poca vida, victoria

T4 | S1-S10 | Unir, revisar las hojas fotograma a fotograma y dejarlo en el taller | principal | pendiente

## Log

L1 «Mira, hay cosas graves pasando. A veces las armas, los bastones de los jugadores, se ven como por detrás del brazo. Quisiera que hagas una prueba: tomes esta misma escena, la hagas screenshot a cada fotograma de un jugador caminando en diferentes direcciones. Puedes poner a diferentes jugadores con diferentes armas para que tú examines realmente la calidad porque hay cosas que deberían estar por delante y se ven por detrás. Hay cosas que deberían estar por detrás y se ven por delante del jugador. El pelo se ve un poco raro y bugueado, la barba también. A veces la boca está por detrás de la barba y no se ve.»

L2 «Los ojos son algo que está bastante raro. Quisiera que estuvieses más animado, que interactuasen con el ambiente, que pestañeen a menudo. La animación del idle del personaje, sin hacer nada, podría estar un poco más currada. Podríamos tener diferentes tipos de animaciones así: el personaje sin hacer nada; el personaje mira hacia los lados; se estira; hace una cuclilla. Y así, con 7, 8 tipos de animaciones más que los personajes puedan realizar aleatoriamente cuando entran en idle. Reparte esto en sub agente por favor.»

L3 Primera filmación: 880 fotogramas (10 clases, 8 direcciones, 11 por ciclo). Fallos: la manga tapa el arma cercana; el brillo del bastón se pinta sobre la cara; el pelo largo y la trenza cuelgan por delante del pecho; la barba asoma por la espalda; con barba no hay boca; el nudo de cinta y pañuelo sale en la frente; el escudo cambia de lado en cada paso; la oreja cercana queda tras la cabeza; trozos de piel sueltos entre mechones; manos medio transparentes; la capa es un globo.

L4 «La cara de uno o cuatro personajes, por ejemplo, del enano, del gnomo, del troll y del goblin: la nariz que me llevan parece de puerco. Podrías adaptarla a la cara de él simplemente.» «en la clase del gnomo y el goblin parece que hay una pequeña separación ahí, como una línea entre el pelo del frente y el pelo de atrás, cuando los miras de cara.»

L5 «Todos están sonriendo siempre, lo cual no es bueno, y la cara ocupa ahora mismo un tercio de toda la cabeza. Esto hace que nos veamos obligados a trabajar menos las expresiones faciales pero a mí me gustaría que las expresiones faciales fueran expresivas (valga la redundancia): que puedas elegir la boca del personaje, puedas elegir los ojos y las cejas, que no siempre tengas que estar sonriendo. Todo esto cuando lo creas. entre otras cosas»

L6 Decisión: tres campos nuevos (`eyes`, `brows`, `mouth`, u8, después de `beard`). `head` no cambia nada en el estilo cartoon: sigue en la base de datos y en el protocolo, pero sale de la pantalla y deja su sitio.

L7 «La cara del brujo, de cuando está mirando hacia los lados o cuando está mirando en diagonal hacia la cámara y hacia un lado, está super, super rota.» Causa: el disco de la cara no giraba dentro de la capucha. Hecho y con test.

L8 «Si tienes barba, la boca se mueve cuando caminas en diagonal hacia la cámara y un lado.» Causa: la barba colgaba de media cabeza y la boca, de delante. Hecho y con test.

L9 «Intenta que el pelo de la cabeza no tape las cejas.» El flequillo y la cinta suben y las patillas se retiran: las cejas quedan siempre sobre la piel. Con test para las 8 razas, 6 peinados y 6 cejas.

L10 «Al gnome y al goblin a veces los pantalones se les van por detrás de la ropa, o sea, por detrás del cuerpo.» Causa: en las razas bajas la camisa llegaba casi al suelo y la zancada no se encogía con ellas. El cuerpo sube y el paso va a su medida. Con test para las 8 razas.

L11 «Los pestañazos que dan los jugadores: lo que estás haciendo ahora es quitar el ojo, no crearle unas pestañas de verdad, o sea, crearle unas pestañas que se cierren y se abran.» El ojo tiene un párpado de piel que baja y sube; cerrado, queda el párpado con su línea.

L12 «Las pestañas en sí son una mala idea. O sea, esos palitos que pones para arriba, eso es una mala idea, al menos en varones.» Los hombres no llevan pestañas, solo párpado. Las mujeres, dos cortas.

L13 «Lo por defecto es no tener pelo por delante de las orejas.» El pelo de los lados pasa por encima de la oreja y baja por detrás, igual que de frente. Con test para las 8 razas y los 6 peinados, de los dos lados. La oreja pequeña lleva un borde de piel más oscura para que se distinga.

L14 Al unir los gestos, la cara no seguía a la cabeza (al saltar, los ojos se quedaban atrás). Corregido y con test. El bostezo abre la boca y cierra los ojos, y nadando no hay gestos.
