# WOE-BASE-FINAL-001 · Informe de integración

Prueba local de desarrollo en Apple M5, macOS 26.6.2 y AppleClang 21. La publicación y la aceptación están reservadas al propietario. La conclusión sobre el cierre de base es **PARCIAL**.

## A · Estado de los hitos

| Hito | Estado | Evidencia y límite |
|---|---|---|
| IM-030 | PARCIAL | Aplicación interactiva, arranque, título, traje, dificultad, opciones persistentes, controles reasignables, pausa, salida, retorno y demo. Cuatro pantallas DOS exactas. Opciones y pausa adaptadas. Falta la ayuda contextual descrita para Escape. |
| IM-031 | PARCIAL | Seis ranuras con formato validado, escritura por sustitución y reconstrucción cancelable antes de instalar. Recuperación desde otro proceso y determinismo probado en escenas concretas. Falta la prueba de una partida extensa real con varios cruces. |
| IM-032 | PARCIAL | Introducción, demostración, guía, briefings, fundidos entre niveles, victoria, derrota, créditos y música. Divergencia de la demo, animación de conversación 15h incompleta y comparación temporal parcial. |
| IM-033 | PARCIAL | [Guiones](../systems/scenario-interaction.md) y campaña encadenada con entradas controladas. Falta la partida completa mediante acciones ordinarias y el contraste dinámico de 34h. |
| IM-034 | COMPLETADO en el alcance medido | Menos memoria de atlas y de carga, actualización parcial de materiales, escalas 1×–5× y comprobaciones de estabilidad. Las medidas se limitan al equipo y escenas indicados. |

## B · Experiencia y cobertura de campaña

[Controles y arranque](../../README.md#run-the-development-build) · [Pantallas, guía y guardado](../systems/menus.md) · [Poses, condiciones y referencias DOS](../systems/level-progression.md).

[Campaign flow](../../tests/campaign_flow.cpp) mantiene una única sesión con HUD, temporización, scripts, desvanecimientos y selección musical. Se deja que cada guion solicite su destino y se espera a la presentación antes de cargarlo. Los blancos de interacción proceden de la preparación común de escena. Se omiten trayectos colocando al jugador en la cercanía de la salida. Los valores de guion y los impactos preparados que usa la prueba se detallan abajo. Los enemigos permanecen activos. No es una partida desde el comienzo por controles normales.

| Origen | Entrada controlada del ensayo | Resultado |
|---|---|---|
| 000 | Espacio desde (4,1) hacia el norte tras H0 | 001 |
| 001 | Desde (115,2) hacia el oeste | 002 |
| 002 | Desde (20,1) hacia el norte | 003 |
| 003 | Repetición diagnóstica con V[7]=16 y contador activo en zona de salida | A3, A4, A9 y 004 |
| 004 | Tras H9, panel 5 desde (126,13), V[0]=5 | 005 |
| 005 | Desde (90,25) hacia el sur, V[2]=5 | 006 |
| 006 | Entrada en (56,114) | 007 |
| 007 | Entrada en (61,112), V[3]=0 y V[5]=7 | 008 |
| 008 | Desde (19,126) hacia el sur. La prueba de guion comprueba también la otra cara válida | 009 |
| 009 | Desde (1,44) hacia el oeste | 00A |
| 00A | P en (22,121), ranura 9 seleccionada, uso desde (106,126). Se consume la llave 46 | 00B |
| 00B | Impactos controlados con el cálculo de potencia sobre las instancias 8–11. El predicado 1Ch lee sus estados | A8, ENDGAME.BIN, CREDITS.BIN, victoria, salud FFFFh y orden de título |

Las pruebas [level_progression](../../tests/level_progression.cpp), [inventory_access](../../tests/inventory_access.cpp) y [campaign_endings](../../tests/campaign_endings.cpp) cubren también rechazos, condiciones alternativas, interruptores de 003, objetos reales, derrotas y salto parcial de películas. El inventario de los doce programas contiene 6152 acciones y 14 324 expresiones. Se implementaron 0Ch, 0Dh, 10h, 13h, 1Eh, 1Fh, 30h, 31h y 34h con reversión, y la cuenta periódica V[256..508]. En 006 la aserción de inicialización se conserva inmediatamente después de +12h. Se añade el valor observado tras el primer muestreo. En 00A se corrigieron el incremento de fase compartida y la actualización de A9 vivo. IM-026 ya estaba cubierto por [IM-020D](../systems/hud.md#im-020d--estado-del-traje-y-sonar).

## C · Cambios y propiedad

Inventario respecto al punto de recuperación inicial. Las parejas indicadas como .h/.cpp incluyen ambos archivos.

| Propietario | Archivos |
|---|---|
| WoE nuevos | `cmake/Info.plist`, `src/app/bindings.h`, parejas `campaign`, `demo`, `launch`, `menu`, `preferences` y `save_slot` en src/app, y `src/resources/menu_art` |
| WoE modificados | `CMakeLists.txt`, `src/app/main.cpp`, `src/app/play_level.h` y parejas `campaign_presentation`, `game_audio`, `play_input` en src/app. Parejas `src/integration/gpu_scene`, `src/render/level_renderer`, `src/resources/defeat_page`, `src/resources/music`, `src/world/level`, `src/world/level_script`, `src/world/projectiles`. También `src/world/doors.cpp`, `src/render/hud_instruments.cpp` y `src/render/hud_state.h` |
| Pruebas WoE | Nuevos tests/bindings.cpp, campaign_flow.cpp, demo.cpp, front_end.cpp, save_slot.cpp y script_actions.cpp. Ampliados audio_events.cpp, doors.cpp y level_progression.cpp |
| Documentación WoE | Nuevos docs/systems/menus.md y este informe. Actualizados README.md, docs/README.md, research-status.md, integration/implementation.md y systems/audio.md, level-progression.md y scenario-interaction.md |
| Vortex GPU | Nuevo `src/vortex/gpu/upload_packed.h`. Actualizados include/vortex/gpu/{indexed_grid_scene,materials,prepared_span_scene}.h, src/vortex/gpu/{materials,prepared_span_scene,texture_upload}.cpp, tests/vortex/overlay_faults.h, overlay_faults.cpp, scene_residency.cpp y docs/gpu-materials.md |

**Autorrevisión VORTEX-ARCH-001, ARCH-013/014 y ARCH-021 de las rutas modificadas. COMPLIANT.** Sin cambios estructurales. Se utilizaron las cinco skills locales de conocimiento, recursos, ingeniería inversa, integración y validación y la revisión arquitectónica de Vortex. La revisión independiente del agente de validación se centró en los paneles de 00A. El resto combina contribuciones especializadas y autorrevisión de integración.

| Entrada, coordinación y vida útil | Propietario y API | Verificación |
|---|---|---|
| main → run → Menu y Campaign | WoE interpreta los recursos, asignaciones y reglas. SDLInput, pollWindow, pumpTimed y StepClock gestionan los eventos y el avance. Display, RenderState, FrameTarget, IndexedCanvas y TextCanvas componen y presentan. Al cambiar de contexto se suelta la captura y se invalida la entrada | bindings, front_end, demo, app_smoke |
| Campaign → PlayLevel → PlaySimulation | WoE mantiene referencias estables, prepara el candidato de carga, reproduce comandos lógicos, verifica el destino y cambia de propietario al terminar. LevelRenderer reutiliza prepare_scene para las consultas sin rasterizar | save_slot, front_end, campaign_flow, level_transition_lifetime |
| Menu y simulación → GameAudio | WoE selecciona señales, volumen y música. ChannelMixer, FmSynth y OutputStream conservan la mezcla y el reloj. El dispositivo vive mientras están activos menú y sesiones. El callback no retiene escenas | audio_mix_dos, audio_device_sdl, audio_events_dos, music_dos |
| LevelRenderer → replace_materials → IndexedGridScene::replace → PreparedSpanScene::replaceMaterials | El juego comunica opcionalmente una única página cambiada. Vortex GPU valida regiones, materiales contiguos y máscaras. La actualización parcial se permite con distribución idéntica y sin compartir fuera del rango. Si cambia la disposición se prepara el atlas completo antes de sustituirlo. El mapa de transferencia se cierra antes de enviar y se libera tras el envío | scene_residency, script_actions_metal, cliente instalado y Extremis |

Vortex sigue sin conocer los formatos de Wrath. Se conserva la llamada anterior sin indicación de cambios para otros consumidores. No se añadió ninguna dependencia ni se modificaron licencias. Se mantiene la ampliación FM local de IM-029B con [ymfm y su aviso BSD-3-Clause](../../../VortexEngine/docs/audio.md#optional-fm-synthesis).

## D · Rendimiento y memoria

Mediciones Release en el mismo Mac. En 000 se contaron 254 texturas, 215 sin índice cero y 33 variantes residentes. El motor comparte 7095 regiones de suelo y techo equivalentes. Verifica identidad de fuente, tamaño, paleta y traducción, así como la ausencia de la clave en los datos cuando difiere la máscara. Mantiene independientes los bloques lineales y los mosaicos. Escribe el RGBA empaquetado directamente en la transferencia mapeada para evitar otra copia completa.

| Medida | Antes | Solo compartir | Compartir y transferencia directa |
|---|---:|---:|---:|
| RGBA en MiB | 396,87 | 284,89 | 284,89 |
| Reserva Metal en MiB | 407,98 | 294,88 | 294,88 |
| Mediana del máximo RSS en MiB | 1284,58 | 948,75 | 663,81 |
| Inicialización mediana en ms | 152,83 | 115,42 | 91,36 |
| Pico RSS en cinco vueltas por los doce niveles, KiB | 2 853 824 | 2 810 816 | 1 772 704 |
| Tiempo de las cinco vueltas, segundos | 7,18 | 5,45 | 4,68 |

Tres procesos por variante de atlas. Cada uno descarta 15 cuadros y mide tres rondas de 300 normales y 300 infrarrojos a 2× con cuatro hilos y espera de GPU. Mediana de P50/P95 en ms, normal 0,993/1,260 → 0,995/1,068 e infrarrojo 0,414/0,435 → 0,408/0,429. Los cinco recorridos son sustituciones controladas en un único proceso por versión. En la última versión el máximo fue 1 769 920 KiB en las primeras cuatro vueltas. El máximo RSS incluye asignador y trabajo aplazado, y la reserva Metal es la petición de textura. No deben sumarse en memoria unificada. La medición no demuestra por sí sola ausencia de fugas.

**Panel 003.** El primer prototipo volvió a cargar el atlas al cambiar una cifra. En tres lanzamientos alternos por versión y veinte cambios por lanzamiento, el trabajo del cuadro CPU con dispositivo residente y envío del cambio pasó de 80,156/87,321 a 1,593/1,718 ms. El siguiente cuadro sin cambio pasó de 0,195/0,206 a 0,189/0,198 ms. Los 120 casos coincidieron con la copia de referencia y la lectura Metal. La medida excluye el dibujo y la lectura de comprobación en GPU.

**Cuadros combinados.** Dos binarios Release enlazados con sus propias bibliotecas, cuatro hilos, 10 cuadros de preparación y 120 medidos, actores activos, orden de disparo, alternancia infrarroja cada 30 cuadros, HUD y 777 muestras de audio por cuadro. Los totales incluyen espera de GPU y excluyen presentación en ventana, vsync y latencia del dispositivo. Esta segunda comparación incluye también cambios de juego entre las compilaciones. P50/P95 en ms.

| Escena | CPU antes | CPU después | Metal antes | Metal después |
|---|---:|---:|---:|---:|
| 000 1× | 0,375/0,384 | 0,379/0,434 | 0,744/1,006 | 1,075/3,076 |
| 000 2× | 0,457/0,471 | 0,454/0,469 | 1,044/1,370 | 1,032/1,358 |
| 000 3× | 0,761/0,906 | 0,757/0,776 | 1,528/2,173 | 1,463/1,938 |
| 000 4× | 1,151/1,494 | 1,166/1,411 | 2,036/2,678 | 1,918/2,376 |
| 000 5× | 1,550/1,600 | 1,546/1,592 | 2,493/2,876 | 2,373/2,885 |
| 005 2× | 0,504/0,522 | 0,502/0,518 | 0,545/0,745 | 0,542/0,963 |
| 00A 2× | 0,407/0,413 | 0,406/0,412 | 0,525/0,995 | 0,529/1,218 |

En 000 2× Metal después, simulación y paleta 0,004/0,005, preparación y envío de mundo 0,365/0,501, HUD 0,017/0,039, espera 0,485/0,758 y audio 0,035/0,054 ms. El P95 de espera a 1× subió de 0,663 a 2,709 ms en esta pareja. No se acredita una mejora uniforme de FPS. En la muestra de sustitución Metal a 2×, 000→005 pasó de 193,92 a 105,57 ms y 005→00A de 98,76 a 59,93 ms.

Se repitieron tres parejas alternadas de los mismos binarios Metal para comprobar el pico de 1×. El P95 total de 000 a 1× varió entre 0,917 y 4,087 ms antes y entre 0,930 y 1,170 después. La mediana de P95 de espera fue 2,237 → 0,595 ms. El aumento inicial en 000 no fue reproducible. En 005 y 00A a 2× las medianas de P95 total aumentaron de 0,783 a 0,944 y de 0,845 a 0,966 ms, con P50 estables. No se garantiza una frecuencia de presentación en otras cargas o plataformas.

## E · Validación

| Configuración | Resultado |
|---|---|
| Referencia WoE Release previa | 85/85 |
| WoE Release CPU y Metal, FM y PCM | 92/92 en la ejecución final |
| WoE Debug CPU y Metal | 91/91 en la suite completa anterior a incorporar campaign_flow. Tras ampliar las pruebas, 3/3 en front_end, demo y campaign_flow |
| WoE Debug con ASan y UBSan, parada al primer diagnóstico | 15/15, incluidas las dos rutas de guiones, campaña encadenada, finales CPU y Metal, demo, ranuras, puertas, eventos y mezcla |
| WoE Debug sin GPU y sin FM | 7/7, incluidas demo y campaña |
| Vortex con Metal | 3/3 en Release y 3/3 con ASan y UBSan. scene_residency, postprocess_inputs y software_window. Consumidor independiente de paquete instalado superado |
| InExtremisPort con el mismo motor local | 4/4 en objet_gpu_residency, original_objet_gpu_residency, original_hud_gpu_presentation y first_person_renderer |
| Análisis | Compilaciones con Wall, Wextra y Wpedantic. Clang-tidy en 29 unidades de WoE y las afectadas de Vortex. Se corrigió el aviso de reserva de ranuras. Diagnósticos finales únicamente en cabeceras SDL3 |
| Fuera del Mac | Se inspeccionaron los caminos CMake y la copia de SDL3 para Windows. Sin compilación ni ejecución Windows o Linux |

En el desarrollo fallaron las pruebas nuevas de fase compartida y A9 antes de sus correcciones y la de atlas duplicado antes de compartir regiones. Una corrida intermedia falló en la observación de 006 y otra de sanitizadores también en script_actions_metal. Se contrastaron entrada y muestreo con DOSBox-X y se reconstruyeron los binarios. Los resultados finales anteriores incluyen esas pruebas. [Level transition lifetime](../../tests/level_transition_lifetime.cpp) compara las doce llegadas en cinco vueltas, incluida una infrarroja, con carga en frío, CPU, casco y lectura Metal. Se conservaron las referencias digitales de [4000 bytes](../systems/audio.md) y [494 138 escrituras FM](../systems/music.md). La prueba de I0 reproduce 26 órdenes a 30, 60 y 144 FPS, con dos separadas solo cuatro ticks. Se conserva la mezcla anterior a la música. La igualdad de cadencia en partida libre con DOS queda abierta.

**Ejecuciones de aplicación.** Entrada SDL temporizada y foco controlado en preferencias privadas, sin cambiar el código de producción. En Metal 2× con CoreAudio se saltó la presentación, se inició 000, se avanzó el briefing, se activó IR, se movió al jugador, se guardó y se volvió a cargar desde pausa, se regresó al título y se salió. El observador registró 497 solicitudes de audio, 1988 entregas correctas y 1 017 856 marcos mono a 49 716 Hz antes del dispositivo. No se observó aumento de la petición total por encima de 2048 marcos. La comprobación de reinicio usó otro proceso con dummy. CPU 1× repitió el flujo con disk. En otra sesión CoreAudio, una ranura de cuatro bytes dio error y se conservó la partida para guardar en la segunda.

La prueba de opciones cambió avance a E, desactivó los dos volúmenes, subió sensibilidad y seleccionó traje femenino y dificultad estándar. Se comprobó el perfil escrito y F10. Otra ejecución pasó de CPU a GPU, de escala 2 a 3, con entrada y salida de pantalla completa y reapertura de la ventana. Desde el ejecutable del paquete en un directorio ajeno al proyecto se dejó vencer el título, se reprodujo la introducción, se interrumpió la demo, se salió de la guía y se confirmó la salida a los 135 s. Estas pruebas comprueban navegación y salida mediante eventos controlados. La escucha, la interacción manual y la comparación de todas las pantallas y fases quedan pendientes.

Repetir la [compilación local](../../README.md#run-the-development-build) y ejecutar `ctest --test-dir build/base-final/release --output-on-failure`. Se necesitan los originales y algunas referencias DOS privadas. Los registros locales de esta intervención quedan bajo `research/validation/base-final-001`. Incluyen progress.md, initial y final, last-*.log, debug-final-tests.log, flow-final, switch, corrupt, guideflow.log, tidy, scripts, demo, dos, atlas/results.txt, atlas/digits/measure.txt, stats.log y repeated.log. Los originales, los respaldos, las capturas y las ranuras se mantienen fuera del repositorio.

## F · Límites vigentes

- **Impiden certificar la base.** Falta demostrar la obtención de todos los requisitos y el recorrido continuo 000–00B mediante controles ordinarios, sin posiciones o estados preparados. El ensayo no descarta bloqueos de navegación o de progresión. Falta restaurar una campaña larga de ese tipo y continuarla hasta el final. El diario tiene un coste de reconstrucción proporcional a la duración y un límite de 8 388 608 registros o 24 h. No se certifica una sesión de ese tamaño.
- **Fidelidad pendiente.** La demo nativa termina en 2492 frente al contador DOS observado de 3559. Quedan la presentación completa de 15h, ayuda contextual de Escape, detalle bajo DOS, equivalencia exacta de pantallas de pausa, opciones y ranuras, orden dinámico de 34h y tiempos de animación, enemigos y voces fuera de las muestras medidas. No hay prueba exhaustiva de todas las caras secundarias y combinaciones infrarrojas de los doce niveles. El selector musical 1 sigue sin uso asignado. No se importa el formato DOS de partidas.
- **Fuera de alcance.** Se mantienen separadas las posibles mejoras posteriores de apuntado, iluminación artística, texturas y rediseño de interfaz. No se han iniciado.

## G · Git y consolidación

Los tres proyectos conservan la rama `arch-020-closure` y los HEAD de partida. Wrath `9b7def0407622ab23753bdb627c8148ea334a6b4`, Vortex `8b8819ebe8f6f6a6c968841fa98e9c39022c81e2` y Extremis `1c1b5cdaf14b17247b1de104f31e552a348fbbe5`. El estado local de Wrath incluye IM-028 e IM-029. Git muestra 44 archivos modificados y 39 sin seguimiento en Wrath, 42 y 20 en Vortex. Respecto al respaldo inicial cambiaron 60 rutas en Wrath y 11 en Vortex. Vortex también tenía cambios de FM y geometría. Extremis conserva sus respaldos y el submódulo histórico con cambios privados, sin edición de sus fuentes.

El pin de Wrath y el submódulo histórico de Extremis están en `814797fd66406c80bc830dd9a282bb9d29205ba7`. Las compilaciones usan el checkout hermano mediante FETCHCONTENT_SOURCE_DIR_VORTEX y EXTREMIS_VORTEX_SOURCE_DIR. Huella del manifiesto de Vortex en las cuatro configuraciones de Wrath `e3e1fcfb4be9935c94288ad84de150eee704d99724a0ef1f13fcc9170d240238`. El propietario deberá revisar y consolidar primero el motor, incluidas las ampliaciones de audio y GPU, aislando los cambios previos ajenos. Después puede fijarse esa revisión publicada en Wrath, repetir la prueba sin override y consolidar la reconstrucción. Actualizar las referencias de Extremis solo al adoptar esa revisión. Sin commits, merges, push ni cambios en main.

## H · Ejecutable local

El binario y la copia del paquete tienen SHA-256 `0927718d18d886718693f282e0304a81646a2c7732557a440c296a87859a984e`. Con preferencias iniciales arranca en la presentación y el menú. El comando admite cualquier directorio de partida en el Mac de desarrollo.

```sh
(cd "$HOME/Desktop/Proyectos/WrathOfEarthRE" && SDL_GPU_DRIVER=metal SDL_AUDIO_DRIVER=coreaudio ./build/base-final/release/WrathOfEarthRE --gpu --scale 2)
```

## I · Dictamen

**Preparada para prueba manual. Base sin certificar.** Las pruebas controladas acreditan la conexión de los sistemas y las once salidas. No se ha demostrado una partida integral ordinaria. La publicación y el cierre requieren la decisión del propietario.
