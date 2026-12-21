# Receptores y combate de VDL-002 y VDL-003

## De la simulación al campo

La evidencia DOS se conserva en [armas](../systems/weapons.md) y [combate](../systems/combat.md). Los siguientes colores, potencias y duraciones son decisiones del port. El catálogo del jugador lanza proyectiles. No se infiere un fogonazo de cada pulsación ni un ataque instantáneo de cada daño. El contacto, el daño ambiental y los ataques sin lanzamiento ni explosión identificada no encienden un foco genérico.

[Projectiles::fire](../../src/player/projectiles.cpp) emite tras la admisión del lote. Un lote produce un fogonazo. Los disparadores del mapa, el ataque de entidad y la dispersión radial comparten el mecanismo de [combat_lights.cpp](../../src/world/combat_lights.cpp). Las minas activadas también generan un pulso. La generación de cada vuelo avanza con la descripción del lanzamiento y se combina con la clase de efecto en los cuatro bits superiores. Una ranura reutilizada no hereda energía. Los eventos de iluminación viven en el nivel y se reconstruyen al reproducir la sesión. No se añade ningún campo a la partida.

Cada llamada a `advance_clock` usa los ticks ya consumidos por la simulación, en segundos de 4659/1193182. `Pulses` conserva los eventos entre presentaciones, `Light::energy` usa claves (0,1), (0,2 de duración,1), (0,54 de duración,0,4) y (1,0) con interpolación lineal. La pausa congela el tiempo. Al apagar VDL no se generan fogonazos nuevos. Los anteriores se retiran por tiempo y los proyectiles vivos se recuperan desde los registros. Un salto de simulación mayor que la duración de un evento puede omitir su presentación.

El cañón se aproxima adelantando 0,16 celdas el punto de lanzamiento sólo con transmisión blanca de Vortex en VDL-003. Alturas de 0,43 para el jugador y 0,55 para un atacante o lanzador. Para los enemigos se usa la entidad en la admisión del ataque y la línea real de vuelo. El punto de recepción del arma está a 0,39 y hasta 0,19 por delante de la cámara. VDL-002 aplicaba el 73 % del campo sobre la traducción DOS. [VDL-003](continuous.md) entrega a `IndexedPiece` el 85 % de la muestra más 0,043 por canal en modo de exposición. Se usa el índice de material sin la traducción de celda. La consulta se adelanta sólo con transmisión completa. Las piezas 0, 2 y 3 reciben luz, la llama de la pieza 1 mantiene su tratamiento. El resto del visor permanece independiente.

## Armas

| Arma | Tipo decimal | Fogonazo del jugador | Vuelo |
|---|---|---|---|
| Atmospheric Condenser Gun | 56 | Rojo, 176 ms | Descarga |
| Ionic Particle Gun | 57 | Azul, 176 ms | Iónico |
| Rapid Ionic Particle Gun | 58 | Azul, 125 ms y potencia 0,85 | Iónico rápido |
| Tracking Plasma Gun | 59 | Verde, 176 ms | Plasma guiado |
| Drop to Launch Missile | 60 | Ámbar, 176 ms | Motor y explosión |
| Short Range Missile | 61 | Ámbar, 176 ms | Motor y explosión |
| Multiple Smart Warhead | 62 | Ámbar, 176 ms por lote | Un motor por trayectoria |

El radio del fogonazo es 3,5 celdas y su potencia nominal 0,99 salvo la variante rápida. Los atacantes usan 2,85 y 0,81. El impacto se ancla al último subpaso libre, radio 1,42 y 140 ms. La detonación usa radio 3,1 y 360 ms con caída del componente azul. La dispersión radial y la mina duran 320 y 490 ms. La potencia se combina mediante el margen disponible del canal en el motor.

## Proyectiles

Se compararon las definiciones de los 21 tipos y los cuadros del banco común de la edición de referencia. Los tipos adicionales son perfiles de imagen, sin atribuirles un arma humana sólo por el tono. Cada vuelo dura hasta entrar en impacto o retirarse. El radio es 1,2 más la potencia. Un impacto destructivo con ocho o más cuadros puede promover el efecto a detonación.

| Tipo | Imagen | Impacto inicial y cuadros | Color | Potencia | Efecto normal |
|---|---|---|---|---|---|
| 56 | 78 | 97 + 5 | rojo | 0.48 | Destello |
| 57 | 79 | 102 + 6 | azul | 0.58 | Destello |
| 58 | 80 | 108 + 6 | azul | 0.46 | Destello |
| 59 | 81 | 114 + 6 | verde | 0.62 | Destello |
| 60 | 82 | 120 + 4 | ámbar | 0.23 | Explosión |
| 61 | 82 | 120 + 4 | ámbar | 0.27 | Explosión |
| 62 | 82 | 120 + 4 | ámbar | 0.22 | Explosión |
| 63 | 83 | 114 + 6 | verde | 0.48 | Destello |
| 64 | 84 | 124 + 8 | rojo | 0.42 | Destello |
| 65 | 85 | 132 + 8 | amarillo | 0.23 | Destello |
| 66 | 86 | 140 + 8 | azul | 0.52 | Destello |
| 67 | 87 | 120 + 4 | ámbar | 0.25 | Explosión |
| 68 | 88 | 154 + 13 | verde | 0.61 | Explosión |
| 69 | 89 | 148 + 6 | rojo | 0.19 | Explosión |
| 70 | 90 | 102 + 6 | azul | 0.60 | Destello |
| 71 | 91 | 167 + 10 | magenta | 0.55 | Explosión |
| 72 | 92 | 177 + 6 | rojo | 0.12 | Destello |
| 73 | 93 | 183 + 5 | rojo | 0.14 | Destello |
| 74 | 94 | 188 + 1 | rojo | 0.35 | Destello |
| 75 | 95 | 189 + 9 | ámbar | 0.32 | Explosión |
| 76 | 96 | 198 + 4 | verde | 0.50 | Destello |

## Cobertura de receptores

S indica una ruta conectada en código. La columna visual indica si se distinguió esa clase en una imagen. Una vista de una clase no demuestra todas las combinaciones de luz. M indica máscara condicionada al catálogo. Para cielo se exige exposición o apertura. En el visor el arma recibe luz ambiental y directa a través de una consulta puntual. La última columna identifica las muestras o la comprobación pendiente.

| Receptor | Ambiente | Directa | Cielo | Combate | Emisión | Ocluye | CPU | GPU | Visual |
|---|---|---|---|---|---|---|---|---|---|
| Pared primaria | S | S | S | S | M | Máscara | S | S | Pasillo y 005/92 |
| Banda secundaria elevada | S | S | S | S | No | Sí | S | S | Sin aislamiento de banda |
| Pared retranqueada | S | S | S | S | M | Forma | S | S | Pendiente por variante |
| Suelo | S | S | S | S | No | Sí | S | S | 000 y disparo |
| Techo | S | S | S | S | M | Máscara | S | S | 007/36 y disparo |
| Puerta | S | S | S | S | M | Hoja | S | S | Puerta 50 |
| Panel | S | S | S | S | M | Máscara | S | S | Secuencia discharge |
| Columna de mapa | S | S | S | S | M | Forma | S | S | Sin aislamiento |
| Superficie transparente | S | S | S | S | M | Según texel | S | S | Arcos de 000/456 |
| Decorado | S | S | S | S | M | No | S | S | Planta de 005/92 |
| Sprite animado | S | S | S | S | M | No | S | S | Fuego 001/4 |
| Enemigo | S | S | S | S | No | No | S | S | actor, enemy y sonda |
| NPC | S | S | S | S | No | No | S | S | Pendiente |
| Recogible | S | S | S | S | No | No | S | S | pickup |
| Cadáver | S | S | S | S | No | No | S | S | Pendiente |
| Destructible | S | S | S | S | Según material | Según forma | S | S | Pendiente |
| Arma recogible | S | S | S | S | No | No | S | S | Pendiente |
| Proyectil | S | S | S | S | Luz asociada | No | S | S | blackout y rocket |
| Efecto espacial | S | S | S | S | Según fase | No | S | S | Explosión de rocket |
| Arma y manos | S | S | S | S | Llama original | No | S | S | blackout y sonda |

El muestreo de objetos usa su XY real y alturas 0,06 / 0,50 / 0,94 de celda. La interpolación vertical ignora la orientación del plano del billboard. Es una aproximación para objetos pequeños y grandes. No se ha medido cada variante lateral ni cada fotograma de cadáver, actor o NPC. El panorama, la retícula, el mapa, el inventario y los textos no son receptores del mundo.
