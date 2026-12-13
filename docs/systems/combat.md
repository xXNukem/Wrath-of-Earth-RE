# IM-025A — Combate, daño y muerte

Las siete armas restan 1, 3, 3, 12, 24, 30 y 30 puntos por impacto ordinario. La vitalidad reside en +14h del actor. Entre 2.472 colocaciones, solo la cabeza metálica 21 de 002 tiene FFh e ignora esa resta. Una mina sí pudo destruirla. Si el jugador dispara a un aliado, DOS activa V[512], modifica afiliaciones y reutiliza el byte bajo del puntero de fin de tabla como potencia. Los guiones de 000 y 001 consultan esa variable. [Vitalidad y objetos por nivel](../reference/im025a-vitalidad.csv) · [Rutinas y excepciones](../reference/im025a-combate.csv)

En DOSBox-X, un Mentor de 000 pasó de 30 a 24 con BFh. Un misil de potencia 24 lo abatió. Soltó 04h en (88,13) inmediatamente. Conservó la ocupación durante seis avances de 30 ticks PIT y la liberó en el séptimo. N_NORM seleccionó los sprites 45–51 y el cadáver 52. Conservó su ordinal. Cambiar +0Ch de 06h a FFh reprodujo la misma trayectoria de vitalidad, fases y ocupación. IM-027A identificó su función en el dibujo infrarrojo. En 00B, el predicado 1Ch exige el estado 5 de los actores 8–11 para iniciar el final. [Progresión](level-progression.md)

El escudo pierde la potencia desplazada 9+dificultad bits. El escudo restante regula el riesgo de avería y el soporte biológico regula la pérdida de salud. El impacto añade 16 al rojo de DAC[0]. Con dificultad 1 y cursor general cero, BFh dejó el escudo en E7FFh, el armamento en CFFFh y la salud en FFFFh. Un contacto de potencia 12 con escudo y soporte biológico agotados redujo la salud de 0601h a cero, activando la ruta de derrota WO/DE. [Mediciones](../reference/im025a-dos.csv)

WoE determina daño, azar, botín y progresión. Extremis RE usa `NearestImpact` y `composeIndexed` de Vortex. Las consultas de colisión, el temporizador y la composición indexada existentes cubren las necesidades observadas. [Contrato de integración](../integration/vortex-rendering.md)

## IM-025B — Resolución del daño

El catálogo lee las 21 potencias con signo de FS:1EF9h. Cada impacto modifica el registro de su víctima en el subpaso de colisión. El contacto modifica `PlayerState` durante la decisión del atacante, antes de la siguiente tirada de IA. La exposición ambiental y el combate comparten la resta saturada, la selección de sistemas averiados y la comprobación del soporte biológico. El inventario de sesión recibe las pérdidas de ECM en orden de ranura. [Estado del protagonista](../../src/player/player_state.cpp) · [Impactos y variable de afiliación](../../src/world/level.cpp)

El impacto mortal retira el proyectil y deja al actor en estado 4, fase cero, con la celda ocupada. IM-025C continuará esa animación y resolverá el botín y la liberación de la celda. La salud cero identifica la muerte del protagonista para IM-025D. En 002, un disparo desde (21,75) hacia el panel ejecuta el evento +04h con la última celda aceptada.

En Release pasaron las 75 pruebas de WoE, incluidas las comparaciones de CPU y Metal. Se verificaron por SHA-256 las 93 referencias del manifiesto gráfico. [Casos DOS y límites aritméticos](../../tests/combat_damage.cpp) · [Contactos en partida](../../tests/play_input.cpp)

## IM-025C — Muerte de actores y botín

El impacto mortal añade al suelo el identificador de +13h con el bit alto borrado. FEh y FFh omiten la entrega. El actor conserva su ordinal mientras el estado 4 avanza con el reloj de 30 ticks PIT. Durante esos fotogramas bloquea el paso y deja de moverse, atacar y aparecer como blanco. Al alcanzar la longitud de +1Bh, su celda queda libre y el estado 5 conserva el sprite de cadáver. Los perfiles con longitud cero completan la transición en la siguiente actualización del actor. [Traza DOS](../reference/im025a-dos.csv)

La prueba del Mentor de 000 reproduce BFh y BCh, la entrega de 04h en (88,13), los sprites 45–51 y el cadáver 52. Compara los ocho fotogramas completos en CPU y Metal. En 00B, proyectiles del arma inicial destruyen los actores 8–11. El predicado 1Ch inicia A8 después de que el cuarto actor alcanza el estado 5. [Mentor y recogida](../../tests/projectiles.cpp) · [Guion de 00B](../../tests/campaign_endings.cpp)

Desde la raíz, ejecutar `./build/Release/WrathOfEarthRE --replay 000-mentor`. Para Metal, añadir `--gpu`. El ensayo sitúa al jugador frente al Mentor con salud 8000h. Avanzar el briefing con Espacio, pulsar F2 y 3 y mantener Ctrl hasta abatirlo. Soltar Ctrl y avanzar con W sobre el botiquín para recogerlo.

## IM-025D — Derrota del protagonista

En DOSBox-X se situó al protagonista en (14,93) de 005. El Subducator lanzó BFh y se detuvo el ejecutable al entrar en F0ACh con BX=7. Para medir el impacto mortal se fijaron salud 0601h, escudo y soporte a cero, los dos cursores a cero y un ECM en la primera ranura. Tras el impacto, la salud llegó a cero, el armamento a CFFFh y los cursores a 4/0. En 1D2Bh la recarga de ese mismo paso había dejado el escudo en 0024h y el armamento en D01Fh. Ambos cursores conservaron su posición hasta WO/DE. SHA-256 de la traza: `161720b874838a8b520d85bcc7ba0d4d9f2e1421d025d6d7bf5d8ce40f5d9fa7`. [Traza DOSBox-X, líneas 1–8](../../research/validation/im025d/observations.txt)

20BDh funde la última escena jugable desde el DAC vigente durante 24 retrazos. 08F8h mantiene el negro otros 24 antes de componer WO/DE. El contador PIT marcó 1 al tomar la salida, 103 al completar el primer fundido, 206 al completar el segundo y 314 al presentar la imagen de derrota. La secuencia de 003 entra con el DAC ya negro. El retorno al menú corresponde a IM-030.

18BEh escribe combate, radiación y temperatura en las componentes roja, verde y azul de DAC[0] antes de evaluar el intervalo de 64 ticks. En una segunda pasada con el traje intacto se capturó DAC[0] = (65,0,0) en RGB de ocho bits tras BFh. La captura de 640×480 contenía cero muestras del índice 0. La presentación aplica el cambio por índice y el visor pasa de búsqueda a ataque. [Captura indexada de 005](../../research/validation/im025d/captures/woe_000.raw1.png) · [Pruebas CPU y Metal](../../tests/campaign_endings.cpp)

Desde la raíz, `./build/Release/WrathOfEarthRE --replay 005-impact` inicia la prueba con el traje intacto. Permanecer quieto ante el Subducator y usar F5 para consultar los ocho sistemas. `./build/Release/WrathOfEarthRE --replay 005-defeat --gpu` prueba la derrota en Metal desde la misma posición con salud 0601h, escudo y soporte agotados. En la pantalla final, Espacio acorta la espera y Esc cierra tras el fundido.

## IM-025E — Luz, paleta y explosiones

N_NORM copia A0 a un plano de trabajo y recorre los proyectiles del más reciente al más antiguo, incluidos los que acaban de nacer y los impactos que siguen activos. La tabla 0250h habilita el centro; 0280h traduce sus ocho vecinos. Un vecino que pasa a 19 deja de admitir otro centro en ese fotograma. Paredes, suelos, techos y objetos consultan el plano de trabajo. BA58h sombrea las manos con el A0 de origen. [Mediciones y visor completo](../reference/im025e-efectos.csv)

Con el controlador normal, 2BD4h lee doce programas desde FS:1F96h y otros doce desde FS:20E4h. Cada registro guarda modo, longitud, fase, periodo y contador, seguidos de fotogramas de cuatro bytes. Si la resta PIT da signo negativo, avanza una fase. Los modos 0 y 4 usan el cursor aleatorio general para el intervalo y la fase, respectivamente. El primer banco sustituye filas de sombreado 32–43. El segundo escribe RGB de seis bits desde DAC[16]. El impacto sube el rojo de DAC[0] en 16 hasta 63. Cada evaluación de 64 ticks lo reduce en dos; verde y azul corresponden a radiación y temperatura. El escudo y las averías se leen del traje en el HUD. El selector de controlador 6 omite ambos programas en DOS; el modo infrarrojo corresponde a IM-027. [Regresión](../../tests/combat_lighting.cpp)

La mina usa los sprites 44–53 mientras espera y 54–63 al detonar. El lanzador radial activa los proyectiles C5h después de veinte evaluaciones ambientales. CPU y Metal comparten selectores e índices. Metal resuelve el DAC con las tablas de canales de Vortex sobre el atlas residente.

Para probarlos, ejecutar `./build/Release/WrathOfEarthRE --replay 002-explosions --gpu`. F4, 1, U deposita la mina. Retroceder con S para ver la detonación. F4, 2, U deposita el lanzador. Alejarse antes de la descarga.

## Cierre de IM-025

El 11 de diciembre de 2026 pasaron las 77 pruebas de WoE en Debug y las 77 en Release. La iluminación del combate coincidió píxel a píxel entre CPU y Metal a escalas 1×–5×. En 005 se reprodujeron los 41.984 índices del visor antes y después del disparo. Se verificaron por SHA-256 las 93 referencias del manifiesto gráfico y los 42 fotogramas de armamento de IM-023C/E. Ambas compilaciones usaron Vortex `6636430`, la revisión fijada en CMake, con el árbol limpio. [Regresión gráfica](../../tests/combat_lighting.cpp) · [Mediciones DOS](../reference/im025e-efectos.csv)

Las pruebas manuales confirmaron combate, botín, derrota, explosiones e iluminación. La regresión del Mentor comprueba la entrega de 04h al recibir el impacto mortal y la liberación de la celda tras siete avances de 30 ticks PIT. En 00B, el guion espera a que los cuatro actores 8–11 alcancen el estado 5 mediante impactos reales para iniciar A8 y finalizar la campaña. [Mentor](../../tests/projectiles.cpp) · [Derrota y victoria](../../tests/campaign_endings.cpp)

Conforme a VORTEX-ARCH-001, WoE resuelve el daño en el registro del actor o en `PlayerState`, interpreta A0 y selecciona las tablas, la paleta y las fases PIT. CPU y Metal comparten la preparación de la luz por celda. Vortex ejecuta el muestreo y la composición indexados, mantiene el atlas y aplica en GPU las tablas de canales que recibe de WoE. [Preparación compartida](../../src/render/level_renderer.cpp) · [Integración GPU](../../src/integration/gpu_scene.cpp)

El [análisis de IM-027A](normal-renderer.md#im-027a--infrared-rendering) identifica +0Ch como selector infrarrojo y documenta la pausa de 2BD4h. El audio de combate corresponde a IM-028 y el regreso al menú tras la derrota a IM-030. IM-033 queda para el pulido de detalles. IM-034 cubre la medición y optimización del renderizado y la atribución del consumo de memoria Metal observado en IM-021C. [Medición de memoria](level-progression.md#cierre-de-la-segunda-fase)
