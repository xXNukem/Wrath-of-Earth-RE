# IM-024A — Enemigos e inteligencia artificial

Los doce niveles contienen 2.472 colocaciones de tipo 4. De ellas, 125 comienzan con afiliación aliada. Comparé siluetas y colores con las quince fichas de *Known Forces* de HELP.EXE. Ocho perfiles conservan nombres descriptivos. El catálogo registra cantidades, bases gráficas, atributos iniciales y huellas de los sprites. El campo +0Ch selecciona la tabla [infrarroja de cada actor](normal-renderer.md#im-027a--infrared-rendering). [Catálogo por nivel](../reference/im024a-actores.csv)

WOE.EXE recorre en orden registros de 34 bytes. La activación ordinaria comprueba ±32 celdas por eje. Según las banderas intervienen afiliación, orientación o proximidad. La visión recorre A9 por ejes hasta una distancia dominante inferior a 48 celdas. La marcha combina ocho rumbos, señales del suelo y colisión con ocupantes y puertas. Dos secuencias aleatorias independientes regulan reintentos y rumbo. Reposo y marcha avanzan cada 60 ticks PIT, ataque cada 30. El fotograma que genera el proyectil depende de la ficha del nivel. [Campos, direcciones, fórmulas, guiones y transiciones](../reference/im024a-rutinas.csv)

En DOSBox-X, el Subducator 54 de 005 permaneció en reposo a 49 celdas. A tres celdas disparó en fase 2 un BFh de vida 500. Un obstáculo intermedio aplazó el ataque. En 000, el Rad-out 17 pasó de persecución a ataque por contacto. El Sentry-1 distinguió los dos lados de su campo visual con la bandera direccional activada. La solicitud a la puerta (18,56) activó ambas hojas. [Mediciones controladas](../../research/validation/im024a/observations.txt)

Vortex aporta trazado incremental, reloj, intervalos y sprites. Extremis emplea firstLink para rutas entre polígonos y resolveBoxEntry para contactos. WoE conserva la navegación por celdas, las reglas de activación, la ocupación, los cursores aleatorios y la selección de fotogramas. Estas operaciones caben en las API actuales. [VORTEX-ARCH-001 e integración](../integration/vortex-rendering.md#im-023a--armas-y-proyectiles)

## IM-024B — Modelo de actores

WOE.EXE contiene 69 fichas locales de 12 bytes. Las colocaciones utilizan 68 combinaciones de nivel y base gráfica. El nivel 009 también define F7h, sin colocaciones. La sesión conserva dos cursores independientes, inicializados desde las palabras +2 y +6 de 00.DAT.

El ordinal del registro en el nivel identifica al actor para guiones, ocupación, proyectiles y presentación. Al cambiar de nivel se reconstruyen los registros y la ocupación. El catálogo permanece disponible. Cada registro conserva los 34 bytes originales, incluido el selector infrarrojo +0Ch. Los bancos del escenario aportan las secuencias de reposo, marcha y ataque. Su reproducción dinámica corresponde a IM-024E.

La validación Release contrastó registros y fichas completos en los doce niveles. En 002, el evento de recogida del objeto 0Bh cambió la afiliación del actor 21. Al regresar se recuperaron su afiliación y su ordinal. Pasaron las 72 pruebas, incluidas las transiciones y las referencias CPU y Metal, con Vortex local en la revisión fijada `b1fd186`. [Prueba del catálogo](../../tests/actor_catalog.cpp) · [Prueba de transiciones](../../tests/level_transition_lifetime.cpp)

## IM-024C — Decisiones de los actores

Después del movimiento del jugador y antes del avance de los proyectiles, WoE recorre los registros de 34 bytes en orden de archivo. El byte +0Fh selecciona reposo, activación, persecución o ataque. La afiliación, la distancia y las tablas de orientación de WOE.EXE determinan la adquisición del jugador. La visión consulta el A9 vigente después de cada paso del trazado entero de Vortex. En los recorridos axiales consulta la celda antes del paso. El ECM inhibe la comprobación ordinaria de visión. Las instrucciones 16h y 19h cambian la afiliación o la posición del mismo registro que consulta la IA. [Decisión y temporizadores](../../src/world/actor_decision.cpp) · [Guiones](../../src/world/level_script.cpp)

Las restas PIT de +16h y +18h vencen cuando hay préstamo. En 005 el Subducator 54 adquirió al jugador a tres celdas. La fase 2 emitió una sola decisión de disparo. Al recibir la fase 4, sus esperas quedaron en 382 y 692, y los cursores general y de rumbo en 1 y 2. Con la pared interpuesta, las esperas fueron 361 y 266 y los cursores llegaron a 2 y 4. En 000 el Rad-out 17 pasó de persecución a ataque por contacto. Con la bandera direccional activa, el Sentry-1 aceptó (+2,+1) y rechazó (−2,−1). [Mediciones DOSBox-X](../../research/validation/im024a/observations.txt) · [Pruebas de regresión](../../tests/actor_decision.cpp)

Las pruebas suministran las fases de animación observadas y la distancia relativa medida tras el paso del Rad-out. IM-024D ejecutará los desplazamientos y resolverá navegación y puertas. IM-024E avanzará las fases de animación e IM-024F ejecutará los ataques decididos.

## IM-024D — Navegación y movimiento

Cada actor completa sus repeticiones de movimiento antes de que el siguiente consulte la ocupación. D0D4h intenta un paso de `64 × min(ΔPIT,128)` por eje, repetido según +15h. Una diagonal bloqueada conserva ambas coordenadas del último paso aceptado. El nibble bajo de A9 prescribe rumbos 1–8 para el patrullero que alcanza el centro, y el valor 9 impide el paso. La huella comprueba paredes, diagonales y paneles. CCE8h veta la celda ocupada y los vecinos a distancia inclusiva D000h en ambos ejes. D1AAh utiliza el intervalo [−8000h,8000h) respecto al jugador. [Movimiento y ocupación](../../src/world/actor_motion.cpp)

El contacto con una puerta escribe la celda en +20h. La solicitud 2EFCh busca la hoja, comprueba el bloqueo y remonta la cadena. Conserva el desplazamiento de la cabecera en +1Ch y asigna 400h ticks a +18h. La primera resta ocurre en ese turno. ED7Eh reanuda el estado anterior en fase 20h o ejecuta la respuesta al obstáculo al vencer la espera. Ante un obstáculo ordinario, la rama de contacto gira ±1 octante con el cursor general y espera 256 ticks. [Puertas](../../src/world/doors.cpp) · [Pruebas de límites y trayectorias](../../tests/actor_motion.cpp)

En DOSBox-X, el Rad-out 17 de 000 avanzó de 5F8000h a 5F8900h en tres actualizaciones de cuatro ticks. En una segunda prueba se colocó al mismo actor en (18,5; 55,5), con el jugador en (19,5; 58,5). Las hojas 50 y 51 pasaron juntas a fase 4 y el contador quedó en 992 tras 32 ticks. En el octavo turno el actor reanudó la persecución. En el 26 alcanzó Y=395800h al otro lado de la puerta, con cursores 19 y 0. La traza del cruce corresponde a las líneas 1–9, SHA-256 `004e74c076b2dfbd16438fd2a2ae14985ce5b99e209b9e40ca246f1ce487d93e`. [Traza del cruce](../../research/validation/im024d/cross/observations.txt)

Desde la raíz, el primer comando muestra la persecución en la posición original del Rad-out. El segundo reproduce la colocación controlada ante la puerta. Espacio avanza el briefing. Mantén al jugador quieto para observar el recorrido.

```sh
./build/Release/WrathOfEarthRE --pose rad-out
./build/Release/WrathOfEarthRE --replay 000-actor-door
```

## IM-024E — Animación de actores

WOE.EXE llama a D860h antes de acumular el intervalo PIT actual en 2D6Bh y decidir el movimiento. Los contadores de un byte GS:14633h y GS:14634h descartan el exceso al dispararse. El primero avanza +11h cada 60 ticks y vuelve a fase cero al alcanzar la longitud de reposo (+0Bh) o marcha (+09h). La espera ante puertas utiliza el reposo. El segundo contador comparte su pulso de 30 ticks con las hojas de las puertas. El estado 3 avanza hasta +0Ah. La decisión del mismo turno consume esa fase terminal e inicia la siguiente secuencia. El registro del actor conserva la única fase.

N_NORM:2EB6h selecciona la secuencia. La familia 0 utiliza imágenes consecutivas. La familia 1 almacena ocho vistas por fase de reposo y marcha. El octante relativo es `(((ángulo + 256) >> 9) − orientación) & 7`. En ataque, ambas familias utilizan imágenes consecutivas. La longitud cero de reposo conserva la imagen inicial.

En DOSBox-X, con incrementos 59, 1, 60, 60 y 60, el Sentry-1 15 de 000 mostró las fases 1, 2, 3, 0, 1. El Rad-out 17 en persecución mostró 0, 1, 2, 3, 0, y el 46 en espera conservó 0. En N_NORM:2ECBh, con rumbo del visor 800h y orientación 6, el Rad-out seleccionó 246, 254, 262 y 270 al caminar, y 272, 273 y 274 al empezar el ataque. Traza, líneas 1–12, SHA-256 `120620896546c7b5b70e3019a30099e9f0cc9f3b3599f2bf3eaa525c2e8987ac`. En 005, la traza de IM-024A, líneas 6–11, sitúa la decisión del Subducator en fase 2 y su regreso a persecución en fase 4. [Traza de 000](../../research/validation/im024e/observations.txt) · [Traza de 005](../../research/validation/im024a/observations.txt)

La suite contrasta los índices de los doce bancos completos con IM-024A y recorre las secuencias de los 68 perfiles colocados. La prueba gráfica compara los píxeles visibles del Rad-out con las imágenes seleccionadas en DOS y compara el fotograma completo entre CPU y Metal a escalas 1×–5×. [Prueba del catálogo](../../tests/actor_catalog.cpp) · [Prueba gráfica](../../tests/sprite_raster.cpp)

Desde la raíz, deja al jugador quieto para observar la aproximación y el ataque. Espacio avanza el briefing del nivel 000.

```sh
./build/Release/WrathOfEarthRE --pose rad-out
./build/Release/WrathOfEarthRE --pose subducator --gpu --scale 5
```

## IM-024F — Ataques efectivos

En 3967h, WOE.EXE actualiza los actores en orden de registro, corrige los proyectiles guiados y ejecuta `min(ΔPIT,128) >> 1` subpasos del más reciente al más antiguo. En estado 3, la ficha +02h selecciona la fase de ataque. El bit 1 del temporizador +16h impide repetir el ataque mientras se presenta esa fase. El lanzamiento en EF08h toma una entrada de las 256 compartidas con el jugador. Copia las coordenadas del actor y el propietario. El blanco FFFFFFFFh designa al protagonista. El selector de la instancia `+1Ah & 3Fh` consulta las tablas de tipo y vida FS:1EBAh/1ECFh. FS:577Bh determina el guiado. El bit 20h de las banderas del actor lleva a la rama de contacto.

En 005 el Subducator 54 creó en fase 2 el tipo BFh, vida 500, propietario 12F3h y posición (0B8000h,5D8000h). Con el jugador tres celdas al este, el primer subpaso alcanzó X=0B9800h. Una llamada a 3967h con 54 ticks dejó X=0E0800h y vida 473. Los dos ticks siguientes retiraron el proyectil al alcanzar al jugador. La medición por lotes de las líneas 8–10 evita contar invocaciones del depurador como subpasos. Las líneas 11–14 registran los selectores axiales y oblicuos de EF08h. La línea 15 comprueba EFCCh con un CCh controlado y el jugador desplazado después del lanzamiento. En 000 el Rad-out 17 alcanzó F0ACh en fase 1, con BX=3 y la lista de proyectiles vacía. SHA-256 de la traza: `58e25bc677ce9bdfa9cbe813532e00e0ba43407466cf2fe3cbdee26e230afe4e`. [Traza DOSBox-X](../../research/validation/im024f/observations.txt)

Cada eje consulta por orden el terreno, los actores del entorno 3×3 y el protagonista. C7E4h excluye al emisor y las instancias en estado 4. C8A0h acepta ±6800h en ambos ejes para un disparo enemigo. La pared o el actor inician la secuencia gráfica en la última posición aceptada. E13Fh retira el disparo que llega al jugador. La notificación de IM-025 distingue terreno, actor, jugador y contacto físico. Entrega el ordinal del emisor, la víctima si es un actor, las coordenadas y el tipo de proyectil o el argumento de contacto. Las tiradas internas de la resolución de daño corresponden a IM-025. [Integración y contraste CPU/Metal](../../tests/projectiles.cpp) · [Prueba del contacto](../../tests/actor_decision.cpp)

Desde la raíz, ejecuta `./build/Release/WrathOfEarthRE --pose subducator --gpu` para observar el disparo o `./build/Release/WrathOfEarthRE --pose rad-out` para observar el ataque por contacto. Avanza el briefing de 000 con Espacio y permanece quieto.

## Cierre de IM-024

Las pruebas manuales confirmaron la persecución, el paso por puertas, las animaciones y los ataques. En los doce niveles se verificaron 2.472 colocaciones, 125 inicialmente aliadas y 69 perfiles. El perfil F7h de 009 es el único sin colocaciones. Guiones, ocupación, IA y dibujo consultan el mismo registro de 34 bytes por ordinal. [Catálogo](../../tests/actor_catalog.cpp) · [Reconstrucción entre niveles](../../tests/level_transition_lifetime.cpp)

WoE comprueba los contadores de animación antes del movimiento del jugador. Después actualiza los actores en orden de archivo, corrige el rumbo de los proyectiles guiados y recorre los disparos del más reciente al más antiguo en cada subpaso. Las regresiones verifican el consumo independiente de los dos cursores de sesión, general y de rumbo. Jugador y actores comparten las consultas de colisión, los 256 registros de proyectiles y la preparación gráfica de disparos e impactos para CPU y Metal. Vortex Core comprueba el intervalo sobre el contador suministrado por WoE. WoE elige los umbrales PIT, las fases y la respuesta a cada contacto. [Orden y cursores](../../tests/actor_decision.cpp) · [Navegación y puertas](../../tests/actor_motion.cpp) · [Temporizador y revisión de Vortex](../integration/implementation.md#im-024e--actor-animation)

En el cierre pasaron las 74 pruebas de WoE tanto en Debug como en Release. Vortex y Extremis RE pasaron sus suites Release de 25 y 72 pruebas con la misma ampliación local de IM-024E sobre `b1fd186`. CPU y Metal coincidieron en la representación de actores a escalas 1×–5× y en los fotogramas de vuelo e impacto comprobados. Se verificaron por SHA-256 las 93 referencias gráficas previas y los 42 fotogramas de armamento de IM-023C/E. [Actores en CPU y Metal](../../tests/sprite_raster.cpp) · [Ataques y proyectiles](../../tests/projectiles.cpp)

Tras este cierre, [IM-025](combat.md) documentó el daño y la muerte. [IM-027A](normal-renderer.md#im-027a--infrared-rendering) identificó el uso visual de +0Ch. IM-028 incorporará el audio de los actores, los ataques y los impactos.
