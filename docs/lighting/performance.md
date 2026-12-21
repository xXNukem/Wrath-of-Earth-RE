# Rendimiento de Vortex Dynamic Lighting

## VDL-003 en Apple M5 arm64

Medias en ms en Release sin presentar. `lighting_benchmark original gpu vortex 0 0 180` usa el monitor. `320 240` selecciona el modo clásico con salida 640×480 y mundo de 256×164. Para las demás filas usa las dimensiones indicadas. El mundo panorámico mantiene el viewport expandido, por ejemplo 2940×2404 antes de componer la salida 2940×1912. Cambia `gpu` por `cpu` y `vortex` por `original` para los controles. SDK y datos locales, sin volcado de imágenes. Cada serie descarta 30 cuadros de preparación.

Antes de la intervención la referencia nativa dio 4,995 y 10,018 ms en CPU, 1,665 y 2,164 en Metal, para Original y VDL-002 respectivamente. A 3440×1440 dio 4,025 y 7,651 en CPU, 1,386 y 1,819 en Metal. Los tiempos dependen de la carga. Para la comparación se intercalaron tres órdenes de ejecución, 180 cuadros por combinación. Se informa la media de las medias y la media de los p99 de cada serie. La media incluye el vaciado final del lote. Los percentiles de Metal miden envío desde CPU, sin marcas temporales del dispositivo. No equivalen a FPS presentados.

| Vista | CPU DOS | CPU 002 | CPU 003 | Metal DOS | Metal 002 | Metal 003 | p99 CPU 003 | p99 envío 003 |
|---|---|---|---|---|---|---|---|---|
| 2940x1912 | 6.346 | 11.563 | 13.474 | 2.966 | 3.117 | 4.013 | 15.591 | 5.378 |
| 1920x1080 | 2.522 | 4.488 | 5.217 | 0.843 | 1.069 | 1.368 | 5.860 | 1.649 |
| 3440x1440 | 5.705 | 10.770 | 12.084 | 2.922 | 3.236 | 3.916 | 13.978 | 5.407 |
| 2560x1440 | 6.171 | 8.705 | 9.417 | 2.150 | 2.328 | 2.787 | 10.146 | 4.022 |
| 640x480 | 0.443 | 0.627 | 0.662 | 0.248 | 0.365 | 0.423 | 0.716 | 0.600 |

A 1920×1080 añade el ordinal de caso después de `60`, de 1 a 20 en el orden de esta tabla. La ráfaga y las explosiones emplean lanzadores de diagnóstico con proyectiles del juego. En `transition` se sustituye el nivel cada diez cuadros. La tabla se tomó antes del último ajuste cromático de 004. Las vistas fijas no usan 004. Se repitió la transición con el binario final, 11,881 ms CPU y 15,239 ms Metal de media con p99 de 149,815 ms y 222,787 ms de envío respectivamente.

| Vista | CPU DOS | CPU 002 | CPU 003 | Metal DOS | Metal 002 | Metal 003 | p99 CPU 003 | p99 envío 003 |
|---|---|---|---|---|---|---|---|---|
| dark | 2.694 | 2.640 | 3.576 | 0.686 | 0.754 | 1.042 | 3.782 | 1.047 |
| tubes | 2.317 | 4.129 | 4.925 | 0.694 | 0.834 | 1.311 | 5.160 | 1.362 |
| exterior | 3.138 | 5.706 | 5.443 | 1.280 | 1.608 | 2.275 | 5.910 | 2.741 |
| window | 2.411 | 4.738 | 5.534 | 0.726 | 0.868 | 1.541 | 5.885 | 1.623 |
| dense | 2.286 | 4.744 | 5.285 | 0.817 | 1.039 | 1.398 | 5.420 | 1.490 |
| alien | 2.317 | 3.756 | 7.038 | 0.682 | 0.847 | 3.563 | 7.343 | 3.688 |
| turn | 2.287 | 4.519 | 4.763 | 0.790 | 0.907 | 1.262 | 5.398 | 1.476 |
| walk | 2.302 | 2.442 | 3.500 | 0.712 | 0.788 | 1.041 | 3.763 | 1.078 |
| door | 2.663 | 5.105 | 5.773 | 1.275 | 1.641 | 2.019 | 9.153 | 5.245 |
| single | 2.226 | 2.735 | 3.798 | 0.705 | 0.924 | 1.363 | 6.210 | 2.854 |
| rapid | 2.303 | 3.894 | 4.975 | 0.824 | 1.265 | 1.460 | 6.314 | 2.923 |
| salvo | 2.262 | 3.381 | 4.448 | 0.771 | 1.182 | 1.410 | 6.411 | 2.862 |
| actor | 2.869 | 5.246 | 6.040 | 0.977 | 1.578 | 2.053 | 8.144 | 3.431 |
| blasts | 2.276 | 3.708 | 4.724 | 0.735 | 1.155 | 1.469 | 6.603 | 2.962 |
| transition | 3.094 | 11.846 | 13.165 | 7.835 | 14.525 | 15.984 | 167.315 | 225.320 |
| wall | 1.873 | 2.119 | 3.448 | 0.644 | 0.734 | 1.056 | 3.733 | 0.950 |
| floor | 3.051 | 5.020 | 5.691 | 1.046 | 1.301 | 1.746 | 6.227 | 1.836 |
| rocket | 2.289 | 3.023 | 3.930 | 0.686 | 0.918 | 1.331 | 6.441 | 2.659 |
| under | 2.401 | 4.192 | 5.055 | 0.804 | 0.960 | 1.281 | 5.909 | 1.404 |
| entry | 3.483 | 5.388 | 7.824 | 2.012 | 2.586 | 3.070 | 10.034 | 6.840 |

El coste de 00B se concentra en preparación. En Metal a 1080p pasó de 0,288 a 2,877 ms, con 0,005 ms para la actualización del campo estable. La caché evita recomponer el campo al girar. Persisten más tramos y operaciones de emisión. La comparación intercalada de tres iteraciones internas de 150 cuadros nativos dio CPU 11,213 / 10,985 / 10,947 y Metal 2,365 / 2,381 / 2,371. La variación impide atribuir una aceleración aislada al descarte de máscaras vacías, la tabla de respuesta o las correcciones de visibilidad. El sobrecoste relativo frente a VDL-002 no se eliminó. No se redujeron resolución, FOV ni frecuencia de simulación.

En ventana real con casco, giro, sin VSync solicitado, 180 cuadros, salida 1476×960 e interno 2220×1440, `WOE_BENCH_VDL=1 video_benchmark original gpu 6 turn 0 0 1 1 180` registró 119,47 / 119,97 / 119,75 FPS en Metal y 119,87 / 94,05 / 98,51 en CPU (Original, 002, 003). El p99 de VDL-003 fue 9,40 ms y 11,03 ms, respectivamente. Son iteraciones del bucle con presentación, sin cronómetro de GPU ni medición externa de refresco. La muestra sostiene la meta de 60 en esa vista. Hay picos de carga al cambiar de nivel.

## Rendimiento de VDL-002

Release en Apple M5, mismo nivel, cámara, HUD y FOV en las tres rutas. Se preservó la referencia previa en `build/vdl2/ref`. Los primeros tiempos de 3440 × 1440 fueron 3,923 / 7,447 ms en CPU y 1,428 / 1,900 ms en Metal para Original / VDL-001. A 2940 × 1912 fueron 4,998 / 9,223 y 1,675 / 2,198 ms. Varían entre series. La tabla compara tres tandas intercaladas, rotando el orden de las versiones y los tamaños. Cada cifra es la mediana de tres series de 180 cuadros tras 30 de calentamiento. Las cifras de tiempos son milisegundos. La referencia de cada tamaño se ha vuelto a ejecutar con el controlador de medición equivalente enlazado a las bibliotecas anteriores.

| Salida | Mundo | Ruta | Original | VDL-001 | VDL-002 | p95 / p99 | Mediana / máx. | Prep. / render | Campo µs | Carga / frío | RSS MiB |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 640x480 | 256x164 | cpu | 0.363 | 0.526 | 0.494 | 0.517 / 0.523 | 0.492 / 0.541 | 0.107 / 0.165 | 7.66 | 6.67 / 82.44 | 154.7 |
| 640x480 | 256x164 | metal | 0.208 | 0.280 | 0.324 | 0.351 / 0.357 | 0.318 / 0.364 | 0.101 / 0.203 | 6.58 | 5.62 / 77.37 | 737.6 |
| 1920x1080 | 1920x1360 | cpu | 2.474 | 4.103 | 4.280 | 4.540 / 4.595 | 4.263 / 4.787 | 0.358 / 3.510 | 9.20 | 7.20 / 92.44 | 173.2 |
| 1920x1080 | 1920x1360 | metal | 0.770 | 0.915 | 0.963 | 1.152 / 1.175 | 0.933 / 1.207 | 0.364 / 0.500 | 8.18 | 6.36 / 76.83 | 735.9 |
| 2560x1440 | 2560x1812 | cpu | 5.419 | 7.457 | 7.442 | 7.944 / 8.057 | 7.457 / 8.162 | 0.450 / 6.313 | 10.50 | 6.36 / 79.93 | 187.1 |
| 2560x1440 | 2560x1812 | metal | 1.591 | 1.647 | 1.849 | 2.287 / 2.389 | 1.920 / 2.400 | 0.670 / 1.034 | 11.85 | 6.83 / 83.66 | 736.1 |
| 3440x1440 | 3440x1812 | cpu | 4.480 | 8.943 | 9.111 | 9.551 / 10.096 | 9.152 / 10.244 | 0.600 / 7.623 | 15.03 | 6.75 / 83.28 | 198.0 |
| 3440x1440 | 3440x1812 | metal | 2.387 | 2.472 | 2.536 | 3.337 / 3.680 | 2.833 / 3.710 | 0.936 / 1.430 | 13.31 | 8.93 / 96.21 | 736.5 |
| 2940x1912 | 2940x2404 | cpu | 5.763 | 10.913 | 12.124 | 13.303 / 13.671 | 12.108 / 13.679 | 0.599 / 10.177 | 27.89 | 6.70 / 83.70 | 203.9 |
| 2940x1912 | 2940x2404 | metal | 2.582 | 2.769 | 3.151 | 3.857 / 4.448 | 3.391 / 4.765 | 1.083 / 1.876 | 17.09 | 9.02 / 102.85 | 736.0 |

El coste incremental CPU a resolución nativa supera el objetivo de 10–15 %. El coste se concentra en el dibujo de millones de texeles, incluso con una sola actualización de campo durante la tanda estable. La caché evita recomponer las luces fijas al girar. Con la misma geometría se midió una reducción de 6,37 a 1,25 ms en la mediana de la prueba de puerta 50 al limitar la revisión de asociaciones y máscaras. Se descartó cambiar la tabla de 64 KiB por evaluación aritmética. En la repetición alternada a 1080p las medias de VDL-002 fueron 4,26 / 4,20 ms con tabla y 4,53 / 4,72 ms sin ella. Los valores dependen de la carga del equipo.

La carga y primera construcción fría se muestran por separado. El RSS máximo es del proceso. La preparación incluye el campo. La media del lote incluye el drenaje de Metal. La mediana, p95, p99 y máximo por cuadro miden CPU hasta el envío, sin cronómetros internos de la GPU. La cifra de salida de 640 × 480 corresponde al preset lógico de 320 × 240. Los tamaños expandidos conservan las dimensiones que el renderer prepara antes de la presentación.

### Casos a 1920 × 1080

Una tanda de 60 cuadros por combinación. Cada casilla triple expresa Original / VDL-001 / VDL-002 en ms. La columna de luz indica el coste medio de actualización en VDL-002 sobre CPU. La cifra de fuentes es el máximo de registros publicados, incluidos los que pueden estar apagados. La columna de actualizaciones corresponde al campo en el nivel activo al terminar.

| Nº | Escena | CPU | Metal | P95 CPU / envío Metal | Luz ms | Fuentes | Actualizaciones |
|---|---|---|---|---|---|---|---|
| 1 | dark | 2.804 / 2.817 / 2.535 | 0.659 / 0.648 / 0.730 | 2.70 / 0.75 | 0.008 | 589 | 1 |
| 2 | tubes | 2.251 / 3.936 / 4.144 | 0.668 / 0.804 / 0.793 | 4.32 / 0.80 | 0.008 | 589 | 1 |
| 3 | exterior | 3.089 / 3.490 / 5.525 | 1.257 / 1.260 / 1.605 | 5.89 / 1.69 | 0.008 | 589 | 1 |
| 4 | window | 2.264 / 4.198 / 4.450 | 0.731 / 0.834 / 0.858 | 4.54 / 0.89 | 0.008 | 336 | 1 |
| 5 | dense | 2.278 / 4.372 / 4.645 | 0.804 / 0.897 / 1.050 | 4.78 / 1.08 | 0.011 | 845 | 1 |
| 6 | alien | 2.295 / 3.619 / 3.849 | 0.704 / 0.800 / 0.828 | 4.14 / 0.84 | 0.007 | 542 | 1 |
| 7 | turn | 2.404 / 4.154 / 4.227 | 0.765 / 0.848 / 0.923 | 4.55 / 1.05 | 0.009 | 589 | 1 |
| 8 | walk | 2.254 / 2.353 / 2.404 | 0.685 / 0.694 / 0.783 | 2.53 / 0.80 | 0.007 | 589 | 1 |
| 9 | door | 2.649 / 4.746 / 5.126 | 1.209 / 1.606 / 1.651 | 6.19 / 2.56 | 0.189 | 589 | 9 |
| 10 | single | 2.243 / 2.379 / 2.821 | 0.689 / 0.694 / 0.932 | 3.77 / 1.09 | 0.141 | 591 | 30 |
| 11 | rapid | 2.357 / 2.447 / 3.977 | 0.806 / 0.815 / 1.261 | 4.32 / 1.54 | 0.327 | 595 | 61 |
| 12 | salvo | 2.266 / 2.368 / 3.457 | 0.759 / 0.946 / 1.559 | 4.19 / 1.82 | 0.288 | 595 | 61 |
| 13 | actor | 3.238 / 3.176 / 5.800 | 0.976 / 0.974 / 1.550 | 6.90 / 1.67 | 0.423 | 593 | 61 |
| 14 | blasts | 2.283 / 2.372 / 3.902 | 0.762 / 0.751 / 1.271 | 4.40 / 1.35 | 0.302 | 598 | 61 |
| 15 | transition | 3.202 / 6.198 / 12.393 | 8.008 / 10.449 / 15.558 | 61.97 / 117.76 | 7.176 | 1016 | 1 |

`rapid`, `salvo` y `blasts` estresan el lanzador real desde posiciones controladas. La cadencia programada de esta prueba no representa el consumo de munición de un arma humana. `actor` dispara desde una entidad. `transition` cambia de nivel cada diez cuadros e incluye reconstrucciones frías con picos superiores a 16,67 ms. Se mide fuera de pantalla. No se garantiza una tasa estable durante esas transiciones.

### Presentación con ventana

Giro continuo, HUD, escala 6, 180 cuadros, sincronización desactivada, ventana 1476 × 960. El contador mide iteraciones de presentación y puede exceder la frecuencia de refresco. No demuestra cuántas llegó a mostrar el panel.

| Ruta | Modo | Media ms | p95 | p99 | Iteraciones/s |
|---|---|---|---|---|---|
| cpu | Original | 16.668 | 16.970 | 20.566 | 59.997 |
| cpu | VDL-001 | 16.666 | 17.009 | 21.062 | 60.001 |
| cpu | VDL-002 | 14.761 | 16.971 | 17.511 | 67.745 |
| metal | Original | 3.393 | 6.356 | 13.477 | 294.698 |
| metal | VDL-001 | 2.274 | 3.110 | 7.992 | 439.725 |
| metal | VDL-002 | 2.801 | 6.071 | 13.574 | 356.975 |

Los CSV locales `paired.csv`, `scenarios.csv`, `timing.csv`, `ref/timing.csv` y `presentation.csv` en `build/vdl2` incluyen el detalle, espera al final del lote y memoria. `rays` y `misses` son contadores acumulados de la prueba sobre revisiones observadas, sin desglose por fuente o región. No se midieron tiempos de GPU por pase, ni una traza completa de asignaciones. Los binarios de prueba y las capturas quedan en directorios ignorados.

Para repetir una serie, el último número opcional es el ordinal de escena de la tabla. El valor cero selecciona la luminaria fija. Las dos primeras órdenes usan el mismo recorrido fuera de pantalla y la última presenta una ventana.

```sh
export SDL_GPU_DRIVER=metal WOE_PREF_PATH="$PWD/build/vdl2/user"
build/vdl2/lighting_benchmark original cpu vortex 0 0 180
build/vdl2/lighting_benchmark original gpu vortex 1920 1080 60 10
WOE_BENCH_VDL=1 build/vdl2/video_benchmark original gpu 6 turn 0 0 1 1 180
```

## Registro histórico de VDL-001

### Método

Se usaron el Apple M5, macOS arm64, SDL 3.4.22 y las compilaciones Release de la [validación](validation.md). El [banco de iluminación](../../tests/lighting_benchmark.cpp) fija la cámara de 000 en (18,5 · 51,5), rumbo 2048, junto a varios fluorescentes. Calienta 30 cuadros y mide 180 por proceso. Incluye mundo, consultas y casco sin presentar en ventana. El comparador de Metal lee y contrasta el resultado completo con CPU después del cronómetro.

La opción 320 × 240 reproduce el modo lógico original con visor 256 × 164 y casco 640 × 480. Las resoluciones modernas usan la vista expandida con escala de interfaz 2 y campo de visión de 100 grados. La altura del mundo incluye las filas que se recortan para situar la mira. El par 0 0 seleccionó 2940 × 1912 en esta pantalla.

```sh
export SDL_GPU_DRIVER=metal WOE_PREF_PATH="$PWD/build/vdl/user"
for size in "320 240" "1920 1080" "2560 1440" "3440 1440" "0 0"; do
  for backend in cpu gpu; do
    for light in original vortex; do
      build/vdl/lighting_benchmark original "$backend" "$light" ${size% *} ${size#* } 180
    done
  done
done
```

### Escena iluminada

Tiempos en ms. La preparación incluye la actualización del campo, expresada aparte en µs. El render mide el dibujo del mundo o su envío. La media incluye el vaciado final de la cola dividido entre 180. La columna de espera muestra ese vaciado para el lote completo. Los percentiles usan el tiempo por llamada del host. En GPU incluyen esperas que aparezcan durante el envío. No hay marcas temporales aisladas de ejecución en el dispositivo. Los FPS expresan capacidad de procesamiento fuera de pantalla.

La carga comprende la creación del nivel, el enlace del casco y la configuración de vista con la sesión ya abierta. El primer cálculo de VDL está en la columna Frío. RSS es el pico del proceso en MiB, que incluye los recursos del banco y del controlador. No hay medición separada de VRAM.

| Salida | Mundo | Ruta | Prep. | Render | Luz µs | Media | FPS | p95 | p99 | Espera lote | Carga | Frío | RSS |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 640x480 | 256x164 | CPU Original | 0,050 | 0,080 | 0,00 | 0,320 | 3126,2 | 0,342 | 0,356 | 0,000 | 6,95 | 0,00 | 69,6 |
| 640x480 | 256x164 | CPU Vortex | 0,060 | 0,139 | 2,13 | 0,396 | 2522,1 | 0,412 | 0,423 | 0,000 | 4,67 | 33,81 | 134,0 |
| 640x480 | 256x164 | Metal Original | 0,048 | 0,145 | 0,00 | 0,212 | 4708,0 | 0,230 | 0,242 | 0,214 | 4,97 | 0,00 | 672,8 |
| 640x480 | 256x164 | Metal Vortex | 0,060 | 0,190 | 0,71 | 0,268 | 3732,5 | 0,284 | 0,298 | 0,218 | 4,90 | 35,54 | 717,8 |
| 1920x1080 | 1920x1360 | CPU Original | 0,156 | 1,629 | 0,00 | 2,134 | 468,6 | 2,180 | 2,193 | 0,000 | 4,73 | 0,00 | 87,9 |
| 1920x1080 | 1920x1360 | CPU Vortex | 0,237 | 2,734 | 1,76 | 3,328 | 300,5 | 3,645 | 3,816 | 0,000 | 5,04 | 35,31 | 152,7 |
| 1920x1080 | 1920x1360 | Metal Original | 0,167 | 0,406 | 0,00 | 0,649 | 1540,8 | 0,657 | 0,663 | 0,636 | 4,83 | 0,00 | 668,4 |
| 1920x1080 | 1920x1360 | Metal Vortex | 0,252 | 0,418 | 0,86 | 0,782 | 1278,3 | 0,762 | 0,775 | 7,267 | 5,11 | 36,79 | 714,3 |
| 2560x1440 | 2560x1812 | CPU Original | 0,208 | 3,861 | 0,00 | 4,663 | 214,4 | 4,748 | 4,922 | 0,000 | 4,97 | 0,00 | 102,0 |
| 2560x1440 | 2560x1812 | CPU Vortex | 0,316 | 5,087 | 1,39 | 5,995 | 166,8 | 6,279 | 6,501 | 0,000 | 5,13 | 35,47 | 166,8 |
| 2560x1440 | 2560x1812 | Metal Original | 0,220 | 0,643 | 0,00 | 1,046 | 956,2 | 1,004 | 1,065 | 19,293 | 4,79 | 0,00 | 664,5 |
| 2560x1440 | 2560x1812 | Metal Vortex | 0,332 | 0,705 | 0,84 | 1,380 | 724,7 | 1,368 | 1,679 | 29,096 | 5,23 | 37,17 | 714,6 |
| 3440x1440 | 3440x1812 | CPU Original | 0,273 | 2,830 | 0,00 | 3,887 | 257,3 | 4,048 | 4,108 | 0,000 | 4,97 | 0,00 | 113,8 |
| 3440x1440 | 3440x1812 | CPU Vortex | 0,434 | 6,294 | 1,56 | 7,553 | 132,4 | 7,973 | 8,297 | 0,000 | 5,27 | 36,99 | 178,2 |
| 3440x1440 | 3440x1812 | Metal Original | 0,289 | 0,856 | 0,00 | 1,379 | 725,0 | 1,382 | 1,580 | 25,251 | 4,84 | 0,00 | 663,0 |
| 3440x1440 | 3440x1812 | Metal Vortex | 0,422 | 0,932 | 0,80 | 1,833 | 545,7 | 1,826 | 2,104 | 38,623 | 5,45 | 38,49 | 714,8 |
| 2940x1912 | 2940x2404 | CPU Original | 0,257 | 3,562 | 0,00 | 4,927 | 203,0 | 5,429 | 5,623 | 0,000 | 4,95 | 0,00 | 118,9 |
| 2940x1912 | 2940x2404 | CPU Vortex | 0,401 | 7,957 | 1,79 | 9,530 | 104,9 | 9,960 | 10,168 | 0,000 | 5,17 | 36,19 | 183,6 |
| 2940x1912 | 2940x2404 | Metal Original | 0,266 | 0,960 | 0,00 | 1,596 | 626,5 | 1,596 | 1,771 | 33,751 | 5,03 | 0,00 | 662,6 |
| 2940x1912 | 2940x2404 | Metal Vortex | 0,390 | 1,150 | 0,79 | 2,099 | 476,4 | 2,112 | 2,287 | 44,277 | 5,22 | 38,16 | 714,4 |

El campo de VDL registró 387 luces, una actualización y 5 478 808 bytes de caché en 000. Original registró cero en las tres métricas. El tiempo estable mantuvo margen sobre 60 FPS en los casos medidos. **El coste relativo de esta escena supera el objetivo del 10–15 %**. Aumenta un 24–94 % en CPU y un 21–33 % en Metal. La composición por píxel y la preparación de los intervalos explican más coste que el mantenimiento del campo estabilizado. El primer cálculo de 33,8–38,5 ms puede producir un salto al activar la opción o entrar en otro nivel.

### Comparación con el binario previo

El [recorrido de vídeo](../../tests/video_benchmark.cpp) mantiene ocho trabajadores, giro, casco, FOV 100 y salida de ventana 1476 × 960. La referencia de WoE y Vortex corresponde a las revisiones de [arquitectura](architecture.md) sin cambios locales. Se conservó su ejecutable antes de modificar las fuentes. La comprobación inicial de 120 cuadros dio las mismas huellas finales antes y después en las seis combinaciones. Se repitió alternando el orden de los tres ejecutables o modos en tres rondas de 180 cuadros. Las columnas muestran la mediana de las medias en ms sin presentación. La huella final volvió a coincidir en cada grupo. La cámara termina en una zona con poco aporte de los emisores.

```sh
WOE_BENCH_VDL=0 build/vdl/video_benchmark original cpu 6 turn 0 0 1 0 180
WOE_BENCH_VDL=1 build/vdl/video_benchmark original gpu 6 turn 0 0 1 0 180
```

Repetir para cada modo, backend y escala. El ejecutable de referencia, generado con la misma configuración Release, ignora la variable de VDL.

| Backend | Escala | Interna | Previo | Original | Vortex | Original frente a previo | Vortex frente a Original |
|---|---:|---|---:|---:|---:|---:|---:|
| CPU | 1 | 370x240 | 0,352 | 0,369 | 0,428 | +4,9 % | +15,8 % |
| CPU | 4 | 1480x960 | 1,719 | 1,772 | 1,795 | +3,1 % | +1,3 % |
| CPU | 6 | 2220x1440 | 3,633 | 3,751 | 3,780 | +3,2 % | +0,8 % |
| Metal | 1 | 370x240 | 0,809 | 0,875 | 0,935 | +8,3 % | +6,8 % |
| Metal | 4 | 1480x960 | 0,722 | 0,769 | 0,796 | +6,5 % | +3,5 % |
| Metal | 6 | 2220x1440 | 1,174 | 1,263 | 1,290 | +7,5 % | +2,2 % |

Original evita construir el campo. Los descriptores de intervalos compartidos crecieron y existe una diferencia de tiempo medible respecto al binario previo. Las cifras de una máquina no aíslan el efecto de cada cambio. Con presentación real, al cambiar los dos últimos argumentos a `1 180` en la escala 6, las medias Original/Vortex fueron 8,339/8,335 ms en CPU y 8,341/8,343 ms en Metal. El p99 de Vortex fue 9,197 y 9,344 ms respectivamente. La presentación limita la comparación.

### Ajustes medidos

- En una prueba A/B de CPU, precalcular la curva RGB de 64 KiB redujo 3,483 a 3,274 ms a 1080p y 9,418 a 9,004 ms a resolución nativa. Las huellas de los 12 615 pares PNG de los doce niveles coincidieron antes y después de esa optimización. El ajuste posterior de las lámparas de pie y colgantes cambió el aporte local y la selección de cámaras. La revisión final contiene 12 621 pares. Las cifras de la tabla proceden de una ejecución posterior.
- Para reproducir la comparación de sondas, variar sólo `settings.spacing` en [Scene](../../src/render/lighting/scene.cpp), recompilar `woe_lighting` y ejecutar `build/vdl/woe_lighting audit original 0 build/vdl/sampling0` para los ordinales 0, 5 y 11. En 000, las separaciones 0,5 / 0,25 / 0,125 requirieron 2,40 / 5,48 / 16,27 MB de campo y 132 203 / 354 031 / 1 132 070 rayos. La primera vista tardó 51,45 / 55,54 / 64,89 ms. En 005 y 00B, 0,25 mantuvo 5,14 y 4,78 MB y 0,125 subió a 15,11 y 15,00 MB. Se eligió 0,25 para resolver el interior de cada cara sin triplicar la memoria.
- `SDL_GPU_DRIVER=metal build/vdl/dynamic_lighting_test original --gpu` recorre la puerta 50 en apertura y cierre. La máscara transparente al retirarse la hoja mantuvo su identidad y evitó reconstruir la parte fija. Se midieron 19 078 aciertos y 202 rayos en cada cambio, 1,77–2,20 ms por vista durante el movimiento y 0,19 ms al quedar quieta. La primera implementación llegaba a 12,66 ms al desaparecer la hoja. Son tiempos de una vista de prueba con cambio de estado, no una cota para todas las puertas simultáneas.
