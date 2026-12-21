# Reproducción y validación

Se necesita el checkout de Vortex con la extensión RGB y los tres archivos de la [edición de referencia](overview.md). El analizador y el banco de pruebas son objetivos de desarrollo explícitos. Python 3 y Pillow sólo intervienen en los informes locales.

```sh
cmake -S . -B build/vdl2 -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
  -DFETCHCONTENT_SOURCE_DIR_VORTEX="$(cd ../VortexEngine && pwd)" \
  -DVORTEX_ENABLE_FM=ON -DVORTEX_ENABLE_GPU=ON \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DCMAKE_CXX_FLAGS="-Wall -Wextra -Wpedantic"
cmake --build build/vdl2 -j 8
cmake --build build/vdl2 --target woe_lighting video_benchmark lighting_benchmark -j 8
SDL_GPU_DRIVER=metal ctest --test-dir build/vdl2 -j 3 --output-on-failure
python3 tools/lighting.py audit --level 6 --output build/lighting-audit
python3 tools/lighting.py review
open build/vdl2/review/gallery.html
```

Omitir `--level` procesa toda la campaña. Se aceptan ordinales decimales 0–11. `--binary` permite seleccionar otro ejecutable de inspección. Cada carpeta contiene los datos privados de la [revisión](level-review.md), `audit.json`, identidades de emisores, cuadros de animación, mapas y comparativas. `cache.txt` recoge milisegundos de carga y primera vista, bytes del campo, rayos y fallos de caché. Los identificadores de textura se expresan como slot/bloque. Las referencias de celda son índices `128*y+x`. Cada par utiliza la misma posición, rumbo, lente DOS, tamaño, paleta y fase. Los gráficos, binarios descodificados y capturas se quedan en directorios locales ignorados.

## Cierre de VDL-003

Véanse [diagnóstico y comandos](continuous.md), [inventario](level-review.md), [prueba de autoría](profiles.md) y [mediciones](performance.md). Se compararon los 12 621 estados Original de referencia antes de guardar cada triple. También coincidieron los mundos y las presentaciones Original de 299 instantes con los archivados de VDL-002. El rectángulo exterior del casco se mantuvo idéntico. La secuencia de apagón en 000, con disparo real aceptado, registró ΔRGB de combate en el mundo de 0, 47,891, 45,366, 38,659, 27,212, 9,118, 3,976, 1,001 y 0 a los ticks 0, 1, 9, 21, 33, 49, 65, 97 y 125. Las capturas de ventana de macOS por separado demuestran presentación. No están sincronizadas entre lanzamientos. Se probó `--pose blackout` con Ctrl en las cuatro combinaciones del port.

En Release local pasaron Vortex 68/68, editor con Metal 25/25 y CPU 19/19, In Extremis 110/110, Zero Tolerance 31/31 y Rampage 19/19. Las pruebas de SDK instalado incluyen el consumidor independiente de perfiles y la sala de índices. En WoE, 111/111 antes del ajuste del exterior de 004. Con el ajuste final y la sesión macOS bloqueada la ruta estándar dio 110/111. `video_runtime_metal` recibió `Fullscreen change rejected` al pedir un espacio de pantalla completa, reproducido con VDL-002. Con `SDL_VIDEO_MAC_FULLSCREEN_SPACES=0` sólo en el proceso de pruebas, 111/111. El port no fija esa opción. Repetir `ctest --test-dir build/vdl3 -R '^video_runtime_metal$' --output-on-failure` con el escritorio activo para cerrar la verificación en el binario final.

ASan y UBSan en Debug CPU pasaron en cuatro casos del motor y seis casos distintos de WoE. Las comprobaciones de `clang-tidy` de 49 unidades editadas no dieron diagnósticos propios. Hay avisos en SDL y nlohmann externos. No se ha certificado la ausencia de fugas en todas las rutas.

Para Windows instala el mismo SDK local con GPU y FM, configura `VORTEX_EDITOR_PROVIDER_CONFIG` con el descriptor de esa compilación y ejecuta CTest Release en cada árbol. En PowerShell selecciona primero `$env:SDL_GPU_DRIVER = "direct3d12"` y después `"vulkan"`. Ejecuta las pruebas `dynamic_lighting_gpu` y `lighting_sequence_gpu`, el ejemplo de sala acelerado y la apertura y prueba de perfil. Verifica backend y shader en el registro, la resolución de paleta, los bordes emisivos y el HUD. Windows y esos controladores nativos siguen sin ejecutar aquí.

## Reproducción de VDL-002

La comparación triple exige la salida de VDL-001 preservada previamente en `build/lighting-review`. Este directorio es de lectura. Para una revisión de dos modos desde cero se usa el procedimiento anterior. La [herramienta triple](../../tools/lighting_compare.py) utiliza Pillow sólo en desarrollo. Compara los PNG de Original por igualdad exacta, conserva las mismas poses de `views.txt` y verifica la cobertura de centros. Genera JSON y JS para usar la [galería](../../tools/lighting_compare.html) sin servidor. Los binarios, imágenes, perfiles de usuario y ficheros DOS se mantienen fuera del control de versiones.

```sh
export SDL_GPU_DRIVER=metal WOE_PREF_PATH="$PWD/build/vdl2/user"
build/vdl2/lighting_sequence_test original gpu build/vdl2/seq
python3 tools/lighting_compare.py build/vdl2/woe_lighting original \
  build/lighting-review build/vdl2/gallery --sequences build/vdl2/ref/seq build/vdl2/seq
open build/vdl2/gallery/gallery.html
```

En esta máquina `build/vdl2/refseq.sh` vuelve a enlazar el controlador equivalente con las bibliotecas anteriores. En otra máquina sin esa copia se puede omitir el par `--sequences`. `--reuse` relee volcados ya renderizados y `--resume` reutiliza los análisis por nivel. Ambos exigen que los datos y la revisión sean idénticos a los de sus volcados.

### Por qué había 8 864 vistas idénticas

Se congelaron las dos bases locales y se ejecutó el control `python3 build/vdl2/ref/counterfactual.py` sobre todas las vistas que coincidían en VDL-001. Cada variante parte de los mismos datos. La primera columna identifica exactamente las variantes que produjeron algún cambio, sin atribuirles causalidad exclusiva.

| Variantes con cambio | Cámaras |
|---|---:|
| Ninguna | 8 317 |
| Sólo radio ×1,6 | 239 |
| Sólo sin sombras | 180 |
| Ambas anteriores | 58 |
| Intensidad ×10 y radio | 46 |
| Las tres | 20 |
| Sólo intensidad | 4 |

En 8 093 posiciones no había un emisor a menos de 3,5 celdas del observador. Es una prueba de proximidad independiente. Una superficie visible puede estar mucho más lejos. La falta de ambiente y de eventos de disparo en VDL-001 está confirmada por código y por la secuencia del pasillo. El resto de los casos no identifica inequívocamente una causa por píxel. Oclusiones legítimas, cobertura, selectores apagados y cuantización pueden coincidir.

### Capas y métricas

`woe_lighting diagnose original 0 DIRECTORIO` lee filas de `layers.txt` con X, Y, rumbo 0–4095, letras, multiplicador de energía, multiplicador de radio e ID decimal de aislamiento (cero desactiva). Las letras a, s, f y c incluyen ambiente, cielo y aperturas, fuentes artificiales y combate. Una cámara fija sin simulación no dispara. Las letras i, o, v, p, x y t seleccionan rebote, accesibilidad, visibilidad, pendientes, sombras directas desactivadas y fuente magenta. El grafo ambiental conserva su visibilidad al desactivar sombras directas. Un ID aislado excluye el resto del entorno y las máscaras emisivas. `diagnostics.txt` registra RGB empaquetado, aciertos, fallos, rayos, pendientes, transferencia y bytes de caché. El trabajo síncrono suele dejar cero pendientes.

Las 372 vistas de capas en 31 cámaras permiten medir cada contribución sobre la misma base DOS. La opción de combate muestra el mundo aislado contra el mismo instante sin luz RGB de combate, manteniendo el proyectil y la iluminación DOS. La diferencia ×4 muestra la magnitud absoluta por canal. Las métricas se calculan antes de amplificar. Media RGB absoluta de 0–255, mínima por debajo de 2 si existen diferencias, moderada desde 2, perceptible desde 7 y revisión de exceso desde 30. El último umbral requiere inspección y no equivale a saturación. Se registra porcentaje de píxeles cambiados, luminancia de presentación de Pillow, ocho intervalos, contraste σ, dispersión de la diferencia absoluta, negro total y saturación de algún canal. Las métricas son del mundo de 256 × 164. En secuencias se informa por separado del cambio de la iluminación de arma y manos sobre el cuadro completo de 640 × 480 y se exige igualdad fuera del visor. Las capas no son aditivas.

### Validación observada

- Release Apple Silicon con FM, CPU y Metal. Pasaron 108/108 antes y 110/110 después. Las referencias de Original conservaron los 12 621 PNG y las 299 parejas de mundo y composición de las secuencias. La lectura Metal de las pruebas se compara con el resultado CPU. Cinco pruebas Debug CPU con ASan y UBSan cubren combate, vídeo, campaña, secuencia y VDL. No se midió una fuga de GPU con Instruments.
- [lighting_sequence](../../tests/lighting_sequence.cpp) recorre 12 escenarios de 000 y una prueba de disparo en cada uno de los otros once niveles, con 13 instantes por secuencia, coteja consumo aleatorio, salud, recarga y estado de proyectiles. Usa cámara reubicada y pasos controlados. La secuencia `enemy` invoca el lanzamiento del actor 17. `rocket` parte una celda por delante del traje y exige desplazamiento y explosión. `repeat` vuelve a disparar en el tick 125. `door` acciona la puerta 50 y `discharge` avanza los cambios periódicos. Las muestras a 30, 60, 90, 120, 144 y 1 000 Hz son pruebas de reloj sintético de Vortex. La frecuencia de pantalla real no se forzó a esos valores.
- Se abrió la aplicación por LaunchServices (`open`) y por Terminal con directorios de preferencias aislados. En CPU y Metal se inició una partida desde el menú principal, se eligió Vortex en el menú de pausa y se capturó la ventana al regresar y disparar. Se guardaron ventanas con `screencapture -l` por identificador. Se repitió el pasillo con `--pose blackout` en cuatro combinaciones. Estas capturas de ventana no bloquean los ticks. No se efectuó un doble clic manual en Finder ni se caminó desde el inicio hasta esa celda. La reproducción cuantitativa utiliza las posiciones y los tiempos controlados, independientes de la prueba de menú.
- En la misma aplicación, `--pose vdl-probe --lighting vortex` activa una fuente magenta de diagnóstico sobre actor y pasillo. F12 cambia el punto de vista. Se inspeccionaron los cambios sobre paredes, suelo, techo, atacante y manos en CPU y Metal. El modo normal no activa esta fuente.
- El motor pasó 67/67, su ejemplo instalado 18/18, In Extremis 109/109, Zero Tolerance 31/31, Vortex Editor 24/24 y Terminator Rampage 19/19. Los resultados corresponden a las configuraciones locales. No se probaron Windows nativo, consolas ni equipos sin Metal. En Windows ejecutar `ctest --test-dir build/vdl2 -C Release -R "lighting_sequence|dynamic_lighting|video_runtime_windows_gpu" --output-on-failure` con `SDL_GPU_DRIVER=direct3d12` y repetir con `vulkan`. Comprobar el backend real en el log.
- Seis revisores independientes examinaron motor, adaptador, render, coste, fidelidad y cobertura visual. Se corrigieron, entre otros, la resolución de índices sin VDL, las referencias a máscaras tras un cambio, la restauración de eventos, los extremos de oclusión, los techos abiertos, la prueba del cohete y el aislamiento de ventanas. El cliente de SDK y los revisores aportan evidencias distintas.

### Alcance de la inspección visual

En la entrega local se abrieron hojas de contacto con 212 imágenes distintas de la galería final. Se cuentan archivos únicos, incluso cuando dos modos tienen los mismos píxeles. La muestra reúne 78 imágenes de campaña en 54 cámaras y 134 de secuencias. Comprende 189 imágenes de las tres versiones y 23 de capas de diagnóstico. Las hojas se conservan en `build/vdl2` con los nombres `grid0-last`, `grid1-last`, `skies-last`, `canopy`, `c0`, `c1`, `extra0`, `extra1` y `blackout-review-last` en PNG.

El total de 39 730 incluye tres imágenes por cámara, 372 capas y cinco imágenes por instante temporal (tres versiones, arma neutra y diferencia de combate). Las otras 39 518 se cuentan sólo como validación automática. Quedan fuera del cómputo los mapas, la diferencia estática amplificada, las pruebas intermedias de ajuste, los inventarios gráficos, las capturas de la ventana real y las revisiones independientes. Alcanzar todos los centros válidos iniciales no garantiza haber visto cada cara, puerta, estado del guion o fotograma.

## Registro histórico de VDL-001

Los siguientes resultados y comandos se refieren a los binarios y la galería preservados del recorrido anterior.

### Resultados de la revisión local

- Apple M5, macOS arm64, SDL 3.4.22 y AppleClang 21. Release con FM y Metal. Pasaron 106 pruebas antes del cambio y 108 después, incluidas `combat_lighting_cpu_dos`, `combat_lighting_metal`, `modern_video`, `modern_video_metal`, `level_transition_lifetime`, `level_transition_lifetime_metal`, `level_progression_dos` y `woe_catalog`. Los oráculos anteriores permanecen intactos.
- [dynamic_lighting](../../tests/dynamic_lighting.cpp) verifica las opciones, identidad y vida de fuentes, giros sin invalidación, IR, exposición de ensayo, cambios de techo, fases de la puerta 50, cambios de animación y de panel por guion. `dynamic_lighting_gpu` compara píxeles CPU y Metal al inicio y en una posición iluminada de cada nivel y con otras lentes y tamaños en 000. [front_end](../../tests/front_end.cpp) contrasta las partidas con el estado de campaña, fases, actores y las dos secuencias aleatorias. [video_runtime](../../tests/video_runtime.cpp) recorre la fila en una sesión con teclado y clic SDL. Las pruebas de preferencias incluyen WOE1–5. La interacción con mando físico queda sin comprobar.
- Debug con GPU desactivada, AddressSanitizer y UndefinedBehaviorSanitizer pasó `combat_lighting_cpu_dos`, `dynamic_lighting`, `video_runtime` y `front_end`. Compilar y enlazar con `-fsanitize=address,undefined -fno-omit-frame-pointer`. El análisis de las unidades afectadas usó clang-tidy con el SDK y las bases de compilación de WoE, Vortex y el ejemplo instalado.
- Las pruebas de consumidores dieron 67/67 en Vortex, 109/109 en In Extremis, 31/31 en Zero Tolerance y 24/24 en Vortex Editor. Vortex incluyó la compilación del cliente independiente contra el SDK instalado. No hubo cambios de fuentes en esos tres consumidores.
- En Windows, configurar Release con GPU y ejecutar dos veces `ctest --test-dir build/vdl -C Release -R "dynamic_lighting|video_runtime_windows_gpu" --output-on-failure`, primero con `SDL_GPU_DRIVER=direct3d12` y luego con `SDL_GPU_DRIVER=vulkan`. La prueba de GPU requiere lectura efectiva. La compilación y ejecución nativa de Windows siguen pendientes.

Para repetir la captura de la aplicación en macOS, ejecutar lo siguiente desde la raíz. Quitar `--gpu` selecciona CPU en el recorrido directo. Cambiar `vortex` por `original` permite comprobar el modo inicial.

```sh
WOE_PREF_PATH="$PWD/build/vdl/user" SDL_GPU_DRIVER=metal \
  build/vdl/WrathOfEarthRE.app/Contents/MacOS/WrathOfEarthRE \
  --pose field --gpu --lighting vortex --smoke-test --capture "$PWD/build/vdl/field-vortex.bmp"
```

Las cuatro ejecuciones cargaron los datos DOS y produjeron archivos idénticos entre CPU y Metal dentro de cada modo. El rectángulo de diferencias de la captura 640 × 480 fue [66,574) × [20,336), dentro del visor. La inspección visual de las cuatro pantallas lógicas del menú 320 × 240 confirmó la novena fila y la salida visibles en ambos idiomas. Las imágenes se generaron con las mismas etiquetas y `MenuArt::draw` que usa el menú.

Para entrar directamente en la partida, sustituir `--pose field` por `--pose initial` y retirar `--smoke-test` y `--capture` con su ruta. También se comprobó el arranque interactivo de las cuatro combinaciones con un perfil de pruebas separado.
