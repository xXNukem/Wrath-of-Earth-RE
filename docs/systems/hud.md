# IM-019A — HUD y casco originales

**Casco estático.** H4.PCX (WOE.RSC) usa RLE indexado, 320×240×8 bits. El visor de 256×164 empieza en (32,7), o (64,14) en VGA 640×480. FFh abre 35 208 píxeles del visor. 1042:56C0h carga el fondo. 57C1h reduce la paleta RGB a seis bits por canal, fija el índice 0 a negro y 3594h ajusta 1–15.

**Composición.** Al mundo le siguen las manos (BA58h), el marco (C0D4h), textos e instrumentos (8F19h–9128h) y el cursor contextual (20E4h, cero transparente). El tercer flujo de `999` (+FA60h) separa índices y tramos verticales opacos. FDh avanza columna, FEh cambia plano y FFh termina. La pieza 30 repone en (12,2) 16 888 píxeles de H4.

**Componentes dinámicos.** 9B84h consulta posición y mapa explorado, 9D20h lee rumbo y C084h aproxima las barras paso a paso (GS:A61Eh/A610h/98DAh). B678h convierte coordenadas a decimal. D210h dibuja texto con 44 glifos de N_SETUP.DRV (DE63h), de 1–4×5 píxeles, con cero transparente. F0–F5 contienen siete fotogramas de 48×48 por recurso.

**Intérprete.** 05h activa cinco dibujos de uso. 1Ah encola mensajes en ocho ranuras. En la introducción de 000 (+04E4h–0563h), 22h carga H0.PCX, 24h selecciona F5, 25h traza recuadros, 26h escribe, 20h espera animando, 23h redibuja y 21h restaura H4.

**VORTEX-ARCH-001.** VortexEngine `c2f5e35`, limpio, aporta `blitIndexed`, `composeOverlay` y `OverlayPass`. El indicador de rumbo (A1F4h) y 25h comparten B234h. IM-019C incorporó su trazado entero a Core. WoE conserva formatos, posiciones, estados y tiempos.

[Introducción DOS](../../research/validation/im019a/captures/woe_008.raw1.png) · [HUD inicial](../../research/validation/im019a/captures/woe_009.raw1.png) · [DOS tras Espacio ante (79,0), pose de depuración](../../research/validation/im019a/captures/woe_011.raw1.png)

## IM-019D — Instrumentos durante la partida

Las direcciones siguientes usan CS 1042h y desplazamiento de archivo IP + 0620h en el ejecutable de referencia. Los 65 descriptores de diez bytes de N_SETUP.DRV empiezan en E1FFh. Su primer byte selecciona el modo y los cuatro últimos codifican posición y semitamaño del panel VGA. 8360h selecciona las tablas de apertura y cierre. DB43h avanza una fase al acumular 20 ticks del PIT y descarta el exceso. 91ACh dibuja el borde y el tramado durante la transición.

| Elemento | Fuente y regla DOS |
|---|---|
| Búsqueda | 9B84h lee A6 en una ventana de 16×16, con celdas de 4×4. El origen usa FS:4D4Bh. 9D20h recorre 47 columnas desde el rumbo dividido por 32 menos 23. El estado dañado acumula la desviación según el signo del byte de 2D44h. 9DB4h toma los dos bits superiores de GS:98BE para mover las marcas laterales. 3962h suma la velocidad longitudinal después de la desaceleración. |
| Contacto | A1F8h retiene el último candidato admisible en orden de dibujo. En los nodos tipo 4 consulta los indicadores de entidad, el centro lógico y la profundidad mínima 11F9Ah. El marco requiere semitamaño mayor que dos. El texto y el marco siguen el desplazamiento del escenario de 1523h. |
| Automapa | 9E28h utiliza 64×64 celdas de 2×2 y FS:4DCBh, o el origen manual. A6 determina el color y el tramado. Las marcas A–Z preceden a los lugares del nivel y al marcador parpadeante del jugador. El quinto flujo del nivel contiene un puntero LE16 al título y registros de cuatro bytes con X, Y y puntero al nombre. FFFFh termina el directorio. A0ACh/A0DCh imprimen cuatro cifras de la posición 16.16 desplazada diez bits a la derecha. A194h superpone la pieza 4 y la aguja de índice 2, calculada con la dirección 16.16 y un brazo de 20 píxeles. |
| Barras | 4772h inicializa alturas 1, 1, 2, 1, 1, 1. Cada actualización acerca la altura un píxel a 1 + (valor >> 11). Las barras segunda y tercera leen los nibbles de A5. Las otras usan la carga seleccionada, A61Eh, A610h y 98DAh. El índice de alarma 0Eh alterna con FFh según el bit 7 de GS:9BBEh, incrementado en cuatro por IRQ. |
| Retrato y cursor | 85E9h inicia ambas partes del retrato en el fotograma cero. 1704h y 1CB1h disparan la actualización tras 25 ticks. La boca acepta del 0 al 6 mediante rechazo y los ojos empiezan el parpadeo con un byte aleatorio menor que 32. C19Ch separa las primeras 27 filas de las últimas 21. El cursor parte de (160,120), selecciona la primera región inclusiva y resta siete a las dos coordenadas. 5FABh continúa el cursor en el panel inferior al cruzar la fila 180. |

La prueba de reproducción contrasta 4 301 índices en la captura 009, 3 672 en la 011, 14 975 en el automapa y 2 304 en el retrato de la captura 008. Usa la exploración A6 de DOS para la posición de cada toma. El automapa se obtuvo pulsando F6 durante la partida y conserva el título y los lugares del nivel 000. [Captura DOS del automapa](../../research/validation/im019d/captures/woe_003.raw1.png)

## IM-019E — Controles y presentación de 000

22C8h recorre descriptores de doce bytes con extremos inclusivos. 8360h enlaza la tabla del modo. Con WOE.CFG original, el botón izquierdo controla el movimiento del visor y el derecho activa sus áreas. El área infrarroja acepta ambas liberaciones, como se detalla en IM-020D. F6 selecciona automapa y F1 búsqueda. M marca la celda, C borra, Inicio centra, Tab con flechas desplaza y R con arriba o abajo cambia el radio. En DOS, M escribió 21h,7Bh en GS:9BC2 y C repuso FFFFh.

1Ah conserva ocho ranuras, duración y retrato. Espacio ante (79,0), cara 1, encola «MINE ENTRANCE LOCKED» durante 768 ticks y después un mensaje con F1. F9 recupera el anterior. El sonido referenciado, la recogida de objetos, sus guiones, el infrarrojo y el barrido que consume energía dependen de sus sistemas de juego.

En el briefing, 20h espera hasta superar 2560 o 1280 ticks, o recibir una pulsación. El retrato cambia cada 25 ticks. 23h limpia las anotaciones, 21h recupera H4 y 3B78h escribe la paleta durante 24 retornos verticales. Las pruebas comparan ambas páginas y el fundido con DOSBox-X. [Primera página](../../research/validation/im019e/references/briefing-1.png) · [Segunda página](../../research/validation/im019e/references/briefing-2.png) · [Fundido](../../research/validation/im019a/captures/woe_008.raw1.png)

## IM-020D — Estado del traje y sonar

IM-027A confirmó que el área compartida de 35F4h acepta la liberación de cualquiera de los dos botones en x=308–319 e y=40–112. La solicitud pasa por la condición del séptimo sistema (A61Ch) y la batería común (A61Eh). Véanse el [orden frente a F8](../original/driver-loader.md#im-027a--order-within-a-play-pass) y las [tablas de manos y destellos](normal-renderer.md#im-027a--infrared-rendering).

El HUD lee salud y las ocho palabras del traje del jugador. F5 permite seleccionar un sistema con 1–8, Tab+flechas verticales o el botón derecho sobre su nombre. B140h representa la condición con una barra de `1+(valor>>10)` píxeles. Con la batería en 5100h se contrastaron en DOS los nombres, el esquema y la barra. [Prueba de regiones](../../tests/hud_instruments.cpp) · [Captura indexada](../../research/validation/im020d/systems.idx)

8C5Ah atiende el pulso pendiente antes del barrido local. Con el controlador sano y batería suficiente descuenta 3000h y recorre A7 por filas, incluidas las paredes alcanzadas. Una petición sin fondos se consume. Un controlador averiado retiene la petición y la última celda. Al cambiar de celda, el coste para radios 1–8 es 0, 80h, 100h, 200h, 400h, 800h, 1000h y 2000h. El radio baja hasta poder pagarse. Cada muestra válida consume un byte aleatorio. Si `(byte<<8)<radar`, escribe `((A4+1)*2)|(A6&1)` como byte.

En 000, con radar 8000h, batería 3100h y radio 3, DOS consumió 321 muestras de A7 y 49 locales. La batería terminó a cero. La prueba compara las 16 384 celdas y el siguiente byte aleatorio. Con controlador degradado, tres dibujos consecutivos dejaron el cursor aleatorio en 5, 10 y 15 y la desviación de brújula en +1, 0 y −1. [Mediciones DOS](../../research/validation/im020d/observations.txt) · [Prueba del sonar](../../tests/sonar.cpp)
