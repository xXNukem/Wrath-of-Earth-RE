# IM-018A — Interacción con el escenario, nivel 000

Espacio prueba puertas centradas en 1042:2DC8h. Una puerta bloqueada consume el uso. Si queda disponible, 27D1h llama a 6894h con SI=6. 2EFCh busca puertas por celda. [IM-017B](normal-renderer.md#im-017b--puertas-del-nivel-000)

El sexto flujo de 000 (+4589Fh) contiene el guion en GS:8E7CEh. Su palabra +06h apunta a 0564h. Con profundidad GS:E814h ≤10000h, 6894h copia celda central GS:E812h y cara GS:F096h a FS:4BA2h/4BA4h. El predicado 0Bh compara ambas en 809Ch.

La tabla CS:690Eh despacha acciones. 03h escribe A3 (GS:257DA2h+256y+x). 06h cambia el bit 7 de +03h y sigue +06h en los registros GS:5EFCEh+9i. 08h escribe la textura en +04h.

En DOSBox-X, Espacio en (78,25), cara 2, cambió A3 (97h→9Ah) y desbloqueó la puerta 188 (82h→02h, fase +08h=0). En (83,36), cara 3, desactivó el campo 28–36 (A9 20h→00h). Los controles (101,17), (110,26) y (113,5) desbloquearon la puerta 180 al alcanzar los tres A4h en A3.

El acceso (117,72) exige identificador 8, cara 1 y A3=56h (guion +0A58h). Las paredes (79–81,0) emiten mensajes (1Ah). Una clase independiente de terminal sigue sin confirmar.

Según VORTEX-ARCH-001, Vortex (`c2f5e35`, limpio) proyecta segmentos y desplaza hojas. WoE interpreta condiciones, enlaces y acciones.

Captura `research/validation/im018a/observations.txt`, líneas 3–9, SHA-256 `e0714c15729f87153ebe4775431815589976070f368b95113b4f6c8884f97694`.

## IM-018C — Efectos del guion

WOE.EXE, segmento 1042h, despacho CS:690Eh.

| Acción | Comportamiento original y dependencia |
|---|---|
| 05h | 6AC2h escribe 5 en GS:A1FAh. 2449h consume el uso alternativo. 8EB9h dibuja y decrementa el contador. WoE comunica el consumo. La animación depende del HUD. Espacio conserva su espera de 100h ticks. |
| 09h | 6C11h evalúa un operando, lo descarta y escribe nivel actual + 1 en GS:98C8h. 1453h compara con GS:98C6h y 14A6h llama al cargador. WoE entra en 001. IM-032 incorporó la transición de paleta. |
| 1Ah, 26h | 762Eh encola texto mediante 83E0h. 7B7Dh dibuja texto mediante D210h. Dependen de la interfaz. |
| 20h–25h | 7931h espera y anima. 79F9h restaura H4.PCX. 7A4Ah carga Hn.PCX. 7ABEh redibuja. 7AE4h selecciona un recurso de animación. 7B3Bh traza una línea VGA. Dependen de la presentación 2D original. |
| 2Ch, 37h | 7CBDh pide un SMP posicional en el centro de la celda. 7EDDh pide un SPC exclusivo mediante 8654h. [IM-028A documenta operandos, ejemplos y avisos de 15h y 1Ah](audio.md#guiones). [IM-028B](../integration/implementation.md#im-028b--audio-en-partida) conserva el orden de las señales y solo las publica si se confirma el guion. |

El acceso por identificador requiere inventario. DOSBox-X, `research/validation/im018c/game.log`, líneas 4772, 5052 y 5539, SHA-256 `5646ec2696a9fc8689fb7891c9bcc5f1fdd8787b1b8acaaa29ab7a8217447193`. Tras Espacio en (78,25), A1FAh=05h. Desde (4,0), el par actual/solicitado recorrió 000/001→001/001.

## IM-033 — Inventario de guiones y muestreo ambiental

### Evidencia DOS

WOE.EXE SHA-256 `bf7993043dc648024656950845a52249875bd91f72def9b8eb3fbc4c4171b3d8`, WOE.RSC `3bbf4ebd7abfe4b58e253a05ebee29ea3fcad8f8f9cf0c3291f24e53c6fdc876`. Los IP corresponden a CS 0866h en DOSBox-X, segmento 1042h en Ghidra y desplazamiento 620h + IP en el archivo.

Para repetir el inventario, leer `LevelData::script_stream()` y recorrer las once palabras LE16 desde +00h hasta +14h. Saltar los ceros y seguir las dos ramas de 00h, las 256 entradas de 01h salvo FFFFh, las continuaciones y ambos operandos de las expresiones de cortocircuito. Contar una vez cada desplazamiento por nivel, incluido 04h. El directorio de texto empieza en +16h. +0Ah carece de llamadas en estos recursos.

| Nivel | Acciones | Expresiones |
|---|---:|---:|
|000|599|1321|
|001|572|1549|
|002|360|969|
|003|819|2317|
|004|53|120|
|005|196|447|
|006|825|1889|
|007|365|745|
|008|1061|2205|
|009|1038|2137|
|00A|245|580|
|00B|19|45|

Total de 6152 acciones y 14324 expresiones. Se usan 52 códigos de acción de 00h a 38h, excluidos 02h, 0Fh, 11h, 12h y 33h. Aparecen los 29 operadores 00h–1Ch. El inventario identifica instrucciones presentes, incluso en rutas cuya activación natural sigue sin demostrarse.

| Acción e IP | Llamadores y operación comprobada |
|---|---|
|0Ch 6D0Ch, 13h 6E65h, 30h 7D92h|003 +00h. 26 tríos modifican los cuatro bits bajos y altos de A5 y escriben A3 como 03h.|
|0Dh 6D46h, 10h 6DDCh|227 celdas y 29 rectángulos inclusivos A0. +10h en 002, 003 y 008. +00h en 006 y 008. 7F31h ordena los extremos.|
|1Eh 7732h|003 +06h en (77–79,45), cara 2. Destinos 183, 182, 181, X=17,24,31, Y=23. El dígito V[2–4] indexa las palabras de FS:4B8Ch en la página LIB 184. Copia 16 filas de 16 bytes desde ese desplazamiento a (63−X)×64+Y. Ambas filas retroceden 64 bytes.|
|1Fh 77DCh|003 +00h en +07CFh y +07D9h, selector 18. 009 +10h contiene 21 llamadas con selector 13. Argumentos rumbo, X, Y, selector. DCB8h reserva una entrada o salta a 7918h sin sonido si se agotó el grupo. El centro de celda, propietario FFFFFFFEh, tipo y vida preceden al movimiento. 78F8h selecciona los cuatro ejes de DD48h mediante 8 + (rumbo >> 10). 7836h solicita el efecto posicional del selector.|
|31h 7DBFh|006 +00h, 336 escrituras del índice base LE16 en +4 de los registros de siete bytes de objetos de celda.|
|34h 7E56h|008 y 009 +00h, panel bajo el jugador con imagen 173 y 10 respectivamente. Aplica la potencia del selector 19 mediante F0E4h, sin el aviso 11 ni el cambio de panel que preceden a esa entrada.|

18D6h comprueba el intervalo ambiental de 64 ticks. 1AF2h reduce los bytes no nulos V[256..508] en GS:9E8CEh. V[509..511] pertenecen al reloj separado. 1B18h llama al guion con SI=0. En 003, al pasar V[257] de 1 a 0, se generan dos registros CAh de vida 666 en (126,78) y (126,7), con direcciones 0Bh y 09h, y se recarga 10. En 009, entrando en (20,63), se observa C5h, dirección 0Ah y origen (29,63).

Validación controlada en DOSBox-X con nivel solicitado en 1453h, paradas en 14D7h, 1AF2h, 1B15h, 1B1Bh y 7902h. En 006 se inyectaron V[2]=5 y V[4]=5 antes de entrar. La inicialización dejó V[2]=0. La primera llamada periódica lo cambió a 1 conservando V[4]=5, con V[257]=15, V[258]=8 y base del objeto 88 igual a 473. En 003, V[256]=4 antes del muestreo dejó A3=3 y A5=A8h en (64,89). Con SI=6 y FS:4BA2h fijado a (77,45,2), la página 183 tras el primer uso coincidió con la copia calculada, SHA-256 `d8a48072ec72ef8f38e6dfdaf4bc7f7f1633106c7d3af1551e1ceb8574e27fbe`. Son pruebas con entradas controladas. La activación de 34h se contrastó estáticamente.

Evidencia privada en `research/validation/base-final-001/scripts`. `inventory.py` genera `sites.txt` con SHA-256 `43c099cbd097793137157f8f7f4ad65e879a9e223dffa61c0ca702820c72ce55`. Las sondas `dos/test*.py` produjeron `dos/observations.txt` con SHA-256 `b9bdfcf0b7923ca5e6f406cf048c6992f6a2156367ea404d4dedc3f52126dc2a`.

### Reconstrucción

`PlaySimulation` comparte el intervalo ambiental del jugador con `Level::sample_scenario`. `Level::update_periodic` sigue permitiendo probar el evento aislado del reloj del traje. `LevelScript` reconoce los códigos inventariados, mantiene los contadores en el registro de reversión y publica los efectos externos tras confirmar el evento. `LevelRenderer` conserva las páginas originales y aplica los dígitos mediante `vortex::blitIndexed`. Cuando cambia una sola página, WoE comunica su índice a IndexedGridScene. Vortex comprueba la disposición y las regiones compartidas antes de elegir entre actualización parcial y sustitución completa.

Ejecutar CTest con `-R 'script_actions|level_progression_dos'`. Incluye reversión ante un código inválido, temporizadores, lanzadores, daño, bases de imagen, A0, A3 y A5. La prueba Metal compara la imagen de 003 con la CPU y esta con la copia por filas independiente. El reconocimiento estático de los códigos y estas pruebas focalizadas no acreditan todas las combinaciones de condiciones de campaña.

La prueba privada `scripts/cycle.cpp` de IM-033 recorre dos veces las diez cifras en (77,45), desde (77,44), rumbo 400h, escala 1 y un hilo. En Release coincidieron la copia independiente, CPU y Metal en los veinte cambios. El primer render CPU tras cada cambio, incluyendo el reemplazo del atlas cuando existe un dispositivo Metal, costó 69,33/75,22 ms (P50/P95) con dispositivo y 0,178/0,309 ms sin él. El render CPU consecutivo sin cambio, con el dispositivo activo, costó 0,164/0,174 ms. Las mediciones excluyen el dibujo Metal y la descarga de comprobación. Esta medición previa motivó la [actualización parcial de IM-034](../integration/base-final.md). Registros `metal-measure.log` y `cpu-measure.log` en la misma carpeta.
