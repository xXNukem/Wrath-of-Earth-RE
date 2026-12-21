# WOE-VDL-002 · Matriz de reutilización

## Auditoría previa

Se seleccionó Vortex `8187cc4` con las modificaciones locales de VDL-001, junto a WoE `d658334` con su VDL-001. Antes de cambiar el código se guardaron fuentes, binarios, medidas y un experimento contra el SDK instalado en `build/vdl2/ref`. La galería `build/lighting-review` y la aplicación `build/vdl` conservan la primera entrega.

El contrato ARCH-013/014 mantiene transporte, visibilidad, interpolación y composición en Core, Render y GPU. La entrada es `main → Menu::video → Video::apply/attach → LevelRenderer::State::prepare_scene`. El estado aplicado incluye la preferencia WOE5. El dibujo CPU y el envío GPU usan el mismo `IndexedGridFrame`. Resuelven la paleta antes de la capa del casco y la presentación SDL. Los ensayos con exposición y el infrarrojo conservan su propia ruta. Al cambiar de nivel se descarta la caché antes del banco.

En VDL-001, `Scene::update` entregaba ambiente cero, tiempo cero y sólo perfiles de materiales y decorados. `GridResources::lighting` sí aplicaba la huella de proyectiles DOS a ambos modos. Ninguna llamada añadía el disparo a Field ni consultaba la luz de la mano. Las vistas de diagnóstico de campaña usan el primer estado del guion, sin combates. Entre las 8864 idénticas, 8093 carecían de un emisor en 3,5 celdas y en 771 había alguno cercano. Es una clasificación de proximidad, insuficiente para inferir por sí sola el estado de cada superficie.

En Vortex Editor, `SpatialScene::illuminate/policy` asocia `Rig` a materiales, objetos y habitaciones, resuelve transformaciones, adjunta fuentes temporales y entrega segundos a Field. `play.cpp` ensaya un pulso con la pista 0 y `Repeat::Once`. La previsualización CPU/GPU usa Perspective y el mapa común. Su modelo de documento queda fuera del port.

La prueba previa `ref/probe.cpp` usó una fuente azul estática, un pulso rojo y dos caras, más el cliente indexado del SDK instalado. A 0,9 / 1 / 1,5 / 1,6 / 1,8 / 2 s el rojo fue 0 / 190 / 95 / 0 / 38 / 0 y el azul se mantuvo en 32. A 1,6 s la fuente se movió detrás de la pared. Los seis fotogramas coincidieron en CPU y lectura Metal. Un cambio sólo de energía no lanzó rayos. La recolección de contribuciones al mover una fuente aún visitaba todas las fuentes en VDL-001.

## Decisiones de entrada

La última columna identifica el caso ejecutado o la evidencia de inspección. Metal fue el backend GPU probado. La matriz registra la decisión previa con el uso final actualizado. Los resultados ejecutados se registran en [validación](validation.md).

| Capacidad | API existente | Uso anterior | Uso actual | Clasificación | Modificación necesaria | Estado de validación |
|---|---|---|---|---|---|---|
| RGB | Field, IndexedRadiance | Sí | Mismo recorrido | REUSE | Ninguna conversión a slice | SDK y Metal |
| Ambiente global | Settings::ambient | Cero | Cero adicional | REUSE | Conservar A0 | Original |
| Ambiente por cara | Surface::ambient | No | Environment por región | EXTEND | Traducir selectores | Tablas DOS |
| Campo espacial variable | Map::radiance | Sólo lámparas | Añadir entorno | EXTEND | Muestras de entorno por posición | Campo sintético |
| Puntual | Light | Sí | Perfiles revisados | REUSE | Datos del juego | Auditoría |
| Direccional finita | Shape::Directional | No | Sesgo de cielo y rectángulos | NOT APPLICABLE | Sin sol puntual confirmado | Panoramas |
| Focal | Cone y Beam | No | Sin foco identificado | NOT APPLICABLE | Ninguna | vortex_lighting |
| Área | Rectangle y softness | No | Portales | INTEGRATE | Tamaño y perfil | Apertura |
| Autoemisión de cara | Response::self | No | Evitar iluminar cara completa | NOT APPLICABLE | Máscara en su lugar | Material |
| Emisor de material | Response::emission | Explícito | Conservar origen UV explícito | NOT APPLICABLE | Evitar segunda fuente central | Identidad |
| Máscara de emisión | IndexedMaterial | No | Protección de índices | EXTEND | Conservar región antes de sombrear | CPU/Metal |
| Decorado emisor | Light con posición | Sí | Identidad y fase | REUSE | Perfiles | Catálogo |
| Tiempo | birth, lifetime, energy | Tiempo cero | Segundos PIT | INTEGRATE | Publicar eventos admitidos | Pulso |
| Curva de intensidad | Animation::tracks[0] | No | Disparo e impacto | INTEGRATE | Perfiles | Pulso |
| Curvas de color | tracks[1..3] | No | Explosión | INTEGRATE | Perfiles | Pulso |
| Emisores móviles | Geometry::position | Hojas | Proyectiles | INTEGRATE | Identidad de lanzamiento | Vuelo |
| Seguimiento | Transform, posición | Parcial | Pose y vuelo | REUSE | Usar posición ya resuelta | Vuelo |
| Oclusión | Field::visible, transmission | Parcial | Política de cara | FIX | visible ignoraba cast y transmisión | Material transmisivo |
| Sombras | Geometry::shadows | Sí | Mantener | REUSE | Ajustar fuentes | Puerta |
| Transparencia | Catalog::sample | Parcial | Huecos y hojas | INTEGRATE | Interpretar índice cero | Máscara |
| Aperturas | Rectangle, through | No | Transferencia visible | INTEGRATE | Etiquetar fronteras | Puerta/ventana |
| Exterior | Color, Surface | No | Perfil del panorama | INTEGRATE | Datos WoE | Galería |
| Exposición al cielo | Visibilidad | No | Muestras locales | EXTEND | Conectividad y orientación | Entorno |
| Rebote | Sin transporte secundario | No | Un intercambio difuso | NEW | Mismo propietario Field | Entorno |
| Oclusión ambiental | Visibilidad | No | Accesibilidad local | EXTEND | Atenuar sólo ambiente | Esquina |
| Paredes y bandas | TabulatedWalls | Sí | Tramos y máscaras | EXTEND | Máscaras selectivas | Capturas |
| Suelos | GridPlaneInterval | Sí | Partición en celdas obstruidas | EXTEND | Entorno y combate | Capturas |
| Techos | GridPlaneInterval | Sí | Conservar cielo | REUSE | Selección de máscara | Capturas |
| Sprites | IndexedActorLayer | Centro celda | Muestreo por altura | EXTEND | Posición real, varias muestras | Actores |
| Punto arbitrario | slice, visible | No | Consulta RGB sin rejilla completa | EXTEND | Reusar BVH y energías | Mano |
| Objeto sostenido | IndexedPiece | Sólo DOS | Ganancia por pieza | EXTEND | Aplicación localizada | Casco |
| Caché fija | fixedRevision | Sí | Mantener | REUSE | Identidad separada | Giro |
| Actualización incremental | Field::update | Parcial | Coste local de vuelo | EXTEND | Aislar cambios de geometría de fuente | Comparación completa |
| Paralelismo | RenderWorkers | Sí | Mantener | REUSE | Mismo grupo | Benchmark |
| CPU | IndexedGridFrame | Sí | Mismo frame | EXTEND | Optimizar composición | Lectura |
| GPU | IndexedGridScene | Sí | Atlas y resolución tardía | EXTEND | Máscaras en atlas ya residente | Metal |
| Retención de eventos | Light::lifetime | Ninguna | Pulses por propietario | EXTEND | Conservar eventos entre presentaciones, liberar al vencer | vortex_lighting y room |
| Contacto de sonda | through | Extremo omitido | Incluir otro bloqueador en el destino de cara | FIX | Cerrar fuga de hoja centrada | threshold en vortex_lighting |
| Visibilidad de diagnóstico | Mode::Visibility | Sólo mapa | Ganancia sin energía también en consultas | FIX | Unificar la lectura | Galería de capas |
