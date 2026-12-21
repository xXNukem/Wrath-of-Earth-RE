# WOE-MODERN-001C · Español de España

En el menú principal o en pausa, abre **Opciones → Idioma**. Si la interfaz está en inglés, entra en **Game Options → Language**. Selecciona **Español** o **English** y confirma. Cambiar a español activa los subtítulos y cambiar a inglés los desactiva. Puedes cambiar esa opción por separado. Sal de Opciones para guardar la elección. Los textos propios de la escena siguen visibles aunque desactives la banda de subtítulos.

El arranque normal consulta la primera lengua de SDL. El código `es` selecciona español en cualquier región. Las [preferencias WOE5](../systems/menus.md#preferencias-nativas) tienen prioridad. Los diagnósticos directos siguen en inglés para reproducir los resultados de DOS. La partida conserva su nombre y su diario de eventos al cambiar de idioma.

## Inventario comprobado

Se utilizó la [edición DOS de referencia](../original/file-inventory.md) identificada por los SHA-256 de WOE.EXE, WOE.RSC y WOE.LIB. Los registros repetidos y los mensajes compuestos cuentan como campos de origen. Se contrastan con **226 entradas distintas** del [catálogo](../../src/localization/spanish.inc).

| Procedencia | Campos localizados | Identificación |
|---|---:|---|
| Guiones, informes, objetivos, conversaciones y avisos | 87 | L, nivel y ordinal en decimal |
| Nombres de mapas y lugares | 12 + 41 | M, nivel y ordinal. El 0 es el título |
| Objetos y avisos de recogida | 77 + 77 | I, identificador del primer objeto con ese nombre |
| Guía ilustrada | 16 | G, ordinal 0–15 |
| Modos, sistemas, visor, armamento y avisos de equipo | 62 | 0x seguido del desplazamiento en FS |
| **Total** | **372 de 372** | **100 % del inventario de campos comprobado** |

Los doce directorios de guion de 000 a 00B aportan respectivamente 16, 25, 5, 13, 3, 4, 9, 5, 0, 1, 6 y 0 registros. Los dos niveles sin registros propios tienen títulos de mapa. Se mantienen fechas, coordenadas, cantidades, nombres y códigos de acceso del original, incluidas las coordenadas poco habituales de DC. Se conservan los números, letras de acceso, ejes y abreviaturas válidas en ambos idiomas.

La [interfaz del port](../../src/localization/interface.cpp) tiene 282 pares de texto, incluidos nombres de teclas SDL. La auditoría estática encuentra 67 etiquetas de menús y errores, todas cubiertas. Se prueban las 52 filas de CLASSIC y las 77 de MODERN y sus combinaciones con nombres de teclas. Los prefijos de selección numérica, teclado numérico e idiomas de teclado conservan los parámetros. Estas cifras, los textos gráficos y las 100 voces se comprueban por separado para evitar sumar las mismas frases varias veces.

### Evidencia y correspondencias

- WOE.EXE usa la base de archivo F9C0h para FS. Las tablas de modos y sistemas comienzan en FS:5011 y FS:532B. Las 16 filas de guía ocupan ocho bytes cada una desde FS:0571. El último u16 de cada fila apunta al texto terminado en FFh. El primer salto separa título y cuerpo. Los iconos de inventario se seleccionan desde FS:52B9.
- N_SETUP.DRV en WOE.RSC contiene los descriptores de seis bytes en E5CDh y los nombres en E79Bh. [ItemCatalog](../../src/resources/item_catalog.cpp) sigue leyendo los mismos índices y efectos. El prefijo común de diez glifos permite construir el aviso con el nombre localizado.
- El u16 little endian de +16h en el flujo de guion señala el directorio de textos. Cada entrada apunta a dos bytes de cabecera seguidos de glifos hasta FFh. Se correlacionaron los operandos de 15h, 1Ah y 37h con las [llamadas de voz](../systems/audio.md#guiones) y se escucharon las 100 grabaciones de la instalación local. AN y AL corresponden a las páginas de 000, EB y EC a las de 004. La asociación de contenido no demuestra que se alcancen todas las llamadas jugando.
- [Captions](../../src/localization/captions.cpp) aporta los avisos del traje 00–13. Otros 80 textos de guion y seis de equipo identifican sus SPC con dos caracteres. Las voces 22–27 corresponden, por orden, a agotamiento de ECM, batería insuficiente, activación de ECM, activación del lanzador, mina armada y destrucción de ECM. Para el inglés opcional se recuperan los diálogos de los recursos de nivel y se conservan las frases breves de aviso.
- Las inscripciones integradas se componen en memoria. H1.PCX muestra las teclas de la guía, la brújula de N_SETUP.DRV en 5CDBh marca el oeste con O y la pieza 39 conserva el emisor y código del pase. [Art](../../src/localization/art.cpp) actualiza las etiquetas móviles y avisos de A9 sobre una copia de cada fotograma. ENDGAME.BIN recibe 14 líneas narrativas y CREDITS.BIN nueve rótulos de funciones. Se conservan los nombres, logotipos, créditos personales, el título y las dos firmas de arranque. La imagen de derrota DE no aporta prosa que traducir.

## Glosario de campaña

| Grupo | Criterio en español |
|---|---|
| Lugares y personajes | Thermadax, Aragon, Resyk, UDC, comandante Kreigson. Se traduce la función de cada instalación |
| Personal y criaturas | Colono, jefe de operaciones, centinela, droide minero, subyugador, irradiado. Se conservan Mentor, Mentor-2, Chephadact y los modelos Chephalite |
| Traje | Exploración, ataque, armamento, inventario, sistemas del traje, automapa, ahorro de energía, infrarrojos, escudos, soporte vital |
| Objetos y señales | Localizador personal (PTU), sistemas ECM, tarjeta de seguridad, artefacto alienígena, barra de control, bomba sísmica, sepiolita |
| Armamento | Condensador atmosférico, cañón iónico, cañón iónico rápido, cañón de plasma guiado, misil de suelta previa, misil de corto alcance y ojiva múltiple inteligente |
| Progresión | Campo de fuerza, estación de transmisión de energía, hangar de lanzaderas, teletransporte y planta transmisora |

## Composición y ciclo de vida

- [Catalog](../../src/localization/catalog.cpp) mantiene el texto UTF-8 fuera de las reglas. Las claves de presentación usan FNV-1a de 64 bits sobre los glifos originales, normalizando el salto 2Ch a FEh como hace HudSession. Una ausencia devuelve el flujo inglés intacto. Los duplicados en el índice provocan error. El idioma nunca entra en los operandos del guion, el identificador de objeto, los tiempos, los eventos guardados ni el estado aleatorio.
- [Font](../../src/localization/font.h) adapta los bancos de N_SETUP.DRV de cinco filas (DE63h, anchos E1D3h) y nueve filas (0555h, anchos 1971h). La fuente tiene una sola caja. Ambas grafías UTF-8 de ÁÉÍÓÚÑÜ seleccionan la misma letra original con trazos suplementarios de píxel. ¿ y ¡ reutilizan la tinta del signo invertido. Se conservan el espaciado y los controles FCh–FFh. Se ajustan los saltos por ancho medido y solo se comprime una etiqueta de menú si rebasa su botón.
- [Menu](../../src/app/menu.cpp) aplica la preferencia al casco. El cambio invalida los rótulos y la página retenida sin reiniciar retratos ni la sesión. [DemoGuide](../../src/app/demo.cpp) revela una fracción del texto traducido según el cursor original, que sigue determinando sonido y duración. [CampaignPresentation](../../src/app/campaign_presentation.cpp) mantiene el consumo de filas y las paletas de los originales.
- [GameAudio](../../src/app/game_audio.cpp) publica la clave de la voz realmente aceptada al preparar cada bloque de 400 muestras. Un entero atómico sin bloqueo comunica la clave al hilo de presentación. No hay traducción ni composición en el callback. [Helmet](../../src/render/helmet.cpp) evita repetir una frase que ya está visible en la página o en la radio. Si se salta una página y sigue sonando la voz, muestra el subtítulo hasta la sustitución o finalización de la SPC. La sincronización tiene la granularidad del bloque y del fotograma, con la latencia de salida del dispositivo. No hay marcas por palabra.
- La banda habitual mide hasta 248 píxeles lógicos. En F3–F6 se utiliza el espacio inferior entre indicadores y retrato, con 136 píxeles de texto. CPU y Metal consumen la misma capa. En la revisión de las rutas ARCH-013 y ARCH-014 se siguió el arranque hasta la composición y el cierre. Vortex conserva `GlyphRun`, `BitmapGlyph`, `GlyphMarks`, `TextCanvas`, `TextReveal`, las superficies y la composición de capas. El port aporta bancos, posición, terminología y tiempos de juego. No hubo cambios de motor, licencias externas ni dependencias de Extremis.

## Verificación y límites

Con los archivos de referencia, ejecutar [localization](../../tests/localization.cpp) y [localization_audit](../../tests/localization_audit.py) desde la compilación configurada.

```sh
ctest --test-dir build/modern/release -R '^localization(_audit)?$' --output-on-failure
```

La primera prueba recorre los directorios de los doce niveles y los recursos reales. Comprueba correspondencias, identificadores, duplicados, glifos, límites, las dos bandas de subtítulos en ambos idiomas, los perfiles de entrada y la migración de preferencias. Compara los tiempos y eventos de las 16 fichas en ambos idiomas y verifica sustitución, exclusión y fin de voz. La segunda contrasta etiquetas y marcadores de la interfaz. La referencia previa tenía 96 pruebas en Release. La compilación localizada superó las 98, incluidas las comparaciones DOS en inglés. También pasaron seis pruebas focalizadas en Debug con ASan y UBSan y las mismas seis en Release CPU sin FM. Se ejecutó clang-tidy sobre las 17 unidades C++ afectadas. Los avisos visibles procedían de las cabeceras externas de SDL3. La revisión de integración fue propia.

La comparación local a 1920×1200 disponibles y escritorio lógico de 1440×900 dio 408 pares CPU/Metal idénticos. Incluye los siete modos y la banda de voz con las escalas ofrecidas hasta MAX en 4:3, 16:9, 21:9 y AUTO, con y sin marco. A 2× se añadieron los siete avisos de modo y ocho grupos de inventario. En el arranque normal con Metal y CoreAudio se comprobó la primera selección en español, el salto durante la voz, el cambio de idioma en pausa y la carga de una ranura tras reiniciar con una lengua de sistema distinta.

Las capturas de composición de cada registro de guion con retrato fijo y los grupos de inventario son entradas controladas. La auditoría no equivale a una partida completa, ni certifica inscripciones ambientales diminutas en todas las texturas o cualquier combinación posible de dispositivos. Quedan fuera las utilidades DOS independientes, el manual externo HELP.EXE, publicidad ajena al flujo nativo y las trazas de diagnóstico.

La traducción de los diálogos, textos narrativos, fichas, inscripciones y subtítulos se deriva de la obra original. Mantenerla en uso local y verificar la autorización de los titulares antes de distribuir ese material. Las capturas, grabaciones, herramientas privadas y extracciones quedan fuera del repositorio. La aplicación requiere siempre los archivos del propietario.
