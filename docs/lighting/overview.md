# Vortex Dynamic Lighting

La implementación vigente y las mediciones de continuidad están en [WOE-VDL-003](continuous.md). Para importar, editar y aplicar ajustes externos consulta [Perfiles](profiles.md). Los datos DOS y la cronología de VDL-002 se conservan aquí.

En **Opciones → Opciones de vídeo → Iluminación**, Original conserva la imagen indexada de referencia y es el valor inicial. Vortex añade luz RGB localizada en los doce niveles. El cambio se guarda al elegir la fila y se ve al reanudar la partida. `--lighting original` y `--lighting vortex` permiten comparar sin guardar la selección de arranque. La [preferencia WOE5](../systems/menus.md#preferencias-nativas) es independiente de las partidas.

El [estudio de reutilización](reuse.md) distingue lo que ya resolvía Vortex en VDL-001 de las correcciones y extensiones actuales. Los [perfiles de combate y receptores](combat.md) documentan qué se ilumina. La referencia congelada de VDL-001 sólo aportaba lámparas y decorados al mundo. En un pasillo sin emisores el disparo conservaba exactamente la huella DOS.

## Iluminación DOS confirmada

Se usaron los archivos de la [edición de referencia](../original/file-inventory.md). Estas son las huellas SHA-256 comprobadas en la auditoría.

| Archivo | SHA-256 |
|---|---|
| WOE.EXE | `bf7993043dc648024656950845a52249875bd91f72def9b8eb3fbc4c4171b3d8` |
| WOE.RSC | `3bbf4ebd7abfe4b58e253a05ebee29ea3fcad8f8f9cf0c3291f24e53c6fdc876` |
| WOE.LIB | `92808a4125b2324c8bfd220b6946e8d9c1b80d1268aae7fb8238c928c0d2baf2` |

- [Vista normal](../systems/normal-renderer.md). En el primer flujo descodificado, A0 ocupa un byte por celda en `256*y+x`. Cada pareja de atributos ocupa 8000h bytes y el segundo plano empieza 128 bytes más adelante en cada fila. A1 y A2 seleccionan suelo y techo. A3 y A4 determinan apariencia y forma. A6 y A8 intervienen en las bandas. Una pared completa recibe el selector de la celda contigua y una retranqueada puede tomar el de su propia celda. Los planos usan la fila proyectada, las columnas verticales su escala y los objetos su celda y tamaño.
- `N_SETUP.DRV` contiene 32 traducciones de 256 índices en 8623h. En A623h hay 32 × 128 palabras LE relativas, múltiplos de 256, que eligen entre las primeras 16 tablas. [ShadeTables](../../src/resources/shade_tables.cpp) expone las tablas normales y las 16 térmicas. La distancia ya forma parte del muestreo DOS.
- [Combate](../systems/combat.md). En `N_NORM:04C9–0811`, el plano temporal en GS:23FD22h recibe los proyectiles en orden inverso. [Level::prepare_lighting](../../src/world/level.cpp) entrega la revisión y el recorrido a `IndexedLightField::refresh`. El centro iluminable pasa a cero y los vecinos usan la transformación de `N_NORM.DRV` +0250h. `scene_light` resuelve el resultado y `ambient_light` conserva la lectura sin proyectiles.
- [CombatLighting](../../src/resources/combat_lighting.cpp) aplica los programas de FS:1F96h y FS:20E4h hasta FS:22FAh. Cada cabecera de siete bytes indica modo, cuenta, fase, periodo y tiempo restante. Siguen cuadros de cuatro bytes. Doce programas cambian selectores y doce actualizan el DAC. Los selectores 32–47 consultan las filas inicializadas a 16–31. La paleta animada empieza en 16 y el destello de pantalla conserva el índice 0. La entrada infrarroja congela esos programas y sus llamadas aleatorias. El render térmico sigue los selectores propios de superficies y objetos.
- Las puertas y otros paneles usan un segmento orientado y columnas de 64 texeles. Las hojas se separan en horizontal o vertical. El modo 4 selecciona una imagen cada cuatro unidades de recorrido y el 6 alterna muestras de color fijo. Los [guiones](../systems/scenario-interaction.md) pueden cambiar el material, la fase o el estado de una cadena.

## Decisiones de la reconstrucción

La [arquitectura](architecture.md) conserva ese orden y trata la luz RGB como una contribución al color de la superficie. El [catálogo](emitter-catalog.md) recoge decisiones artísticas. La [revisión de niveles](level-review.md), las [mediciones](performance.md) y la [validación](validation.md) separan cobertura automática, inspección visual y pruebas de compatibilidad. Ningún efecto nuevo se atribuye al programa de 1995.
