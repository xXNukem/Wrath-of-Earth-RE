# Catálogo artístico

[El catálogo compilado](../../src/render/lighting/catalog.cpp) cruza cada slot con la palabra doble LE de `29800h + 4*slot` en el primer flujo. El valor FFFFFFFFh indica ausencia. Se divide el desplazamiento válido de WOE.LIB entre 4096. Cada bloque almacena 64 × 64 índices. Una pared se recorre por columnas y un plano por filas. Una banda selecciona un cuarto de página. Para los decorados se compara FNV-1a de los 4096 índices descodificados del banco del nivel. Las imágenes comunes, los enemigos y los objetos de inventario se excluyen.

Una identidad de 64 bits contiene el ordinal del nivel más uno en los bits 48–63, la inicial de familia en 32–39 y el ordinal de instancia en 0–31. Las paredes usan `4*celda+lado`. El cambio de cuadro conserva la identidad. El catálogo expresa energía, radio en celdas, color lineal relativo y centro UV. El código aplica una separación de 0,045 de la cara y exponente 1,65. Las luces son puntuales. La normal define su posición y la geometría limita su alcance.

| Familia visual | Ejemplos verificados visualmente | Criterio |
|---|---|---|
| Fluorescentes, tubos y apliques | LIB 15, 16, 120, 421, 669, 1001 y tubos 65, 359, 361, 369, 370 | Blanco frío, radio 1,8–2,46. Dos tubos próximos se agrupan como luminaria. |
| Lámparas y colgantes | Discos 62 y 121, postes y luminarias del banco local | Blanco neutro o cian tenue. Una coincidencia de 121 con lámpara de pie cuenta una sola vez. Se descarta el segundo registro de la misma posición en 001. |
| Indicadores, terminales y pantallas | 68, 144, 145, 237, 238, 242, 245, 1101–1120 | Luz corta. Una pantalla oscura sólo conserva la pequeña contribución del piloto si existe. |
| Arcos y bobinas | 100–102, 105–107, 157–162, 602, 1147–1151 y bobinas cian | Descarga azul. 163 y los electrodos sin arco dejan de emitir. |
| Balizas | 882–885 y piloto 896 | Intensidad ligada a la fase visible. La carcasa oscura no aporta rojo. |
| Fuego y antorchas | Dos secuencias de hoguera, teas, 340–341, 351–352, 1252–1253, 1260–1267 | Luz cálida, más baja en las hogueras. Se modulan los ocho cuadros de panel en dos orientaciones. |
| Depósitos, columnas y núcleos | Cápsulas verdes, columnas rojas y verdes, trama luminosa 1304 y 1359 | Interpretación artística de confianza media. Alcance corto para no blanquear las galerías de 00B. |

Las lámparas de pie y colgantes sin secuencia propia siguen el selector de su celda. En 004, el decorado 9 en (72,5 · 5,5) y (72,5 · 15,5) conserva su imagen mientras A0 vale 42. El programa de `WOE.EXE` FS:20A4h, desplazamiento 11A64h, contiene cuatro filas 20, 20, 20 y 16 con periodo 32. La fase avanza antes de publicar la fila. El test `lamp_program` reproduce la alternancia 20, 20, 16, 20 con cuatro pasos de 33 ticks. VDL asigna potencias 0,299 y 0,408 a esas dos filas. Los decorados animados reciben su energía del cuadro activo y el fuego mantiene su propia emisión.

La dirección artística se comprueba con las hojas de [revisión](level-review.md). Reflejos, hielo, señales, cielo, aspas, pinchos, cajas, puertas de metal y objetos recogibles no se seleccionan por su brillo. Los máximos de luminancia sirven para priorizar la inspección. Las ubicaciones de fuentes aceptadas y los candidatos sin confirmar quedan en el informe privado.

Para añadir una fuente, localizar el bloque o los cuadros en `emitters/`, revisar todas sus variantes y las escrituras de `script.changes`, comprobar la región visible de la cara y añadir el perfil a `ceiling`, `wall` o `decoration`. Una fase oscura debe quedar fuera del catálogo. Verificar una pose cercana, la habitación contigua y el apagado. Para una secuencia, comprobar todos los identificadores y la persistencia de píxeles luminosos en `cycles`. Regenerar las comparativas y ejecutar las dos pruebas de VDL. Conservar en Git sólo reglas, identificadores y observaciones.

## Revisión de fuentes en VDL-002

Los 3 169 registros anteriores fueron contrastados con el nuevo inventario. Hay 3 203 asociaciones de luminarias y decorados, 18 vistas de paisaje y 1 793 límites de cielo. La cifra incluye asociaciones que pueden estar apagadas. La tabla de [niveles](level-review.md) separa las categorías. Las vistas pintadas y los bordes de cielo no se contabilizan como tubos. La misma textura repetida en caras distintas puede representar fuentes distintas. Se comprueba la unicidad de la identidad en cada nivel.

En 00B se distinguen 518 apariciones del motivo magenta 1359, incluidas ocho en paneles, de 20 núcleos 1304. El primero es una tira de alcance 0,93 y potencia 0,235 antes de ganancia. Se conserva el contraste de sus zonas oscuras. El motivo luminoso es una interpretación artística. Las variantes eléctricas, los indicadores y la señalización se revisan por bloque y fase, sin promover una textura por su promedio RGB.

`vdl::mask` crea una máscara auxiliar únicamente en recursos clasificados. El fósforo, el vidrio claro del centro, la descarga azul y las franjas magenta usan criterios de región y color de paleta. Los índices transparentes quedan fuera. Los decorados reconocidos se evalúan por fotograma y por brillo del texel. Las reglas son heurísticas. Para añadir un bloque hay que revisar en paralelo la posición del emisor y su máscara, comprobar la variante apagada, la máscara cero, la fase siguiente y el resultado sin VDL.
