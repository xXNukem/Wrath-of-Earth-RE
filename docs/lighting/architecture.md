# Integración de iluminación indexada

[VDL-003](continuous.md) actualiza el muestreo, la exposición y las anclas de pared descritas en esta referencia de VDL-002. Se mantiene la propiedad de la escena. El [intercambio de perfiles](profiles.md) opera antes de publicar la luz.

## Propiedad y recorrido en VDL-002

Autorrevisión ARCH-013 y ARCH-014 sobre WoE `d658334e1b6fd851b2de802be4d231c165565e5e` y Vortex `8187cc4ca2d693218f3295fef9828bfec593eb6f`, ambos con los cambios locales de VDL. El checkout seleccionado coincide con el pin base. [CMake](../../cmake/Vortex.cmake) comprueba la extensión local `indexed_radiance.h`. El pin base por sí solo carece de ella. La [revisión de arquitectura](../integration/implementation.md#architecture-review) remite al contrato del motor.

El campo de Vortex ya resolvía oclusión, potencia, color, dependencias y trabajo paralelo. Una conversión con `Field::slice` perdería la altura de la superficie y el color. El punto que faltaba era llevar el RGB a los intervalos indexados conservando la traducción DOS y la paleta tardía. Se amplió el propietario existente de cada etapa, sin cambiar la proyección ni añadir otro recorrido de rayos en WoE.

| Ruta | Ejecución y vida útil | Evidencia |
|---|---|---|
| Entrada, cambio de vídeo, retorno a CPU | [Video::attach y apply](../../src/app/video.cpp) conectan la preferencia al renderer. Al cambiar únicamente iluminación se descarta la imagen retenida y se conservan nivel, lente, dispositivo y simulación. | `video_runtime`, `video_runtime_metal`, `front_end` |
| Vista CPU y GPU | [LevelRenderer](../../src/render/level_renderer.cpp) prepara materiales, exposición DOS y `IndexedGridFrame` una sola vez por vista. La vista de dibujo puede añadir `IndexedLighting::withRadiance`. `prepare_targets` y sonar siguen con sus consultas de referencia. | `dynamic_lighting`, `dynamic_lighting_gpu`, `modern_video` |
| Datos espaciales | [Scene](../../src/render/lighting/scene.cpp) adapta celdas y materiales. Comparte [forma y caras](../../src/render/world_faces.h) con LevelSource, `visitCellBoundary`, `panel_cell`, `panel_slot` y `sampleOpeningImage` con los correspondientes propietarios. Los índices de caras enlazan el campo con coordenadas de superficie. | Auditoría, sustitución de materiales y puerta 50 |
| Transporte | `lighting::Field::update` prepara el mapa 3D con `RenderWorkers`. `Map::radiance` interpola en cada receptor. La vista toma prestado el campo hasta acabar la composición síncrona. `Field::visible` se usa para la revisión y las pruebas. | `vortex_light_field`, cliente instalado de ejemplo |
| Composición | Las paredes interpolan dos tramos, los planos se dividen en celdas con obstáculos internos y los paneles usan muestras por columna. El motor calcula la respuesta vertical de los objetos en su posición real. CPU y GPU comparten la preparación. | [Contrato RGB](../../../VortexEngine/docs/lighting.md#rgb-on-indexed-receivers) |
| Exclusiones | Original, infrarrojo, vistas sin sombrear y ensayo con exposición explícita no enlazan el campo. Panorama, casco, mapa, textos y páginas completas conservan su propio tratamiento. Las manos y el cuerpo del arma reciben ganancia independiente. | `combat_lighting_cpu_dos`, `combat_lighting_metal`, `lighting_sequence_gpu` |
| Reemplazo | `prepare_level` descarta la caché antes de sustituir banco y nivel. El backend conserva la propiedad de atlas, buffers y dispositivo. La vuelta a Original deja en reposo la caché del nivel hasta reactivación o descarga. | `level_transition_lifetime`, `level_transition_lifetime_metal`, doce instalaciones consecutivas |

**COMPLIANT** para la propiedad de estas rutas y la extensión ordinaria. La prueba independiente del cliente instalado es distinta de una revisión por otro agente. La ejecución nativa de Windows sigue sin verificarse.

## Orden e invalidación

1. El modo Original mantiene `GridResources::lighting`. Si el ensayo aporta una exposición, `scene_light` devuelve directamente `16+(255-muestra)*15/255`. VDL nunca publica una exposición de ensayo. El ambiente adicional del campo es cero. Los cuadros de combate y los efectos del DAC se resuelven antes de añadir la luz incidente.
2. El nivel comunica revisiones visuales sólo tras completar el evento. Cambios de A0 actualizan la respuesta de las fuentes afectadas. A3, las caras y los objetos renuevan asociaciones. Una nueva máscara de pared cambia la revisión fija. Las ediciones de ensayo y los parches de texeles reconstruyen el atlas. Las variaciones ordinarias de potencia aprovechan la visibilidad ya calculada.
3. Los paneles se consultan por material y fase, incluso fuera de cámara. Las dos caras conservan su identidad durante el viaje. Una hoja retraída usa una máscara transparente. Las poses parciales usan la misma separación de columnas que la imagen. Se publica la parte móvil cuando cambia algún panel. El motor localiza las dependencias afectadas en el campo. Los decorados animados leen sólo la fase que la simulación ya eligió.
4. Una celda mide una unidad de ancho y de alto. La separación de sondas es 0,25. El mapa se interpola dentro de la cara. La intensidad sigue la atenuación del emisor al receptor. La contribución se combina por canal tras la paleta. Se conserva la única atenuación DOS desde el observador. Ninguna decisión de IA, daño, colisión, cronología o grabación depende del color.

## Límites de la aproximación

- Las fuentes de luminarias son puntuales. Los huecos usan rectángulos orientados. Las sondas de los planos no resuelven huecos arbitrariamente estrechos. Las puertas se representan por sus dos caras y la máscara de la hoja actual.
- Los objetos se anclan en XY y se evalúan a tres alturas. Los billboards no proyectan sombra. La posición del arma y del cañón es aproximada.
- Un cambio de asociación de material puede volver a examinar las caras y los decorados del nivel. Los cambios ordinarios de fase consultan únicamente las animaciones registradas, los selectores programados y el estado de los paneles. Un cambio en una hoja reconstruye el grupo móvil y reutiliza las dependencias espaciales compatibles. La [medición](performance.md) separa estos costes del primer cálculo.

## Integración VDL-002

La [matriz previa](reuse.md) explica la selección de APIs. La aplicación pone el mismo ajuste en `PlayLevel` antes de restaurar una sesión y al conectar o reconfigurar vídeo. `LevelRenderer` construye la escena a demanda durante el dibujo. La selección de blancos y el sonar no necesitan VDL. Al desactivar se conserva la escena para poder volver a usarla. La selección de Original en un nivel nuevo evita crear el campo. Una sustitución de nivel destruye las referencias anteriores y configura la nueva captura de eventos.

### Calibración del ambiente

[environment.cpp](../../src/render/lighting/environment.cpp) mide la media ponderada de los canales de los índices 28–254 traducidos por cada tabla, con coeficientes 0,2126 / 0,7152 / 0,0722. En la edición de referencia los extremos miden 94,60 y 4,85 sobre 255. Para cada selector se consulta la tabla de pared a profundidad de referencia 40 y se normaliza entre esos extremos. Es una medida sobre los valores de presentación VGA expandidos. Un selector por sí solo no expresa energía lineal.

El muestreo de A0 usa `ambient_light`, sin la huella de proyectiles. Esa huella sigue en `scene_light` para el sombreado DOS. La contribución RGB de combate se origina en los eventos reales, sin volver a traducir la huella en emisores. Los programas animados se vuelven a consultar al preparar la imagen. Se mantienen los selectores térmicos, el cambio de DAC y los destellos de daño del juego. `apply_trial` puede imponer otra exposición completa. Ese ensayo queda excluido.

### Exterior, huecos y materiales

El juego publica una `Environment::Cell` por posición. Sólo los receptores con suelo se habilitan. Un A2 vacío en una celda sin retranqueo y conectado a otro cielo vale 1. Un hueco aislado vale 0,33. En cubiertas perforadas reconocidas por LIB se usa la fracción de índices cero. La transparencia para los rayos del techo se toma de la imagen con el orden de plano, distinto de las columnas de pared. Las bandas altas quedan expuestas sobre las aperturas. Los panoramas negros de 001, 006 y 009 no aportan luz de cielo. Los perfiles de incidencia están en `climates`. Se utiliza el sesgo difuso por normal de Vortex y el color del panorama, sin fuente solar añadida.

En el límite entre cielo y cubierta se presenta una fuente rectangular orientada hacia el interior, a altura 0,59 y a 0,19 del borde exterior. Mide 0,78 por 0,65. Las franjas con cielo a ambos lados usan 1,8 celdas y potencia 0,47 por lado frente a 2,52 y 1,03 en los demás huecos. Las vistas pintadas LIB 871–873 de 005 y 007 se modelan aparte con 0,78 por 0,4 y radio 2,9. Son ventanas simuladas. El inventario no demuestra que esas imágenes sean portales transitables.

Vortex integra luz directa con atenuación, visibilidad y ganancia por canal. En su malla ambiental, tres rayos por conexión muestrean la apertura de la hoja. La accesibilidad atenúa el ambiente con factor de oclusión 0,54. Un intercambio difuso con coeficiente 0,24 usa el color medio del suelo y un término neutro de 0,22 como aproximación de reflectancia. El rebote incluye ambiente y cielo. Las lámparas y proyectiles usan luz directa. El motor evita realimentación y limita el intercambio a vecinos conectados. Una incidencia diagonal o una rendija más fina que los rayos de prueba puede resultar aproximada.

La mezcla en el campo consume el margen libre de cada canal. Tras la traducción DOS y la paleta se aplica la curva entera documentada en [Vortex](../../../VortexEngine/docs/lighting.md#rgb-on-indexed-receivers). Las ganancias son RGB normalizadas. No se presupone fotometría lineal ni se añade una segunda atenuación por distancia a cámara. La máscara emisiva recupera sólo los índices autorizados. Las superficies conservan su clave de transparencia. La [respuesta de combate](combat.md) comparte este recorrido.

### Trabajo por actualización

Las luces fijas, las asociaciones revisables y los vuelos tienen identidades independientes. La cámara no cambia la revisión del campo. Se separan movimiento de máscara, energía y geometría. El motor conserva las asociaciones de caras estables y vuelve a trazar las que alcanza un cambio. En la ruta de puertas se actualiza el lote móvil. En A0 se vuelve a leer la malla de ambiente cuando cambia su revisión. Un cambio de material puede revisar todas las asociaciones. No se promete coste constante. Las señales de los guiones se publican desde los mismos escritores de atributos. Los receptores y el atlas prestado permanecen inmutables hasta que terminan los trabajadores.
