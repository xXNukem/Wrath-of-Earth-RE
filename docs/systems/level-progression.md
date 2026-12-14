# IM-021A — Progresión entre niveles

Llegada hexadecimal (X/Y en 16.16, rumbo en 4096 unidades/vuelta). Condiciones decimales. V[i] designa GS:9E7CEh+i. Cada salida 09h avanza al siguiente nivel.

|Nivel|X/Y/rumbo|Entrada/instrucción¹|Condición|
|---|---|---|---|
|000|218200/7B8200/EE8|06/09F9|Pared (4,0), cara 1|
|001|068200/7E8200/E1A|06/0880|Pared (114,2), cara 3|
|002|726600/7C8E00/81C|06/0435|Pared (20,0), cara 1|
|003|087600/7B9600/C2F|10/0EBF|X=7–9, Y=113–114, V[7]=16|
|004|116A00/787E00/130|06/0224|Panel 5 (126,12), V[0]=5|
|005|038A00/786A00/BF0|06/0761|Pared (90,26), cara 2, V[2]=5|
|006|028200/778200/18C|10/04FD|Celda (56,114)|
|007|489600/706E00/810|10/0F68|Celda (61,112), V[3]≠1, V[5]=7|
|008|746A00/1A9600/FA4|06/2D74|Pared (18,127) o (19,127), cara 2|
|009|406200/025A00/48C|06/34DD|Pared (0,44), cara 3|
|00A|7E5200/219600/98C|06/025D|Pared (106,127), cara 2, objeto 46|
|00B|429600/0C6A00/7F0|00/008D|Instancias 8–11 con (+0Fh & 7)=5 → A8, ENDGAME.BIN, CREDITS.BIN, 29h(1)|

¹ Sexto flujo, hexadecimal. 06h=uso, 10h=cambio de celda, 00h=periódico. En 003, V[7]=16 y V[509]=V[510]=0 activan 2Ah→29h(2), salud cero. [Guiones](../../research/validation/im021a/script-sites.txt)

6BE0h guarda 48 componentes DAC. 3B78h funde a negro en 24 retrazos más escritura final. 6C11h descarta el operando (5 en 005→006). 1453h compara solicitado/actual (GS:98C8h/98C6h). 157Dh restaura la paleta. El selector 28ADh admite retornos mediante el mapa alternativo (5D68h, GS:9928h=1). [000→001](scenario-interaction.md#im-018c--efectos-del-guion)

54D3h sustituye mapa, registros, texturas LIB, sprites, panorama, leyenda y guion. La pose procede del primer flujo +31418h. 57DFh reconstruye ocupación. 56A0h borra marcas. [Descriptores FS:4AFEh](../original/woe-rsc.md#host-loader-and-spatial-block)

DOS conservó salud, ocho sistemas, velocidades, reloj ambiental, radio y cursor aleatorio entre 14A6h/14B9h. El regreso forzado repuso puertas, objetos y A6. V[144] sobrevivió. +12h reinicializó V[2] en 006. [DOS, líneas 5–38](../../research/validation/im021a/observations.txt) · SHA-256 `339c22f27ef13bfe1f82d238f5bb887bcc5b78b63b27c458e3f40a889ab37ac6`

003→004 reproduce A3/A4/A9 (40/20/120 ticks por cuadro), H9.PCX, dos esperas de 2560 ticks y H4. 000 usa A4/H0. 001/003/005 encolan mensajes.

**VORTEX-ARCH-001.** WoE decide rutas, persistencia, recursos y tiempos. Vortex aporta intervalos, líneas y composición indexada CPU/Metal. [Fundido compartible](../../src/render/helmet.cpp)

## IM-021B — Intérprete y dependencias

El intérprete ejecuta la entrada +12h del recurso de destino una vez. Despacha +06h al usar y +10h al cambiar de celda durante el movimiento. Evalúa el operando de 09h antes de solicitar el sucesor. Un operando inválido o un sucesor posterior a 00B revierte el evento. La sesión conserva las variables entre cargas y los guiones inicializan sus propios índices. Ambos renderizadores aportan los paneles centrados al predicado 17h. [Prueba de las once rutas](../../tests/level_progression.cpp)

| Dependencia | Instrucciones originales observadas |
|---|---|
| IM-022 · Inventario | 16h consulta la cantidad. 1Dh y 27h solicitan retirar una o todas las unidades. Falta el propietario del inventario y los eventos de uso, recogida y entrega. Las salidas vinculadas a esos eventos se validaron con condiciones de prueba controladas. |
| IM-021D · Presentación y desenlaces | 2Bh evalúa recurso y espera. IM-021D incorpora la reproducción, los fundidos y las acciones 29h/2Ah y 38h. |
| IM-024/025 · Entidades y combate | El predicado 1Ch de 00B necesita el estado de las instancias 8–11. La llegada ya ejecuta +12h. |
| IM-028 · Audio | 2Ch y 37h evalúan sus operandos. La reproducción depende del audio. |

Al terminar IM-021B, en los once recursos posteriores a 000 aparecían acciones pendientes 0Bh–0Eh, 10h, 13h–17h, 19h, 1Bh–1Ch, 1Eh–1Fh, 28h, 2Dh–32h y 34h–36h. En esa etapa quedaban pendientes los predicados 0Dh, 11h–12h y 1Ah. Un evento que alcance alguno se revierte. IM-021D incorpora el predicado 1Ch. En 00A hay puertas enlazadas a paneles de otro tipo. Se conservan sus registros y queda pendiente el movimiento conjunto de esas piezas. PlayerState y el generador aleatorio pertenecen a la sesión. En IM-021B el movimiento y el sonar aún se construían por nivel.

## IM-021C — Estado y recursos durante la carga

La simulación cambia la pose de llegada y conserva las tres velocidades. Entre 14A6h y 14B9h, DOS mantuvo salud B321h, sistemas CC01h–CC08h, exposición 29h, radio 6 y cursor aleatorio 223h. La prueba reproduce esos valores y comprueba tres velocidades activas. En 005→006, el guion de entrada pone V[2] a cero y conserva V[144]. Al regresar a 005 se recuperan el panel 0, el objeto 0 y A6(7,7). El retorno a 003 restaura la puerta 100. [Traza DOS, líneas 5–19 y 37–38](../../research/validation/im021a/observations.txt)

WoE prepara el destino antes de sustituir el escenario. Conserva los lectores, las tablas de proyección y sombreado, la paleta y el HUD. Reutiliza bloques de WOE.LIB por desplazamiento. Vortex sustituye el atlas e invalida sus descriptores con `PreparedSpanScene::replaceMaterials`. Se mantienen los trabajadores, las canalizaciones y los destinos de dibujo. La compilación utiliza la revisión fijada `f3c3431`. [Transición en partida](../../src/app/play_level.h)

En cinco recorridos consecutivos, las doce llegadas coincidieron con cargas independientes. Se compararon ocupación, exploración, registros, texturas, panorama y píxeles CPU/Metal, incluido el HUD. El pico RSS se estabilizó en 34 MiB para CPU y 1,45 GiB para Metal. [Prueba reproducible](../../tests/level_transition_lifetime.cpp)

## IM-021D — Secuencias y desenlaces

| Ruta | Condición y presentación |
|---|---|
| 003→004 | El guion de cambio de celda solicita A3 mediante 2Bh y sale mediante 09h. El ejecutable ordena A4 y A9 en 147Bh antes de cargar 004. Los tres recursos contienen 34, 236 y 44 cuadros y usan intervalos de 40, 20 y 120 ticks PIT, respectivamente. La entrada +12h de 004 compone H9.PCX, dos páginas con retrato F5 y esperas de 2560 ticks, y restaura H4 mediante 21h. |
| Final alternativo de 003 | El guion periódico con V[7]=16 y V[509]=V[510]=0 ejecuta 2Ah y 29h(2). La rutina 7C2Eh lleva la paleta a blanco y después a negro, con 24 retrazos por fundido. 1D47h–1D63h deja la salud a cero. |
| Final de 00B | El predicado 1Ch comprueba los tres bits bajos de +0Fh en las instancias 8–11. Las cuatro deben valer 5. El guion solicita A8 (60 cuadros, 40 ticks por cuadro), 38h y 29h(1). El ejecutable presenta ENDGAME.BIN y CREDITS.BIN mediante el lector de 4D2Ch y termina con salud FFFFh. La actualización de las instancias corresponde a IM-024/025. |

El lector de películas (4AFCh) aplica tramos literales por separado a los cuatro planos VGA y conserva los índices entre cuadros. Los BIN describen filas de una ventana circular de 320×240. ENDGAME contiene 686 filas, una cada dos retrazos. Los créditos contienen 2354, una por retrazo. Ambos usan la paleta de FS:00A1h. WoE interpreta estos recursos y los guiones. Vortex aporta la composición indexada, las líneas de fundido y la transformación de canales compartida por CPU y Metal.

La traza de IM-021A registra el orden, los intervalos, la restauración y los resultados de partida. En DOSBox-X, los cuatro planos VGA del primer cuadro de A8 dieron CRC32 `5c83fbcc`. La página completa con la primera fila visible de ENDGAME dio `5d1cb85a`. Las pruebas comparan ambos valores, la duración de las rutas, los predicados, el avance por teclado, la composición CPU/Metal y la restauración de H4. [Traza de progresión](../../research/validation/im021a/observations.txt) · [Medición VGA](../../research/validation/im021d/observations.txt) · [Pruebas](../../tests/campaign_endings.cpp)

Desde la raíz, cada comando abre una partida de prueba y prepara las entradas del evento original. La salida de 003 sitúa al jugador en (8,113) con V[7]=16 y V[509]=V[510]=1. La alternativa conserva ambos ceros. El final prepara el estado 5 de las cuatro instancias durante esa sesión.

```sh
./build/Release/WrathOfEarthRE --replay 003-exit
./build/Release/WrathOfEarthRE --replay 003-alt
./build/Release/WrathOfEarthRE --replay 00B-final
```

Añadir `--gpu` selecciona Metal. La simulación espera a que la ventana tenga foco. Haz clic en ella si se abre en segundo plano. Espacio avanza la película, el texto desplazable o la espera del briefing. El fundido blanco y negro se completa automáticamente. Tras recuperar el casco en 004, Esc cierra la partida.

## IM-021D.1 — Final alternativo de 003

DOSBox-X, a 20 000 ciclos, midió 101 ticks PIT hasta blanco y otros 107 hasta negro (0,394 y 0,418 s). Cada llamada a 3B78h espera 24 retrazos, escribe las 768 componentes DAC en cada uno y publica el extremo inmediatamente después del paso 24. Salud B321h al terminar ambos fundidos. A continuación, 29h(2) conduce a 1D4Fh (FFFFh transitorio) y 1D5Ch (cero en GS:98DAh), en el tick 208. Para reproducir la medición se muestrea CS:624Dh en 7C2Eh, 7C51h, 7C70h y 20BDh. [Traza de DOSBox-X, líneas 1–73](../../research/validation/im021d1/observations.txt)

20BDh y 08F8h mantienen la pantalla negra otros 48 retrazos. DOS compone WO y DE, funde la imagen de entrada y muestra nueve cuadros separados por 25 ticks. Tras esperar 1025 ticks o recibir una tecla, funde a negro y vuelve al menú en 044Bh. [Prueba de los dos renderizadores](../../tests/campaign_endings.cpp)

El cierre anterior estaba en el bucle común de partida. CPU y Metal ahora confirman cada paso después de presentar la ventana. Al alcanzar la entrada al menú pendiente de IM-030, la aplicación conserva el último negro hasta que el usuario pulsa Esc o cierra la ventana. La presentación de WO y DE se activa por el resultado del guion. El sistema general de muerte corresponde a IM-025.

## IM-021D.2 — Pantalla de derrota

En 0866:09CBh, DOSBox-X mostró el registro CRTC 13h a 80h. El paso es de 256 bytes por fila y plano también después del reinicio de dirección en la fila lógica 180. La rutina 41F6h mantiene la columna de cada tramo y avanza DI en 100h por píxel vertical. El decodificador aplicaba 80 bytes al tramo inferior. En el último cuadro, esto desplazaba 14 710 píxeles desde la fila 181. La lectura de VRAM de IM-021D.1 había repetido esa misma suposición al reconstruir su referencia.

Las diez capturas directas de DOSBox-X fijan la salida visible de 640×480. La prueba compara todos sus píxeles RGB con CPU y Metal. Los CRC32 RGB a 320×240 del primer y último cuadro son `c5e76f41` y `a2bdbdd8`. [Primer cuadro DOS](../../research/validation/im021d2/captures/woe_000.raw1.png) · [Último cuadro DOS](../../research/validation/im021d2/captures/woe_009.raw1.png) · [Prueba por píxel](../../tests/dos_scanout.py)

## Cierre de la segunda fase

IM-021 y la segunda fase quedan cerrados. Debug y Release superaron las mismas 57 pruebas de WoE con Metal activado. CPU y Metal reprodujeron los diez fotogramas completos de derrota, las ocho primeras filas del panorama y la franja superior del visor a escalas 1×–5× en la pose inicial. Las 93 referencias y observaciones comprobadas conservaron su SHA-256. Los resultados locales de CTest se encuentran en `build/im021e-debug.xml` y `build/im021e-release.xml`.

IM-021E contrasta las once salidas con sus guiones originales y comprueba la pose y el guion de entrada al cargar cada uno de los doce niveles. En IM-021E se usaron entradas controladas para las rutas que requerían inventario. En IM-022E se verificó la salida de 00A con la llave recogida en partida y una ranura vacía seleccionada. IM-032 amplió el fundido de 09h a las salidas ordinarias de la aplicación. [Prueba de progresión](../../tests/level_progression.cpp) · [Carga en partida](../../src/app/play_input.cpp)

Cinco recorridos por los doce niveles verifican la sustitución de recursos CPU/Metal y la conservación del HUD. La sesión conserva salud, ocho sistemas, tres velocidades, exposición, sonar, generador aleatorio y variables hasta que las modifica el guion de entrada. Cada carga reconstruye puertas, objetos, paneles, ocupación y exploración. Según VORTEX-ARCH-001, WoE decide qué conservar, qué cargar y en qué orden presentar los recursos. Vortex gestiona el atlas, los intervalos y la composición compartida. [Prueba de conservación y recarga](../../tests/level_transition_lifetime.cpp)

El usuario validó manualmente los desenlaces de 003, el briefing de 004, el final de 00B, la imagen de derrota y el cielo con casco. Las regresiones gráficas usan las capturas DOS ya verificadas. [Secuencias](../../tests/campaign_endings.cpp) · [Comparación por píxel](../../tests/dos_scanout.py)

| Hito pendiente al cerrar IM-021 | Dependencia histórica |
|---|---|
| IM-022 | Inventario y recogida. La salida de 00A requiere el objeto 46. |
| IM-023–025 | Armas y proyectiles (023), enemigos e IA (024), combate, daño y muerte (025). El predicado final de 00B consulta las instancias 8–11. |
| IM-026–027 | Mecánicas especiales (026) y visión infrarroja (027). |
| IM-028–030 | Sonido (028), música (029) y regreso al menú tras la derrota (030). |
| IM-034 | Atribuir el pico RSS del proceso Metal registrado en IM-021C. Alcanzó 1 521 408 KiB en el tercer recorrido y mantuvo ese máximo hasta el quinto. CPU alcanzó 34 768 KiB. |

## IM-032 e IM-033

En partida, [Campaign](../../src/app/campaign.cpp) activa el fundido de salida en 09h y la restitución de la imagen al llegar, salvo el programa específico de 004. [front_end](../../tests/front_end.cpp) comienza ante la salida de 000 en 048000/018000/C00, acciona Espacio, espera el fundido y repite desde disco hasta 001. La misma secuencia desde la pose inicial normal se rechaza por carecer de la solicitud real de transición. El ensayo comprueba el cruce desde una pose controlada.

En 006 la entrada deja V[2] en cero. Después del primer muestreo pasa a uno. La prueba conserva la condición de entrada y comprueba por separado la actualización periódica vista en DOSBox-X. El [inventario de guiones](scenario-interaction.md) y el [cierre integrado](../integration/base-final.md) actualizan las dependencias históricas.

En 00A, las cabeceras 98–115 comparten la hoja 220 en (117,27). 2EBB–2ED1 le suma cuatro al abrir el conjunto. 2FB1 aplica la máscara en la actualización automática. Igualar ambas operaciones perdía fase. La segunda diferencia estaba en 6B40–6B59. El guion en (0,23,3) +0549/+056C bloquea y desbloquea el grupo 115 ya abierto leyendo A9 vivo. [LevelScript::chain](../../src/world/level_script.cpp) conserva el desplazamiento de paso al escribir el valor base y al revertir. [Pruebas de puertas](../../tests/doors.cpp) reproduce las dos anomalías con estados controlados. La secuencia de la hoja es 40h, 10h, 50h y 00h.
