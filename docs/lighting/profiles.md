# Perfiles de autoría de iluminación

Implementación del port para VDL-003. La extracción de materiales y selectores utiliza los recursos de la [edición de referencia](overview.md). El perfil es opcional, de uso local y compatible con el contrato [LightingSnapshot de Vortex](../../../VortexEngine/docs/lighting-profiles.md). Se puede jugar sin tener el editor instalado.

## Exportar y probar una edición

Configura el editor con `VORTEX_EDITOR_PROVIDER_CONFIG` apuntando al descriptor `woe_source-Release.cmake` generado por el objetivo `woe_source_binding`. El paquete instalado de Vortex y el proveedor deben compartir huella de fuentes, opciones y arquitectura. En los ejemplos se ejecutan los binarios desde la raíz de Wrath of Earth RE. Define `editor` con la ruta del ejecutable del editor.

```sh
"$editor" --game woe_source "$PWD/original" 1
```

El primer nivel se elige con el número 1 en la interfaz de lanzamiento del editor. Su ordinal de proveedor es 0. En una copia del documento, selecciona una luminaria, edita su radio o color y añade una luz libre si lo deseas. Guarda el documento editable localmente y exporta las diferencias a `build/prueba.vlight`. El archivo de intercambio contiene únicamente parámetros y etiquetas. Los documentos completos y sus texturas deben permanecer en un directorio local excluido de Git.

```sh
game=build/vdl3/WrathOfEarthRE.app/Contents/MacOS/WrathOfEarthRE
"$game" --lighting vortex --lighting-profile "$PWD/build/prueba.vlight" --pose vdl-author
"$game" --lighting original --lighting-profile "$PWD/build/prueba.vlight" --pose vdl-author
"$game" --lighting vortex --pose vdl-author
```

Añade `--gpu` para pedir el backend gráfico. La cámara de diagnóstico `vdl-author` mira hacia la hoguera del nivel 000, con X 25,5, Y 122,5, altura 0,5 y rumbo 2048 de 4096. Se puede omitir la pose para ir al menú. Al alternar la iluminación en vídeo se utiliza el perfil indicado al arrancar. Para aplicar cambios posteriores en el archivo, vuelve a arrancar. Al omitir el argumento se recupera la configuración integrada.

## Contrato de integración

| Etapa | Implementación | Responsabilidad |
|---|---|---|
| Lectura | [woe_source](../../src/integration/level_source.cpp) | `LevelAssets::load` y la conversión existente de geometría, imágenes y objetos proporcionan un estado inicial. `vdl::Scene::publish` construye la misma lista nativa de emisores, paneles y celdas que usa el juego. |
| Intercambio | [Adaptador](../../src/render/lighting/profile.cpp) | El motor valida la identidad y los cambios, serializa y publica el archivo. El port asocia los cambios a los recursos y estados del juego. |
| Lanzamiento | [Argumentos](../../src/app/launch.cpp) y [campaña](../../src/app/main.cpp) | Se conserva una ruta UTF-8 fuera de preferencias y partidas. `--lighting-profile` por sí solo conserva el modo seleccionado. Original permanece como valor inicial. |
| Ejecución | [Scene](../../src/render/lighting/scene.cpp) | La escena Vortex solicita los cambios al activarse por primera vez. Todas las fuentes pasan por `lighting::Field::update`. Las rutas de CPU y GPU reciben la misma radiancia indexada. La evaluación temporal, la oclusión, la interpolación y la composición siguen en Vortex. |

Un punto XY del proveedor equivale a la posición nativa dividida por 65536. Una unidad es el lado de una celda. La pared normal mide una unidad de altura y la banda superior añade 0,25. El rumbo de la cámara se calcula con la dirección de las tablas originales y `atan2(dy,dx)`. La instantánea conserva los ejes XY nativos. El editor convierte distancias, posición, alturas, radios y alcance de materiales a su escala y revierte esa conversión al exportar. Los ángulos se expresan en radianes y las curvas en segundos del reloj local.

Los tres identificadores de compatibilidad son `woe_source`, el ordinal decimal y `VDL3-` seguido de una huella FNV-1a de 64 bits de las texturas residentes y los sprites del nivel. Se comprueba la presencia de cada ranura antes de recorrer los índices. La huella detecta cambios de esos bancos. No certifica la integridad del ejecutable ni detecta por sí sola todas las alteraciones de un mapa. Si cambian las reglas de asociación o los valores artísticos de base, hay que cambiar el prefijo.

Cada identificación de luminaria contiene `(ordinal + 1) << 48`, la inicial de la familia desplazada 32 bits y el ordinal de la instancia. Las etiquetas incluyen familia, tipo, instancia, recurso y, cuando procede, animación o selector. Se reservan los identificadores del intervalo `[2^48, 2^59)` para las asociaciones nativas y los de `2^60` en adelante para el motor y los eventos. Las adiciones del editor empiezan en `2^59`.

Las imágenes del proveedor llevan las máscaras de emisión de techos, paredes y decorados en el mismo orden que sus texeles. Hay tres materiales editables por ranura residente, en orden suelo, techo y pared. Los paneles texturados usan la misma ranura de pared. Las máscaras de píxeles identifican detalles encendidos y respetan la transparencia. Las respuestas de material `self` y `emission` tienen alcance de superficie completa. Usar emisión de material además de la luminaria ya asociada puede añadir energía dos veces. Las bandas, el panorama y los sprites carecen de sustitución de respuesta por material en este adaptador. Las luces de decorados sí admiten edición individual.

## Ciclo de vida y límites

Con un perfil explícito, el primer uso de VDL en cada escena reconstruye una vez el estado inicial en una sesión aislada para calcular cambios respecto de los valores del proveedor. Esto añade una lectura de recursos durante la activación del perfil. Evita fijar la intensidad de un fotograma animado o la posición de una puerta en el instante de cargar la partida. Se conservan sólo las ediciones validadas y las fuentes libres. No hay lecturas de archivos por fotograma. La misma ruta se comprueba de nuevo en el siguiente nivel. Sin perfil se evita este trabajo. Original y la visión infrarroja omiten la aplicación de VDL.

Una edición de posición desplaza el emisor respecto de su anclaje nativo. Una edición de potencia escala su intensidad nativa. Si el recurso inicial está apagado y su intensidad vale cero se conserva el control del juego hasta el encendido. Los cambios de fotograma o selector, desapariciones de fuentes y desplazamientos de puertas siguen dependiendo del estado real. Las fuentes libres pueden usar el reloj de proyectiles, incluso sin combate activo. El color global del cielo y las luces rectangulares de las aperturas se editan por separado.

Un archivo ausente, incompatible o malformado produce un diagnóstico en la salida de errores y se usa la base del nivel. Si el campo rechaza el coste o la geometría de un ajuste, se descarta la edición y se reconstruye la escena nativa. El archivo no modifica los recursos, la exposición temporal de ensayos ni la secuencia de simulación. La instantánea publica los estados iniciales. Los scripts y los eventos futuros de combate pertenecen a la partida.

## Comprobaciones

```sh
cmake --build build/vdl3 --target lighting_profile_test woe_levels
ctest --test-dir build/vdl3 -R '^(lighting_profile|woe_world|woe_catalog)$' --output-on-failure
```

[lighting_profile](../../tests/lighting_profile.cpp) compara la geometría, el color, la intensidad y el identificador de cada luz publicada con los del renderer al iniciar el guion en los doce niveles. El recuento en orden de ordinal es 589, 164, 1016, 237, 183, 845, 205, 336, 555, 68, 274 y 542. Incluye las aperturas y ventanas. Se comprueban además cambios de material de suelo, un alta temporal que expira, la iluminación del arma, la alternancia con Original, la restauración de la base ante errores y una edición de color tras avanzar la animación real. El programa de inspección de Vortex aporta la prueba independiente `independent_lighting_profile`.

## Caso de autoría comprobado

Se exportó desde el editor un cambio de la hoguera `281831458996238` a RGB `(0.05, 0.30, 1)` y radio 3,5 junto a una fuente libre en `(24.9, 122.65, 0.6)` con RGB `(0.2, 1, 0.45)`, potencia 1,5 y radio 2,5. En la aplicación Release del 21 de diciembre de 2026 se ejecutaron 12 capturas mediante `--pose vdl-author --world-only --smoke-test --capture`, con y sin `--gpu`. Cada modo se ejecutó primero sin perfil, luego con el archivo y finalmente sin él, en procesos distintos con preferencias aisladas.

* A 256 × 164, el perfil cambió 38 549 de 41 984 píxeles de Vortex y el error absoluto medio por canal RGB fue 33,38 sobre 255. CPU y Metal produjeron archivos idénticos en cada combinación. Las tres capturas de Original coincidieron, al igual que las dos de Vortex sin archivo.
* En la hoja final se inspeccionaron ocho de esas capturas y catorce vistas del editor. La influencia verde añadida alcanza suelo, techo y paredes en ambos programas. El editor mostró una escena más oscura y coloreó el fuego más intensamente. Su captura de 256 × 164 emplea Perspective y la del juego utiliza tablas, paleta y máscaras indexadas. La posición y dirección son comparables. Esta comprobación no establece equivalencia de píxeles entre programas ni mide la imagen posterior al escalado del sistema operativo.
* El ensayo nativo con `--vortex-play` conserva su contrato de exposición. Para verificar un perfil RGB se usa la aplicación con `--lighting-profile` en la línea de comandos.
