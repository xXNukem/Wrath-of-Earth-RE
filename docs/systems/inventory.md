# IM-022A — Inventario, recogida y uso

Las direcciones de código corresponden a WOE.EXE, segmento Ghidra 1042h, CS 0866h en DOSBox-X y desplazamiento de archivo IP + 0620h. Los identificadores y desplazamientos siguientes son hexadecimales. Las coordenadas y cantidades de objetos son decimales. [Ejecutable de referencia](../original/file-inventory.md) · [Inspección de las rutinas](../../research/validation/im022a/ghidra.log)

## Recursos y registros

| Fuente | Formato y consumidor |
|---|---|
| WOE.RSC, primer flujo de cada nivel | Cuarto descriptor en +29C12h. Contiene desplazamiento LE32 relativo a +29C18h y cantidad LE16. Cada registro ocupa tres bytes, ID, X, Y. En ejecución, GS:5EFC8h y 5EFCCh apuntan a la lista y dan su longitud, con base GS:5EFCEh. |
| N_SETUP.DRV, E5CDh | 77 descriptores de seis bytes. Puntero LE16 al nombre seguido de selector de efecto, magnitud, admisión y aplicación automática. F557h–F58Ah los expande a ocho bytes en GS:39096h. El puntero de nombre pasa a LE32 mediante `37F06h + puntero − E79Bh`. Los nombres usan la fuente del HUD y terminan en FFh. Los 77 descriptores coincidieron con la memoria DOS. |
| Suelo, N_NORM.DRV | 0D99h–0EA1h crea nodos tipo 5 para celdas visibles con profundidad ≥54B6h. 0DCEh–0E83h proyecta el centro de la celda y 3325h dibuja el sprite. La imagen se elige con la base LE16 y la fase de +2 en GS:38F06h + 4×ID. N_SETUP.DRV aporta esa tabla desde E499h. Los flujos 1 y 2 de 999 coincidieron byte por byte con GS:397B6h y GS:393B6h. |
| HUD | AF8Bh toma la palabra de FS:52B9h + 2×ID. BB74h usa su valor dividido por cuatro como índice de pieza. El tercer flujo de 999 coincide con GS:667CEh. Las piezas de inventario codifican tramos por plano y dos índices de cuatro bits por byte. [Decodificador de IM-019](../../src/resources/hud_bank.cpp) |
| Instancias de IM-016 | El byte +13h de la instancia de 22h bytes guarda el objeto asociado. En 000, las instancias 13, 40 y 101 contienen las tarjetas azul, oro y verde. E0B1h–E0FCh deposita `valor & 7Fh` en la celda de la entidad para valores menores que FEh. La activación por combate pertenece a IM-025. |

| ID | Objeto o familia |
|---|---|
| 00–06 | Plasma, energía, cohetes, cohetes guiados, potenciador, botiquín y Robo-Doc. Aplicación automática. |
| 07–0A | Tarjetas roja, verde, azul y oro, en ese orden. |
| 0B–15 | Artefacto, transformador, módulo de ascensor, unidad de rastreo, caja de herramientas, extintor, tres portapapeles, cortador láser y carga sísmica. |
| 16–18 | Mina inactiva, ECM y lanzador múltiple. Las variantes 19–25 carecen de admisión para recogida. |
| 26–2F | Artefactos 26–2D, llave alienígena 2E y disco 2F. |
| 30–37 | Seis barras de control, amarilla, blanca, azul, roja, cian y verde. 36–37 son las cargas restantes del artefacto 2D. |
| 38–4C | Nombre genérico y admisión cero. |

## Inventario, controles y efectos

4691h inicia diez ranuras de un byte en FS:529Bh–52A4h con FFh. FS:52A5h selecciona una ranura de 0 a 9. Los duplicados ocupan ranuras distintas. BC00h busca por orden de lista en la celda del jugador, exige admisión 1 y aplicación automática 0, ocupa el primer hueco y compacta el suelo en C028h. El descarte BC88h vacía la selección y añade el registro al final de la lista en la celda actual. El HUD comprueba los diez huecos antes de ofrecer la recogida. Las rutinas internas de entrega presuponen un hueco libre.

| Control original | Resultado |
|---|---|
| P o botón derecho en (270,156)–(307,177) | Recoger. T o (270,134)–(307,155) llama al evento +08h del objetivo. |
| F4, después 1–9 o 0 | Abrir inventario y seleccionar una de las diez filas. Tab con arriba o abajo recorre circularmente la selección. Los extremos de las diez áreas son X=24–152 e Y=27+14i hasta 39+14i, inclusivos. |
| D / U en inventario | Descartar / usar. Sus botones ocupan X=180–276, respectivamente Y=92–102 y 106–116. AE20h dibuja el nombre y resalta la selección. AF8Bh dibuja su icono. |

8F20h→BE98h examina el suelo durante la actualización del HUD. Para aplicación automática, la cantidad es `magnitud << 8`. En 04–06, GS:98DAh recibe `min(FFFFh, salud + cantidad)`. Con salud completa el objeto permanece. El paquete 01 entrega 4000h a 3B10h, que carga la batería y distribuye el excedente entre sistemas dañados, cuatro unidades por unidad de excedente. Los selectores de 00, 02 y 03 apuntan a GS:A620h, A622h y A624h. La munición y sus consumidores corresponden a IM-023.

BCDCh despacha el uso. El artefacto 2D→36→37→FF restaura las ocho condiciones del traje y la palabra A620h a FFFFh. La salud se conserva. El ECM 17 resta C000h a la batería con aritmética de 16 bits en ambas ramas y elige el mensaje según la carga previa. 16 deposita 1B. 18 deposita 19 si GS:36B73h vale cero. Los efectos posteriores del equipo quedan para sus hitos.

## Guiones y accesos

| Entrada, predicado o acción | Comportamiento |
|---|---|
| Entradas +02h, +0Ch y +0Eh | Uso ordinario, recogida y descarte. FS:4BA5h transporta el ID, consultado por la expresión 0Dh. En el uso, 689Ah sólo aporta pared y cara hasta profundidad 10000h inclusive. BC4Fh comunica FAh si agota una lista de suelo no vacía sin encontrar un objeto manual en la celda. |
| Entrada +08h / +14h | Evento sobre una entidad centrada / consulta de disponibilidad del HUD. 2Eh escribe el indicador de disponibilidad en FS:4BC0h. |
| Expresión 16h | 8170h cuenta coincidencias en las diez ranuras. |
| Acciones 1Bh / 1Ch | Transferir el objeto de una instancia, sustituyendo su +13h por FFh, o entregar directamente un ID. Almacenan los siete bits bajos y encolan el mensaje durante 300h ticks. |
| 1Dh / 27h / 36h | Retirar la primera coincidencia, todas las coincidencias o el contenido de la ranura seleccionada. |
| 2Dh | Cambiar X e Y del registro del suelo indicado por su posición en la lista. |

## Contraste con DOSBox-X

Se usaron el ejecutable original, poses y operandos de prueba controlados, las rutinas originales y el cargador de IM-021. La tarjeta de 000 se situó en la ranura seleccionada. El módulo de 005, la llave de 00A, el artefacto y los botiquines de 009 procedían de sus listas originales. La traza privada tiene SHA-256 `0f00e7ab5e19453c34f780cccfcf8204bd3f00651987406ba5950f37d19212a3`. [Mediciones, líneas 4–25](../../research/validation/im022a/observations.txt)

| Prueba | Resultado |
|---|---|
| 005, módulo 0D en (92,114) | 135→134 registros al recogerlo. Al descartarlo, quedó en el registro 135. Tras recogerlo de nuevo y cargar 006, sobrevivió en la misma ranura incluso después del guion de entrada. |
| 000, pared (117,72), cara 1 | La tarjeta roja conservó A3=56h y puerta 14=C2h en +03h. La verde cambió A3 a 57h y +03h a 42h. El guion consumió la tarjeta verde. |
| 00A, pared (106,127), cara 2 | La solicitud quedó en 00A hasta recoger 2Eh en (22,121). El siguiente uso solicitó 00B y consumió la llave aunque estuviera seleccionada otra ranura. |
| 009, botiquín y artefacto | FFFFh conservó el botiquín, 4200h pasó a 8200h y E000h a FFFFh. El artefacto completó sus tres usos y mantuvo la salud de prueba en 4321h. |
| Selección | La tecla 0 seleccionó 9. Tab con las flechas cruzó 9→0→9. La tecla 1 seleccionó 0. |

Conforme a VORTEX-ARCH-001, WoE debe conservar las ranuras y su selección en la sesión, junto a PlayerState, y las instancias del suelo en el nivel. El intérprete y el HUD consultan el mismo inventario. Vortex ya aporta entrada, proyección de sprites, animación y composición indexada CPU/Metal. Los identificadores, las reglas de consumo, las áreas activas y los guiones pertenecen a WoE. [Estado y recursos entre niveles](level-progression.md#im-021c--estado-y-recursos-durante-la-carga) · [HUD original](hud.md)

## IM-022C — Acciones durante la partida

P y el área común de recogida usan la misma lista que dibuja el escenario. La recogida manual busca el primer objeto admisible de la celda. La automática se detiene en el primer objeto admisible, incluso cuando la salud completa impide consumirlo. El descarte añade el objeto al final de la lista en la celda actual. El mensaje de recogida emplea el prefijo y el nombre originales durante 200h ticks para la acción manual y 180h para la automática. [Acciones y controles](../../src/app/play_input.cpp) · [Pruebas DOS y Metal](../../tests/item_actions.cpp)

El nodo de suelo tipo 5 se intercala entre las listas de celdas y paneles. CPU y Metal proyectan el mismo sprite del banco 999. El paso de animación se calcula con el reloj de partida existente. D860h y D8DEh avanzan la fase cada 60 ticks. Las pruebas comparan el fotograma antes de recoger el módulo, después de quitarlo y después de devolverlo a su celda. Los eventos +0Ch y +0Eh reciben el identificador real. La recogida sin candidato en una lista no vacía comunica FAh.

Desde la raíz, cada comando abre una partida de prueba independiente.

```sh
./build/Release/WrathOfEarthRE --replay 005-module
./build/Release/WrathOfEarthRE --replay 009-medipack
./build/Release/WrathOfEarthRE --replay 009-artifact
```

- **Módulo.** En (92,114), pulsa P, F4 y 1. Camina hasta otra celda y pulsa D para dejarlo allí. P vuelve a recogerlo. Las teclas 1–9 y 0 seleccionan las diez ranuras.
- **Botiquín.** Avanza con ↑ desde (75,24) hasta (76,24). El replay inicia la salud en 4200h. Entrar en la celda consume el botiquín y la lleva a 8200h.
- **Artefacto.** El replay sitúa al jugador en (64,62) con el escudo en 4000h. Pulsa P, F4, 1 y U. El primer uso restaura el traje. Tras tres usos la ranura queda vacía.

Añade `--gpu` a cualquiera de los comandos para usar Metal. IM-022D cubre la presentación de las ranuras. Las tarjetas, llaves y condiciones de progresión corresponden a IM-022E. La munición y los efectos del armamento dependen de IM-023 e IM-025.

## IM-022D — Inventario en el casco

F4 abre los paneles 30–42 de N_SETUP.DRV con la misma transición de 20 ticks PIT que los demás instrumentos. AE1Bh–AF78h dibuja las diez filas desde (36,30), separadas por 14 píxeles lógicos. La selección usa la tinta 3Dh y las demás filas, 31h. FFh muestra el rótulo original de FS:52B1h. AF8Bh dibuja en (188,29) el icono del objeto seleccionado. DROP y USE resaltan su primera letra. En DOS las tres cargas del artefacto muestran el mismo nombre e icono. El tercer uso vacía la fila.

BEAEh muestra en (28,17) el nombre del primer objeto admisible de la celda. BFAEh muestra la pieza 31 de 999 en (272,155) al poder recogerlo. Con las diez ranuras ocupadas queda el nombre. La entrada +14h del guion también habilita PICKUP mediante 2Eh y FS:4BC0h. En 001 el dispensador en (89,33) comprueba la cara 3 y A3=51h. [Reglas del escenario](../../src/world/level_script.cpp)

DOSBox-X registró la recogida del módulo de 005 con P, el paso a una ranura vacía y la vuelta a la ocupada. Una segunda toma controlada en 005 partió de 2Dh en FS:529Bh. Tres pulsaciones de U produjeron 36h, 37h y FFh. Con un módulo en la segunda ranura de prueba, el evento de ratón 02h seleccionó esa fila en (24,41), descartó el módulo en (180,92) y activó USE en (276,116) tras seleccionar el artefacto. La liberación 82h conservó la carga. Las pruebas comparan índices VGA y comprueban los bloques de color y transparencia en las cinco escalas. [Capturas del módulo](../../research/validation/im022d/captures) · [Capturas del uso y descarte](../../research/validation/im022d/use/captures) · [Comparación automatizada](../../tests/inventory_hud_dos.py)

Para la prueba manual, usa los comandos del módulo y del artefacto de IM-022C. F4 abre el inventario. El botón derecho selecciona una fila y activa DROP o USE. P recoge, D descarta y U usa. Tab+↑ avanza y Tab+↓ retrocede con vuelta circular. IM-030 debe modernizar los controles y permitir reasignar teclas y botones antes de la publicación.

## IM-022E — Accesos y progresión

Todos los eventos del nivel activo consultan el inventario de la sesión, incluida la entrada al nivel de destino. El uso de un objeto comunica el ID de la ranura seleccionada a +02h. El uso del escenario ejecuta +06h y puede consultar las diez ranuras mediante 16h. Los guiones controlan la retirada de la primera coincidencia (1Dh), de todas (27h) o de la selección (36h). Una entrega inválida o sin hueco revierte los cambios del evento. [Intérprete](../../src/world/level_script.cpp)

| Prueba | Resultado |
|---|---|
| 000, lector en (117,72), cara 1 | La roja (07h) conserva A3=56h y puerta 14=C2h. La verde (08h) cambia esos bytes a 57h y 42h y se consume. |
| 000→002 | T ejecuta +08h junto al personaje. 1Bh transfiere su objeto y marca FFh en el byte +13h de la instancia. La tarjeta azul entregada por la instancia 13 puede accionar repetidamente el lector de 002. |
| 001 y 005 | 2Dh recoloca los registros del suelo al entregar la unidad de rastreo. En 005 el módulo modifica el material de la cara del ascensor. Usar las cinco cargas en sus celdas activa la salida. |
| 00A→00B | El disco (2Fh) se consume al apuntar al sprite 576. El uso de la pared (106,127), cara 2, busca la llave 2Eh en cualquier ranura. Tras recogerla en (22,121), la salida la consume, carga 00B y ejecuta su guion de entrada. |

Las comprobaciones de 000 y 00A emplean la proyección de la escena y los valores de la traza de IM-022A. Las pruebas de capacidad, duplicados y operandos inválidos siguen siendo sintéticas. Para 15h, las entregas con diálogo utilizan el texto del guion, su duración y la espera mínima de 500h ticks antes de aceptar una tecla. La presentación utiliza H4. La escena animada propia del diálogo queda pendiente. [Pruebas de accesos](../../tests/inventory_access.cpp) · [Mediciones DOS](../../research/validation/im022a/observations.txt)

Desde la raíz del proyecto:

```sh
./build/Release/WrathOfEarthRE --replay 000-cards
./build/Release/WrathOfEarthRE --pose alien-key
```

- **Tarjetas.** Avanza el briefing con Espacio. Pulsa F4, 1, U y después 2, U. El replay suministra las dos tarjetas y sitúa al jugador ante el lector para reproducir la medición DOS.
- **Llave.** Pulsa Espacio para comprobar el rechazo inicial. F12 lleva a la celda original de la llave. Pulsa P, F4 y 0 para recogerla y seleccionar otra ranura. F12 vuelve a la salida. Pulsa Espacio para entrar en 00B.

## Cierre de IM-022

Debug y Release pasaron las 64 pruebas de WoE en cada configuración. Las 93 referencias anteriores conservaron sus hashes SHA-256. En ambas configuraciones, CPU y Metal reprodujeron las regiones del inventario de siete capturas DOS en las cinco escalas. [Comparación del HUD](../../tests/inventory_hud_dos.py)

Las pruebas manuales confirmaron la recogida, el uso, el descarte, el inventario del casco, las tarjetas y la llave alienígena. La prueba de 00A comprueba que la salida rechaza al jugador sin llave. Después recoge la llave del suelo, selecciona la décima ranura vacía y activa la misma pared. El guion consume la llave, carga 00B y ejecuta la entrada conservando la selección y el resto del inventario. [Prueba de progresión](../../tests/inventory_access.cpp)

Conforme a VORTEX-ARCH-001, WoE interpreta los 77 descriptores y aplica las reglas de los objetos. El nivel activo posee los registros del suelo. La sesión conserva las diez ranuras y su selección entre niveles, y tanto el casco como el intérprete consultan ese mismo inventario. Vortex proporciona la entrada y la composición indexada en CPU y Metal. [Modelo y transiciones](../integration/implementation.md#im-022b--inventory-and-ground-objects) · [Conexión con el casco y el intérprete](../../src/app/play_input.cpp)

IM-023 conectó los objetos 00h, 02h y 03h con las reservas de plasma, cohetes y misiles guiados que consultan el disparo y F3. [Validación del armamento](weapons.md#cierre-de-im-023)

### Trabajo pendiente

- **Entregas con diálogo (15h).** Falta reproducir los fondos y personajes animados de la entrega. El texto y la espera ya se presentan sobre H4.
- **IM-030.** Modernizar los controles y permitir reasignar teclas y botones del ratón antes de la publicación.
