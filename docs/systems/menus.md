# Menús, demostración y partidas

## Referencias DOS

[Archivos originales y SHA-256](../original/file-inventory.md). WOE.EXE `bf7993043dc648024656950845a52249875bd91f72def9b8eb3fbc4c4171b3d8`, WOE.CFG `759cbe105c3688da1adde94141c515b566908b7f3a219b947d45f92e7deb8d4e`, N_SETUP.DRV `5c4a6b512b46d921fee2b1d9ce6672a192844e05590399955462ed17513b35d8`. En esta ejecución CS DOS 0866h corresponde a 1042h en Ghidra y 0620h + IP en el archivo. Para FS se suma F9C0h. GS tiene base lineal 100000h. Todos los offsets siguientes son hexadecimales.

| Lugar | Evidencia |
|---|---|
| 0448, 0C00, 05C2–05C5 | A0, A1, A2, CREDITS.BIN, A6 y A5. El título espera 1400h ticks. La demostración vuelve a pasar por la introducción. [Selección musical](music.md) |
| FS:28E8, 4111, 40F5, 41E4 | Cinco entradas en orden de nueva partida, carga, opciones, introducción y salida. Las letras empiezan en 0, los dígitos en 1A, FD separa palabras y FF termina. Flechas circulares y ratón. SK con prioridad 3F al cambiar y confirmar. |
| FS:292D, 293D, 0807–085B | Elección de traje, inicialmente masculino. GS:9BC0 vale 0 o 24h. B018 y BB74 seleccionan las piezas a partir de 5 o 14. Easy, Standard y Difficult asignan 4−CL a GS:9BF7, respectivamente 1, 2 y 3. A4 precede a la llegada a 000. |
| FS:2824, 1773, 1761 | Ocho controles editables y diez reservados. Música de 0 a 100 por decenas, efectos sí/no, detalle alto/bajo y botón izquierdo o derecho para movimiento. El detalle bajo agrupa columnas. [Configuración del controlador](../original/driver-payloads.md) |
| FS:27D8, 1E11–1E25 | Reanudar, opciones, nueva partida, guardar, cargar y abandonar partida. 1D79 limpia los efectos. El menú conserva el avance musical. |
| N_SETUP.DRV +EDEE + 2×14h y +ED62 + 4×14h | El campo key_quit de la configuración de referencia vale 68 decimal. Destino 998Bh. +F60B–F638 lo convierte en la acción 0Fh. En el host, 5DB3–5DC6 escribe GS:9942, 289F–28A8 lo incorpora a 98DE y 1D35–1D66 permite entrar en la pausa fuera de la demo con FS:056D a cero. |

HELP.EXE +3FCA6 describe el inicio, +40916–413D5 los modos y F10 para el menú, +4140C–4170A el movimiento y las teclas del visor. +415D8 menciona ayuda contextual con Escape. +41780 indica el botón derecho como movimiento predeterminado. En la configuración conservada, el [ensayo del HUD](hud.md) encontró el izquierdo para movimiento. Las asignaciones del manual y la partida configurada deben distinguirse.

## Imagen y validación

WO y WC emplean el lector de cuatro planos compartido con la derrota. M1 contiene tres registros. FS:1C82 selecciona los desplazamientos. La paleta usa FS:1E03, 19CF y 184F con 1ABF en la dificultad. N_SETUP.DRV contiene glifos de 13×9 desde +555, 44 anchos en +1971, dos bandas de 236×22 en +199D y +2DE5 y la traducción en +432D. El puntero 6 se dibuja desplazado seis píxeles en ambos ejes.

En una copia privada con DOSBox-X, saltar la presentación, capturar el título, confirmar nueva partida, capturar el traje por defecto, confirmar, capturar Easy y bajar a Standard. Muestrear un píxel por bloque de 2×2 de las imágenes RGB 640×480. La prueba [front_end](../../tests/front_end.cpp) comprueba FNV-1a de 64 bits de los 76 800 píxeles, incluidos los del cursor, en orden RGB por filas. Capturas locales 000, 002, 003 y 004 de `research/validation/base-final-001/dos/captures`. La composición de opciones, pausa y ranuras es una adaptación con las bandas y letras originales.

## Demostración

00.DAT, SHA-256 `3eef5a5ecf4ed2a363a6c98f79c12a26f3c4ca1dc362b91f711b8db4427af679`, mide 32 054 bytes. 0D08–0D0B copia el nivel 002 de la cabecera de ocho bytes. 15A6 y 15D2–16C0 consumen 5 340 registros de seis bytes. Cada registro contiene el código de exploración del teclado en +0, el intervalo de interrupciones LE16 en +1 y 22 bits de acciones en el LE24 de +3. Los intervalos suman 76 769 ticks. El registro final que empieza por FF queda fuera. [Lector](../../src/app/demo.cpp) y [prueba a dos frecuencias](../../tests/demo.cpp).

La sonda local `demo/dos/check.log` con 140 000 ciclos fuerza el vencimiento en 05C5 y salta la introducción en 0C89. La primera curva nativa reproduce la muestra DOS 6F0E00/7D9A00/8E4. La ejecución DOS llega a 0D53 con contador 3559 y salud cero. El retorno de la demo puede poner la salud a cero. Esta observación por sí sola no demuestra la causa de la salida. Queda abierta la divergencia posterior de la trayectoria.

Hasta 001F el port terminaba en el registro 2492 tras 36 338 ticks. Desde [001G](../integration/modern-001.md#woe-modern-001g) se consumen también los valores aleatorios de los sprites de celda. La demo nativa llega al terminador tras 5340 registros y 76 769 ticks con salud 18 175. El bucle devuelve el control a la guía. [La prueba](../../tests/demo.cpp) conserva ambos recorridos y verifica la misma pose a 30 y 144 FPS para cada uno. Ningún final coincide con la observación DOS.

### Guía ilustrada

Después de pulsar Espacio durante la demostración, DOSBox-X pasó por 155A, 0D53, 0D70 y 0E41. Reinició la música 0 y presentó la guía antes del menú. El código 0D81–1424 lee H1.PCX y 188 sprites de 9B con sus desplazamientos LE32 en 9C. FS:0571 contiene 16 registros de ocho bytes. Cada uno tiene base de sprite LE32, número de fotogramas u8, indicador de giro u8 y desplazamiento de texto LE16 en FS. FE separa líneas y FF termina. Se actualiza la iluminación de 2BD4 y se emite SL/3F por glifo. El programa espera la escritura del texto antes de procesar Escape, Re Pág y Av Pág. Avanza solo tras 201 muestras. La reconstrucción usa retrazos nominales a 60 Hz.

La primera página de la copia local de DOSBox-X en `demo/guide/captures/woe_000.raw1.png` tiene SHA-256 `8e2325d5f8268a55228fd1755c6d09eb3859d2ef59b32dd37bc178a3f51c13fa`. La prueba demo reproduce sus 76 800 píxeles en una fase de lámpara y retrato, las 334 señales iniciales, el ciclo completo de 16 páginas, el salto en ambos sentidos y la salida diferida. Queda abierta la sincronía exacta de las fases durante toda la secuencia.

## Guardado DOS

1F26–2096 gestiona el guardado. 4984 permite seis ranuras y cancelación con la séptima fila. FS:2976 y 2981 definen `woe_save.0` hasta `woe_save.5`. El nombre ocupa veinte caracteres codificados, completados con FD, seguidos de un nivel LE16. 3D50 presenta las vacías. FS:2A61 contiene 22 pares de dirección y longitud de 32 bits con terminador FFFFFFFFh. Hay 16 intervalos de GS y seis de FS con dirección negativa, 205 734 bytes en total antes de comprimir. 53CB usa 52D8 y 5251, 5479 usa 50F4 y 516A en sentido inverso. 4A4A llama a 54D3 antes de la restauración de los intervalos en 4A5C. La semántica interna de todos los campos aún no está demostrada. No se importan estos archivos.

## Formato nativo WOEJ versión 1

[SaveSlot](../../src/app/save_slot.cpp) escribe enteros little-endian. Cada suma FNV-1a de 32 bits comienza en 2166136261. Sirve para detectar corrupción accidental. Los registros representan acciones lógicas y tiempos, por lo que cambiar una asignación física no altera el pasado.

| Offset decimal | Longitud | Contenido |
|---|---|---|
| 0 | 4 + 1 | WOEJ y versión 1 |
| 5 | 3 | Dificultad 1–3, nivel final 0–11, traje 0/1 |
| 8 | 4 | N, de 1 a 8 388 608 |
| 12 | 20 | Nombre ASCII en mayúsculas, dígitos y espacios, relleno cero |
| 32 | 4 | Suma de los primeros 32 bytes |
| 36 | 10×N | Tipo, byte de destino, dos enteros de 32 bits o un tiempo de 64 bits |
| 36 + 10×N | 4 | Suma de cabecera y registros |

Los tipos 0, 1, 6 y 7 indican reinicio del reloj, avance, cambio de nivel y reanudación. El tiempo es monótono desde el primer reinicio a cero, en nanosegundos, hasta 24 h. Solo 6 usa destino. Los tipos 2, 3, 4 y 5 codifican tecla y estado, dos desplazamientos IEEE 754 binary32, botón y cero, o cuadro con los indicadores de fondo retenido y mano presentada. El segundo byte queda a cero en estos tipos.

La escritura usa un directorio temporal exclusivo junto al destino y renombra el archivo cerrado. La lista muestra la cabecera protegida y verifica tamaño. La carga comprueba todos los registros y el cierre. [Campaign](../../src/app/campaign.cpp) repite en otra sesión desde 000, reconstruye blancos por la ruta común del renderer y exige una solicitud de salida real por transición. Se rechazan resultados finales, estados modales y niveles discordantes. Solo se instala el candidato tras preparar sus recursos. La carga se puede cancelar con Escape. Reproduce relojes, exploración, puertas, entidades, inventario, iluminación y azar por simulación. Reconstruye recursos, vuelve a conectar el audio al nivel y descarta teclas sostenidas. No almacena búferes del dispositivo, fase FM, memoria gráfica ni direcciones. El coste crece con la sesión. Cambios futuros en la simulación pueden requerir una nueva versión.

El tipo 8 conserva el contexto de entrada con destino cero. Sus enteros (0,0), (1,0) y (1,1) representan CLASSIC, cámara MODERN y cursor MODERN. Los desplazamientos ya incluyen sensibilidad y, en el cursor, escala de pantalla. G y X se habilitan como teclas lógicas en MODERN. Hasta el primer registro de contexto se reproduce el antiguo despacho por imagen del cursor para conservar los diarios anteriores. Desde 001E el tipo 8 conserva el significado anterior, incluido Espacio mantenido. El tipo 9 registra MODERN con el primer entero a 0 para cámara, 1 para cursor temporal o 2 para cursor fijo. El segundo entero y el destino son cero. El lector admite las acciones adicionales de radio y visor compacto dentro del contexto de instrumento. Las asignaciones físicas y el idioma quedan fuera del diario. Los lectores anteriores a 001E desconocen el tipo 9.

Desde [001F](../integration/modern-001.md#woe-modern-001f) el tipo 10 codifica los mismos tres estados de cursor y exige también el segundo entero y el destino a cero. Registra las restricciones de disparo e inventario en MODERN. Al reproducir un tramo MODERN de tipo 8 se mantienen los accesos globales a objetos. Un tramo de tipo 9 conserva además el disparo global de 001E. Al finalizar la reconstrucción se recuperan las reglas actuales. La nueva grabación añade el contexto vigente sin reescribir los eventos anteriores. Los lectores de 001E desconocen el tipo 10. Sigue pendiente, como tarea independiente, sustituir el diario por serialización directa.

Desde [001G](../integration/modern-001.md#woe-modern-001g) el tipo 11 habilita el avance de los sprites de celda y su consumo de azar compartido. Es un registro único opcional, con destino y ambos enteros a cero. Se inserta tras el reinicio al grabar por primera vez con esta versión. Los prefijos anteriores se reconstruyen con las fases iniciales y sin esas extracciones aleatorias. Al continuar se activa la regla actual aunque el diario leído carezca de la marca. Los lectores anteriores a 001G desconocen el tipo 11.

## Preferencias nativas

[Preferences](../../src/app/preferences.cpp) lee `settings.cfg` de la carpeta de preferencias SDL donde residen las seis ranuras. WOE1 conserva los campos música, efectos, escala 1–5, sensibilidad, pantalla completa, intro, GPU, dificultad y traje, seguidos de una tabla de teclas. Al cargar WOE1 se conserva esa tabla como CLASSIC y se inicializa MODERN con sus valores predeterminados.

WOE2 conserva el orden inicial. Admite escala 0 para MAX y 1–24 para los múltiplos enteros. Añade aspecto (0–3 para 4:3, 16:9, 21:9 y AUTO), FOV (0 original o 60–120 en pasos de 5), backend automático, VSync, marco y perfil moderno. Los booleanos valen 0 o 1. AUTO y la selección explícita de GPU se excluyen. Siguen dos tablas independientes de 52 códigos SDL en el orden de [Bindings](../../src/app/bindings.h), primero CLASSIC. Cada tabla exige códigos válidos sin duplicados. Un error descarta el candidato completo. La escritura cierra un temporal antes de renombrarlo. [Controles y ejecución](../../README.md).

WOE3 añade una última línea con el idioma (`en` o `es`) y un booleano de subtítulos. Los archivos WOE1 y WOE2 heredan el idioma inicial elegido mediante SDL y los subtítulos predeterminados de ese idioma. La lectura rechaza códigos desconocidos, campos incompletos y datos sobrantes. El cambio desde [Opciones → Idioma](../integration/localization.md) afecta a la presentación de todas las ranuras y deja intacto el diario guardado.

WOE4 conserva WOE3 y añade 25 códigos de instrumento MODERN después de la línea de idioma. En orden corresponden a cuatro direcciones de armamento, cuatro de inventario, tres accesos adicionales de uso y descarte, cuatro direcciones de sistemas, cuatro del mapa, cuatro controles de radio, clic primario y visor compacto. El botón de acceso temporal sirve de secundario con cursor fijo. Los conflictos entre acciones de la tabla base intercambian teclas. La tabla de instrumento rechaza conflictos en el mismo panel y con los mandos comunes aplicables. Permite, por ejemplo, W en cámara y en cada una de varias listas. La migración de WOE2/3 mantiene las dos tablas antiguas y busca una tecla libre para un nuevo atajo que choque con una preferencia anterior. [Controles por modo](../integration/modern-001.md#woe-modern-001e).

WOE5 conserva todos los campos de WOE4 y termina con un booleano de [iluminación](../lighting/overview.md). El cero selecciona Original y el uno Vortex. Los perfiles WOE1–4 arrancan con Original. La octava fila del menú de vídeo guarda la selección al aplicarla, incluida una partida en pausa. Un parámetro de inicio conserva el valor persistente durante otras escrituras de preferencias hasta que se elija explícitamente esa fila. El formato de las partidas no cambia.
