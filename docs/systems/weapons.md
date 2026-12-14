# IM-023A — Armas y proyectiles

Las fichas de F3 y de HELP.EXE coinciden. El alcance y la potencia son valores mostrados. La espera equivale a cuatro ticks PIT por unidad de recarga mostrada y la vida se mide en subpasos. Cada fila indica el sprite de vuelo y los fotogramas de impacto de `999`, en decimal. [Ejecutable de referencia](../original/file-inventory.md)

| Tecla y arma | Alcance / potencia | Recurso y coste hexadecimal | Espera / vida | Vuelo / impacto |
|---|---:|---|---:|---|
| 1 Atmospheric Condenser Gun | 100 / 1 | Libre | 120 / 166 | 78 / 97–101 |
| 2 Ionic Particle Gun | 300 / 3 | Batería 03FF | 200 / 500 | 79 / 102–107 |
| 3 Rapid Ionic Particle Gun | 300 / 3 | Batería 05FF | 80 / 500 | 80 / 108–113 |
| 4 Tracking Plasma Gun | 400 / 12 | Plasma 07FF | 200 / 666 | 81 / 114–119 |
| 5 Drop to Launch Missile | 1000 / 24 | Cohetes 0FFF | 320 / 1666 | 82 / 120–123 |
| 6 Short Range Missile | 1000 / 30 | Guiados 0FFF | 320 / 1666 | 82 / 120–123 |
| 7 Multiple Smart Warhead | 1000 / 30 | Guiados 0FFF por blanco, 1–4 | 400 / 1666 | 82 / 120–123 |

| Estructura DOS | Lectura confirmada |
|---|---|
| WOE.EXE, Ghidra 1042h, DOS 0866h | Offset de archivo = IP + 620h. Para las tablas FS, offset = F9C0h + desplazamiento. |
| FS:1EBA / 1ECF / 1F0E / 1F18 / 1F32 | Tipo u8, vida u16, espera u16, dirección del recurso u32 y coste u16. El arma 1 omite la consulta del recurso. |
| GS:A61E / A620 / A622 / A624 | Batería, plasma, cohetes y guiados. Munición inicial cero. Los objetos 00h/02h/03h añaden 4000h hasta FFFFh. Lleno, el objeto permanece. |
| 3014h–33BAh | Modo ataque, espera cero. Salvo arma 1, acepta si el siguiente byte aleatorio ≤ byte alto de GS:A618. Si reserva ≤ coste, baja una selección y termina el intento. El arma 7 exige superar 3FFFh antes de descontar 0FFFh por blanco. Radar ≤4000h bloquea 6–7 y centra la mira de 1–5. |
| GS:14644 | 256 registros de 24h bytes. +00 tipo B8h–BEh al nacer, +01 octante/estado, +02 vida, +04/+08 posición 16.16, +0C siguiente, +10/+14 incrementos de error, +18 error, +1C propietario, +20 blanco. |
| 3152h / EFCCh / DD48h | Rumbo = orientación + desviación tabulada de la columna, redondeado a par. El plasma sigue con la mira antes de salir. Los dos últimos recalculan rumbo hacia su instancia. El múltiple consulta cuatro punteros en FS:53C7. |
| 3967h / DD62h | Por actualización, `min(ticks,128) >> 1` subpasos. Decrementa vida antes de avanzar. Paso principal ±1800h. Con componentes mayor M y menor m, error inicial 2m−M. Si es negativo suma 2m, en otro caso avanza el segundo eje y suma 2m−2M. |
| C9F0h / CAC0h / C7E4h | Cada eje consulta A9 con avance de contacto 1000h y extremos transversales ±0C00h. Después busca ocupantes en 3×3 con distancia inclusiva ≤6800h en ambos ejes. Excluye propietario y estado 4. |
| DF84h / E15Bh / N_NORM:352Fh | Impacto en estado 0Ch. El sprite avanza cada 14 subpasos mientras quede vida. El vuelo usa el descriptor de N_SETUP.DRV en E499h y los dos primeros flujos de 999. |

**Controles y visor.** F2 activa ataque, Ctrl dispara, 1–7 seleccionan. F3 admite Tab+↑/↓ y botón derecho en las siete filas de FS:4EB9. FS:50C3 guarda la selección. F3 muestra atributos, icono 40–46 y tres reservas. F2 muestra carga, blanco y ARMED/REARMING según FS:50C9. El cambio de selección sustituye el índice inmediatamente.

**Composición.** El tercer flujo de 999 aporta manos 28–29, armas 47–53 y destellos 54–60 antes del casco. El paso alterna la mano que recibe el balanceo en 38ACh. Durante 20 ticks, las armas 2–4 desplazan el origen VGA de 1E39h a 1E3Eh y las 5–7 de 1E08h a 1E03h. El condensador muestra el arma durante 120 ticks y el destello mientras queden al menos 70. [Máscaras y orden](hud.md)

**Objetos relacionados.** El Multi Launcher de inventario (18h) se deposita como 19h. Tras veinte evaluaciones ambientales pasa a 1Ah y emite desde el centro de la celda hasta 32 proyectiles de tipo C5h, separados por 80h de rumbo y con vida 666. La mina 16h se deposita como 1Bh, consulta ocupación en DB81h y muestra las fases 1Ch–25h. [Inventario](inventory.md)

**Contraste DOSBox-X.** En 005 se invocaron la selección y el disparo originales. Para aislar el guiado se suministraron punteros de blancos correspondientes a cuatro instancias reales. En 000 la hoja 50 produjo impacto con A9=80h y permitió el mismo paso con A9=50h. Se midieron además pared, contacto con entidad, recogida, saturación, retroceso y avance de fotogramas. [Mediciones](../../research/validation/im023a/observations.txt) · [Rutinas](../../research/validation/im023a/weapon-routines.log)

Las líneas 1–18 de la [traza](../../research/validation/im023a/observations.txt) cubren disparo y guiado, 19–28 contactos y recogida, 29–45 visor e impacto y 46–47 el lanzador desplegable. SHA-256 `b54f0fb3eafe25a90337b85e52aa8a9b535535548096aa1cca0304804fa5db48`. [Responsabilidades de integración](../integration/vortex-rendering.md#im-023a--armas-y-proyectiles)

## IM-023B — Estado de sesión

`WeaponState` conserva la selección, los tres contadores de munición y la recarga entre niveles. La batería y la condición del radar y del armamento se leen de `PlayerState`. La recogida usa el primer objeto admisible de la celda y la magnitud de su descriptor. El artefacto restaura también la reserva de plasma. [Modelo](../../src/player/weapon_state.cpp) · [Recogida y selección](../../src/app/play_input.cpp)

El modelo evalúa un intento con el modo de ataque, los blancos adquiridos y los registros disponibles. Devuelve cuántos lanzamientos se han pagado y consume el byte aleatorio en el orden de 3014h. La recarga avanza con los ticks de la simulación. IM-023C consumirá estos datos para dibujar el armamento e IM-023D conectará el disparador y los proyectiles. [Comparación con DOS](../../tests/weapon_state.cpp) · [Pruebas de partida y transición](../../tests/item_actions.cpp)

## IM-023C — Manos y armamento en el visor

Las coordenadas se expresan en píxeles lógicos de 320 × 240. La rutina 8D80h dibuja cuerpo, destello, mano derecha y mano izquierda. C0D4h superpone el marco 30 y el rótulo de modo. Las manos usan la pieza 28. La izquierda se refleja desde x=99 y la derecha comienza en x=220. La fase de marcha intercambia la mano móvil al pasar por el índice 8 del ciclo de 16 posiciones. Abrir una puerta o ejecutar 05h presenta la pieza 29 en (164,65) durante cinco dibujos de la mano derecha.

| Selección F2 | Origen en reposo | Origen durante el disparo | Destello |
|---|---|---|---|
| 1 | Ambas manos | (200,127), sustituye la derecha | (200,120), mientras queden ≥70 de 120 ticks |
| 2–4 | (228,30) | (248,30) | (204,35), 20 ticks |
| 5–7 | (32,30) | (12,30) | (12,35), 20 ticks |

El contador de destello FS:4D0D y la recarga FS:50C9 avanzan con el PIT. Cambiar la selección sustituye el recurso en ese mismo estado del contador. El panel 17 muestra el texto original de armado o recarga. La posición depende de la adquisición del blanco. BA58h selecciona la tabla de luz de la celda para cuerpo y manos, y BA14h usa la tabla cero para el destello normal. Los selectores ambientales animados siguen la política vigente de la escena. [Iluminación del escenario](../integration/implementation.md)

En DOSBox-X se leyeron los cuatro planos VGA de 005 antes de C0D4h y tras su retorno. Las líneas 2–19 registran selección, temporización, paso y gesto. Las líneas 20–25 cubren el umbral inclusivo, la oclusión, la celda sombreada y los dos textos de recarga. SHA-256 del registro `25c3c77e5c375e444956968a20d8b45f7c3eb8e851faf786e9754984d90c198d`. [Registro DOS](../../research/validation/im023c/verified.txt) · [Prueba de píxeles CPU y Metal](../../tests/first_person_weapon.cpp)

Desde la raíz, `./build/Release/WrathOfEarthRE --replay 005-weapons` inicia la prueba con munición. F2 activa el armamento, 1–7 seleccionan, F8 inyecta un intento controlado y F1 vuelve a búsqueda. ↑/↓ permiten observar el paso. Para Metal, añadir `--gpu`. Ambas rutas aceptan `--scale 1` hasta `--scale 5`.


## IM-023D — Disparo y proyectiles en partida

Ctrl acciona el arma seleccionada mientras F2 está activo. El plasma adquiere la columna del blanco al salir. Los dos misiles guiados recalculan la dirección respecto a la instancia del nivel en EFCCh. El múltiple recorre cuatro punteros y descuenta 0FFFh por lanzamiento. El escenario conserva hasta 256 registros y los retira al cambiar de nivel. La tabla de impacto, el descriptor de vuelo y el banco de sprites 999 se comparten entre CPU y Metal. [Disparo](../../src/player/projectiles.cpp) · [Pruebas de partida](../../tests/projectiles.cpp)

En 005, el primer paso del misil guiado termina en (6055936, 7497728), con vida 1665. Los cuatro lanzamientos siguientes dejan B004h partiendo de F000h. En 000, la hoja 50 cerrada detiene el proyectil en Y=3667968. Abierta, lo deja avanzar hasta Y=3674112. El impacto del condensador presenta las imágenes 97–101 durante catorce subpasos cada una, sujeto a la vida restante. [Registro DOS](../../research/validation/im023a/observations.txt)

Para probar cuatro blancos del escenario, ejecutar `./build/Release/WrathOfEarthRE --replay 005-salvo`, pulsar F2 y 7 y mantener Ctrl. La cámara comienza en (8.5, 90.5) con rumbo B00h. F3 muestra la reserva de guiados. Con `--pose door-vertical`, disparar con F2, 1 y Ctrl, abrir la puerta con Espacio y repetir. Añadir `--gpu` a cualquiera de los comandos para usar Metal.

## IM-023E — Instrumentos de armamento

F3 despacha los paneles 18–29 en AB9Ch–ADFFh. Presenta siete nombres, el icono 40–46 y los cinco campos de la ficha con sus glifos originales. De izquierda a derecha, las barras muestran guiados, cohetes y plasma. Cada altura es `1 + (reserva >> 11)` y el color procede de FS:53A6. Las armas iónicas comparten la batería de `PlayerState`. La carga seleccionada, la recarga y el retroceso se leen de `WeaponState`. [Catálogo](../../src/resources/weapon_catalog.cpp) · [Indicadores](../../src/render/hud_instruments.cpp)

En F2, el panel 16 dibuja el radar frontal y el barrido cambia de pieza cada 16 ticks. El panel 17 pinta la mira, la identificación y la distancia `min(profundidad >> 10, 9999)`. El múltiple presenta hasta cuatro distancias en filas separadas por seis píxeles. Con radar degradado se pierde la identificación y la distancia. Con radar fuera de servicio desaparecen ambos instrumentos. La mira adquirida acompaña el desplazamiento vertical de la escena. La mira vacía usa la página del casco. [Comparación de las regiones VGA](../../tests/weapon_hud.cpp)

DOSBox-X, nivel 005. Las líneas 2–14 del registro cubren F3, adquisición, salva y averías. Las líneas 15–18 recogen el descenso de selección por carga insuficiente, los intentos guiados rechazados y la llamada a 8654h con AX=3331h al cruzar 4000h. Las líneas 19–25 comprueban dos orígenes VGA y los contactos del radar con rumbo B00h. SHA-256 del registro `ce7e0912dbc84967dfb30a1ed18c48992c5093045023f6c0c4dffbcc41fd27d6`. [Mediciones DOS](../../research/validation/im023e/observations.txt)

Para la prueba manual, ejecutar `./build/Release/WrathOfEarthRE --replay 005-salvo`. F3 permite seleccionar con 1–7, Tab+↑/↓ o el botón derecho sobre una fila. Pulsar F2, 7 y Ctrl frente a los cuatro blancos. Volver a F3 para ver el descenso en la barra izquierda. Añadir `--gpu` para repetir en Metal.

## Cierre de IM-023

La prueba manual confirmó las siete armas en partida. Las regresiones cubren sus cadencias PIT, el consumo individual de munición y batería, la recarga, las animaciones y F2/F3. En 005 comprueban el guiado y la salva de cuatro blancos. En 000 verifican los impactos contra paredes, entidades y la puerta cerrada, además del paso por la misma puerta abierta. [Modelo de armas](../../tests/weapon_state.cpp) · [Trayectorias y contactos](../../tests/projectiles.cpp)

Vortex Core conserva el error entre pasos y entrega cada eje en orden. WoE decide el blanco, el rumbo, el coste y la respuesta a cada contacto. CPU y Metal comparten la preparación de sprites y del HUD. [VORTEX-ARCH-001 e integración](../integration/vortex-rendering.md#im-023a--armas-y-proyectiles)

Debug y Release pasaron las 71 pruebas de WoE en cada configuración, incluidas las comparaciones de manos y HUD con DOS en CPU y Metal a escalas 1×–5×. Se verificaron por SHA-256 las 93 referencias anteriores y los 42 fotogramas de IM-023C/E. Vortex pasó 25/25 y Extremis RE (`f1dd755`) pasó 72/72 con la ampliación local de Vortex sobre `f3c3431`. [Animaciones](../../tests/first_person_weapon.cpp) · [HUD](../../tests/weapon_hud.cpp)

IM-024 integró el movimiento de los blancos y los ataques enemigos con los proyectiles del jugador. IM-025 integró la iluminación, el daño y la muerte. La reproducción de disparos, impactos y del aviso de reserva baja `13.SPC` se integró en [IM-028B](../integration/implementation.md#im-028b--audio-en-partida). [Cierre de IM-024](enemies.md#cierre-de-im-024)
