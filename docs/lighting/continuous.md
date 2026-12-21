# WOE-VDL-003 — CONTINUOUS SURFACE LIGHTING

## Diagnóstico y elección

La malla del mapa se hacía visible por tres vías independientes. Primero, el selector por celda y la huella de proyectiles del juego ya habían traducido los índices cuando entraba la luz RGB. El material de una baldosa podía pasar de negro a brillante de golpe. Segundo, en VDL-002 el ambiente y la oclusión local llegaban al borde con pesos distintos según el lado consultado. Tercero, los tramos indexados saltaban muestras interiores. La referencia congelada de dos suelos contiguos daba rojo 161 a ambos lados con luz directa. Con ambiente y cielo, a X=0,99999 y 1, el receptor daba 100 y 109. Ahora da 101 y 101. En el centro del primer suelo iluminado, interpolar sólo los extremos daba 115 donde el campo daba 127. La separación sigue siendo 0,25 celdas.

| Hipótesis | Evidencia y decisión |
|---|---|
| A, B | La base DOS sí seleccionaba por celda. La contribución RGB ya se evaluaba en posiciones fraccionarias. |
| C, D, E | Había interpolación bilineal. Los parches independientes podían discrepar en ambiente y en trazas rasantes. La subdivisión alineada por sí sola conserva la luz directa en el control. |
| F, G | Dos intervalos verticales en la pared y los extremos de una baldosa en planos libres podían perder el pico interior. |
| H | Hay redondeo de 8 bits y pasos de tablas. Un código de diferencia es compatible con el control de rasterizado. No explica saltos de decenas de códigos en el campo. |
| I, J, K | Confirmadas la base original escalonada, la dependencia del ambiente de la celda consultada y la divergencia de visibilidad en uniones rasantes. Se conserva el corte por un obstáculo real. |
| L | Perspective consulta cada fragmento. El indexado interpola tramos de los mismos receptores. Comparten el mapa. |
| M, O | Sin evidencia de caché por celda ni ruta de peor calidad para combate. Los desplazamientos de 1/64 actualizan el campo. La simulación sigue avanzando por ticks. |
| N | Se corrigieron la fracción del impacto horizontal y la orientación de la máscara y anclaje en paneles. No hay un error de escala global. |

Se eligió ampliar la ruta indexada (B) y corregir el adaptador (A). La representación común (C) ya es `Field::map`. Migrar rasterización a Perspective (D) arriesgaba las reglas de altura, cobertura, índices y oclusión DOS. La tecnología compartida conserva las ventajas de la preparación CPU y del mismo dibujo en Metal sin una segunda geometría del juego.

## Propiedad y reutilización

| Capacidad | Antes | Intervención | Evidencia |
|---|---|---|---|
| Campo, energía, movimiento, curvas y trabajo paralelo | `Field`, `Light`, `Pulses`, `RenderWorkers` | REUSE. Un campo por escena | `vortex_lighting` y `lighting_sequence` |
| Radiancia | `Map::radiance`, `Field::sample` | INTEGRATE. Mantener los puntos interiores también en los tramos | `vortex_continuity` |
| Uniones y ambiente | `Environment`, visibilidad y caché de parches | FIX. Centros conectados y vértices compartidos | `lighting_surface.py` |
| Atenuación por distancia | Sombras indexadas y A0 | FIX. Separar el selector de distancia de la exposición local | `combat_lighting_cpu_dos` y secuencias |
| Respuesta RGB indexada | Incremento después de la paleta | EXTEND. Exposición optativa en CPU y GPU | `vortex_installed_room` y `dynamic_lighting_gpu` |
| Material y oclusión | Máscaras y `visible` | EXTEND. `appendSelection` y `throughput` | `vortex_lighting` y `ProviderLighting` |
| Escena del proveedor | `LevelSource`, `world::Level` y LevelKit | EXTEND. Instantánea, etiquetas y máscaras opcionales | `lighting_profile`, `GameTests` |
| Cambios parciales | Documento completo y exposición estática | NEW. `LightingChanges` y `.vlight` del SDK | `examples/inspect` y `ProviderLighting` |
| Edición | Inspector, selección, historial y Perspective | INTEGRATE. Usar esas mismas operaciones en lotes | `--lighting-batch` y apertura de copia |

**Revisión ARCH-013/014. COMPLIANT en reparto de responsabilidades** para el árbol local con cambios. Se revisó la entrada de producción además del diagnóstico. El contrato de [Vortex](../../../VortexEngine/docs/architecture-contract.md), ARCH-022 y la comprobación de variante ARCH-023 rigen esta integración. No se encontró una especificación ARCH-024 en el checkout elegido. Los binarios del editor, del proveedor y del juego requieren cabeceras compatibles. El pin publicado por sí solo carece de estos cambios locales.

El menú, preferencias WOE5, argumentos y sesión siguen propagando el ajuste existente. La ruta de [preparación](../../src/render/level_renderer.cpp) enlaza `GridResources::lighting`, `withCells` y `withRadiance` sólo en dibujo Vortex sin infrarrojos ni exposición de ensayo. CPU y GPU comparten la escena preparada. Al volver a Original se conserva la referencia, incluidos los efectos de combate. No se modifica la simulación. Ni sonar ni llamadas de visibilidad consumen el campo nuevo como entrada de juego.

[El adaptador](../../src/render/lighting/scene.cpp) aporta caras, orientación, estados de panel y luces. Las texturas de la puerta usan B→A, incluida la máscara, y las altas bandas mantienen su altura. Las poses se convierten de Q16 a celdas. La cámara del editor usa 64 unidades por celda en estos documentos, el mismo signo Y y un giro de 4096 unidades por vuelta. El proveedor permite reencontrar una luz aunque cambie la lista de visibles. El perfil se enlaza al crear la escena del nivel. Su base independiente evita influir en el RNG al restaurar. Un perfil inválido deja la configuración nativa. El juego carece de dependencia de la interfaz del editor.

## Modelo de imagen

Se conservan los [datos DOS documentados](overview.md). El [adaptador de ambiente](../../src/render/lighting/environment.cpp) mide las traducciones VGA de los índices 28–254 con pesos RGB 0,2126 / 0,7152 / 0,0722. Para cada selector mezcla respuestas en escalas proyectadas 40 y 127 con pesos 0,45 y 0,55, normalizadas entre filas 15 y 0. No se interpolan identificadores. Se calibra el color del recinto con `0,503 + 0,87 × perfil`. El nivel 004 concentra 11 083 celdas activas en el selector 11. Se reduce su respuesta ambiental exterior al 61 % a cielo completamente abierto y se usa un cielo azul más tenue. La modulación parcial sigue la exposición de cada celda. Esto conserva la noche sin cambiar sus salas cerradas.

Para el mundo ordinario Vortex se suministra el selector de referencia 2 como función de profundidad, conservando selectores explícitos. El atributo A0 real llega por el ambiente y los proyectiles por la [iluminación de combate](combat.md). Así la tabla DOS espacial no se suma por segunda vez a su reconstrucción. El campo de Vortex comparte pesos entre celdas conectadas, evalúa el cielo, la oclusión y un rebote limitado. El motor interpola en coordenadas mundiales y de receptor. La [respuesta indexada](../../../VortexEngine/docs/lighting.md#continuity-at-shared-edges) tiene unidad 128 y puede oscurecer. Los emisivos conservan índices fuente. Las texturas siguen sin filtrado. El arma usa la muestra espacial sobre sus piezas, el HUD queda fuera. Los actores reciben tres anclas verticales salvo las excepciones autoiluminadas. No se sintetizan trayectorias entre ticks.

| Ruta | Muestreo y composición | Coste dominante |
|---|---|---|
| LightingShowcase, Nadir6, Medulla9 | Editor y Perspective, quads y UV de receptor independientes, bilineal por fragmento. Las demostraciones tienen su propia escala y materiales. | Campo y rasterizado de triángulos |
| Editor importado | Perspective, 16 unidades por intervalo equivalen a 0,25 celdas en lote. Color de material multiplicado por ganancia. | Conversión y sondeo de malla editable |
| Original | Columnas y planos tabulados, selector y paleta por distancia | Preparación y resolución de índices |
| VDL-002 | Campo a 0,25, más base DOS por celda y ganancia aditiva | Tramos y composición |
| VDL-003 | Mismo paso, anclas de pared a cuartos y cortes de planos en ejes de sonda, exposición optativa | Más extremos de tramos y respuesta de paleta |

La vista normal del editor suele ser más oscura. Su multiplicación de albedo tiene unidad 255. No reproduce la tabla DOS ni la respuesta del port. El cielo del editor puede verse como fondo plano. Algunas aristas editables compiten por un acabado. El proveedor mantiene las entradas completas. Debe compararse la capa de ganancia antes de juzgar la equivalencia del color final. Véanse [perfiles y unidades](profiles.md).

## Medición y límites

`woe_lighting continuity` vuelca los vértices y 25 muestras RGB por cara fija. En cada pareja coplanar orientada se evalúan ambos límites en 1/8, 3/8, 5/8 y 7/8 del borde, junto con el gradiente a 1/64 hacia dentro. El salto registrado es el máximo absoluto por canal en los cuatro puntos. El gráfico central usa otro corte, señalado aparte. Se admite un código de redondeo. La selección de control usa suelo y techo en una vecindad 4×4 sin A4 ni paneles, definida antes de ver los resultados. El conjunto amplio incluye caras inalcanzables y fronteras físicas. Las muestras son anteriores a la composición y a cualquier textura.

| Superficie | Uniones | Saltos >1 VDL-002 | Saltos >1 VDL-003 |
|---|---:|---:|---:|
| Suelo | 166661 | 39717 | 3807 |
| Techo | 166661 | 39513 | 3832 |
| Pared | 36662 | 4330 | 235 |
| Banda | 24882 | 5663 | 3560 |
| Conjunto | 394866 | 89223 | 11434 |
| Subconjunto despejado | 135104 | 4171 | 0 |

El máximo despejado pasó de 24 a 1. La junta 35657/35937 de 000 pasó de 32 a 0. En 005 el máximo de banda 25910/25609 subió de 84 a 176. En el estado inicial de [paredes](../../src/render/walls/primary_walls.cpp) la cara 25910 está tras la celda sólida (103,86), A4=3, rodeada por las bandas 25915–25917. No se fuerza continuidad a través de ese obstáculo. Falta clasificar individualmente los demás bordes. Un cambio de material, selector explícito, oclusión o profundidad puede seguir siendo visible. El control de un pasillo del motor desplaza la luz en pasos de 1/64. La variación máxima en su control es 2, con desfase de pico de hasta 0,159375 celdas. Una interpolación continua no garantiza que el máximo deje de coincidir con una sonda.

## Reproducción local

Desde la raíz del port, usa un directorio nuevo. Compila el motor y sus ejemplos instalados, genera el proveedor, instala en un prefijo privado y configura el editor contra ese paquete. La referencia anterior debe venir de los árboles conservados antes de editar. Para crear `before` se usa el volcado de `continuity` con los accesores de observación de los receptores y el mapa sobre esos árboles. El ejecutable de observación congelado se conserva bajo `build/vdl3/before`. Los directorios de los lotes deben estar libres. Los scripts de diagnóstico necesitan Pillow sólo fuera de la aplicación.

```sh
d=build/vdl3
cmake -S . -B "$d" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DFETCHCONTENT_SOURCE_DIR_VORTEX="$PWD/../VortexEngine" -DVORTEX_ENABLE_FM=ON -DVORTEX_ENABLE_GPU=ON
cmake --build "$d" --target WrathOfEarthRE woe_source_binding woe_lighting lighting_sequence_test lighting_benchmark video_benchmark
SDL_GPU_DRIVER=metal "$d/lighting_sequence_test" original gpu "$d/seq"
python3 tools/lighting_compare.py "$d/woe_lighting" original build/lighting-review "$d/gallery" --previous build/vdl2/gallery --sequences build/vdl2/seq "$d/seq"
for n in $(seq 0 11); do
  "$d/woe_lighting" continuity original "$n" "$d/after/n$n"
done
python3 tools/lighting_surface.py build/lighting-review "$d/before" "$d/after" "$d/diagnostics" --tools "$d/before/survey" "$d/woe_lighting" --data original --gallery "$d/gallery"
python3 tools/lighting_editor.py "$d/editor/VortexEditor" original "$d/gallery" "$d/editor-cpu"
SDL_GPU_DRIVER=metal python3 tools/lighting_editor.py "$d/editor/VortexEditor" original "$d/gallery" "$d/editor-metal" --gpu --compare "$d/editor-cpu"
python3 tools/lighting_gallery.py "$d"
```

El anexo consume además las capturas locales de las demos, el intercambio y las trazas de `lighting_benchmark`. Para las nueve secuencias 7, 8, 9, 10, 12, 14, 18, 19 y 20 guarda 40 muestras por variante con `WOE_LIGHTING_DUMP="$PWD/$d/final/s-10-step" "$d/lighting_benchmark" original gpu vortex 320 240 40 10`, sustituyendo el caso en ambos sitios. Usa `neutral` para Original y `ref` para la revisión congelada con la misma instrumentación. No actives el volcado al medir tiempos. La traza de entrada se aproxima a una apertura. No demuestra el cruce al exterior por sí sola. La galería adicional requiere estos artefactos. Las imágenes y los documentos con recursos son locales.

La [validación](validation.md) cubre el procedimiento de comparación y los límites de plataforma. Las cifras de rendimiento se conservan en [rendimiento](performance.md).
