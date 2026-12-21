# Revisión de campaña

Los recursos `000`–`00B` se cargaron por separado con `LevelAssets::load` y la entrada del guion, con una sesión nueva por nivel. Cada rejilla de 128 × 128 aporta sus diez atributos, cuatro caras posibles, bandas y registros de objetos. La auditoría lee 196 608 celdas, incluso tras paredes y en regiones separadas. Una cámara de diagnóstico puede situarse en una zona cerrada para la campaña.

## Inspección VDL-003

Nombres de los inventarios del proveedor, sin fechas ni NO INFO. F agrupa focos y decorados. V cuenta ventanas simuladas y A las fuentes de apertura. Los recuentos se mantienen respecto de VDL-002. Las 12 621 cámaras se volvieron a renderizar en el estado inicial. Se añadieron otras tres orientaciones por nivel hacia una junta del control. Una pared interpuesta puede ocultar el blanco. Centros compara visibilidad detectada con el conjunto transitable de referencia. Los siete centros restantes tienen capturas adicionales por parejas. No se contabilizan como triple ni como cobertura original. Abiertas considera el subconjunto despejado de [continuidad](continuous.md). Todas incluye también oclusores y caras ocultas.

| Nivel | Lugar | F | V | A | Poses | Centros | Abiertas >1 | Todas >1 | Inspección de muestras |
|---|---|---|---|---|---|---|---|---|---|
| 000 | Thermadax · Mining Facilities | 387 | 0 | 202 | 1313 | 11498/11499 | 50→0 | 1182 | Hoguera con gradiente rojo. El apagón recupera el negro tras el disparo. |
| 001 | Thermadax · Ore Extraction | 164 | 0 | 0 | 1020 | 5642/5642 | 90→0 | 69 | Luz lateral cálida. Se distinguen el muro y la puerta del fondo. |
| 002 | Thermadax · Ore Processing | 408 | 0 | 608 | 1012 | 9295/9295 | 1073→0 | 642 | Contraste de la antorcha y el terreno bajo techo. Mejora el corte sobre el suelo exterior. |
| 003 | Thermadax · Transmission Complex | 166 | 0 | 71 | 885 | 5852/5854 | 552→0 | 936 | Núcleo azul localizado. Algunos primeros planos de metal se oscurecen. |
| 004 | Aragon Satellite · Outer Settlement | 71 | 0 | 112 | 872 | 11854/11854 | 610→0 | 1766 | Hielo azul bajo cielo nocturno. Se redujo la exposición al aire libre. Persisten interiores muy brillantes. |
| 005 | Aragon Satellite · Communications Centre | 384 | 6 | 455 | 1220 | 11023/11024 | 617→0 | 1819 | Rejillas y hielo. El mayor salto de banda queda detrás del muro inicial. |
| 006 | Aragon Satellite · Mining Complex | 205 | 0 | 0 | 864 | 5333/5335 | 447→0 | 507 | Pasillo azul con más suelo visible. Algunos primeros planos pierden brillo. |
| 007 | Orbital Command Centre · CCI-0513 | 324 | 12 | 0 | 1012 | 11468/11468 | 362→0 | 804 | Corredor con plantas y ventana azul. El marco recibe luz y el panorama conserva el dibujo. |
| 008 | Aragon · Production Plants | 334 | 0 | 221 | 1315 | 5674/5674 | 214→0 | 1781 | Cilindro claro y huecos del techo. Contraste con corredores oscuros. |
| 009 | Aragon · Alien Construction | 68 | 0 | 0 | 964 | 4377/4377 | 69→0 | 1012 | Paredes ocres y detalle magenta. Aumenta la lectura del fondo en algunas zonas oscuras. |
| 00A | Aragon · Colonial Settlements | 154 | 0 | 120 | 1307 | 7050/7051 | 23→0 | 849 | Luz fría sobre terreno verde. El fondo del editor difiere del panorama del juego. |
| 00B | Aragon · Alien Construction | 538 | 0 | 4 | 837 | 3814/3814 | 64→0 | 67 | El patrón magenta de los núcleos sigue en los materiales. Coste alto de preparación. |

Se examinaron en el editor 93 posiciones con al menos dos capas, más las capas especiales de la primera de cada nivel. Las rutas reproducen cámaras de diagnóstico. No representan partidas ganadas. En 004 el cambio de perfil redujo la mediana de píxeles con algún canal a 255 de 12 142,5 a 202 sobre 41 984 por imagen. Se mantienen 534 vistas de ese nivel con diferencia RGB ≥30 respecto de Original. Es un criterio de revisión, no una prueba automática de saturación.

## Inventario histórico de VDL-002

Los nombres proceden del texto del mapa. T/S son slots de textura válidos e imágenes locales. F/D/A separa asociaciones fijas, dinámicas por material o selector y animadas. Las vistas de paisaje V y los bordes de cielo H se cuentan aparte. Ext/Int son componentes cardinales de centros expuestos y cubiertos. P cuenta centros con exposición parcial. La columna de cámaras indica posiciones y orientaciones de diagnóstico. Se alcanzó el 100 % de los centros válidos iniciales en cada nivel. Δ es la media de errores absolutos RGB sobre 255 frente a Original. La ganancia modula las luminarias.

| Nivel | Lugar | T/S | F/D/A | V | H | Ext/Int | P | Cámaras | Centros | Δ RGB | Ganancia y revisión visual |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 000 | Thermadax · Mining Facilities | 254/395 | 306/71/10 | 0 | 202 | 12/166 | 7 | 1313 | 11499 | 15.622 | 0.75 · Ámbar. Contraste entre tubos fríos, patio y apagón |
| 001 | Thermadax · Ore Extraction | 137/366 | 104/54/6 | 0 | 0 | 0/110 | 49 | 1020 | 5642 | 7.744 | 0.99 · Sin cielo. Fuego bajo y colgantes en la mina |
| 002 | Thermadax · Ore Processing | 256/443 | 273/78/57 | 0 | 608 | 45/90 | 10 | 1012 | 9295 | 18.17 | 0.62 · Óxido. Menos potencia en los fluorescentes junto al exterior |
| 003 | Thermadax · Transmission Complex | 242/373 | 129/0/37 | 0 | 71 | 11/93 | 0 | 885 | 5854 | 10.945 | 0.77 · Luz rasante cálida. Bobinas y terminales fríos |
| 004 | Aragon Satellite · Outer Settlement | 107/299 | 58/13/0 | 0 | 112 | 18/38 | 55 | 872 | 11854 | 9.63 | 0.88 · Cielo estrellado azul. Lámparas pulsadas por selector 42 |
| 005 | Aragon Satellite · Communications Centre | 246/347 | 327/43/14 | 6 | 455 | 44/136 | 0 | 1220 | 11024 | 13.34 | 0.61 · Azul frío. Ventanales pintados y brillo de monitores |
| 006 | Aragon Satellite · Mining Complex | 256/474 | 113/92/0 | 0 | 0 | 0/110 | 0 | 864 | 5335 | 6.661 | 0.71 · Sin cielo. Bobinas sobre fondo cálido y salas apagadas |
| 007 | Orbital Command Centre · CCI-0513 | 252/412 | 230/88/6 | 12 | 0 | 0/82 | 0 | 1012 | 11468 | 8.02 | 0.79 · Azul difuso. Ventanas 871–873, sin sol directo |
| 008 | Aragon · Production Plants | 256/349 | 284/50/0 | 0 | 221 | 49/150 | 573 | 1315 | 5674 | 14.573 | 0.69 · Día frío. Reducida la doble entrada bajo cubiertas estrechas |
| 009 | Aragon · Alien Construction | 82/320 | 4/64/0 | 0 | 0 | 0/58 | 0 | 964 | 4377 | 2.862 | 1.06 · Sin cielo. Teas cálidas con transiciones oscuras |
| 00A | Aragon · Colonial Settlements | 164/401 | 60/94/0 | 0 | 120 | 30/80 | 761 | 1307 | 7051 | 12.103 | 0.63 · Cielo claro. Control del solapamiento entre luminarias y follaje |
| 00B | Aragon · Alien Construction | 64/159 | 538/0/0 | 0 | 4 | 5/73 | 0 | 837 | 3814 | 2.744 | 0.59 · Magenta tenue. Alcance corto en las tiras repetidas |

En las 12 621 cámaras se observaron 9 vistas sin diferencia, 2 228 mínimas, 3 055 moderadas, 6 711 perceptibles y 618 para revisar por amplitud. El inventario previo se conserva para comparar los criterios. Los componentes de la tabla anterior abarcan todas las celdas transitables juntas. Los componentes Ext/Int se computan en subconjuntos independientes.

Las escenas 005/92 y 007/36,39 muestran la luz de paisajes simulados sobre suelo y techo. En 000/456 una abertura con arcos permite ver el exterior. En 008/610 las franjas de cielo a ambos lados de una cubierta corta acumulaban luz. Se redujeron el radio y la potencia de esas parejas y se volvió a renderizar. 009 y 00B conservan diferencias pequeñas en buena parte del recorrido. No se aplicó una corrección global.

## Inventario y ajustes de referencia de VDL-001

Los nombres proceden de la leyenda del mapa. T cuenta slots de textura válidos y S imágenes del banco local, incluidas las variantes. El banco común tiene otras 202 imágenes. Las tres clases de fuentes son disjuntas para la instantánea inspeccionada. F corresponde a fuentes fijas, D a hojas, materiales, posiciones o selectores con control dinámico identificado y A a decorados de fase animada. Una asociación fija aún puede cambiar si un evento sustituye la apariencia de la celda. La ganancia se aplica sólo a los emisores. Las cámaras son poses distintas. Δ cuenta los pares que difieren al menos en un píxel.

| Nivel | Lugar | T | S | F | D | A | Cámaras | Δ | Centros observados / válidos | Componentes | Ganancia y ajuste |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 000 | Thermadax · Mining Facilities | 254 | 395 | 306 | 71 | 10 | 1313 | 554 | 11499/11499 | 135 | 0,81 · tubos fríos, pilotos cortos y arcos decrecientes |
| 001 | Thermadax · Ore Extraction | 137 | 366 | 104 | 54 | 6 | 1020 | 324 | 5642/5642 | 109 | 0,94 · fuego bajo y una única bobina en la ubicación duplicada |
| 002 | Thermadax · Ore Processing | 256 | 443 | 273 | 78 | 57 | 1012 | 581 | 9295/9295 | 52 | 0,67 · menor alcance en pasillos programados |
| 003 | Thermadax · Transmission Complex | 242 | 373 | 129 | 0 | 37 | 885 | 283 | 5854/5854 | 94 | 0,84 · bobinas cian y nodos azules, preservar el cielo |
| 004 | Aragon Satellite · Outer Settlement | 107 | 299 | 42 | 9 | 0 | 872 | 106 | 11854/11854 | 22 | 0,83 · agrupar halo y poste y sincronizar las lámparas con A0 |
| 005 | Aragon Satellite · Communications Centre | 246 | 347 | 313 | 43 | 14 | 1220 | 404 | 11024/11024 | 104 | 0,68 · contener agrupaciones de pilares y luz de plasma |
| 006 | Aragon Satellite · Mining Complex | 256 | 474 | 103 | 90 | 0 | 864 | 281 | 5335/5335 | 110 | 0,77 · reducir acumulación entre apliques y antorchas |
| 007 | Orbital Command Centre · CCI-0513 | 252 | 412 | 240 | 90 | 6 | 1012 | 323 | 11468/11468 | 82 | 0,78 · mantener el azul de las salas y separar pilotos de monitores |
| 008 | Aragon · Production Plants | 256 | 349 | 284 | 50 | 0 | 1315 | 420 | 5674/5674 | 162 | 0,82 · descargas horizontales sólo en fases activas |
| 009 | Aragon · Alien Construction | 82 | 320 | 4 | 64 | 0 | 964 | 76 | 4377/4377 | 58 | 0,98 · atenuar la combinación de llama mural y perfil lateral |
| 00A | Aragon · Colonial Settlements | 164 | 401 | 60 | 94 | 0 | 1307 | 217 | 7051/7051 | 109 | 0,71 · respetar los apagados y el fondo de los corredores |
| 00B | Aragon · Alien Construction | 64 | 159 | 538 | 0 | 0 | 837 | 188 | 3814/3814 | 77 | 0,64 · limitar el aporte de la trama magenta repetida |

Se revisaron las hojas de materiales y de decorados, las variantes de guion y varias muestras por nivel antes y después del ajuste. La primera iteración aclaraba en exceso grupos de luminarias de 002 y 00A. En las respectivas selecciones de cámaras el máximo de diferencia media absoluta por canal pasó de 109,77 a 33,27 y de 80,47 a 34,05. Las selecciones cambiaron al ampliar la cobertura. Los extremos sirven para detectar problemas y por sí solos no miden calidad artística.

## Cómo interpretar las cámaras

[La herramienta](../../tools/lighting.py) forma componentes por vecindad cardinal de centros que superan la prueba de paso de [WoE](../../tools/lighting.cpp) en los dos ejes. Distingue pasillos, cruces y habitaciones por el número de vecinos y usa A2 para priorizar vistas sin techo. Estas etiquetas son heurísticas. Las zonas de paso y los materiales guían la elección de orientaciones. Una pasada adicional apunta desde un vecino hacia cada centro que aún no se ha observado.

El mapa de cobertura cruza las columnas nativas del sonar, un radio de doce celdas y la visibilidad de Vortex a media altura. Incluye la posición de la cámara cuando aparece en el recorrido. El turquesa indica observado y el rojo pendiente. Se cubrieron los 92 887 centros válidos. De 12 621 pares, 3757 cambian y 8864 conservan exactamente los píxeles originales. Las escenas sin fuentes activas cercanas y las vistas de cielo ayudan a controlar cambios globales.

La cobertura describe la geometría inicial con posiciones de diagnóstico. No demuestra acceso por medios normales, revisión humana de cada PNG, visibilidad de cada texel ni ejecución de todas las ramas. Las hojas `scripted` y el recorrido estático permiten investigar transiciones no activadas en esas vistas. El recuento reproduce las 6152 acciones y 14 324 expresiones de [IM-033](../systems/scenario-interaction.md) y registra 3253 instrucciones relacionadas con materiales, objetos, paneles o iluminación. Los operandos sin valor literal aparecen como nulos.
