# WOE-MODERN-001 · Vídeo, visor, controles y sello de arranque

Estado local preparado para prueba manual en macOS. El propietario comunicó una prueba satisfactoria de la base. Se conserva el [diario de eventos](../systems/menus.md#formato-nativo-woej-versión-1). La serialización directa sigue pendiente como intervención independiente.

## Vídeo y proyección

[VideoSettings](../../src/app/video_settings.cpp) selecciona 4:3, 16:9, 21:9 o AUTO. Se revisaron VideoRenderSettings, VideoRenderMode, VideoPreferences, UserSettings, PortMenuState, view_scale y view_layout de Extremis. Se comparte el cálculo de Vortex mediante DisplayInfo, DisplayExtent, CanvasProfile y OverlayLayout. Wrath conserva su lienzo cuadrado de píxel de 320×240, con visor de 256×164 en (32,7). El perfil limita la extensión automática entre 4:3 y 4:1. Desde [WOE-FIX-002](issues.md#woe-fix-002), AUTO usa la superficie física de salida. El monitor aporta el mayor modo físico, incluida su densidad. Se enumeran múltiplos hasta 24× que quepan y una opción MAX. La malla necesita columnas pares y filas simétricas. Se redondea al múltiplo compatible, por ejemplo 1284×720 a 16:9 3×. En MAX fraccionario se usan subdivisiones de dos muestras si hay al menos 480 filas.

- La [cámara](../../src/geometry/camera.cpp) mantiene las 256 direcciones tabuladas de N_SETUP.DRV, el horizonte de 82 filas y las distancias originales en el modo clásico. Los extremos de la tabla abarcan 71,806640625°. La lente de referencia usa 176 píxeles de focal y 5B0000h como numerador de semialtura. La extensión a focal original y 240 filas lógicas inserta esas columnas en el centro y conserva las 82 distancias. Las referencias DOS a 1× y las escalas anteriores conservan la ruta original.
- [Viewport](../../src/geometry/viewport.cpp) aplica los 60–120 grados a la anchura del visor. Vortex genera direcciones rectilíneas para la anchura ampliada. La apertura total crece con la extensión lateral. La focal controla alturas, planos, recorte de paneles y sprites. Se expresa la iluminación en unidades de proyección originales. Los incrementos horizontales y verticales del panorama proceden del ángulo de los rayos, con 512 texeles por vuelta y columna IR reservada. Se descartó prolongar linealmente la tabla de cielo porque repetía la fila superior con aperturas grandes.
- [LevelRenderer](../../src/render/level_renderer.cpp) prepara CPU y GPU por IndexedGridFrame. Las vistas ampliadas vuelven a consultar la proyección DOS para las decisiones de interacción y combate después del dibujo. Cuesta una preparación adicional sin rasterizar. La mira adapta las coordenadas visuales a la nueva focal. El sonar mantiene su consulta independiente.
- [Helmet](../../src/render/helmet.cpp) trabaja con el horizonte en (160,89). En 240 filas la malla simétrica necesita 302 filas de mundo. OverlayInset omite las 62 superiores antes de superponer los instrumentos. El casco y los anclajes se actualizaron en [001A](#woe-modern-001a). Las páginas completas vuelven a su propio lienzo 4:3 con los canales de fundido de campaña.
- [Video](../../src/app/video.cpp) conserva sesión, archivo de recursos y dispositivo de audio al aplicar cada opción desde el propio menú según [WOE-FIX-004](issues.md#woe-fix-004). En un cambio de backend prepara otra pareja Display y FrameTarget, sustituye la escena GPU, reasocia SDLInput y retira las texturas antes del renderer. Con el mismo backend reutiliza el dispositivo y el atlas. Invalida el fotograma retenido y la entrada al cambiar. Una configuración fallida en partida restaura la anterior. Al arrancar se intenta CPU si falla el presentador, con parámetros básicos si también falla la configuración solicitada. AUTO prefiere GPU cuando está compilada. En Windows, [WOE-FIX-003](issues.md#selección-y-diagnóstico-windows) registra el controlador de cada intento y prueba el siguiente si falla la creación del presentador y no se ha forzado una API. La sincronización vertical se consulta tras solicitar el intervalo. El puntero mantiene coordenadas lógicas DOS. La presentación adapta las posiciones de los controles periféricos.

El límite de pendiente de ±2 del proyector de segmentos rechazó la entrada a 000 en 16:9, 3× y 120°. El caso se reprodujo al iniciar una partida y se corrigió en Vortex. Las pendientes admiten ±8. El motor conserva la propiedad de las tablas de perspectiva genéricas, muestreo de planos y cielo, normalización de profundidad de luz y recorte de composición CPU/GPU. Los mapas, distancias, unidades de rumbo, controles y decisiones artísticas pertenecen al juego. [Contrato público y pruebas del motor](../../../VortexEngine/docs/rendering.md#variable-lenses-on-indexed-grids).

## WOE-MODERN-001A

El propietario rechazó los recortes de H4 alrededor de los mandos. Dejaban lámparas, tornillos y la consola inferior, y las muñecas acababan en el aire. La nueva composición mantiene una sola preparación para CPU y Metal. El propietario comunicó un resultado visual generalmente satisfactorio y señaló la distorsión de paredes tratada en [001B](#woe-modern-001b).

1. El escenario conserva la proyección de [Viewport](../../src/geometry/viewport.cpp). El lienzo de superposición tiene 240 filas y una anchura par suficiente para cubrir la pantalla, incluso en MAX fraccionario. Las regiones transparentes muestran la muestra de mundo correspondiente.
2. [Manos y armas](../../src/render/first_person_weapon.cpp) conserva los recursos, espejado, sombreado, retroceso y desplazamiento de cada paso. Con casco se mueven los anclajes horizontales. Sin casco, las piezas 28, 29 y 47 llegan al borde inferior entre escalas y retrato. Las piezas 48–53 salen del borde lateral a partir de la fila 52 para dejar libres los iconos de compacto e IR. Los destellos se desplazan con su soporte. Las posiciones son decisiones visuales del port.
3. [Arte estático](../../src/render/helmet_art.cpp) prepara H4 con la apertura y la pieza 30 para ON. En 4:3 se conserva la reposición de la pieza sobre las manos. En panorámico se amplía todo el dibujo horizontalmente con muestreo indexado de vecino más próximo. Los rellenos de las barras siguen las mismas columnas que las escalas. El retrato permanece cuadrado.
4. OFF parte de una capa transparente. Solo extrae los [trazos funcionales de H4](../systems/hud.md) en sus posiciones de origen y los ancla a los bordes. Descarta completamente la decoración y el oclusor. [HudInstruments](../../src/render/hud_instruments.cpp) superpone los paneles dinámicos a escala uniforme, con el mapa, el radar, los textos y la mira en la cuadrícula central. El cursor se pinta al final. Los botones conservan sus áreas DOS y la posición visual del cursor sigue los mandos periféricos. La interpolación se limita a los espacios entre áreas.
5. [Helmet](../../src/render/helmet.cpp) entrega la misma composición a OverlayComposer y OverlayPass. Las páginas especiales siguen su ruta de pantalla completa. Vortex aporta IndexedLayers, IndexedPiece, blitIndexed, composeIndexed, GridMap y la presentación. Esta corrección no cambia el motor, la entrada ni las reglas de combate.

### Verificación de 001A

Desde la raíz, con el árbol local de Vortex seleccionado, ejecutar `ctest --test-dir build/modern/release -R 'modern_video|first_person_weapon|helmet|hud_' --output-on-failure`. [modern_video](../../tests/modern_video.cpp) compara cada píxel del fondo con el dibujo clásico o con un mundo de muestras identificables, comprueba los 1.721 píxeles funcionales, las páginas completas, los siete modos y la posición del cursor al accionar controles. [first_person_weapon](../../tests/first_person_weapon.cpp) comprueba las siete selecciones, destellos, pasos y uso junto a las huellas DOS anteriores. Las pruebas clásicas reutilizan referencias DOSBox-X ya registradas.

Release pasó 96/96, Release CPU sin FM 2/2 focalizadas y Debug ASan/UBSan 4/4 focalizadas, incluidas las rutas Metal. Clang-tidy revisó seis unidades y solo mostró avisos en cabeceras SDL externas. Se probó la aplicación con Metal, CoreAudio y preferencias aisladas, incluida la vista 21:9 de 1680×720. Autorrevisión con las skills de recursos, integración, validación y conocimiento.

Evidencia local excluida de Git en `research/validation/modern-001a/`. El auxiliar privado `gallery.sh` usa las bibliotecas Release y la reproducción controlada de 005. Desde la raíz se regenera con `w="$PWD" v="$PWD/../VortexEngine" c="$PWD/research/validation/modern-001a" bash research/validation/modern-001a/gallery.sh`. La galería `comparativas/index.html` muestra 25 escenas por formato en ON y OFF, con focal original y escala 2×. AUTO utiliza un escritorio de prueba de 1440×900. Los 200 PNG proceden de CPU tras comparar cada resultado con Metal. El retrato con mensaje y el gesto de uso emplean entradas controladas de presentación. La inspección visual de muestras motivó separar las muñecas de las escalas y bajar los soportes laterales para despejar los controles.

## WOE-MODERN-001B

**Paredes próximas.** La [regla DOS de 58A6h–58EBh](../systems/normal-renderer.md) sustituye las profundidades inferiores a 54B6h por ese valor al calcular la semialtura de la pared. En un rayo lateral la distancia hacia delante puede ser mucho menor que la separación física del jugador al muro. Al ampliar el campo visible, el límite igualaba la altura de columnas contiguas aunque cambiase la profundidad. Las franjas de la textura se volvían horizontales y podía quedar un hueco al llegar al suelo.

**Evidencia.** Nivel 000, cámara (76,5 y 15,4375), rumbo 0, vista 16:9 a 2× con casco desactivado. La cámara está a 7/16 de celda de la pared y supera la consulta de paso. La última columna de 856 tiene las siguientes semialturas proyectadas en píxeles físicos antes del recorte de pantalla.

| FOV del visor | Focal lógica | Profundidad 16.16 en bruto | Antes | Después |
|---|---:|---:|---:|---:|
| 90° | 128 | 17245 | 400 | 503 |
| 100° | 107 | 14377 | 334 | 504 |
| 110° | 90 | 12134 | 281 | 502 |
| 120° | 74 | 9962 | 231 | 503 |

**Corrección.** [wall_profile](../../src/render/walls/primary_walls.cpp) mantiene el mínimo DOS en la ruta clásica. En vistas ampliadas el mínimo es `1 + numerador / 32768` con división entera, el menor divisor que mantiene la semialtura lógica dentro de la palabra con signo de la proyección indexada. [LevelRenderer](../../src/render/level_renderer.cpp) conserva explícitamente 54B6h para descartar sprites. IndexedGridFrame inicializa la cámara de objetos a partir del perfil de paredes, por lo que cambiar solo el perfil habría alterado dicha visibilidad. Las caras secundarias a igual profundidad reutilizan la escala primaria. El resto sigue su propia división. Las consultas de interacción y sonar mantienen la vista DOS.

Se contrastó la proyección rectilínea de Extremis en `first_person_view.cpp`, que usa RayWorld con el ancho de referencia y el rayo lineal de Vortex, con la tabla angular de Wrath. En Wrath el ángulo varía como el arcotangente del desplazamiento lateral dividido por la focal. La altura usa profundidad proyectada. Se mantiene la expansión natural de los extremos y la cuantización de los rumbos. El error observado procedía de saturar la escala después del cruce. No se modificaron rayos, FOV, proporción vertical, muestreo horizontal, planos ni posprocesado.

**Reproducción.** Ejecutar `ctest --test-dir build/modern/release -R 'modern_video|primary_reference|secondary_faces|sprite_preparation' --output-on-failure`. [near_walls y sprite_cutoff](../../tests/modern_video.cpp) usan otro punto de la misma pared, X=74,5, con más tramo continuo para las focales largas. Comprueban profundidad, texel horizontal, monotonía, semialtura y rechazo de sprites. La prueba de semialtura falló antes de la corrección.

El auxiliar privado de `research/validation/modern-001b/` comparó 784 vistas por versión, con siete poses controladas, 4:3, 16:9, 21:9 y AUTO de 1440×900, ambos estados del casco y focal original más 60°–120° en pasos de 5°. Las diferencias con la escala calculada a partir de la profundidad real bajaron de 70.770 columnas a cero. La esquina es una pose de diagnóstico. Las 76 parejas de PNG en `index.html` limitan los cambios a las columnas afectadas. CPU y Metal coincidieron en la pared lateral con todos los ajustes y en 60 vistas MAX adicionales, incluidas las dos poses de caras secundarias. Las 200 capturas de 001A se reprodujeron idénticas. Release 96/96, CPU sin FM 3/3, Debug ASan/UBSan 4/4. Clang-tidy solo mostró avisos en SDL externo. Prueba de la aplicación con Metal y CoreAudio en 21:9.

**ARCH-013 · COMPLIANT.** Autorrevisión con las skills de integración y validación. WoE elige los dos mínimos. Vortex conserva la ejecución de TabulatedWalls, IndexedGridFrame e IndexedActorLayer en la preparación común de CPU y Metal, con los mismos recursos y ciclo de vida. Sin cambios en Vortex ni Extremis. Son las revisiones locales indicadas en [dependencias](#dependencias-locales).

## WOE-MODERN-001E

### Entrada y controles

[PlaySimulation](../../src/app/play_input.cpp) recibe los eventos temporizados de SDLInput. La cámara MODERN usa RelativeAxis con 4096 unidades por vuelta y conserva fracciones. La sensibilidad es el valor de menú dividido entre diez. El cursor incorpora relativeMotionScale. El [análisis DOS](../systems/hud.md#ordinal-de-movimiento) distingue el ordinal de movimiento del gráfico del cursor.

El perfil MODERN anterior acoplaba Tab al modificador DOS y el clic de instrumento a los disparadores. Faltaban navegación horizontal, cursor fijo y accesos alternativos específicos del instrumento. Ahora Tab alterna cámara y cursor fijo. Mantener el botón derecho da acceso temporal. Tab durante ese acceso fija el cursor. Soltar entonces el derecho sin haberlo pulsado como mando del instrumento carece de efecto. En modo fijo se aceptan ambos botones. El clic primario tiene asignación propia y el secundario usa la tecla o botón de acceso temporal.

| Modo | CLASSIC | MODERN con cursor | Regiones propias |
|---|---|---|---|
| F1 Exploración | Comunes | Comunes | Mapa pequeño, brújula y contactos de lectura |
| F2 Ataque | 1–7, Ctrl dispara | 1–7, disparo suspendido | Radar y mira de lectura |
| F3 Armamento | 1–7, Tab+↑ siguiente, Tab+↓ anterior | 1–7 y flechas | Siete filas |
| F4 Inventario | 1–9 y 0, Tab+↑ siguiente, Tab+↓ anterior, U usar, D soltar | 1–9 y 0, flechas, Intro/Q/U usar, G/D soltar | Diez filas, soltar y usar |
| F5 Sistemas | 1–8, Tab+↑ anterior, Tab+↓ siguiente | 1–8 y flechas | Ocho sistemas |
| F6 Automapa | Tab+flechas, Inicio o 7 numérico centran, M marca, C borra, S barre, R+↑/↓ regula el radio | Flechas, Inicio, M, C, X barre, más y menos regulan el radio, también en el teclado numérico | Cuatro direcciones, centro, marca, borrado, barrido y radio |
| F7 Ahorro de energía | Comunes | Comunes | Sin botones propios |

- En las listas modernas ↑/← retroceden y ↓/→ avanzan circularmente. Insert/Supr cambian de instrumento, Re Pág/Av Pág regulan contraste, F8 alterna infrarrojos, F9 recupera mensajes y F11 regula música. Esc y F10 abren el menú. K con cursor equivale al botón de visor compacto.
- Las doce áreas comunes de [HudSession](../../src/app/hud_session.cpp) incluyen inicio y fin del arrastre y uso del escenario en CLASSIC. Se mantienen los botones de recogida, conversación, ambos sentidos de navegación y contraste, infrarrojos, compacto y último mensaje. En MODERN las pulsaciones sobre el visor usan los descriptores de instrumento sin arrastrar ni enviar un segundo uso al mundo. Una liberación requiere una pulsación de ese botón en el mismo contexto.
- En cámara MODERN se puede caminar con WASD o flechas, correr con Mayús y girar con el ratón. Desde [001F](#woe-modern-001f) solo se dispara en F2 con el izquierdo o Ctrl derecho. En F4, Q usa el objeto seleccionado y G lo suelta. En CLASSIC se conservan Espacio, T y P y las condiciones documentadas de D y S. Véanse [inventario](../systems/inventory.md) y [sonar](../systems/hud.md).
- Las transiciones limpian teclas, desplazamientos relativos pendientes, movimiento voluntario, arrastre y repetición del mapa. El reloj, los enemigos y la deriva del terreno siguen activos. [Bindings](../../src/app/bindings.h) resuelve los conflictos según la [configuración persistente](../systems/menus.md#preferencias-nativas). [HudInstruments](../../src/render/hud_instruments.cpp) invalida las leyendas por tecla, acción, perfil e idioma. El texto usa los glifos originales, respeta el arco del radar y cede a los mensajes de varias líneas. CLASSIC predeterminado en inglés conserva los rótulos DOS.

### Prioridad de INTERACT

La prioridad siguiente es una adaptación del port. El aviso y la pulsación consultan la misma selección. E vuelve a preparar el blanco en la pose de simulación y consume un único flanco. T y P siguen disponibles como accesos independientes.

1. Se elige un interlocutor proyectado con columnas visibles en la franja central 64–190, dentro de la proximidad DOS de 9999h en ambos ejes. Desempatan distancia al centro y profundidad. La entrada +08h debe producir una respuesta.
2. Una hoja cerrada centrada consume la acción. El bloqueo impide ofrecer apertura o activar lo que quede detrás. Se conserva el límite de 18000h de paneles y la consulta de paredes a 10000h. La consulta moderna descarta los paneles sin columnas visibles frente a las paredes primarias.
3. Recogida habilitada por +14h, con sitio en inventario y lista de suelo disponible. En 001 dependen de la cara y de A3 los dos dispensadores. En 009 las seis concesiones dependen de la celda y de sus variables. Exigir una pared en 009 bloqueaba la recogida.
4. Uso del escenario +06h si los predicados reconocen la pared o el panel y el contador de uso lo permite. Se incluyen mensajes, interruptores, mecanismos y salidas. Las escrituras de recálculo de 006 por sí solas no bastan para anunciar un blanco.
5. Primer objeto manual admisible de la celda, con hueco. Se reutiliza la recogida +0Ch. Los objetos automáticos siguen su propia ruta. E no selecciona ni gasta un objeto en nombre del jugador.

[LevelScript](../../src/world/level_script.cpp) comparte la evaluación de expresiones e instrucciones entre consulta y ejecución. En consulta se deshacen las escrituras y se descartan inventario, proyectiles, parches y órdenes pendientes antes de publicarlos. Las acciones reales siguen en [Level](../../src/world/level.cpp) y PlaySimulation. El alcance proviene de [LevelPanels](../../src/render/panels/level_panels.cpp) y [LevelRenderer](../../src/render/level_renderer.cpp). Los blancos usan la proyección lógica común, también en panorámico.

### Comprobación de 001E

Ejecutar `ctest --test-dir build/modern/release --output-on-failure -R '^(bindings|context|front_end|save_slot|localization|modern_video|modern_video_metal|wall_interaction_dos|sonar_dos)$'`. [Context](../../tests/context.cpp) comprueba cambios de estado y píxeles, zonas de ratón, efectos de guiones y prioridad con poses controladas de 000, 001, 004, 008 y 009. El acceso a 005 desde 004 se prueba antes y después de fijar la variable de condición. [Bindings](../../tests/bindings.cpp) inyecta eventos SDL, pérdida de foco, acceso temporal y fijo y cambios con teclas pulsadas. [Front end](../../tests/front_end.cpp) reconstruye radio y marcas desde el diario.

Resultados locales de 001E con el Vortex hermano y los datos de la [edición de referencia](../original/file-inventory.md). Release con FM y Metal superó 99/99 pruebas. ASan y UBSan en Debug y CPU en Release sin GPU ni FM superaron 8/8 cada uno. Clang-tidy revisó 19 unidades y solo quedaron avisos en cabeceras externas de SDL. El recorrido con Metal y CoreAudio en 21:9 usó teclado y clics SDL para abrir opciones, reasignar, guardar, cargar y salir. Se revisó el contraste del aviso sobre el casco y la tecla de descarte reasignada. Se ejercitaron además 4:3 en CPU y 16:9 en GPU sin marco.

La evidencia privada permanece en `research/validation/modern-001e/`. El recorrido de menú usa preferencias y ranuras aisladas. El primer intento apuntó a Cargar con una ranura vacía. Se corrigieron las coordenadas del auxiliar para recorrer Guardar y después Cargar. La sesión final `recheck/end-coreaudio.log` terminó con salida normal. Las pruebas dirigidas dejan pendiente el recorrido completo por el propietario. Este árbol tiene un único PlayerMotion. No se encontró una opción MOVEMENT STYLE para comparar dos estilos.

**ARCH-013 y ARCH-014.** Autorrevisión con las skills de integración, gestión de conocimiento y validación. El menú y la sesión poseen las asignaciones y las decisiones de juego. PlayLevel conserva la vida de la escena y la consulta de objetivos. Vortex conserva SDLInput, ModalKeyboard, Pointer, proyección, GlyphRun, TextCanvas e IndexedLayers. CPU y Metal consumen la misma preparación. Sin cambios en Vortex ni Extremis.

## WOE-MODERN-001F

### Matriz de permisos

El [despacho DOS y las mediciones de 005](../systems/hud.md#permisos-de-los-instrumentos) distinguen la selección de instrumento de la orden de entrada. La tabla compara acciones iniciadas por el jugador. En la columna anterior se indican las diferencias de MODERN 001E. CLASSIC ya respetaba los permisos. «Objetos» agrupa utilizar y soltar la ranura seleccionada. Recoger es una operación distinta.

| Instrumento | DOS y evidencia (IP) | MODERN 001E | Ambos perfiles en 001F | Impacto ordinario | Prueba |
|---|---|---|---|---|---|
| F1 SEARCH | 26BBh, mapa local, brújula, contacto. Sin disparo ni objetos | Permitía disparo y objetos | Ambos bloqueados | F2 | Pasa |
| F2 ATTACK | 252Bh y 3014h, selección 1–7 y disparo condicionado. Sin objetos | Permitía objetos | Disparo condicionado, objetos bloqueados | Sigue en F2 | Pasa |
| F3 WEAPONS | 254Bh, selección 1–7 y reservas. Sin disparo ni objetos | Permitía disparo y objetos | Solo selección y consulta | Sigue en F3 | Pasa |
| F4 INVENTORY | 25C9h, diez ranuras, uso y descarte. Sin disparo | Permitía disparo | Objetos permitidos, disparo bloqueado | Sigue en F4 | Pasa |
| F5 SYSTEMS | 2653h, ocho lecturas de estado. Sin disparo ni objetos | Permitía disparo y objetos | Solo selección y consulta | F2 | Pasa |
| F6 AUTOMAP | 2480h y 8C5Ah, navegación, marcas, radio y sonar. Sin disparo ni objetos | Permitía disparo y objetos | Mapa y sonar. Sin disparo ni objetos | F2 | Pasa |
| F7 ENERGY SAVING | 26BBh, sin paneles propios, disparo ni objetos | Permitía disparo y objetos | Solo controles comunes | F2 | Pasa |

- En todos los modos siguen disponibles el movimiento, la carrera, el infrarrojo y las interacciones con el escenario según sus condiciones. La [prioridad de E](#prioridad-de-interact) es propia del port. El cursor MODERN suspende movimiento voluntario, giro y disparo incluso en F2. La [tabla de mandos](#entrada-y-controles) detalla modificadores, navegación y botones por instrumento.
- La pulsación y el muestreo mantenido convergen en [PlaySimulation::fire](../../src/app/play_input.cpp). Se comprueba F2 antes de tocar la mira, avanzar el azar, consumir reservas, emitir sonido o alertar a los actores. El gatillo no selecciona F2. Mantenerlo al entrar en F2 permite disparar en el siguiente paso válido. Salir impide el siguiente disparo y deja avanzar la recarga y los proyectiles existentes. El cambio por daño conserva las excepciones de F3 y F4.
- En F2 se siguen aplicando [radar, estado del armamento, munición, batería y recarga](../systems/weapons.md). Cambiar de selección no recarga el arma. En F4 se reutiliza el despacho de inventario para Q/G y los accesos del cursor. Cada [objeto](../systems/inventory.md) mantiene sus efectos y costes. Los botones propios se despachan por panel con el controlador conectado. Las áreas comunes se consultan aparte.
- El cambio de modo restablece la selección de sistema y el desplazamiento del mapa. Conserva el arma, la ranura y las marcas. El controlador deteriorado afecta a los paneles y al [sonar](../systems/hud.md). Solo F6 permite solicitar un pulso. Uno ya pendiente puede ejecutarse al salir, por 3000h con fondos suficientes. El barrido local al cambiar de celda, la recarga según luz y soporte vital y el coste de infrarrojos siguen sus propios relojes. No se aplica un multiplicador de energía en F7.

### Reproducción y alcance

Ejecutar `ctest --test-dir build/modern/release --output-on-failure -R '^(bindings|context|front_end|save_slot|weapon_state_dos|sonar_dos|hud_faults_dos|campaign_endings|level_progression_dos|campaign_flow)$'`.

- [context](../../tests/context.cpp) cruza siete modos, dos perfiles, marco ON/OFF y mandos predeterminados/reasignados. Comprueba proyectiles, recarga, destello, batería, azar, inventario, suelo, números, marcas y sonar. Antes del cambio, el arma 2 en SEARCH con MODERN dejaba un proyectil, 200 ticks de recarga y 1023 unidades de consumo. Ahora las tres cantidades son cero y F2 conserva los valores anteriores. El objeto 2Dh solo pasa a 36h en F4. Las pruebas incluyen disparo mantenido, estados del cursor, cambio con carrera e infrarrojo, pulso pendiente, entrada en combate tras el impacto de 005 y uso contextual desde los siete modos en 000.
- [bindings](../../tests/bindings.cpp) reproduce el clic de SDL al abandonar el inventario, el botón mantenido en SEARCH y un disparo positivo en ATTACK. Esta comprobación sustituye la expectativa de 001E que exigía poder disparar desde F4.
- [front_end](../../tests/front_end.cpp) reproduce una partida de prueba con un disparo de 001E fuera de F2, continúa con las nuevas reglas y vuelve a cargar el diario mixto. [save_slot](../../tests/save_slot.cpp) comprueba los [contextos de grabación](../systems/menus.md#formato-nativo-woej-versión-1) y rechaza valores inválidos. La compatibilidad histórica se limita a la reconstrucción.
- Las pruebas de guiones usan poses y estados controlados. La cobertura de progresión es de regresión y no acredita una partida manual completa.

**Resultados locales.** La referencia anterior pasaba 99/99. Al introducir las comprobaciones de permisos fallaron `context` y `bindings`. Tras la corrección pasaron 99/99 en Release con FM y Metal, 8/8 en Debug con ASan y UBSan y 8/8 en Release CPU sin GPU ni FM. Se amplió después `context` para comprobar el bloqueo de F4 durante una conversación, la ausencia de disparo al volver y el acceso posterior a la tarjeta recibida. Se repitió esta prueba en las tres configuraciones. Clang-tidy revisó siete unidades y solo emitió avisos de cabeceras SDL3.

La ejecución con Metal y CoreAudio recorrió F1–F7 con entradas SDL temporizadas y preferencias aisladas en español, 16:9 sin marco. Las capturas 012 y 015 muestran el resultado del clic en F1 y F2 respectivamente. El registro privado `research/validation/modern-001f/` conserva los pares `matrix.before` y `matrix.after` (perfil moderno, marco, modo desde cero, proyectiles nuevos, recarga, gasto de batería, objeto tras usar, objetos soltados), los resultados de CTest y `live-coreaudio.log`.

**ARCH-013 y ARCH-014.** Autorrevisión con las guías de integración, ingeniería inversa, validación y gestión de conocimiento. SDLInput entrega las órdenes temporizadas. PlaySimulation posee los permisos de juego, HudSession el instrumento activo y Campaign la reconstrucción en una sesión candidata. El cambio queda en WoE y se comparte entre CPU y Metal. Sin cambios en Vortex ni en Extremis.

## WOE-MODERN-001G

### Animaciones ambientales

**Causa confirmada.** La selección `base() + group()` ya coincidía con ambos controladores DOS. Faltaba la escritura de la fase +6 en la lista de celdas que precede a objetos y actores en [D888h](../original/woe-rsc.md#cell-animation). El caso de regresión de [front_end](../../tests/front_end.cpp) fallaba antes del cambio en la instancia 2 de 000, fuera del campo visual.

El inventario usa los registros originales, antes de ejecutar guiones. Los índices son decimales dentro del banco de cada nivel. «Fija» significa que D860h conserva el desplazamiento. De estas instancias, 41 parten de un desplazamiento distinto de cero. Entre las automáticas, 510 también empiezan con una fase distinta de cero.

| Nivel | Celdas | Fijas | Cíclicas | Aleatorias | Automáticas |
|---|---:|---:|---:|---:|---:|
| 000 | 721 | 649 | 66 | 6 | 72 |
| 001 | 324 | 285 | 33 | 6 | 39 |
| 002 | 396 | 245 | 119 | 32 | 151 |
| 003 | 407 | 286 | 120 | 1 | 121 |
| 004 | 351 | 346 | 5 | 0 | 5 |
| 005 | 515 | 451 | 61 | 3 | 64 |
| 006 | 363 | 302 | 61 | 0 | 61 |
| 007 | 86 | 80 | 6 | 0 | 6 |
| 008 | 581 | 566 | 13 | 2 | 15 |
| 009 | 83 | 83 | 0 | 0 | 0 |
| 00A | 577 | 445 | 132 | 0 | 132 |
| 00B | 96 | 96 | 0 | 0 | 0 |
| Total | 4500 | 3834 | 616 | 50 | 666 |

Se identificaron 66 combinaciones de nivel, base, +2 y +3. En la tabla siguiente `base×n` indica un ciclo de n posiciones consecutivas con retorno a cero. `base?n` indica selección aleatoria entre n posiciones, con repetición posible. Los intervalos inclusivos agrupan varias longitudes. Se agrupan también las políticas +2 equivalentes para esta actualización.

| Nivel | Ciclos | Sorteos |
|---|---|---|
| 000 | 58×4, 185×4, 293×8, 325×10 | 53?4, 165?8 |
| 001 | 84×8, 95×10 | 76?8 |
| 002 | 27×10, 276×4, 372×{16,18,20}, 392×16–20, 427×12, 439×4 | 260?8, 268?8, 348?8 |
| 003 | 2×4, 6×12, 102×12, 114×4, 118×16–20, 138×8, 147×10, 172×4 | 167?4 |
| 004 | 102×10 | — |
| 005 | 17×8, 194×8, 277×12, 293×12, 337×10 | 337?8, 339?8 |
| 006 | 61×8, 75×8, 86×10, 403×16, 423×4 | — |
| 007 | 2×4, 7×4, 69×12, 81×12 | — |
| 008 | 310×10, 341×4 | 310?8, 311?8 |
| 009 | — | — |
| 00A | 20×8, 32×10, 55×17–20 | — |
| 00B | — | — |

En el inventario visual se distinguen cápsulas, árboles con figuras suspendidas, llamas, antorchas, chispas, columnas de líquido y surtidores. Son descripciones visuales. La base 293 de 000 tiene ocho posiciones y solo tres imágenes distintas. La base 337 de 005 admite tanto un ciclo como un sorteo según el registro. En 006 se observaron además 32 registros de fase fija con bases 466–473 al evaluar 800 veces el escenario desde la entrada. Ese efecto de partículas ya depende de [31h](../systems/scenario-interaction.md) y queda fuera de las 666 instancias. No se asigna un ciclo por contigüidad de imágenes.

### Integración y comprobación

- [PlaySimulation](../../src/app/play_input.cpp) pasa el generador de la sesión a [Level](../../src/world/level.cpp). Se reutiliza el intervalo de 60 ticks con `vortex::consumeSampleInterval` antes de acumular los ticks del paso siguiente. [CellSpriteInstance](../../src/resources/instances.cpp) aplica `vortex::SampledFrame` sobre el propio byte o extrae los bits altos del siguiente valor de juego. [La carga](../../src/resources/level_data.cpp) valida la fase y el rango del banco. No hay reloj por sprite, nuevas asignaciones por pulso ni reconstrucción de texturas.
- [La preparación de sprites](../../src/render/sprites/level_sprites.cpp) sigue leyendo el mismo estado para CPU y Metal. Cambiar de vista, alejarse o alternar infrarrojos conserva la fase. Sustituir el nivel recarga las fases del recurso. La sesión conserva el cursor de azar. La revisión local de ARCH-013 y ARCH-014 abarca entrada, simulación, consumo y sustitución del nivel. Se reutiliza Vortex sin modificarlo.
- [Campaign](../../src/app/campaign.cpp) preserva el estado aleatorio de los tramos históricos. El [tipo 11 de WOEJ](../systems/menus.md#formato-nativo-woej-versión-1) marca el primer tramo con la nueva regla. Se prueban un prefijo anterior, su continuación, la recarga del diario mixto y marcas inválidas. Los nuevos sorteos pueden cambiar decisiones posteriores de actores. Las pruebas conservan por separado las trazas históricas y actuales de [sonidos](../systems/audio.md#seguimiento-de-im-033) y [demo](../systems/menus.md). La divergencia final de la demo con DOS sigue abierta.
- [cell_animation_dos](../../tests/cell_animation.cpp) recorre las 4500 instancias durante 40 pulsos y verifica también 36 tablas de DOSBox-X en 000 y 002, 18 481 registros en total. Se comparan las huellas de los siete bytes por instancia. El ensayo fuerza las cargas y los intervalos. No equivale a una partida completa.
- En una sesión gráfica independiente se midió el cursor 278 al detenerse en 155Ah. Se fijaron dos cámaras de 000, árbol 44 en `628200h/368200h/000h` y cápsula 2 en `668200h/7C8200h/C00h`. Con GS:98E6 en 4 o 6 se obtuvieron cinco vistas normales de cada posición y tres infrarrojas del árbol, separadas por pulsos de 60 ticks. Coinciden los 13 visores de 256×164 con la misma paleta de conversión para ambos orígenes. La comparación excluye HUD y calibración del DAC. El cursor medido solo se usa en la prueba. `cell_animation_metal` contrasta además CPU y Metal en vista clásica, 856×480 a 100° y 560×240 a 120°. El inventario y los pares temporales se guardan en privado bajo `research/validation/modern-001g/index.html`.

Repetir con los recursos locales y una compilación Release con GPU habilitada.

```sh
ctest --test-dir build/modern/release --output-on-failure -R 'cell_animation|front_end|save_slot|audio_events_dos|demo|script_actions'
```

### Coste y resultados

Microprueba Release en el Mac de desarrollo. Se alternaron en el mismo binario 61 lotes de 2000 llamadas por variante, con la pose inicial y 60 ticks por llamada. Se mide el tiempo medio por llamada de cada lote, incluidos actores, puertas y minas, sin dibujo. La variante histórica omite la lista de celdas. La diferencia de medianas incluye el consumo de azar y la escritura de fases.

| Nivel | Histórica P50 / P95 (ns) | Actual P50 / P95 (ns) | Δ P50 (ns) |
|---|---:|---:|---:|
| 000 | 419 / 924 | 695 / 1324 | +276 |
| 002 | 207 / 217 | 444 / 470 | +237 |
| 00A | 362 / 375 | 646 / 658 | +284 |
| 00B | 130 / 133 | 157 / 162 | +27 |

El coste corresponde a un pulso de simulación, unas 4,27 veces por segundo a cadencia nominal. No es una medición de FPS. Las dos compilaciones Release independientes de antes y después dieron en 002 medianas de 190 y 428 ns.

La suite Release con Metal y FM pasó 101/101. El subconjunto CPU de seis pruebas pasó en Release sin GPU ni FM y en Debug con ASan y UBSan. Se ejecutó el arranque con Metal y CoreAudio, preferencias aisladas, entrada controlada y salida normal. Clang-tidy revisó once unidades sin avisos propios, con diagnósticos en cabeceras SDL3. La revisión de código fue propia. No hubo cambios de Vortex ni pruebas de Extremis en esta intervención.

## Presentación

[main](../../src/app/main.cpp) llama una vez a [author_intro](../../src/app/author_intro.cpp) antes de abrir GameAudio. Las rutas directas se excluyen. La animación de 7,4 segundos de tiempo activo usa WindowClock, RenderState, GlyphTextures, FrameTexture y presentFrame. La salida de sol sobre un horizonte planetario ilumina “A Source Port by” y “xXNukem”. Dieciséis trazos convergen para revelar el sello oficial con “Powered by” y “Vortex Engine”. El fundido termina en negro. Teclado o ratón saltan el sello y se vacían los eventos residuales. Se eligió silencio para conservar la primera entrada sonora original. Al volver al título se omite el sello.

[Arte y glifos](../../src/app/author_art.cpp) toma las celdas de 13×9 en N_SETUP.DRV +0555h y anchos en +1971h. Este banco tiene más detalle que el del HUD y solo ofrece mayúsculas. Se adaptan los trazos para las minúsculas, manteniendo píxeles y una escala entera uniforme. [CMake](../../cmake/AuthorIntro.cmake) integra sin conversión el PNG de 1024×1024 de `docs/images/vortex-engine-logo.png` del Vortex seleccionado, SHA-256 `e3ba14d60992c456118ef81fda4cb47f03d307008fa10a5ab116aebcfd953f39`. SDL_LoadPNG_IO requiere SDL 3.4. No se añadió otra biblioteca ni se vinculó Extremis.

## Verificación local

Mac con AppleClang 21 y SDL 3.4.22. Compilación y controles en el [README](../../README.md#run-the-development-build). Todas las trazas, capturas y copias de recuperación están excluidas de Git bajo `research/validation/modern-001/`.

| Ejecución | Evidencia |
|---|---|
| Wrath Release con FM y Metal | 92/92 de partida y 96/96 al cierre. Incluye referencias DOS gráficas, IR, simulación, mezcla PCM y secuenciación FM. `baseline.log` y `verified.log` |
| [modern_video](../../tests/modern_video.cpp) | Dos estados del casco por cuatro aspectos por siete modos. Comparación de mundo y composición CPU/Metal, manos, controles de H4, columnas centrales, retorno al clásico, escala fraccionaria y cielo a 120°. Se varían FOV, IR y resolución en casos representativos |
| [front_end](../../tests/front_end.cpp), [bindings](../../tests/bindings.cpp) y save_slot | Configuración anterior, asignaciones separadas, entradas incorrectas, cursor, botones, foco, movimiento fraccionario y carga de controles. El auxiliar privado probó 48 combinaciones de coordenadas SDL y tres ciclos de restauración con un diario anterior. `mouse/results.md` |
| [author_intro](../../tests/author_intro.cpp) | Software y Metal, salto, restauración, foco y fotogramas a tiempo absoluto. Reproducción completa del auxiliar a 7,44 y 7,47 s incluida la preparación. Capturas en `author/frames/`, `author/metal/` y `author/hidpi/` |
| Aplicación | Entradas SDL temporizadas y preferencias privadas. `full-coreaudio.log` registra el arranque sin omitir el sello, salto posterior de la intro DOS, AUTO y MAX 3416×2224 y F1–F8. `live2-coreaudio.log` registra el cambio de GPU a CPU en juego. `stable-coreaudio.log` registra 21:9 a 1680×720, FOV 120, MODERN, marco OFF y vuelta de pantalla completa a ventana. Una apertura de CoreAudio, 618 peticiones y 2472 entregas correctas a 49 716 Hz. `checkout-dummy.log` confirma recuperación en software al solicitar un dispositivo GPU inexistente |
| Variantes y análisis | CPU sin FM 5/5. Debug ASan y UBSan 8/8. clang-tidy sobre 28 unidades del juego y 8 del motor, avisos exclusivamente en cabeceras SDL de Homebrew |
| Vortex y Extremis | 10/10 de Vortex, 4/4 de Extremis con el motor hermano. Paquete Vortex instalado en prefijo privado y cuatro ejecutables externos C++17 de proyección, iluminación, planos y residencia Metal. `v.log`, `e.log`, `digits/client.log` |

Para regenerar las capturas desde la raíz se puede ejecutar `build/modern/release/author_intro_test original research/validation/modern-001/author/metal metal`. Para la batería completa se usó `ctest --test-dir build/modern/release -j2 --output-on-failure`.

Se usaron las skills locales de recursos, ingeniería inversa, integración, validación y conocimiento. Hubo trabajo delegado por separado para entrada y sello. La revisión de integración correspondió al coordinador. La aceptación artística y el tacto del ratón quedan para el propietario. No se ha medido el cambio entre varios monitores físicos, ni Windows o Linux. Los modos ampliados son adaptaciones nativas. La igualdad DOS se exige en el clásico.

## Dependencias locales

Los tres proyectos permanecen en `arch-020-closure`. Wrath parte de `9b7def0`, Vortex de `8b8819e` y Extremis de `1c1b5cd`. Se usaron los árboles locales con cambios pendientes. El pin publicado `814797f` carece de las ampliaciones necesarias. Para una publicación futura se consolidaría primero Vortex, se actualizaría la referencia de Wrath y se comprobaría la compilación sin override antes de publicar el juego. La revisión de Extremis se usó solo para referencia y regresiones.
