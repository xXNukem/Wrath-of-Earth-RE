# Incidencias de distribución y vídeo

## Revisión inicial

Base WoE `0a2639b`, Vortex `96736e304489c7b478d3372a9f0dd10977bb9981` sin cambios locales, igual al pin. Autorrevisión ARCH-013/014. [Rutas de render](vortex-rendering.md#prepared-world-rendering-arch-017) y [política de vídeo](modern-001.md#vídeo-y-proyección).

| Incidencia | Observación y causa en la base | Criterio de verificación |
|---|---|---|
| WOE-FIX-001 | [main.cpp](../../src/app/main.cpp) solo comprobaba original/WOE.RSC, cambiaba el directorio de trabajo y omitía la búsqueda en las rutas de diagnóstico. Desde otro directorio, el ejecutable de desarrollo con `--smoke-test` devolvió 1 al abrir RSC. Los errores solo llegaban a SDL_Log. | Validar el conjunto completo antes de abrir vídeo, incluido el paquete. |
| WOE-FIX-002 | Franjas laterales comunicadas. [Video](../../src/app/video.cpp) usaba el escritorio antes de entrar en pantalla completa y nunca recalculaba AUTO al cambiar la superficie. PresentationSDL aplica LETTERBOX al tamaño de la textura, sujeto al redondeo de columnas pares. Menús y páginas usan su propio 320×240. | Separar encuadre fijo, redondeo y tamaño obsoleto. Medir salida real CPU/GPU y HiDPI. |
| WOE-FIX-003 | Lentitud comunicada en Windows. El flujo Release activa GPU y DXC. `Video::open` y `start` permiten pasar a CPU ante fallos de presentador o atlas. Una ventana acelerada por sí sola no acredita el backend de la escena. | Medir escena, HUD y presentación. Identificar la API y el dispositivo afectados en Windows. |
| WOE-FIX-004 | [Menu::video](../../src/app/menu.cpp) solo editaba preferencias. `options` comparaba al salir y `run` reconstruía el menú tras recibir `reopen`. El estado lógico de 320×240 y la textura del menú dependían del renderer antiguo. | Validar cambios inmediatos, conservación de estado y recuperación ante fallos. |

## WOE-FIX-001

**Implementado y ejecutado en macOS.** [El localizador](../../src/app/original_files.cpp) parte de `SDL_GetBasePath`. Reconoce la raíz del bundle y sus directorios Contents/Resources y Contents/MacOS. Busca los tres archivos legibles junto al ejecutable o bundle y después en su subcarpeta `original/`. Solo el [desarrollo nativo](../../CMakeLists.txt) incluye como último candidato el directorio original del proyecto configurado, incluso en builds externos. Un conjunto incompleto nunca aporta archivos a otro. El diálogo señala el candidato con menos ausencias y respeta el orden en caso de empate.

`main` conserva el directorio de trabajo. Pasa el mismo directorio absoluto a Helmet y Campaign, el ejecutable DOS a música, efectos, MenuArt y DemoGuide y el RSC a las presentaciones. Se incluyen captura, reproducción y audición. Se comprueba la equivalencia del destino de captura para proteger los tres originales. Las rutas SDL se convierten con `u8path` y los mensajes con `u8string`. Los lectores siguen abriendo los datos en modo de lectura.

[Diagnostics](../../src/app/diagnostics.cpp) instala y retira el receptor del registro de SDL antes de cerrar SDL. Escribe y vacía cada mensaje en `diagnostics.log` junto a las preferencias. Si falla la apertura, intenta `WrathOfEarthRE.log` en la carpeta temporal. El idioma guardado prevalece sobre el del sistema en el juego. Las capturas de referencia usan el idioma del sistema. El diagnóstico GPU de Windows lee las preferencias del juego. [Instalación y recuperación](../../README.md#startup-problems).

**Pruebas.** [original_files](../../tests/original_files.cpp) usa archivos sintéticos, rutas Unicode con espacios, directorios que simulan archivos, dos instalaciones incompletas, prioridad, desarrollo y mensajes inglés/español. La compilación de desarrollo y el ZIP extraído arrancaron desde otro directorio con `--smoke-test`. Para reproducir la prueba del paquete, extraer en una carpeta nueva con espacios y caracteres no ASCII, probar los tres archivos en `original/` con CPU y junto al bundle con `--gpu`. Comprobar la ruta elegida y el backend en el registro. Las pruebas locales usaron enlaces a los [originales de referencia](../original/file-inventory.md#reference-sha-256-hashes) solo tras extraer el ZIP.

En una copia de prueba, omitir WOE.LIB, usar un RSC vacío o seleccionar un controlador GPU inexistente con `SDL_GPU_DRIVER=no-such-gpu` y `--gpu --smoke-test`. Se comprobó el texto registrado y se observó la pila `SDL_ShowSimpleMessageBox → Cocoa_ShowMessageBox → NSAlert runModal` con `sample` en los tres casos. Los procesos de prueba se terminaron durante el diálogo. Queda sin evaluar su apariencia. Sin sistema de ventanas, el fallo del propio diálogo quedó registrado. Una biblioteca que impida cargar el proceso queda fuera del alcance del manejador.

## WOE-FIX-002

**Reproducido y corregido en el área de juego.** Al llevar una ventana AUTO a 1050×450 puntos, con una salida de 2100×900, `SDL_GetRenderLogicalPresentationRect` devolvió 1387×900 en x=356,5 en la base, tanto con escena CPU como con Metal. Conservaba el lienzo 740×480 del escritorio. Tras el cambio, [Video](../../src/app/video.cpp) obtiene 1120×480 internos a 2× con 1120×604 de mundo y presenta 2100×900 en el origen, con y sin marco. El excedente vertical corresponde al [horizonte del visor](modern-001.md#vídeo-y-proyección) ya existente.

- `displayInfo` de PresentationSDL proporciona los modos físicos. WoE consulta además `SDL_GetRenderOutputSize` tras sincronizar la ventana y al cambiar de tamaño. [VideoSettings](../../src/app/video_settings.cpp) selecciona el aspecto y usa `CanvasProfile` para la proyección. La malla conserva las columnas pares. La proporción de presentación se calcula antes del redondeo de muestras. El cambio ajusta el campo lateral de la cámara y el lienzo del HUD.
- `logicalCanvas` mantiene LETTERBOX. AUTO sigue la superficie dentro del intervalo original del port, de 4:3 a 4:1. Fuera de ese intervalo se preservan los límites del visor. Las relaciones fijas conservan márgenes si la superficie difiere. En 2000×1000, 16:9 ocupó 1777×1000 y 21:9 ocupó 2000×857. Menús, películas y páginas completas conservan 320×240 mediante `RenderState`. Las capturas directas mantienen la geometría de referencia.
- En pantalla completa se procesan los eventos SDL pendientes tras `SDL_SyncWindow` antes de comprobar el estado. Sin ese paso se reprodujo un rechazo en macOS con Spaces. Se verificaron tres repeticiones consecutivas con Spaces activo, salida de 2940×1846, y una prueba separada con Spaces desactivado, 2940×1912. La ejecución con Spaces desactivado usó una variable de entorno de prueba.

## WOE-FIX-003

Seguimiento abierto [WOE-FIX-003B](windows-performance.md). Las mediciones de
Windows, los cambios coordinados con Vortex y el protocolo actual del benchmark
se documentan aparte. Las instrucciones y cifras siguientes corresponden a la
versión anterior del benchmark.

**Abierta para validación nativa en Windows.** Se confirmó la falta del backend Vulkan en la DLL de la beta y se reprodujo una caída a CPU durante la selección automática bajo Wine. Sigue sin determinarse qué ocurrió en el equipo que comunicó la lentitud.

### Distribución Windows x64 del 14 de diciembre de 2026

El [trabajo Windows de la etiqueta](https://github.com/xXNukem/Wrath-of-Earth-RE/actions/runs/49406723138/job/152070756972) terminó correctamente. El registro recoge Visual Studio 2022 x64, `VORTEX_ENABLE_GPU=ON`, DXC 2026-11-26, `--config Release`, generación de DXIL y SPIR-V, `Release\vortex_gpu.lib` y `Release\WrathOfEarthRE.exe`. Se examinó por separado el [ZIP publicado](https://github.com/xXNukem/Wrath-of-Earth-RE/releases/tag/v0.1.0-beta.1) del commit `2f10cb8`.

| Objeto de la beta | SHA-256 |
|---|---|
| WrathOfEarthRE-Windows.zip | `7e03253a6faaa40725ba268a2381f947633d3fe76aa0b5fa6be86e2aa78ba857` |
| WrathOfEarthRE.exe | `966886e35da222a09e047b1868143c32ef639d5bb2fdb891af664dd1b2abcc4c` |
| SDL3.dll | `318ab2eac03627dae85760601a65fd1a23c92794b32e328be02c2f80930c1297` |

- **Shaders confirmados en el PE.** La recompilación con el mismo DXC y el mismo pin de Vortex generó los doce programas necesarios de `horizontal`, `prepared` y `overlay` para vértice y fragmento en ambos formatos. Se encontraron completos, byte a byte, en los dos ejecutables. [VortexShaders.cmake](../../../VortexEngine/cmake/VortexShaders.cmake) los incrusta. [shader_setup.h](../../../VortexEngine/src/vortex/gpu/shader_setup.h) elige DXIL si está soportado y SPIR-V en la otra ruta Windows.
- **Vulkan ausente en la beta.** La versión 3.4.22 de SDL3 instalada como `sdl3:x64-windows` omitía la [característica opcional](https://github.com/microsoft/vcpkg/blob/028f1dc68eceaa3659b0c0a0b3602cb3570c4b80/ports/sdl3/vcpkg.json#L18-L49) que activa [SDL_VULKAN](https://github.com/microsoft/vcpkg/blob/028f1dc68eceaa3659b0c0a0b3602cb3570c4b80/ports/sdl3/portfile.cmake#L75). [SDL_GPU_VULKAN depende del soporte de vídeo Vulkan](https://github.com/libsdl-org/SDL/blob/release-3.4.22/CMakeLists.txt#L3547-L3563). Al ejecutar `SDL_GetNumGPUDrivers` y `SDL_GetGPUDriver` de la DLL de la beta se obtuvo únicamente `direct3d12`. Una API compilada todavía necesita dispositivo y controlador compatibles.
- **Distribución corregida.** El [flujo Windows](../../.github/workflows/woe-beta-release.yml) pide `sdl3[vulkan]:x64-windows`. El [verificador](../../packaging/verify_release.py) carga la DLL instalada al ejecutarse con Python de Windows y exige los dos controladores, además de comprobar los programas en el PE y la caché CMake. El mismo verificador rechazó la DLL publicada y aceptó la DLL de diagnóstico. El nuevo trabajo MSVC/vcpkg queda sin ejecutar.

### Selección y diagnóstico Windows

La [selección de SDL 3.4.22](https://github.com/libsdl-org/SDL/blob/release-3.4.22/src/gpu/SDL_gpu.c#L601-L637) devuelve el primer controlador que supera la comprobación previa. Puede fallar después al crear el dispositivo. Bajo Wine, [la consulta de versión del adaptador D3D12](https://github.com/libsdl-org/SDL/blob/release-3.4.22/src/gpu/d3d12/SDL_gpu_d3d12.c#L9152-L9156) devolvió `0x887A0004`. AUTO pasó a CPU pese a que Vulkan forzado sí presentó el mundo. Es una reproducción de la decisión de selección en un entorno de traducción. No se ha observado ese error en Windows nativo.

[Video::open](../../src/app/video.cpp) aplica la misma política al arranque y al cambio de backend con `Video::apply`. En Windows, al solicitar GPU o AUTO sin [SDL_GPU_DRIVER](https://wiki.libsdl.org/SDL3/SDL_HINT_GPU_DRIVER), `windows_presenter` recorre el orden anunciado por SDL hasta que Vortex consigue crear el presentador. La preferencia temporal se retira al salir. Una API forzada se respeta aunque falle. Vortex sigue creando y validando el dispositivo, los programas y los destinos. El contrato de [Display](../../../VortexEngine/include/vortex/platform/sdl_presentation.h) deja las preferencias de controlador en manos de la aplicación. El reintento cubre la creación del presentador. Si la escena falla más tarde, `Video::start` conserva la salida, registra el motivo, inicializa la escena CPU y corrige la selección. Los cambios fallidos sobre una partida conservan el backend anterior.

[El arranque](../../src/app/main.cpp) registra la solicitud. `Video display` indica `scene=pending` hasta asociar el nivel. El registro distingue los controladores compilados de la API inicializada, el adaptador y la versión que [SDL pueda comunicar](https://wiki.libsdl.org/SDL3/SDL_GetGPUDeviceProperties). La inicialización del HUD se confirma después de `OverlayPass::initialize` y la del atlas y los dos pases de escena después de `LevelRenderer::initialize_gpu`. [El menú](../../src/app/menu.cpp) muestra el estado de `Video::gpu()` y conserva la distinción con AUTO. `Video frame` se emite tras presentar el primer mundo recién dibujado al entrar o reanudar, omitiendo páginas y cuadros retenidos.

[Diagnostico-GPU.cmd](../../packaging/Diagnostico-GPU.cmd) ejecuta tres procesos independientes. [Instrucciones y códigos de salida](../../README.md#windows-gpu-diagnostics). `--diagnose-gpu` utiliza la configuración de vídeo guardada, sobreescribe solo en memoria la selección del renderer, omite menús y audio y no negocia VSync. Tras presentar el nivel 000 lee la textura del mundo con `PresentationSDL::readFrame` y comprueba dimensiones y API. No guarda la imagen. Esa lectura se limita a la prueba y las capturas explícitas. El resultado acredita ejecución del camino GPU y puede incluir adaptadores por software.

### Validación del 15 de diciembre de 2026

**Compilación e inspección.** Windows x64 UCRT con LLVM-MinGW 20261202, Clang 23.1.7, C++17, Release y DXC de Windows. SDL3 3.4.22 del [paquete de desarrollo MinGW](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.22), DLL SHA-256 `acf1f17c5ae86a6b5e4ec0de5ebc2df0a0a578dc1dd0e0fa19d4b559c020adde`. El ejecutable de diagnóstico importa SDL3 y bibliotecas del sistema, con runtime C++ estático. El PE de la beta importa además `MSVCP140.dll`, `VCRUNTIME140.dll` y `VCRUNTIME140_1.dll` ausentes del ZIP y que deben estar instaladas para que arranque. Se usó el pin de Vortex sin modificaciones. En desarrollo cruzado hacia Windows se omite la ruta de fuentes del host, que produjo un error de ruta absoluta en la primera prueba sin GPU. Las compilaciones nativas de desarrollo mantienen su ruta habitual. Clang-tidy sobre las cinco unidades afectadas dio los mismos avisos de cabeceras externas que la base.

**Ejecución de binarios Windows bajo Wine 11.23.** La DLL de diagnóstico enumeró `direct3d12` y `vulkan`. La API Direct3D 12 forzada falló al consultar el adaptador, con motivo registrado y retorno 2. Vulkan y AUTO dibujaron el primer cuadro del nivel con Vulkan traducido, con SPIR-V, presentación y lectura del mundo. En AUTO quedó registrado el intento fallido de Direct3D 12 antes del éxito de Vulkan. Las capturas CPU y Vulkan de la pose inicial a 1× y 3× coincidieron byte a byte.

- [video_runtime y video_runtime_windows_gpu](../../tests/video_runtime.cpp) pasaron. El primero fuerza un controlador inexistente. El segundo selecciona GPU desde el menú de una partida por CPU mediante eventos SDL, comprueba preferencia y backend, dibuja y lee el mundo. También se ejecutó forzando Vulkan. La etiqueta de texto se revisó en código.
- Una copia de ensayo enlazó un sustituto de `woe::replace_materials` que lanza una excepción para simular el fallo del atlas. Tanto GPU como AUTO registraron el motivo, `scene=CPU api=vulkan`, presentación CPU y retorno 2. El sustituto queda fuera del paquete. La configuración de desarrollo con GPU y FM desactivadas registró `VORTEX_ENABLE_GPU=OFF` y retornó 2.
- Para repetir en Windows con datos, configurar también una compilación con `BUILD_TESTING=ON`, construir `WrathOfEarthRE` y `video_runtime_test` y ejecutar `ctest --test-dir build/vs -C Release -R "^video_runtime" --output-on-failure` en una sesión gráfica interactiva. Repetir con cada API disponible y sin forzar controlador. Guardar los tres bloques del registro del ZIP y cotejar la selección del menú al entrar y reanudar una partida a la resolución afectada.

**Paquete de diagnóstico privado.** `WrathOfEarthRE-Windows-Diagnostics.zip` con SHA-256 `15174531d2c181ba0773a101cb4dd922ff2e95cbd0a03b9e1b8f9af62830702b`. Compilación limpia con `BUILD_TESTING=OFF`, `WOE_RELEASE_DISTRIBUTION=ON`, GPU y FM activadas. Se verificaron los once archivos y el CRC. Tras extraer en una ruta Unicode con espacios se enlazaron los originales solo para la prueba. El CMD ejecutó los tres procesos con 1712×960 internos, 1712×1208 de mundo y 853×480 de salida. Los resultados del EXE fueron 2, 0 y 0 respectivamente. El CMD notificó el fallo parcial con 1 y las preferencias conservaron sus bytes.

**Pendiente.** Ejecución nativa en hardware Windows, creación efectiva de shaders DXIL en Direct3D 12, Vulkan nativo, AUTO, lectura visual del menú y mediciones comparables en el equipo afectado. Mantener la incidencia abierta y sin publicación.

| Ruta | Ejecución y transferencia |
|---|---|
| CPU | `LevelRenderer::render_into` y `OverlayComposer` producen los píxeles. `FrameTarget::present` sube el cuadro. Se observó `scene=CPU api=metal`. |
| GPU | `createPresenter` proporciona el dispositivo SDL_GPU. `LevelRenderer::render_gpu` comparte la preparación CPU de geometría, visibilidad e intervalos. `IndexedGridScene::render` y `PreparedSpanScene::submitIndexed` dibujan planos y columnas y resuelven la paleta. `OverlayPass::drawLayers` compone el HUD sobre el destino GPU. La presentación usa la textura sin subir una imagen CPU del mundo. |
| Sincronización | `FrameTarget::beginGpu` vacía la cola del renderer SDL. Los pases envían comandos y reutilizan atlas y descriptores sin cambios. La lectura de vuelta se limita a las capturas solicitadas y al diagnóstico explícito. No se encontró una espera explícita de GPU inactiva por cuadro en esta ruta. Las vistas ampliadas también preparan la consulta DOS de interacción. |

### Medición local previa

Apple M5, SDL 3.4.22, Release, cuatro hilos, nivel 000 inmóvil, 16:9, marco activo y VSync solicitado y consultado a cero. [video_benchmark](../../tests/video_benchmark.cpp) descarta 15 cuadros y mide tres lotes de 100. Mediana de la media por lote en ms/cuadro. Sin presentación se mide escena más HUD, incluido el vaciado de la GPU al final de cada lote. El caso con presentación incluye la subida del cuadro CPU y las esperas de la ventana.

| Interna | CPU base | CPU actual | Metal base | Metal actual |
|---|---:|---:|---:|---:|
| 856×480 | 1,145 | 0,949 | 2,631 | 2,482 |
| 1712×960 | 2,513 | 2,614 | 4,971 | 4,973 |
| 2568×1440 | 5,201 | 5,063 | 7,599 | 7,613 |

Las columnas de la tabla excluyen la presentación. La pareja de ejecuciones con presentación dio aproximadamente 16,67 ms en los seis casos de cada versión. Una ejecución anterior de la base dio alrededor de 8,33 ms. La cadencia observada depende del entorno y no mide por sí sola el rendimiento de la escena. En 2568×1440 sin presentación, las medianas de tiempo del hilo principal para escena y HUD fueron 4,17 y 0,89 ms en CPU, 7,50 y 0,034 ms en Metal. Los tiempos de envío incluyen posibles esperas de cola y no representan tiempo exclusivo de shader.

Una muestra de un segundo con `sample` en la última variante Metal registró 710 de 810 muestras del hilo principal en `render_gpu`, 530 dentro de `submitIndexed`, incluidas 149 en comparación de memoria. El [envío de Vortex](../../../VortexEngine/src/vortex/gpu/prepared_span_scene.cpp) prepara y compara descriptores aun en una pose fija. Es trabajo de CPU medible. MAX también puede superar el tamaño de la ventana, como en la prueba de 3420×1922 internos y 1706×960 de salida. Ninguna observación identifica la causa de la lentitud extrema comunicada en Windows.

Para reproducir, configurar con pruebas, GPU y datos locales, construir el objetivo `video_benchmark` en Release y ejecutar desde la raíz. En macOS usar `SDL_GPU_DRIVER=metal`. Para Windows, desde PowerShell con el generador de Visual Studio y DXC configurado, usar los dos controladores por separado y conservar la salida de cada ejecución.

```powershell
cmake --build build/vs --config Release --target video_benchmark
foreach ($driver in 'direct3d12', 'vulkan') {
    $env:SDL_GPU_DRIVER = $driver
    .\build\vs\Release\video_benchmark.exe .\original
    .\build\vs\Release\video_benchmark.exe .\original --no-present
}
Remove-Item Env:SDL_GPU_DRIVER
```

El programa comprueba que la escena usa el backend solicitado. Revisar la resolución realmente admitida y la API registrada. En equipos que no permitan 6×, el menú y la prueba limitan la escala al mayor múltiplo disponible.

## WOE-FIX-004

**Implementado.** [Menu::choose](../../src/app/menu.cpp) limita la vida del guardián de estado al menú dibujado. `Menu::video` aplica y guarda cada cambio desde la fila activa. Desaparecen la orden diferida `reopen` y la destrucción del menú. El menú conserva el cursor y la selección. El juego pausado conserva la campaña, el audio y el HUD. Los cambios de cámara e instrumentos se ven al volver a la escena.

[Video::apply](../../src/app/video.cpp) conserva los recursos sin cambios. VSync se negocia sin reconstruir el fotograma. Solo se sustituyen los destinos si cambia la geometría necesaria. Al cambiar de backend se prepara el nuevo Display con su página y sus destinos, se asocia el nivel y se reasigna SDLInput. Se liberan las texturas anteriores antes del renderer. Si falla la operación se restauran las preferencias y se recuperan ventana, sincronización, proyección y HUD antes de avisar. Los errores secundarios de SDL durante la recuperación se registran.

[video_runtime](../../tests/video_runtime.cpp) inyecta teclas en el menú SDL con el controlador dummy, cambia dos veces el FOV y después el marco, y comprueba la configuración guardada y la vista. Comprueba también escala inválida y rechazo del cambio a GPU. `video_runtime_metal` ejercita ventanas reales, CPU → GPU → AUTO → CPU, MAX, VSync, pantalla completa, proporciones, asociación de entrada, pose, modo del HUD y presentación tras la recuperación. El mantenimiento de las coordenadas del cursor se comprobó por inspección. No hubo prueba manual con ratón físico.

## Cierre de la revisión

Autorrevisión con las guías locales de integración, conocimiento, validación y arquitectura de Vortex. Sin revisión independiente. El paquete descargó el mismo commit del motor y se contrastó el contrato con el del checkout local. Las instrucciones privadas solo estaban disponibles en el checkout local. **COMPLIANT** para la distribución de responsabilidades en las rutas revisadas. WoE conserva la política de ventana, cámaras, preferencias y datos. Vortex conserva [la ejecución de escena y presentación](vortex-rendering.md#prepared-world-rendering-arch-017). Sin cambios en el motor, sus API o el pin. **INSUFFICIENT EVIDENCE** para atribuir el rendimiento de Windows a un defecto del motor.

En la intervención previa de macOS la referencia pasó 101/101 pruebas en Release. El cambio pasó 104/104, incluidas las comparaciones de capturas CPU/Metal. Debug con ASan y UBSan pasó seis casos focalizados y Release sin GPU ni FM pasó cuatro. Clang-tidy revisó las diez unidades modificadas o nuevas con avisos únicamente en cabeceras SDL externas. Se verificaron el ZIP macOS, la firma ad hoc, la dependencia SDL3 relativa, los avisos de licencia y la exclusión de datos originales. Estas comprobaciones no acreditan nueva fidelidad DOS, firma notarizada, compatibilidad de controladores Windows ni ejecución de Extremis RE o Vortex Editor.

## Archivos de la intervención

| Área | Archivos en Wrath of Earth RE |
|---|---|
| Compilación y distribución | `.github/workflows/woe-beta-release.yml`, `CMakeLists.txt`, `cmake/WoeReleaseDistribution.cmake`, `packaging/verify_release.py`, `packaging/Diagnostico-GPU.cmd` |
| Arranque y diagnóstico | `src/app/main.cpp`, `src/app/launch.h`, `src/app/launch.cpp`, `src/app/original_files.h`, `src/app/original_files.cpp`, `src/app/diagnostics.h`, `src/app/diagnostics.cpp` |
| Menú y vídeo | `src/app/menu.h`, `src/app/menu.cpp`, `src/app/video.h`, `src/app/video.cpp`, `src/app/video_settings.h`, `src/app/video_settings.cpp` |
| Pruebas y mediciones | `tests/original_files.cpp`, `tests/video_runtime.cpp`, `tests/video_benchmark.cpp` |
| Instalación y conocimiento | `README.md`, `docs/README.md`, `docs/research-status.md`, `docs/integration/implementation.md`, `docs/integration/modern-001.md`, `docs/integration/issues.md` |
