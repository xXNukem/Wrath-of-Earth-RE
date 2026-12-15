# WOE-FIX-003B · Rendimiento nativo de Windows

15 de diciembre de 2026. Seguimiento abierto. Los resultados corresponden a este equipo y a las escenas indicadas.

## Instalación y reproducción

- WoE a0a43b7452c71506b6c139e17febb60b1df90fdf (beta 2) y Vortex 96736e304489c7b478d3372a9f0dd10977bb9981, inicialmente limpios en `fix/windows-performance`. Cambios locales, sin actualizar el pin remoto. La versión optimizada necesita los dos árboles locales.
- Ryzen 9 3900X, 12 núcleos y 24 hilos lógicos, RTX 4080, NVIDIA 617.14 (32.0.16.1714), escritorio 3440×1440. Presentación sincronizada observada próxima a 100 Hz.
- MSVC 19.52 x64, C++17, Ninja, CMake, SDL 3.4.22 VC x64 y DXC instalado en el directorio de trabajo externo. Release con /O2 /Ob2 /DNDEBUG /MD. FM y GPU activos. Shaders DXIL y SPIR-V compilados, controladores efectivos verificados con lectura de la escena. Sin bibliotecas de depuración observadas en la ruta de ejecución.
- Base conservada en `F:\WOE003B\ref\WrathOfEarthRE.exe`. Ejecutable final en `F:\WOE003B\play\WrathOfEarthRE.exe`. Las carpetas de datos de desarrollo y juego apuntan a copias en `F:\WOE003B\original`, con SHA-256 comprobado frente a los tres ficheros de `F:\Proyectos`. Datos excluidos de Git. Las sesiones de prueba usan preferencias separadas. El hash de settings.cfg del usuario y la fecha de diagnostics.log quedaron intactos.

Desde la raíz del proyecto en una consola de desarrollo x64 con Ninja y el directorio de SDL3.dll en PATH, usar directorios de salida nuevos.

```powershell
cmake -S . -B F:/WOE003B/repro -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DFETCHCONTENT_SOURCE_DIR_VORTEX=F:/Proyectos/VortexEngine -DVORTEX_ENABLE_GPU=ON -DVORTEX_ENABLE_FM=ON -DVORTEX_DXC=F:/WOE003B/bin/x64/dxc.exe -DSDL3_DIR=F:/WOE003B/SDL3-3.4.22/cmake
cmake --build F:/WOE003B/repro --target WrathOfEarthRE video_benchmark
py tests/benchmark_matrix.py F:/WOE003B/repro/video_benchmark.exe F:/WOE003B/original F:/WOE003B/repro.csv
```

Para jugar con las preferencias normales en una consola sin variables de prueba, ejecutar

```powershell
& 'F:\WOE003B\play\WrathOfEarthRE.exe' --gpu
```

## Medición

F12 alterna el panel en partida normal. Se actualiza cada medio segundo y calcula la media desde la activación del perfil en ese nivel. El recorrido de poses mantiene F12. El panel parte apagado. Sin panel ni registro se evitan las consultas al reloj de diagnóstico, el dibujo y la escritura. `--profile-video` añade filas a `performance.csv` en la carpeta de preferencias. `WOE_PREF_PATH` permite aislarla en desarrollo. Usar una ruta nueva por ejecución para distinguir sesiones. Diagnóstico de API, adaptador y dimensiones en `diagnostics.log`.

El CSV de partida registra fin de cuadro en ns, API, backend, hilos, panel, ticks, pose de simulación y vista. `frameMs` mide intervalos entre finales de cuadro, incluidos los costes entre iteraciones. El primer cuadro empieza en la entrada al bucle. `inputSimMs` incluye eventos, actualización y lógica previa. `flushMs` mide la entrada al destino GPU. `prepareMs` cubre rayos, paredes y objetos. `renderMs` incluye raster CPU o generación de planos, descriptores, grabación, envío y posibles esperas del controlador. `targetsMs` mide consultas de interacción. `hudMs` incluye lógica y composición del casco. `presentPathMs` incluye cola, escalado final y panel. `swapMs` es el intervalo de presentación SDL contenido en esa ruta, con −1 cuando falta la observación. No sumar ambos. Las esperas internas del controlador y el tiempo hasta la iluminación física del monitor quedan fuera del desglose.

[Datos de las pruebas](windows-performance.csv). El benchmark acepta `original cpu|serial|gpu escala static|turn|move|actors pantallaCompleta vsync hud presentar cuadros`. Los cuatro selectores finales previos al recuento usan 0 o 1. Para GPU, elegir `SDL_GPU_DRIVER=direct3d12` o `vulkan`. La matriz valida el backend. Nivel 000, FOV 100, AUTO, marco desactivado, posición inicial o pose rad-out con objetos. El giro avanza ocho unidades de 4096 por cuadro. El movimiento varía X en ±0,375 celdas según seno. Son poses de render repetibles con estado de juego fijo. La sesión interactiva mide aparte la simulación real.

30 cuadros de calentamiento y 160 medidos por caso, 260 en varias intervenciones. Cada fila es un lote. Media y FPS incluyen el vaciado final de la cola. Mínimo instantáneo = 1000 / máximo en ms. P95 y P99 por rango superior, máximo y desviación típica poblacional sobre intervalos individuales previos al vaciado. `drainBatch` mide el vaciado completo en ms. `wddm3D` utiliza la diferencia del contador nativo PDH GPU Engine Running Time, unidades de 100 ns, sumando motores 3D del PID y normalizando por cuadro. Incluye presentación, incluso con escena CPU, y puede solapar motores. −1 indica indisponible. Es tiempo de actividad programada por Windows. No permite atribuir tiempo exclusivo a un shader. La lectura RGBA y su huella se realizan después de medir.

Escalas 2, 3, 4, 5 y 6 dan 480, 720, 960, 1200 y 1440 líneas de composición. Se midieron los dos vecinos de 1080p porque el menú usa pasos enteros. MAX usa el cálculo automático. A 6× la escena de 3444×1812 se compone en 3444×1440 y AUTO ocupa todo el rectángulo 3440×1440. Al quitar el HUD cambia el destino a sólo mundo. En ventana cambia la escala efectiva. Esas variantes incluyen el cambio de tamaño asociado.

## Atribución y decisiones

1. El recorrido de planos subdividía el suelo y el techo en cada grupo del panorama, incluso en zonas opacas. A 6× eran grupos de seis píxeles. La sonda inicial a 2870×1200 contó 802318 instancias de 80 bytes, unos 64 MB de descriptores en un cuadro. Registró 8,335 ms de aplanado, 8,775 de validación y 6,147 de subida y comandos. Sonda con carga concurrente, orientativa. En una segunda prueba aislada de Direct3D 12 a 3444×1812 se midieron 30,02 FPS. Cuatro muestras del recorrido original dieron entre 933122 y 962960 instancias (media de 75,46 MB por cuadro), 9,05 ms de aplanado, 0,46 de columnas y comparaciones, 10,19 de validación y 4,48 de subida y comandos en promedio. Los costes aparecen tanto en CPU como en la actividad 3D. Cambiar sólo de API dejaba el mismo trabajo.
2. Vortex comparte una tabla de U por columna física entre intervalos. Conserva los límites de celdas, oclusión, coordenadas fijas, pares nativos, máscara, iluminación y transparencia. La GPU consulta la tabla al resolver el cielo. El primer cambio aislado llevó el giro de 33,02 a 213,79 FPS en Direct3D 12 y de 33,65 a 240,59 en Vulkan. En movimiento pasó de 27,93 a 161,78 y de 28,70 a 176,72. El recorrido CPU también reutiliza la tabla.
3. WoE alternaba la vista ampliada con las consultas de la proyección DOS. Separar el almacenamiento de columnas y sprites evitó redimensionar repetidamente las estructuras. En giro, las consultas bajaron de 0,30 a 0,17 ms y de 0,28 a 0,18 ms. El lote pasó a 231,37 y 245,60 FPS. Las consultas siguen usando la pose autoritativa.
4. Se descartó la variante de cobertura por columna que dejó el giro en 206,26 y 214,31 FPS. En CPU se evita el módulo para índices ya dentro del material. El raster de giro pasó de 12,43 a 11,42 ms entre la primera variante y la de índices, con la separación de consultas también presente. La mejora aislada del módulo no se puede deducir de esas dos filas.
5. La tabla GPU se compara y conserva por separado de las filas y columnas. Sólo un envío correcto confirma la copia residente. Evita la transferencia cuando se mantiene la orientación. Los lotes de giro varían incluso con la misma técnica. No se atribuye toda la diferencia entre lotes a esa caché. Los materiales y atlas mantienen su política de actualización parcial.
6. La prueba de residencia detectó además un fondo incorrecto en una escena de 13×3 en Vulkan, reproducido con Vortex original. El borrado explícito del destino completo antes de copiar la parte inferior corrige los píxeles exteriores. Es una corrección de paridad independiente.

Los hilos existentes de RenderWorkers se conservan. Se revisó el paso por IndexedGridScene, PreparedSpanScene, OverlayPass, FrameTarget, comparación y subida de buffers, eventos y presentación. En los lotes de giro sin sincronización, eventos y apertura del destino costaron centésimas de ms o menos, y el HUD GPU unas décimas. La presentación con VSync absorbe el margen hasta el refresco. La reducción del trabajo de planos explica la mayor parte del salto sin ajustar prioridades, frecuencia, calidad, visibilidad ni FOV. No hay evidencia aislada de un defecto del planificador, de MSVC o del ratón. La referencia histórica de Apple M5 cambia CPU, encuadre y dimensiones y no constituye una comparación entre compiladores.

## Movimiento y compatibilidad

A 144 muestras por segundo la prueba de rotación registró 80 poses autoritativas repetidas. La vista interpolada repitió dos al arrancar. Se consumieron los mismos 256 ticks. El reloj mantiene 1193182 / 4659 / 4 actualizaciones por segundo. StepClock expone la fracción residual sin consumirla. Sólo las partidas modernas con vista ampliada interpolan X, Y y el arco corto del rumbo. Teclado y posición se presentan con hasta un paso de retraso respecto de la evolución continua. La vista anticipa el delta pendiente del ratón mediante una copia y evita aplicarlo dos veces. La prueba comprueba la respuesta en la siguiente muestra visual, sin medir latencia física de entrada a pantalla.

Cambio de nivel, reposicionamiento y pérdida de foco invalidan el historial. Objetivos, HUD, colisiones, interacción, IA, diario y guardados siguen la simulación. Se mantienen los modos de referencia, demos y recorridos de diagnóstico. El número de poses repetidas mide orientación y posición, no identidad de todos los píxeles del HUD animado.

VORTEX-ARCH-001 y directivas posteriores. **COMPLIANT** en las rutas comprobadas. Vortex posee muestreo genérico, almacenamiento de GPU, reloj y presentación. WoE posee política de cámara, consultas DOS, instrumentación y entrada de partida. PDH se enlaza únicamente en el benchmark de Windows. **INSUFFICIENT EVIDENCE** para ejecutar Metal, Extremis RE y Vortex Editor en este equipo. Se actualizó el shader Metal de forma paralela. Reconstruir consumidores y shaders juntos por los cambios de tamaño de tipos y bindings. Los visitantes existentes mantienen la semántica anterior por defecto.

## Resultados a 6× y 3440×1440

VSync desactivado salvo las filas marcadas. Tiempos en ms, ocho hilos en CPU y uno en serial. Las series completas incluyen resolución, presentación, etapas y dispersión.

| Caso | Ruta | FPS iniciales | FPS finales | FPS min. | ms | P95 | P99 | Pico | Desv. |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Fija | direct3d12 | 42.95 | 154.90 | 117.49 | 6.46 | 7.47 | 8.02 | 8.51 | 0.50 |
| Fija | vulkan | 43.28 | 158.08 | 26.49 | 6.33 | 7.02 | 20.13 | 37.76 | 2.79 |
| Fija | cpu | 40.64 | 43.78 | 38.78 | 22.84 | 24.21 | 24.73 | 25.79 | 0.74 |
| Fija | serial | 11.66 | 20.16 | 15.70 | 49.60 | 52.13 | 62.87 | 63.70 | 2.24 |
| Giro | direct3d12 | 33.02 | 158.17 | 110.12 | 6.32 | 7.80 | 8.77 | 9.08 | 0.74 |
| Giro | vulkan | 33.65 | 172.11 | 85.13 | 5.81 | 7.42 | 10.34 | 11.75 | 0.87 |
| Giro | cpu | 41.45 | 44.67 | 40.63 | 22.39 | 23.93 | 24.52 | 24.61 | 0.95 |
| Giro | serial | 12.10 | 20.92 | 19.46 | 47.80 | 49.73 | 50.72 | 51.40 | 0.99 |
| Movimiento | direct3d12 | 27.93 | 184.03 | 130.76 | 5.43 | 6.93 | 7.58 | 7.65 | 0.61 |
| Movimiento | vulkan | 28.70 | 189.75 | 147.75 | 5.27 | 6.18 | 6.73 | 6.77 | 0.46 |
| Movimiento | cpu | 41.68 | 54.20 | 46.74 | 18.45 | 19.59 | 21.36 | 21.40 | 0.58 |
| Movimiento | serial | 11.29 | 20.57 | 18.61 | 48.63 | 50.43 | 51.55 | 53.72 | 0.84 |
| Actores | direct3d12 | 43.97 | 230.84 | 186.11 | 4.33 | 4.95 | 5.24 | 5.37 | 0.27 |
| Actores | vulkan | 45.35 | 244.85 | 189.07 | 4.08 | 4.50 | 5.09 | 5.29 | 0.25 |
| Actores | cpu | 42.72 | 53.51 | 42.87 | 18.69 | 21.00 | 22.12 | 23.33 | 0.97 |
| Actores | serial | 11.79 | 20.69 | 19.70 | 48.33 | 50.26 | 50.75 | 50.75 | 0.78 |
| Giro VSync | direct3d12 | 33.40 | 100.05 | 96.80 | 10.00 | 10.22 | 10.31 | 10.33 | 0.67 |
| Giro VSync | vulkan | 33.80 | 100.03 | 96.32 | 10.00 | 10.09 | 10.26 | 10.38 | 0.51 |
| Giro VSync | cpu | 39.35 | 54.30 | 50.29 | 18.41 | 19.28 | 19.85 | 19.88 | 0.48 |
| Giro VSync | serial | 11.74 | 21.12 | 18.96 | 47.34 | 49.11 | 49.93 | 52.75 | 0.91 |

En giro, el tiempo de CPU de la ruta de grabación y envío pasó de 27,38 a 3,32 ms en Direct3D 12 y de 27,00 a 3,17 ms en Vulkan. El contador 3D de WDDM pasó de 7,43 a 0,48 y de 6,42 a 0,54 ms por cuadro respectivamente. Las rutas CPU siguen por debajo de 60 FPS a esta resolución con HUD. El mejor promedio a 6× sin VSync fue 244,85 FPS en Vulkan con la pose de actores. Con MAX en giro se midieron 218,66 y 229,30 FPS. El máximo de la matriz fue 610,82 FPS en Vulkan a 480 líneas. El monitor no permite validar 144 presentaciones físicas por segundo.

En el CSV, `before` es la matriz inicial. Hubo actividad de compilación o sondas durante parte de esa serie. Para fija, giro y movimiento de GPU sin VSync se usó la repetición `old` sobre el código de partida instrumentado. `sky`, `split`, `coverage`, `wrap`, `after` y `resident` documentan etapas intermedias. `final` es la segunda matriz de 48 casos. Las primeras muestras coincidieron con verificaciones gráficas y se repitieron aparte en `clean`. La tabla da prioridad a esa repetición para las cuatro rutas en fija y las tres primeras en giro. No se escogió la ejecución más rápida. La variación entre sesiones de escritorio impide interpretar diferencias pequeñas como ganancias garantizadas.

## Comprobaciones

- Direct3D 12 con VSync en partida normal, con F12 activado y desactivado, giros alternos y desplazamiento. Tras entrar al mundo y descartar 100 cuadros, se midieron 7773 cuadros en 77,74 segundos. Media 99,98 FPS, simulación 64,026 Hz, desviación 0,65 ms, P95 11,00 y P99 12,41 ms. El peor cuadro duró 13,14 ms con 7,92 ms en presentación SDL. Ningún cuadro de la muestra superó 16,67 ms. El arranque en frío sí alcanzó 51,22 ms en la primera pantalla. En los primeros 1,9 s de giro continuo se repitió la orientación de simulación 69 veces entre 191 muestras. La vista cambió en todas las transiciones. Registro local en `F:\WOE003B\liveb5\performance.csv`. Es una sesión corta para evaluar fugas de larga duración.
- CTest de WoE con Direct3D 12, 79 de 80. La prueba `level_reference` falla al importar `tools/verify_re006.py`, ausente del árbol original. No se modificó ni se contó como superada. Un decodificador LZW independiente en `F:\WOE003B\recheck_levels.py` comprobó los 12 niveles, 201762 bytes por nivel, fin de flujo, atributos, entradas de biblioteca y datos empaquetados.
- 30 comparaciones píxel a píxel CPU/GPU por API en `gpu_level_reference`, tres poses, dos sombreados y cinco escalas. Todas idénticas. Coincidieron las huellas RGBA finales de las cuatro rutas en cada uno de los 12 escenarios de la matriz. También coinciden las seis huellas GPU de `old` con las finales. Esto verifica cuadros muestreados, sin afirmar identidad de todas las imágenes de una partida en movimiento.
- Ambas ejecuciones de `--diagnose-gpu --gpu` leyeron el mundo completo con resultado correcto. Las pruebas incluyen sprites, giro con paso fijo, ratón, reinicio de cámara, legibilidad de las seis filas del panel, redimensionado, AUTO, marco, cambios de backend, VSync y pantalla completa. Se corrigieron impedimentos de prueba en Windows relacionados con manejadores abiertos, lectura anticipada del CRT, selección de API, rutas y saltos de línea.
- CTest de Vortex, 51 de 51, incluidas las pruebas del consumidor instalado. También pasó `vortex_scene_residency` en Vulkan tras corregir el fondo.

- La prueba de opciones de Windows pasó también con Vulkan al disponer del foco. Los intentos sin foco fallaron antes de navegar por el menú. Las sesiones interactivas automatizadas necesitan un escritorio disponible.

## Picos investigados y límites

La serie estática Vulkan de 160 cuadros tuvo un pico de 37,76 ms. Se instrumentaron las fases del peor cuadro en stderr y se repitieron seis lotes de 640 cuadros (`peaks`, detalle en `F:\WOE003B\peaks.err`). Los máximos en fija, giro y movimiento fueron 7,69, 8,44 y 8,20 ms en Vulkan y 7,95, 10,06 y 9,32 ms en Direct3D 12. El pico inicial no se reprodujo en estos lotes. La causa queda sin confirmar. En los lotes largos de giro se observaron 170,85 FPS en Direct3D 12 y 174,88 en Vulkan. En movimiento se observaron 146,48 y 155,39 FPS. No se garantizan 144 FPS en cada instante.

En partida Vulkan sin VSync, con 100 cuadros de calentamiento desde el primer cuadro de mundo con simulación activa, `livevk7` registró 6293 cuadros, 212,99 FPS, P95 de 5,54 ms y P99 de 6,02 ms. La primera activación de F12 coincidió con un cuadro de 60,76 ms, de los que 56,15 ms transcurrieron dentro de la presentación SDL. Con el panel apagado el máximo fue 7,74 ms. En 445 muestras de giro continuo se repitió 323 veces el rumbo simulado y ninguna el visual. Al repetir seis conmutaciones en otra partida (`livevk8`), los cuadros de conmutación tardaron de 4,35 a 5,51 ms. En 3822 cuadros se midieron 222,02 FPS, 64,03 Hz de simulación y un pico de 6,91 ms. Los registros completos permanecen en las carpetas correspondientes de `F:\WOE003B`. Antes de jugar, la segunda sesión registró un intervalo de 527 ms con cero ticks, sin render del mundo y menos de 2 ms dentro de las etapas medidas. El tiempo entre iteraciones de pantallas y menús no se atribuye al render 3D.

Quedan sin validar sesiones de varias horas, latencia física, otros equipos y plataformas. Se mantiene la incidencia abierta. SHA-256 del ejecutable local optimizado `552374EB05C95D598A5158E744D42E443353A5078F4760900CE58517276DEEDA`.

## Archivos modificados y añadidos

### Wrath of Earth RE

- `CMakeLists.txt`
- `README.md`
- `docs/integration/issues.md`
- `docs/integration/windows-performance.csv`
- `docs/integration/windows-performance.md`
- `src/app/launch.cpp`
- `src/app/launch.h`
- `src/app/main.cpp`
- `src/app/play_input.cpp`
- `src/app/play_input.h`
- `src/app/video.cpp`
- `src/app/video.h`
- `src/app/video_profile.cpp`
- `src/app/video_profile.h`
- `src/render/level_renderer.cpp`
- `src/render/level_renderer.h`
- `tests/benchmark_matrix.py`
- `tests/level.cpp`
- `tests/localization.cpp`
- `tests/metal_frames.h`
- `tests/play_input.cpp`
- `tests/rsc_archive.cpp`
- `tests/sprite_raster.cpp`
- `tests/video_benchmark.cpp`
- `tests/video_gpu_time.h`
- `tests/video_runtime.cpp`

### Vortex Engine

- `docs/rendering.md`
- `examples/room/mechanism_cases.h`
- `include/vortex/core/graphics/indexed_material.h`
- `include/vortex/core/rational_time.h`
- `include/vortex/gpu/indexed_grid_scene.h`
- `include/vortex/gpu/planes.h`
- `include/vortex/gpu/prepared_span_scene.h`
- `include/vortex/render/first_person/indexed_grid.h`
- `include/vortex/render/first_person/planes/grid_planes.h`
- `src/vortex/gpu/horizontal.hlsl`
- `src/vortex/gpu/horizontal.metal`
- `src/vortex/gpu/planes.cpp`
- `src/vortex/gpu/prepared_span_scene.cpp`
- `src/vortex/gpu/scene_renderer.cpp`
- `src/vortex/gpu/upload_instances.h`
- `src/vortex/render/first_person/indexed_grid.cpp`
- `src/vortex/render/first_person/planes/grid_planes.cpp`
- `tests/vortex/grid_planes.cpp`
- `tests/vortex/scene_residency.cpp`
- `tests/vortex/timeline.cpp`
- `tools/check_room.py`
- `tools/test_check_room.py`
