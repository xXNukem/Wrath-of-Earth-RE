# IM-029A — Música original

**Confirmado en la edición de referencia.** El juego carga un controlador AdLib que contiene seis composiciones, sus instrumentos FM y el secuenciador. La música continúa durante las voces. La presentación que precede a una carga y el briefing que la sigue pueden tener músicas distintas. [Inventario y huellas](../reference/im029a-music.csv) · [Integración y comparación nativa](../integration/implementation.md#im-029b--reproducción-musical-nativa).

## Fuentes y dispositivos

Se usaron los [SHA-256 y segmentos de IM-028A](audio.md#referencias) para WOE.EXE, WOE.RSC, WOE.CFG, N_SETUP.DRV y SND.BIN. Ghidra en solo lectura y comprobación en DOSBox-X. IP del host en hexadecimal, Ghidra 1042h y DOS 0866h en esta ejecución, archivo 0620h + IP. Datos FS en 17A0h, archivo F9C0h + desplazamiento. GS tiene base lineal 100000h. Los offsets con prefijo + pertenecen al recurso indicado.

**Configuración.** En [N_SETUP.DRV](../original/driver-payloads.md), +EFD1 inicia la puesta a cero de diez bytes compartidos mediante +F0ED. +F5AA–F657 lee la configuración decimal con nombres en +EDEE + 2i y destinos en +ED62 + 4i. Se amplía la observación de [RE-004](../original/driver-debugger.md).

| i | Nombre y offset | Destino de 1 byte | Línea y valor de WOE.CFG |
|---|---|---|---|
| 0 | music_device +EE36 | GS:B27C | 26, 1 |
| 8 | music_active +EFC4 | GS:B276 | 34, 250 |

En SETUP.COM (SHA-256 `cd1cd9576cde033984920fa61d0a4283bef138adb9eb5fbd1ecc6bff04584a3e`), subir tres veces y pulsar Espacio abre «Select Music Driver». Las elecciones son «No Music» y «AdLib - and Compatible», además de salir sin cambios. En esta edición no se encontró selector musical MIDI, Roland, GUS o altavoz. Sound Blaster para PCM se elige aparte. El programa utiliza el subconjunto melódico de dos operadores compatible con OPL2, sin escrituras al segundo banco de OPL3. Esto no identifica el chip físico de cada tarjeta compatible.

| music_device / music_active | Ensayo hasta 0428 y primera A0 en DOSBox-X |
|---|---|
| 0 / 250 | Omite el controlador. |
| 2 / 250 | 0422 fuerza dispositivo 0. |
| 1 / 0 | Detecta, prepara la composición 0 y deja GS:B260 a cero. No avanza. |
| 1 / 250 | Detecta, prepara 0, ajusta volumen y habilita avance. |

**Recursos.** Entrada 189 desde cero de WOE.RSC, inicio 745DB3h, tamaño 254Ch (9 548 bytes). SND.BIN es una imagen de código y datos de 16 bits con entrada +0000. Importar como binario x86 de 16 bits en modo real con origen cero. En esta ejecución GS:B25A contiene el puntero lejano 445C:0000, segmento en B25C. Sumar el offset local a 745DB3h para localizarlo en el archivo. Las secuencias y el banco están en esta imagen. [A?.SND](../original/woe-rsc.md#rsc-008--spc-and-other-proprietary-resources) contiene órdenes de presentación. No hay que abrir un fichero musical por nivel.

## Interfaz con el juego

Los 15 sitios directos se localizan buscando `65 FF 1E 5A B2` en WOE.EXE. El host hace PUSHF y CALL FAR GS:[B25A], AH indica función y AL argumento. +0000 habilita interrupciones, guarda BX, CX, DX, SI, DI, DS y ES, iguala DS y ES a CS y ejecuta CLD. Comprueba +004C para evitar reentrada y AH < 1Ch. Hasta que +0053 vale FFh solo atiende detección. Después llama al offset de 16 bits en +007A + 2·AH. Restaura registros y retorna con IRET en +0049. AX puede cambiar.

| IP host | AH y destino en SND.BIN | Operación |
|---|---|---|
| 03E8 | 00, +04D7 | Detección. AL=FFh indica éxito. |
| 03F5, 08D4, 0D70, 5509 | 02, +06A1 | Seleccionar desde el principio. AL=0 en los tres primeros, tabla de niveles en el último. Ignora AL ≥ 6. |
| 0415, 08E0, 0D7C, 4514, 54F7, 5515 | 08, +0619 | Volumen AL. 54F7 usa cero y los demás GS:B276. |
| 6243 | 03, +072F | Paso de reloj desde IRQ0. |
| 453F, 4508 | 04, +09C5 y 05, +0A27 | Soltar notas y suspender, reanudar si +0054 sigue activo. |
| 0BD5 | 01, +0549 | Soltar notas y borrar la detección en +0053. |

En 03AD–0422 el host busca FS:174D con 5846 y carga con 58A4, límite 4200h. El fallo de búsqueda va a 5020 y el de detección a 0422 según el código. +04D7 escribe 01=20, 04=60/80 y prueba el temporizador con 02=FF y 04=21. Espera estados 00 y C0 con máscara E0 en el puerto base, restablece el temporizador y escribe 08=00 y BD=40. +0552 recibe registro en AL y valor en AH. Los OUT de +0558 y +0562 van a 0388h y 0389h, con esperas mediante PIT 2 en +056C (43h, 42h y 61h). Estas esperas separan escrituras. El reloj de la partitura usa PIT 0.

**Medición adicional de IM-029B.** Desde la primera entrada en 6243, detenerse en cada OUT de datos (445C:0562) sin cambiar el controlador. Con la configuración indicada abajo, muestrear PIC_Ticks, CPU_CycleMax, CPU_Cycles y CPU_CycleLeft. En cada parada CPU_Cycles fue cero. La diferencia de `PIC_Ticks × 20000 − CPU_CycleLeft` dividida por 20 da microsegundos emulados. Las primeras 33 posiciones distintas de `research/validation/im029b/spacing/clocks` dieron 32 intervalos de 48,45 a 52,45 µs, media 49,05625 µs. Se mide el conjunto de esperas e instrucciones entre dos escrituras. La cifra depende de la máquina emulada y de la rama del intérprete.

## Reloj, estados y formato

0ABB programa PIT 0 en modo 3 con divisor 1233h (4 659). IRQ 08h entra por 61B1. En 6218–6248 con B260=1 y dispositivo 1 decrementa B25E de ocho bits. Al llegar a cero recarga B25F=5 y llama al controlador. Desde 03FA el primer contador vale cero y desborda a FFh. El contador de CS:624D marcó 0100h y 0105h en las dos primeras llamadas. La selección de otra pieza conserva el divisor en curso. 14B2 reinicia el contador general CS:624D sin reiniciar B25E.

Con PIT nominal de 1 193 182 Hz hay 256,1026 interrupciones/s y después del arranque 51,2205 llamadas/s. En +077B, si +004D está activo, se suma el tempo de +0050 a la fase de ocho bits +0052. Solo el acarreo procesa una fila de los siete canales en orden 0 a 6 (+0791–0821). Desde FFh, con tempo constante, la fila j desde cero empieza en la llamada `floor(256·j/tempo)` desde cero. El tempo expresa un incremento de fase. Para obtener filas/s usar `1193182·tempo/(4659·5·256)`. Conservar la fracción al repetir patrones.

**Cabecera.** En +1235 + 15·selector hay un byte de tempo y siete punteros absolutos de 16 bits little-endian a listas de patrones. Cada lista contiene offsets de 16 bits a flujos de bytes. +06A1 suelta las notas, limpia +004D, +0054, +0055, +0057 y 42 palabras en +05B6, copia el tempo a +0050/+0051 y pone +0052 a FFh. +0719 inicializa cada canal. Al salir +0056=FFh, +0059=3Fh y +004D/+0054=FFh. En +0BC5 hay otras rutas condicionadas por +004E/+004F que no se activaron en las seis piezas.

| Desplazamiento desde +05B6 + 12·canal | Tamaño | Estado |
|---|---|---|
| 0, 2 | 2 bytes cada uno | Base de la lista y posición actual en ella. Inicialmente iguales. |
| 4 | 2 bytes | Cursor del patrón. Al inicio es la primera palabra de la lista. |
| 6, 7 | 1 byte cada uno | Cuenta atrás inicial 1 y duración que se recargará. |
| 8, 9 | 1 byte cada uno | Programa y último valor Bn sin bit de ataque. |
| A, B | 1 byte cada uno | Ajuste de frecuencia baja y transposición local. |

**Intérprete.** +094B decrementa la cuenta. Si llega a cero, +0954 consume hasta un evento con duración. +09B5 guarda SI y recarga el contador. Comandos hexadecimales, argumentos de un byte salvo indicación. Despacho de 80–8B en +00B2.

| Byte | IP local | Acción |
|---|---|---|
| 00–7F | +097A | Nota con duración. Calcula n = (byte + [+0055] + local B) módulo 256. Escribe B0+c sin ataque anterior, A0+c con el byte bajo de tabla [+00CA+n] + ajuste A + 3, después B0+c con [+0136+n] OR 20h. Guarda el valor alto sin ataque. Las tablas tienen 108 posiciones cada una. |
| 80, 81 | +096C, +09B5 | Soltar nota o mantener sin escritura. Ambas consumen la duración. |
| 82 | +084C | Siguiente palabra de la lista. Si vale cero volver a la base. Leer el nuevo patrón inmediatamente. |
| 83 | +09BF | Fin, borra +0054 y pasa a soltar. |
| 84, 85 | +0861, +0868 | Transposición local o global. E8h equivale a −24 por suma de ocho bits. |
| 86 | +086F | Cargar programa FM. |
| 87 | +091B | Ajustar atenuación de portadora a `63 − max(0, (arg AND 63) − (63 − maestro))`, conservando los dos bits superiores del programa. |
| 88 | +0840 | Sustituir base y posición por el puntero absoluto de dos bytes que sigue. Cargar su primer patrón. |
| 89, 8A, 8B | +0836, +082F, +0825 | Tempo, ajuste de frecuencia baja o periodo y contador de desvanecimiento. |
| E0–FF | +0959 | Duración de 1 a 32 filas, byte − DFh. Seguir leyendo. |

83, 89 y 8B están en el código y no aparecen en los recorridos verificados. AH=06 (+060A) también arma el desvanecimiento con periodo 1. +072F resta dos unidades de volumen por vencimiento hasta parar al llegar a cero. Ninguna de las transiciones identificadas pide este efecto.

**Banco.** +01A2 contiene espacio para 64 punteros de dos bytes. +0222–04D6 encaja en 63 registros de 11 bytes. No tratar cada índice como instrumento válido. Por ejemplo, las posiciones decimales 37 y 46 apuntan a +0014 y +0E6C fuera del banco. Los diez índices usados son 0, 1, 2, 5, 6, 7, 8, 9, 23 y 24. Sus offsets respectivos son 0222, 022D, 0238, 0259, 0264, 026F, 027A, 0285, 031F y 032A.

+086F escribe primero cinco bytes para la portadora en registros 60, 80, 20, 40 y E0 más el desplazamiento de operador (03, 04, 05, 0B, 0C, 0D o 13 según canal). Siguen cinco para el modulador en el mismo orden restando tres al desplazamiento y un byte de conexión y realimentación en C0+c. Para el byte 3 conserva KSL en los dos bits altos y aplica `min(63, (dato AND 63) + 63 − maestro)`. +0619 guarda AL en +0056 y AL desplazado dos bits a la derecha en +0059 (maestro). +0671 vuelve a aplicar el nivel a los siete canales. A volumen 250 el maestro es 62.

## Composiciones y continuidad

Los números son selectores de AL, sin títulos atribuidos. Los niveles se expresan en hexadecimal. FS:2DF0 da `4 2 3 4 5 4 2 3 5 3 5 2` para 000–00B. El tiempo es la duración media del periodo conjunto de órdenes una vez estabilizado, sin la espera inicial.

| AL | Cabecera | Uso comprobado | Tempo decimal | Filas por periodo | Segundos |
|---|---|---|---:|---:|---:|
| 0 | +1235 | Título, menú y retorno tras partida | 43 | 11 968 | 1 391,0704 |
| 1 | +1244 | Solo al invocarlo directamente en el controlador | 43 | 1 568 | 182,2525 |
| 2 | +1253 | 001, 006, 00B | 73 | 1 344 | 92,0179 |
| 3 | +1262 | 002, 007, 009 | 43 | 1 536 | 178,5331 |
| 4 | +1271 | 000, 003, 005 | 50 | 640 | 63,9744 |
| 5 | +1280 | 004, 008, 00A | 44 | 768 | 87,2378 |

Las líneas repiten independientemente. En 0 cinco tienen periodo 1 088, otra 64 y otra 704. Su mínimo común múltiplo explica el periodo largo. La repetición de escrituras por fila no implica que la fase fraccionaria, las envolventes o el PCM vuelvan a su estado inicial. Ninguna pieza alcanzó un fin natural. No se halló un uso de 1 en los cuatro sitios de selección del host.

**Situaciones verificadas en DOSBox-X.** Para distinguir continuidad de reinicio se compararon AX, el divisor B25E, +0050–0055 y los cursores desde +05B6. Un mismo programa o tempo por sí solo no identifica la composición.

| Situación | Secuencia observada |
|---|---|
| Arranque sin saltar | 0448 llama a 0C00. A0, A1, A2, CREDITS.BIN, A6 y A5 conservan 0 hasta 044B. También avanza en la espera de menú 05C2–05C5. |
| Demostración automática | Dejar vencer 05C2 (CX=FFFFh en 05C5). 0C84 repite la presentación con 0. La primera palabra de 00.DAT es 0002h y 0D08–0D0B la copia a GS:98C8. 0D50 llama a 1441. En 5509 se observó AX=0203 y en 155A la lista 1E16h. Al interrumpir con Espacio, 0D70 seleccionó 0 y 0D7C aplicó volumen. En 0D81 se verificaron lista 1508h y fase FFh. |
| Nueva partida y briefing | A4 todavía usa 0. En 1453, si cambia el nivel, 14A6 llama a 54D3. Volumen cero, selección y volumen configurado preceden a la entrada en 000. La pieza 4 ya avanza en 14B9, durante H0 con AN y AL (794F y 79D8) y al jugar (155A). Saltar páginas no vuelve a seleccionarla. |
| Cambio de nivel | 001 → 006 vuelve a seleccionar 2, fase FFh y primera lista 1C08h desde el inicio. En 006 → 006 la comparación de 1453 evita la carga y conserva estado. |
| Secuencia especial | Desde 003, A3, A4 y A9 en 4AFC conservan 4 incluso cuando GS:98C6 ya dice 004. Solo en 5509 llega AX=0205. El briefing de 004 y el juego continúan con 5. |
| Victoria y créditos finales | En 00B continúa 2 durante A8, ENDGAME.BIN y CREDITS.BIN (4D2C y 4FED). En 1D47 se toma el resultado de victoria. 20BD y 08B7 conducen a la selección de 0 en 08D4, volumen en 08E0 y menú por 08E5 con salud FFFFh. |
| Derrota | En la rama de 003 con salud cero en 7C2E aún avanza 4. Al volver por 20BD se reinicia 0 antes de 08E5, 08F8, 09CB y menú. |
| Salida | El código de salida restaura el PIT en 0B2E. En la prueba desde 0BB3, 0BCC desactiva B260. 0BD5 llama a AH=01. En 0BDA se observaron +004D y +0053 a cero. |

**Pausa musical.** Desde opciones (0603 → 4400), 44E3 incrementa GS:B276 de 25 en 25 hasta 250 y después pasa a cero. En cero AH=04 borra +004D–004F y envía liberaciones B0–B6, B8 y B7. 4544 desactiva B260. Se conservan +0054, fase, listas y duraciones. Al reactivar, AH=05 habilita +004D si +0054 lo permite, AH=08 aplica volumen y 4519 habilita B260. No se reatacan las notas suspendidas. En la prueba 250 → 0 → 25 → 50 durante SPC se mantuvieron fase 2Fh y divisor 04h al desactivar y volver a activar. El maestro pasó de 62 a 6 y después 12. Este resultado corresponde al control musical. El menú por sí solo deja avanzar la pieza.

## Verificación reproducible

DOSBox-X 2026.12.01, revisión 5ca87b1, macOS ARM, SDL2, 386 normal, 20 000 ciclos fijos, 16 MiB, EMS desactivada, SB16 en 220h, IRQ 7, DMA 1. Montar únicamente copias privadas en investigación. N_SETUP.DRV puede reescribir WOE.CFG al salir (+F66A, +F758, +F79B y +F850).

1. Ejecutar WOE.EXE con el depurador. Detenerse en 03E7, 03ED, 0428 y dos veces en 6243/6248. Leer GS:B25A–B260 y los estados citados. Registrar los sitios de la tabla de llamadas. Observar las presentaciones en 4AFC (AX) y 4D2C (FS:SI). Hacer una pasada sin entrada y otra con Espacio, nueva partida y avance de páginas.
2. Para aislar la carga desde 14B9, fijar en RAM la palabra GS:98C8 y reanudar en 1453. Probar 001, 006, 006, 002, 003, 004, 005, 007, 008, 009, 00A y 00B. Comparar 5509 y 551A con 14B9. Para opciones entrar en 44E3 y detenerse en 441B, intercalando dos pasos por 14B9 con la música desactivada. La prueba de cierre entró en 0BB3.
3. Para la transición completa desde 003, en 14D7 usar variables de escenario con base GS:9E7CE, índices decimales 7=16 y 509=510=1, y centrar al jugador en (8,113). Para la derrota usar 7=16 y 509=510=0. Para la victoria en 00B poner a 5 los tres bits bajos del byte 15 de los actores 8–11, registros de 34 bytes en GS:5EFCE + dword GS:5EFBC. Son estímulos controlados en RAM. Se observaron las ramas originales posteriores, sin completar una campaña manual.
4. Para verificar cada pieza de forma independiente, partir de una copia limpia de SND.BIN por selector. Llamar con AX=0000, 0200 + selector, 08FA y después 0305 tantas veces como indica `calls` en el CSV. Registrar en +0552 antes de cada escritura, manteniendo los OUT originales. Cada registro ocupa seis bytes, índice de llamada desde cero (u32 little-endian, FFFFFFFFh durante preparación), AL y AH. Incluye las 25 escrituras iniciales (9 detección, 9 liberaciones y 7 niveles). Esta prueba acelera las llamadas y separa el orden lógico del tiempo real.

En la estación local, `python3 -B tools/capture_im029a.py` ensambla la sonda de `tools/im029a_trace.s` con Clang, ejecuta DOSBox-X y comprueba la captura en una carpeta nueva bajo `research/validation/im029a/`. `python3 -B tools/verify_im029a.py` comprueba solo el inventario o acepta `--traces DIRECTORIO` con T0.RAW a T5.RAW. Herramientas locales excluidas de Git. La sonda instrumenta únicamente la copia en RAM y retoma en +0558.

En la estación de medida, los registros privados bajo `research/validation/im029a/` son `opts.log` (configuración), `dos/observations.txt` (líneas 1–8 reloj, 9–31 entrada y opciones, 32–67 niveles, 68–95 finales y salida), `change/observations.txt` (003 → 004), `synth2/observations.txt` (introducción completa) y `demo/observations.txt` (espera, demostración e interrupción). Las capturas son locales y no se distribuyen.

**Lectura del CSV.** Cabecera y listas en hexadecimal, instrumentos y periodos en decimal. Para cada canal seguir (base, posición) hasta la primera repetición y sumar duraciones del ciclo. Comparar las listas completas de escrituras por fila, incluidas las vacías y los valores repetidos. `stable_from` es la primera fila del sufijo medido que coincide al desplazarlo un periodo. Se comprobaron al menos dos ciclos completos y se descartaron los divisores propios más cortos. `sha256` cubre la captura binaria completa. Las ejecuciones independientes coincidieron en 260 000 llamadas de avance, 494 138 escrituras, 137 728 ataques y 5 893 cargas de programa verificadas contra el banco. También se rechazaron cabecera truncada, puntero fuera de rango, comando desconocido, programa fuera del banco, ciclo sin duración, traza truncada y escritura fuera de fase.

### Sonoridad y coexistencia con PCM

Con el juego completo usar `oplmode=opl2`, `oplemu=nuked`, `oplrate=49716`, mezclador a 48 000 Hz y captura multipista de DOSBox-X. En esta configuración concatenar en orden los bloques de audio de `movi` en el AVI multipista, PCM estéreo de 16 bits little-endian. Medir el canal izquierdo de 00wb (SB), 01wb (FM) y 02wb (altavoz). Las posiciones se cuentan en marcos desde cero.

| Ventana | Marcos | Marcos con SB y FM simultáneamente distintos de cero |
|---|---:|---:|
| 03E7 hasta segunda entrada en 4AFC (A1), sin teclas | 355 344 | 0, solo suena FM |
| Selección 5509 de 000 hasta 79D8 de AN, sin saltar | 667 536 | 473 500 |
| Desde 155A tras saltar, arriba 4,5 s, F2 0,2 s y Ctrl izquierdo 5 s | 487 056 | 484 810, incluye cola de AL |

En 794F se observó GS:B252=1 (SPC). El IRQ musical siguió avanzando. Los siete canales FM están separados de las cuatro voces digitales y de la exclusividad de SPC en [la ruta PCM](audio.md). La última ventana mezcla varias fuentes y no atribuye cada marco a un efecto concreto.

Dos arranques independientes dieron el primer marco FM no nulo en 47 983 y 47 973. Alinear allí y comparar seis ventanas consecutivas de un segundo. RMS de la primera captura en unidades PCM de 16 bits, sin quitar la componente continua, 3323,511 / 3651,799 / 4558,672 / 4573,232 / 4441,567 / 4729,913. La similitud coseno de los 288 000 valores fue 0,9991436 y difirieron 190 371 muestras. Usar la huella exacta para registros y estas medidas para caracterizar la variación del emulador. Quedan abiertos el espaciado exacto en otras ramas y máquinas, la respuesta de tarjetas físicas, la escucha del propietario y cualquier uso adicional del selector 1.
