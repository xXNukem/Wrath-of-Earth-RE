# IM-028A — Audio original

**CONFIRMADO.** WOE.EXE mezcla hasta cuatro efectos SMP o pasos FST por Sound Blaster. Las SPC usan el mismo dispositivo en modo exclusivo. La música tiene otro controlador y otro reloj. El criterio de clasificación es la ruta de código que consume el recurso. [Formato, prefijos e inventario](../original/woe-rsc.md#rsc-007--smp-resources) · [Integración prevista](../integration/implementation.md#im-028a--audio-original).

## Referencias

SHA-256 de los originales y de las extracciones verificadas contra el directorio de WOE.RSC.

| Archivo | SHA-256 |
|---|---|
| WOE.EXE | `bf7993043dc648024656950845a52249875bd91f72def9b8eb3fbc4c4171b3d8` |
| WOE.RSC | `3bbf4ebd7abfe4b58e253a05ebee29ea3fcad8f8f9cf0c3291f24e53c6fdc876` |
| WOE.CFG | `759cbe105c3688da1adde94141c515b566908b7f3a219b947d45f92e7deb8d4e` |
| N_SETUP.DRV | `5c4a6b512b46d921fee2b1d9ce6672a192844e05590399955462ed17513b35d8` |
| SND.BIN | `5d7eeee355fdf507e997b7eea025f8af0db61571b2beb5597b67de4c1a3f5bd0` |

Los IP hexadecimales del host corresponden a Ghidra 1042h y DOSBox-X 0866h en esta ejecución. Offset de archivo = 0620h + IP. Para datos FS (17A0h), offset = F9C0h + desplazamiento. GS tiene base lineal 100000h. Los offsets de los controladores son relativos a sus recursos. AX lleva dos caracteres en orden little-endian, por ejemplo DO = 4F44h. Evidencia estática de Ghidra en modo de solo lectura y comprobación directa de instrucciones, saltos y tablas en los binarios. Los resultados dinámicos se delimitan [al final](#validación-dosbox-x).

## Dispositivo, memoria y bloques

**CONFIRMADO.** [N_SETUP.DRV](../original/driver-payloads.md) empareja punteros a nombres en EDEEh con destinos u32 en ED62h. En el CFG de referencia, `sound_device` → GS:B262=1, `sound_active` → B277=1, `sb_port` → B26A=220h, `sb_int` → B26C=7, `sb_dma` → B272=1. Las tablas CS:8680, 87B1 y 87E7 seleccionan 0 silencio, 1 Sound Blaster o 2 altavoz de PC. La reproducción digital estudiada reside en el host, independiente de N_NORM.DRV e I_NORM.DRV.

| Dirección | Estado y efecto |
|---|---|
| 01F6–0272 | Limpia cuatro voces. GS:A628 recibe el número de entradas de caché según GS:A626, máximo 255. Se observaron 200 con 16 MiB. |
| GS:A62A + 13 × i | +0 etiqueta u8, +1 cursor GS u32, +5 bytes restantes u32 (cero = libre), +9 desplazamiento GS del descriptor u32. |
| GS:A65E + 12 × j | +0 clave u16, +2 usos u8, +3 clase u8 (0 SMP, 1 FST, FFh libre), +4 posición GS u32 desde 277D22h a intervalos de 64 KiB, +8 longitud u32. |
| 0277–03A7 | Inicializa DSP e instala IRQ en 624Fh. Prepara silencio 80h. Comando 40h con constante B1h, pausa inicial 80h de 018Fh+1 muestras y D1h. Frecuencia teórica 1 000 000 / (256 − 177) ≈ 12 658,23 Hz. DOSBox-X informa 12 658 Hz. |
| 624F–6331 | Si B277=0, reconoce la IRQ y programa silencio sin avanzar las voces. B278=1 tiene salida especial que limpia el indicador. En marcha programa DMA y DSP 14h, 018Fh+1 bytes, conmuta B263 y prepara el otro búfer en ES, B254 o B256. El bloque dura nominalmente 31,601 ms. |
| 6332–63FE | Si B252≠1, toma cuatro contribuciones por instante, suma en palabras y compacta en el mismo búfer mediante desplazamiento de dos bits. Actualiza cursores y restantes. |
| 6400–6449 | Si B252=1 copia directamente de la voz 0. Al entrar con cero restantes quita B252 sin reescribir ES. En 6449h los 400 bytes de salida ya están preparados en los casos con datos. |

Para una voz activa y byte `s` se toma `WOE.EXE[5F20h + 4*s + (etiqueta >> 6)]` (CS:5900). Cada voz vacía o agotada aporta 128. El byte final es `(a+b+c+d) >> 2`, incluso con una sola voz. Para s=0 las cuatro columnas devuelven 96, 86, 64, 0. Para 128 devuelven siempre 128 y para 255 devuelven 159, 170, 191, 255. Las SPC conservan el byte original sin tabla ni división. Se completa con 80h hasta el límite del bloque. En 6370–637D, 63C1–63D3 y 641C–642B el último dato agota el contador de la voz antes de decrementar DX. El relleno alcanza una posición adicional de trabajo que queda fuera de las 400 muestras transferidas. La [secuencia de salida de SPC](#im-028c--secuencias-en-dosbox-x) se verificó en memoria. Siguen pendientes la medida acústica y el intervalo exacto entre interrupciones.

## Admisión, prioridad y repetición

**CONFIRMADO.** En el dispositivo 1, 8798h fuerza DL OR C0h. 879Bh conserva DL para la presentación. Ambas entradas marcan SMP en FS:4D1C y saltan a 89A9h sin consulta espacial ni prueba de B252. Las entradas 87B8h (FST) y 87C4h (SMP) rechazan la petición si B252=1. Después calculan la etiqueta espacial, cuyo byte completo interviene en la prioridad.

1. En 89A9–89C3 gana la primera voz libre en orden 0–3. Con las cuatro ocupadas, 89CC–89DC acepta la voz 0 si su descriptor es FST. El bucle repite la misma consulta sin avanzar EBX. Un paso en otra voz carece de esta preferencia.
2. En 89DE–8A4B se recorre el conjunto desde cero para cada límite de etiqueta antigua, primero <40h, luego <80h, <C0h y por último sin límite. Gana la primera voz elegible con DL nuevo **mayor o igual** que la etiqueta antigua, sin signo. Si ninguna cumple, no cambia el conjunto. No se busca el mínimo global.
3. En 8A4E–8B9D se corta la voz elegida y se busca clave y clase. Ante un fallo se sustituye el primer descriptor de menor uso que ninguna voz activa referencia. 8ADDh prepara FS:4D1D para FST y FS:4D24 para SMP. 5846h localiza el recurso y 58A4h lee bloques de hasta C000h. El cursor empieza en el byte cero y la longitud es la suma real leída. Los usos saturan en FEh.
4. En 8BA2–8BD3 se apagan las otras voces con el mismo descriptor **y** la misma etiqueta completa. Se publica la longitud al final. Una repetición admitida reinicia la muestra. Otra etiqueta permite solapamiento. No hay repetición automática al terminar.

**SPC, 8654–8768.** Con B252=1, rechaza la misma clave o cualquier sustitución cuando la actual es `11`. Las demás pueden interrumpir. Solo el dispositivo 1 continúa. FS:4D2B recibe el nombre, 5846h hace la búsqueda y 86A7h omite una longitud de 1, ausente en este inventario. 86B0h borra las cuatro voces y 86E2h reinicia hasta los cinco primeros descriptores. 8734h llama a B9BAh para cargar el recurso contiguo en GS:277D22. 8746–875C publica la voz 0 y B252=1. Al acabar, los efectos cortados no se reanudan. IM-028C comprobó 879Bh durante 11 en condiciones controladas. Queda pendiente su coincidencia espontánea en una presentación.

## Atenuación por celdas

**CONFIRMADO en el ejecutable.** 87ED–89A8 toma ESI=X y EDI=Y en 16.16. Conserva la celda emisora en FS:4C07 y usa el jugador en GS:98B4/98B8. Cada visita salvo la celda emisora suma a SI el coste u16 de FS:4BC3 indexado por el nibble alto de A9, `GS:[26FDA2h + 256*y + x]`. Para índices 0…Ah los costes decimales son `1,4,20,10,10,1,1,1,10,10,10`. A continuación empieza la tabla de volumen. No hay límite explícito del índice en el host. **PENDIENTE** la interpretación de estados superiores a Ah.

- X igual (8927–8968) recorre desde Y menor hasta Y mayor inclusive. Y igual con X distinta (896A–8999) visita desde X menor hasta antes de X mayor. La exclusión de la fuente se aplica en ambos casos.
- Oblicuo (8822–8925) empieza en la X menor y avanza Y con su signo. El eje dominante es X en empate. Para magnitudes M mayor y m menor, error inicial `2m−M`. Repite M veces. Visita la celda antes de avanzar el eje dominante. Con error ≥0 visita también la intermedia antes de avanzar el eje menor y suma `2m−2M` al error. En otro caso suma `2m`. El extremo final queda fuera.
- SI>42 descarta. FS:4BD9[SI] aporta C0h para 0–1, 80h para 2–7, 40h para 8–21 y 00h para 22–42. Etiqueta = `(DL & 3Fh) | aporte`. La atenuación se decide al admitir el sonido. Las voces no conservan posición ni panorámica estéreo.

## Catálogo de llamadas

**CONFIRMADO** por llamada y tabla salvo indicación expresa. DL figura en hexadecimal antes de la transformación. La existencia de una clave en una tabla no garantiza que una partida llegue a reproducirla.

| Evento | IP del host y operandos |
|---|---|
| Puertas | 2E89 apertura manual desbloqueada desde el jugador, DL=16. 2FAC apertura automática desde el centro de la celda, 15. 18B2 cierre, registro +7=FF y +8=9C, celda del registro, 14. Índice en bytes = `registro[3] & 6`. Para 0,2,4, FS:1755 abre con DO, DL, DA y FS:175B cierra con DC, DM, DB. 563F–568C sustituye los tres pares por IA/IB en 00B. El valor 6 cae fuera de cada terna, sin variante demostrada. |
| Pasos | 38A7–38F3, SI=10h y A4=0 en la celda del jugador. A3 (GS:257DA2+256y+x) se convierte a dos cifras hexadecimales con CS:3AFF. 87B8h recibe esa clave FST, posición del jugador y DL=14. |
| Disparos | 33D0 usa `G` y `'0'+FS:50C3`, G0–G6 en el orden de [armas](weapons.md). EBAE usa `G` y FS:57D1[actor(+1A) & 3Fh]. El alfabeto comienza por `0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ`. 1Fh del guion, 77DC–7836, usa el mismo selector si consigue proyectil. Todos con DL=32 desde el emisor. |
| Impactos | DFB7 y E13F llaman a F318–F33A con la posición del proyectil, DL=32 y clave en FS:57D7 + 2 × (tipo AND 7Fh). Para 38h…4Ch en orden se obtiene `E0 E1 E2 E3 E4 E4 E4 E3 E5 E6 E7 E4 E9 E8 E1 EA EB E8 GI E7 E4`. La rama letal E134 tiene llamada propia. [Ramas de combate](../reference/im025a-combate.csv). |
| Actores | DC4B y E134 usan la ficha +4 en la posición del actor con DL=3C. E2CF, E400 y E630 pasan por F340–F397 para +7 o +9, DL=1E. Selección detallada abajo. |
| Objetos | BE79–BE8A salta a 87C4 con S7 desde el jugador, DL=FF, tras usar el [artefacto 2D→36→37→FF](inventory.md). No se ha establecido un efecto universal de recogida. |
| Interfaz y presentación | SL en 1031, 130B, 13D3 y SK en 3E48, 3F0F, 40FA, 41EB entran por 8798 con DL=3F. SH en A3.SND pasa por 4C17→879B con FF. En la cola de mensajes 8474–84CC, al avanzar GS:9BBF a 2 o 9 se pide F0 en el jugador con FF. |
| Modos del casco | 2776–27AF examina F1–F7 en orden. Si cambia la solicitud y difiere del modo activo, FS:0062 selecciona 00–06.SPC. 571D–572F omite AL=FFh, pide 12 al volver al modo 4 y 07 al entrar en infrarrojo. |
| Daño y reservas | En F0AC, tras la guarda de daño, F0C9 pide 11.SPC si GS:98E5≠1. Al cruzar de ≥4000h a <4000h se solicita 09 por escudo (F12A/F279), 08 por equipo afectado (F193/F2DB), 10 por salud (F1CB/F313), 13 por gasto de arma (30C4/32BA/3362). La solicitud aún pasa por el bloqueo de 8654h. |

### Fichas de actores

GS:9920 da la tabla FS seleccionada por nivel (directorio FS:4ABC). Se compara la palabra de sprite base del actor +0Dh con la palabra +0 de fichas de 12 bytes. Las 68 filas del [catálogo IM-024A](../reference/im024a-actores.csv) coinciden en esa clave al consultar `ficha_FS_hex`. Las palabras +4, +7 y +9 son claves SMP. F340 consulta +0Bh. Si vale cero, 2D44h toma un byte compartido. Solo si es ≤10 decimal consume otro y su bit 1 elige +7 o +9. Si +0Bh es distinto de cero, usa +7 cuando FS:0060≥100h, sin esas extracciones. 16EA–16FA pone a cero el contador cuando ya alcanzó 100h y después suma los ticks de la pasada. Clave cero en F37F omite la llamada.

| Aspecto del catálogo | +4 | +7 / +9 |
|---|---|---|
| Mentor, Mentor-2 | R7 | I4/I5, I5/I4 respectivamente |
| Mining Droid, Colonist (Lobed) | R5, R4 | I0/∅, I2/I3 |
| Sentry-1, Rad-outs | R2, R8 | I7/IF o I7/IE según nivel, I8/I9 |
| Subducator | R3 | I6/I6, I6/IC o IC/IC según ficha |
| Caja verde, Torreta roja, Ice Droid | R9, R7, RA | IA/IB, ID/IF, IZ/IZ |
| Haemalite, Máquina suspendida, Chephadact | RI, R0, RD | IX/IY, IF/∅, IG/∅ |
| Silueta magenta | ZS | ZR/ZR |
| Surftech, Surftech (002), Minetech, Cabeza metálica | R0 | ∅/∅ |
| Chief Ops, Poste, Columna azul | RB, R6, R6 | ∅/∅ |
| Cephalite-X, Cephalite-CX, Figura verde | RC, RE, RD | ∅/∅ |

### Guiones

CS:690E contiene la tabla de acciones. Los offsets de ejemplos son relativos al [flujo de guion](scenario-interaction.md) descomprimido en GS:8E7CE.

- **2Ch**, 7CBD–7CF6, evalúa cuatro expresiones con 7F65h en orden X, Y, clave, prioridad. Convierte X/Y a 16.16 añadiendo 8000h en cada eje. 7CF3h llama a 87C4h con AX y el byte bajo de la última expresión. En 000, +05D0 pide S6 en (83,36) con 30 decimal, +0648 S7 allí con 30 y +0653 SN con 25. +07CC pide S4 en (78,25) con 25.
- **37h**, 7EDD–7EE8, evalúa una expresión y llama directamente a 8654h con AX. En 000, +051A y +055A contienen `37 10 41 4E` y `37 10 41 4C`, AN y AL. En 004, +012A y +016A contienen EB y EC. En 001, +0A7C, +0AC7 y +1248, el aparente 37h es Y=55 decimal dentro de 2Ch. S8 y S9 pertenecen aquí a SMP.
- **15h**, 6EE0–7311, usa el sexto operando para el texto y el séptimo para SPC. **1Ah**, 762E–7670, pasa la primera expresión en AX a 83E0h. Se guarda en +0 de la cola GS:9B5C, ocho entradas de 12 bytes. La reproducción ocurre en 859A–864C al presentar el mensaje, si la clave es distinta de cero.
- **INFERIDO** del barrido de literales de los doce flujos. Para 2Ch aparecen GD, S0–S9, SA–SG, SJ, SN, ZW–ZZ. Para los avisos y conversaciones, 1Ah y 15h aportan candidatos 14–21 y claves alfabéticas. Se buscaron operandos consecutivos `00 u8` o `10 u16le`. El barrido no demuestra ejecución ni resuelve expresiones calculadas. El cotejo posterior por escucha de las 100 SPC identifica el [contenido de los avisos y la correspondencia con los textos](../integration/localization.md#evidencia-y-correspondencias), incluidas las voces 22–27. Sigue pendiente demostrar las rutas de ejecución de las claves sin llamada establecida. Ninguna SPC se identificó como pista del controlador musical.

## Altavoz y música

**CONFIRMADO por código.** En dispositivo 2, 87B1h lleva las señales directas a 8C19h. La vía espacial 8BDAh rechaza FST, retiene seis bits de prioridad y exige diferencias de posición de como máximo 40 celdas por eje. 8C19–8C3B compara con FS:4D1B mientras sigue una secuencia y permite reemplazo a igualdad. GS:B264 apunta a FS:4C74, una secuencia común de pares u16 divisor/duración (02A5h, 0241h, 01DDh, 0179h con duración 10h cada uno y terminador cero). INT 08h en 61C4–6218 usa GS:B268 y los puertos 43h, 42h y 61h. SPC retorna sin reproducción. **PENDIENTE** validación dinámica del altavoz.

**Confirmado en [IM-029A](music.md).** GS:B27C selecciona el controlador AdLib SND.BIN. GS:B276 regula el volumen. Las siete líneas FM avanzan por INT 08h independientemente de los bloques PCM. La [captura multipista](music.md#sonoridad-y-coexistencia-con-pcm) confirma que continúan durante SPC. Véanse la [interfaz del controlador](music.md#interfaz-con-el-juego) y el [mapa de composiciones](music.md#composiciones-y-continuidad).

## Validación DOSBox-X

**CONFIRMADO en el búfer previo al dispositivo.** DOSBox-X 2026.12.01, 5ca87b1, macOS ARM, CPU 386 normal, 20 000 ciclos fijos, 16 MiB, EMS desactivada, SB16 220h/IRQ7/DMA1. SDL dummy. `game.log` línea 623 registra PCM mono de 8 bits, 12 658 Hz y 400 bytes en ciclo simple. Se comprobó el contenido completo residente de cada muestra usada frente a su extracción y los diez bloques de salida frente a la fórmula. **0 diferencias en 4 000 bytes.** El punto de medida precede al DAC y al remuestreo de salida. No hay grabación analógica ni comparación auditiva.

1. Desde la raíz, verificar [RSC-004](../original/woe-rsc.md#rsc-004--resource-extraction). Trabajar en una copia privada con el CFG indicado. Abrir `DEBUGBOX WOE.EXE` y pasar el inicio hasta 0866:1453, 14B9 y 155A en nivel 000. En la primera IRQ estudiada detener en 6332. La reproducción natural estaba en AL.SPC, cursor 15 200, 35 486 bytes restantes. El instante puede variar. Comparar según el cursor observado. Guardar ES:0000…018F al llegar a 6449 antes del reconocimiento final.
2. Los otros nueve casos son **controlados**. En 6449 con interrupciones deshabilitadas, simular llamadas cercanas a las entradas del host con retorno a 6449 y restaurar pila y registros. Para una serie independiente poner a cero B252 y las cuatro voces. Cargar AX, DL y, en llamadas espaciales, ESI/EDI al centro de la celda. Dejar que el original asigne y cargue. Para un bloque, fijar ESI=A62Ah, ES=547Ch y EIP=6332h, continuar hasta 6449h. Comprobar cursores antes y después. Los casos finales avanzan el cursor manualmente hasta N−13 y fijan restantes=13.
3. En la tabla, `clave/etiqueta` está en orden de voz y el cursor inicial es cero salvo indicación. Clave sin extensión en efectos significa SMP. Las huellas se calculan sobre los 400 bytes transferibles. Permiten repetir la comprobación sin redistribuir capturas ni depender de las herramientas privadas.

| Caso | Entrada de referencia | SHA-256 de ES:0000…018F |
|---|---|---|
| first | AL.SPC +15200 | `8186afc8cba153665f0631f32aa9bab08acd6522e125cfb3af93b2c29d23670e` |
| prefix | GE/F2 | `7a7681805a202df07f148189bedbd85ba7000199fb54df708010869d754798a0` |
| multi | GE/F1, GE/F2, DO/D6, 00.FST/D4 | `f6cc85854cd1a479d94fa19799140062b6b24c570a69c776d1cf083dcc86ad43` |
| priority | SK/FF, GE/F2 +400, DO/D6 +400, 00.FST/D4 +400 | `3966b8119c335627c35d904f7e763a7a4c2f5d3b611f03f68285bc83d843ff23` |
| space | E2/72, E2/F2, E2/B2, E2/32 | `192cf4725ec6c4c00c1e53de8ae2f2b5a4f9c508b53cc5443337b3d2f0571178` |
| switch | 07.SPC | `95695f0392c7140da689ae8e469c509589608ad752a40a3e478eaf0531e0e84b` |
| lock | 11.SPC | `b7c1bbe5bfe4c3d764a4fecb25e4d4ef275fd5287deda7499cd5db6248a9f4ea` |
| spctail | 11.SPC +13363 | `cc728b4fb6953778c702db670ba142c95b26a69909740dec171cf653596733b5` |
| step | SK/C1, G0/FF, G1/FF, G2/FF | `b2a102810b4b559c426742c0183084e682b102844249f96f1176159e59aea3d8` |
| smpend | DO/FF +18863 | `00a939016c88011cbf04ed7a3e3351a0ae0e93084846cee55537ad8f260d98d3` |

**Secuencias de admisión observadas.** En 000 con el jugador en (33,123), AL activa impidió DO por 87C4h. Tras limpiar, 8798h con GE/32h dio `prefix`. Repetir GE/32h dejó la voz anterior a cero. GE/31h coexistió con ella, DO/16h y 00.FST/14h en la celda del jugador completaron `multi`. SK/01h fue rechazado aun con el paso en voz 3. SK/3Fh sustituyó la voz 0 para `priority`. Con 00.FST primero y G0, G1, G2 a FFh, SK/01h sí ganó la voz 0 para `step`.

Para `space`, E2 con DL=32h, Y=123 y X sucesivas 33, 34, 35, 37, 43, 55, 76 dio F2, F2, B2, B2, 72, 32 y rechazo. 07.SPC cortó las cuatro voces. Repetir 07 conservó 21 968 bytes restantes. 11 sustituyó 07 y bloqueó 12. Las dos colas de 13 muestras dejaron 387 bytes de silencio transferible. Tras `spctail`, la siguiente entrada borró B252 sin cambiar el destino de prueba.

**Reproducción local.** `python3 -B tools/verify_re004.py` comprueba los tres DRV. `python3 -B tools/verify_im028a.py --csv` emite el inventario y comprueba el manifiesto y las diez huellas. Añadir `--dma research/validation/im028a` compara también los bytes locales. Ambas herramientas están en el directorio de análisis local. En ausencia de esas herramientas, leer el directorio según RSC-001, tomar cada intervalo indicado en el CSV, aplicar la tabla de 1 024 bytes de 5F20h y la fórmula anterior a las ventanas indicadas, o copiar directamente para SPC, y comparar las huellas.

Material privado en `research/validation/im028a/`. `observations.txt` líneas 1–67, SHA-256 `f095ddca86c9e20ae390f58ac5c0a59c612d216cda06a28b289eb62bf79c1412`. `game.log` SHA-256 `7e95e2066563ca25123f7e9507000d33b1df6c9e5db5b38cae6135bd274630ac`. `ghidra.log` SHA-256 `e66ffcb82328f9cc91f84ee9a428cc2bef8a4065e6da8c1336ab4cc26910452c`.

## IM-028C — Secuencias en DOSBox-X

**CONFIRMADO** con el ejecutable, CFG, mapeo y configuración de [IM-028A](#referencias). En una copia privada detener en 0866:1453 y 14B9 antes del guion de entrada de 000. En cada punto leer CS:624D (ticks u16), GS:9948 (tecla u8), GS:9BBC/9BBD (cabeza y cola u8), GS:9BBF (fase u8), B252, FS:4D2B y las cuatro voces de A62A. Para identificar SMP/FST leer el descriptor indicado por +9. Los instantes dependen de la entrada y del equipo.

### Briefing 000 y salida de SPC

| Punto de medida | Espera completa | Espacio en ambas páginas |
|---|---|---|
| 794F → 79D8, página 1 | AN pasa de 116 928 a 0 bytes en la ventana de 2 561 ticks | Quedan 106 128 al salir en el tick 215, tecla 39h |
| 794F → 79D8, página 2 | AL pasa de 50 686 a 0 en 1 281 ticks | AL sustituye AN desde el principio. Quedan 40 286 al salir en el tick 215 |
| 79F9 → 14D7 → 155A | B252=0 y las cuatro voces libres | AL conserva 40 286, 28 686 y 27 486 bytes respectivamente, B252=1 |

20h pone a cero la tecla y el reloj al entrar. 79D8h reinicia el reloj. El siguiente 37h (+055A del guion) es el que sustituye AN. 21h restaura H4 sin cancelar AL. En ambas series cabeza y cola permanecieron en cero. 9BBF pasó de 80h a 0 tras el guion. **Descartado** que Espacio borre por sí mismo la voz o encole otra copia. En la segunda serie todavía quedaban unos 2,17 s de AL al inicio de la partida. Los efectos espaciales siguen sujetos a B252.

Al agotar AL detener en 643Bh, 6449h y la siguiente entrada 6332h. La última escritura contiene los bytes 50 400…50 685 y 114 bytes 80h. La IRQ vacía libera B252 sin tocar el otro bloque, 547C:0000 en la captura. 62D1h selecciona la dirección DMA antes de la conmutación de 6314h. Al siguiente turno queda programado de nuevo el bloque 50 000…50 399, SHA-256 `45d74dab0342bab07a8790163d9cefa0bfac9d0ab892b29e3becc39267434075`. 54BC:0000 recibe silencio al mezclar sin voces. Es una repetición de 400 muestras en memoria, sin reinicio del contador SPC.

### Mensajes y conversación

- 83E0h encola. 8562h fija la fase 6 sin retrato o 1 con retrato. 8474h incrementa antes de probar 2 y 9. Por ello F0/FF se solicita en la primera actualización de ruido tanto al entrar como al salir (852Ah parte de 8). 864Ch solicita la voz al mostrar el texto.
- En 000 encolar un aviso controlado con AX=4141h, BX=3046h y DX=0300h, avanzar 8474h y entrar en 6EE0h con ESI=8FC79h (operandos de 15h en guion +14AA). 6F3E–6F5C pone a cero los cuatro restantes. En la prueba cortó DO, DC, F0 e I6. 7311h pidió AH, 98 928 bytes. 73DB–742Ah vuelve al mensaje pendiente, restaura duración de +0Ah en +04h y reinicia la fase 1 o 6. Se observó 2 → 1 → 2 con nueva petición F0 en la primera actualización.
- Repetir con 11 por 8654h y SH/FF por 879Bh. SH quedó en voz 1 con 63 862 bytes mientras 11 ocupaba la 0. 6F66h mostró los cuatro contadores a cero con B252 todavía a 1. Antes de 7311h la IRQ había liberado B252 y 7316h mostró AH activa. Esta prueba controlada establece el corte al entrar en 15h. La espera de 20h del briefing sigue otra ruta.

### Partida y casos controlados

- **Entrada continua en 000.** Tras agotar AL, mantener ↑ de 0 a 5 s, añadir Mayús de 2 a 5,1 s, Alt de 7 a 9,1 s con → de 7,1 a 9 s, F2 a los 10 s y Ctrl de 10,4 a 15 s. Sondear las cuatro voces aproximadamente cada 50 ms. 01.FST/D4 apareció a 0,503 y 1,508 s, luego seis veces de 2,291 a 4,818 s. No hubo paso en reposo. Durante el lateral, 11.SPC estaba activa al primer cruce y se observó 01 a 8,727 s. Se observaron diez G0/F2, impactos E0/B2, ataques G9, E6 y reinicios I0. El sondeo puede perder voces cortadas entre lecturas. El número de tiradas aleatorias depende de las pasadas de simulación.
- **Puerta 50 de 000.** En 14B9h colocar al jugador en (18,57), EDI=1C2h y llamar a 2E58h. Alejarse a (18,59) y detener en 18B5h. Se observaron simultáneamente DO/D6 con 6 076 restantes, DC/94 con 18 876 e I6/1E e I6/5E con 2 312 cada una.
- **Ataque en 005.** Repetir el [Subducator 54](enemies.md) aislado con jugador (14,93), modo 1 y dos pulsos de 30 ticks. G7/B2 ocupa la voz 0. Tras 54 ticks en 3967h, avanzar DD48h hasta E13Fh. C8A0h detectó al jugador. F318h usa la última posición aceptada (0E0800h,5D8000h). En E142h ya estaba E3/F2 en voz 1 con 13 382 restantes. E158h transfiere después a F0ACh para resolver el daño y los posibles avisos.
- **Artefacto de 009.** En (64,62) llamar a BC00h y tres veces a BCDCh con ranura 0. La recogida dejó las voces libres. Cada uso inició S7/FF con 16 276 bytes. Las voces elegidas fueron 0, 1, 0, siempre con una sola copia activa.

Trazas privadas en `research/validation/im028c/`. SHA-256 de `observations.txt` (espera completa, líneas 1–8) `e3add231d48b7a77a99dcde9d5a268c4960f076a0ed9262807bb5135d568c448`, `skip/observations.txt` (salto y DMA 1–16, puerta 17–20, aviso 21–30, ataque 31–38, artefacto 39–47 y bloqueo 48–53) `1eee41b98ff7d86bdcc4bb508d1abef283479357f44b48612cd268d09ee8a228` y `keys/live.log` (partida 1–122) `44c924cdee353176578d0d26e532406d0c456a4f68a051c5155ea49df2905bd8`.

## IM-028D — Cierre de puertas y fin de DMA

**Confirmado en 000.** Mismo ejecutable y configuración DOSBox-X que en IM-028C. Ghidra en lectura y puntos de parada en CS=0866h. DB19h escribe 9Ch en +8 de las hojas. La llamada de 185Fh a 361Ch procesa el movimiento, los actores y los proyectiles antes del barrido de 1862h. E6ABh y ED19h pueden restablecer 20h en la cadena vinculada. En 187Ch y 1884h se exige +7=FFh y +8=9Ch. Cada pasada que cumple ambas condiciones alcanza 18B2h con DL=14h. Por tanto el cambio inicial de fase por sí solo no prueba una orden de cierre.

1. En 14B9h, colocar al jugador en (19,5 / 58,5), rumbo B00h, y al actor 17 en (18,5 / 55,5). Su registro empieza en GS:5EFCEh + dword de GS:5EFBCh + 17 × 34. Tras 2FACh observar la pareja desde GS:5EFCEh + 450 decimal, dos registros de nueve bytes. En tres pasadas de DB19h con EDI=450 ambas hojas pasaron de 9Ch en 185Fh a 20h en 1862h. En 18BEh seguían abiertas y no se añadió DC.
2. Como control, borrar el enlace +28 y mover X del actor a 208000h. Desde el siguiente DB19h, cuatro pasadas en 9Ch reiniciaron DC/94 con 18 876 bytes. En las tres siguientes, con 98h, quedaron 18 476, 18 076 y 17 676. El número de pasadas depende del tiempo de simulación. Cuatro no es un límite del controlador.
3. Repetir el salto de AL y observar dos mezclas ordinarias tras 643Bh, deteniéndose en 6332h y 6449h. B252 quedó a cero y las cuatro longitudes a cero. La segunda mezcla ya había sobrescrito también 547Ch con 400 bytes 80h. La reutilización de la salida anterior dura una sola IRQ vacía. Una nueva orden admitida permite volver a mezclar datos.
4. Tras el control de puerta, situar al jugador en (33,5 / 123,5) y sondear GS:A62Ah cada 50 ms durante 22 s. Se observaron al menos 20 inicios de I0/1E. A 4,191, 4,240 y 4,289 s aparecieron sucesivamente en voces 0, 1 y 0 con 13 612, 14 012 y 14 012 bytes restantes de 14 412. El original admite reinicios rápidos con el jugador inmóvil. Este sondeo puede perder órdenes y no establece una frecuencia objetivo.

Registro privado `research/validation/im028d/dos/observations.txt` (DMA 1–10, puerta 11–38, reposo 39–142), SHA-256 `315d1cdd0cb981d7f4dee8bc7ef0b5e8afaa4b5080f7e40a5cef8210748edb3a`.

## Seguimiento de IM-033

En el nivel 000, con la posición inicial, sin HUD y sin entradas durante 22 segundos, [audio_events_dos](../../tests/audio_events.cpp) registraba hasta 001F 26 solicitudes I0/1E. A 30, 60 y 144 presentaciones por segundo coinciden todos los ticks. Las solicitudes séptima y octava se producen en 2020 y 2024. El sondeo DOS de IM-028D admite reinicios rápidos. Su resolución de 50 ms y la distinta cadencia de la simulación impiden deducir una separación mínima DOS de cuatro ticks o exigir exactamente 26 órdenes. Desde [001G](../integration/modern-001.md#woe-modern-001g), los seis sorteos de celda por ciclo cambian la secuencia disponible para los actores. El ensayo conserva la traza histórica y comprueba también las 36 solicitudes actuales a las tres frecuencias, incluidos los ticks 4432 y 4436. Ambas trazas son referencias nativas. Se conserva la política de voces. IM-030 conecta SK/3F y el cambio al menú. IM-033 incorpora el llamador 1Fh de [003 y 009](scenario-interaction.md).
