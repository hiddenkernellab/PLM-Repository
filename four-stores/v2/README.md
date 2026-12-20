# HiddenKernel Stores 2.0.6-dev · Prueba de inicio

Esta revisión de desarrollo sirve el menú local mientras el navegador se abre en un hilo independiente. No registra ni modifica el icono de Multimedia. Solo escucha en la propia consola. No cambia el catálogo ni los permisos de instalación. El cierre espera a que termine la llamada al navegador.

En /data/hiddenkernel-stores-startup.log, comprobar «main entered 2.0.6-dev», «HTTP listening», «browser thread», «browser launch begin», «HTTP first connection», «menu initialized» y «browser launch returned». El orden de los avisos del navegador y del servidor puede variar. No se requiere instalar ni eliminar aplicaciones para comprobar el arranque. Si no hay un registro nuevo, no se puede descartar un problema del cargador o de escritura del registro.

La prueba launch_test.c usa una apertura síncrona simulada en Linux que espera el HTML y solicita el estado del menú antes de cerrar. La 2.0.5 agotaba el tiempo en este supuesto. Pendiente de prueba física. Las notas siguientes describen la versión anterior.

# HiddenKernel Stores 2.0.5 · Web local

**Escritura experimental. Compatibilidad con el cargador PLM sin verificar. No usar en una consola de producción.** Se mantiene el ID de catálogo `hiddenkernel-4stores`. La versión 2.0 publicada no mostraba avisos de inicio.

La revisión del 13 de diciembre de 2026 no acreditó a la vez la distribución autorizada, el uso legítimo y la ausencia de mecanismos de explotación, evasión o elevación en ninguna distribución completa. Esto no implica que todos los proyectos infrinjan alguna condición. Una licencia del código no cubre automáticamente todos los archivos de una publicación.

## Diagnóstico de inicio

La compilación 2.0.5 inicia únicamente un servidor HTTP local en 127.0.0.1:8846. No intenta VideoOut ni abre una sesión de mando nativa. El navegador se solicita después de escuchar y un fallo de apertura no detiene el servicio. Cerrar el navegador permite volver a abrir la URL mientras se mantenga el proceso. El botón Detener servidor termina el proceso. No se publica el servicio en la red local.

El primer aviso se solicita antes de abrir archivos. La apertura del navegador se solicita antes del registro del icono. El fichero /data/hiddenkernel-stores-startup.log registra entrada en main, red, escucha HTTP y resultado de apertura del navegador. El ELF continúa requiriendo que el cargador inicialice las bibliotecas; no se modifican privilegios. Después de abrir el puerto local se intenta registrar un acceso directo propio en Multimedia mediante el servicio AppInstUtil disponible. El ID dedicado es HKST88460; el destino es http://127.0.0.1:8846/. Se comprueban los archivos existentes y no se sobrescriben conflictos. Si el servicio o el directorio no permiten la operación, se registra el error y se mantiene el servidor web. No se toca ninguna otra aplicación. La prueba Linux simula el servicio, no acredita permisos ni registro en consola.

Se genera un paquete de acceso para el catálogo homebrew de ps5-payload-websrv, siguiendo su estructura documentada: directorio HiddenKernelStores con eboot.elf y sce_sys/icon0.png. El icono pertenece a HiddenKernel. Este acceso no es un icono nativo de Multimedia; el lanzador existente debe poder iniciar el ELF. El funcionamiento físico sigue pendiente. Referencia: https://github.com/ps5-payload-dev/websrv#installing-homebrew.

## Operaciones disponibles

EmuStore es el único paquete habilitado para descargar. El gestor solicita directamente al autor la versión previa 0.4.0, comprueba el SHA-256 del ZIP y valida los 19 archivos en un directorio temporal. La disponibilidad de las fuentes exactas de esa revisión sigue sin acreditarse. Una huella válida acredita la identidad del contenido, no su seguridad. No se ejecutan los paquetes descargados.

Se reconoce la versión 0.3.1 por sus 18 archivos. La actualización conserva la ubicación y guarda el árbol anterior completo, incluidos los datos adicionales, en una carpeta hermana oculta .hkl-ID-fecha-contador/previous. Los datos adicionales no se migran automáticamente al paquete nuevo. Se necesita espacio para ambas versiones y la descarga. Si se interrumpe el proceso puede quedar una carpeta temporal.

También se pueden retirar imágenes individuales de Jobee’s Lair, BlackBox, Pegasus DL+, Overdrive, Padrino y Wings si se reconoce su huella exacta. La retirada mueve el archivo a previous en el mismo volumen. No elimina las cuentas, los datos externos ni registros del sistema. Con duplicados, versión desconocida o acceso incompleto no se modifica nada. La copia no libera espacio y debe conservarse para la recuperación.

## Revisión de fuentes y distribuciones

Las etiquetas enlazan las publicaciones originales. Se contrastaron los repositorios y metadatos de [GitHub Releases](https://github.com/hiddenkernellab/PLM-Repository/actions/runs/49141799492). Los ID corresponden a aplicaciones o lanzadores, no a los propios ELF. Las etiquetas de las versiones previas pueden diferir de la estable.

| Aplicación | Etiqueta | ID | Fichero evaluado | Licencia declarada | Observaciones |
|---|---|---|---|---|---|
| Jobee's Lair | [v0.5.7](https://github.com/JVK3R/JobeesLair/releases/tag/v0.5.7) | PPSA99471 | JobeesLair.exfat | GPL-3.0+ | Transporte de elevación en su dependencia nativa. |
| ProsperoStore | [v1.000.122](https://github.com/darkxex/ProsperoStore/releases/tag/v1.000.122) | PPSA99000 | PPSA99000.zip | GPL-3.0 | Código de elevación en src/system/elevation.cpp. |
| Orbit Store | [v1.9.7](https://github.com/saawant12/orbit-store-ps5/releases/tag/v1.9.7) | PPSA99177 | PPSA99177.ffpkg | Sin confirmar para el conjunto | El proyecto anuncia su retirada. Falta validar el conjunto distribuido. |
| BlackBox | [2.1.3](https://github.com/D3ATHLY/blackbox/releases/tag/2.1.3) | PPSA11453 | BlackBox.exfat | GPL-3.0+ según README | Incluye un ELF cuya cadena de arranque no se ha validado. |
| Pegasus DL+ | [native-v2.0.5](https://github.com/pegasus-ps5/pegasus-dl/releases/tag/native-v2.0.5) | PPSA99998 | PPSA99998.ffpfsc | GPL-3.0 en rama principal | Falta verificar el código correspondiente al paquete nativo. |
| PS5Library | [v0.7.39](https://github.com/deox1111/ps5-library/releases/tag/v0.7.39) | Sin verificar | ps5-library.elf | GPL-3.0+ | ELF sin conjunto de fuentes completo verificado. |
| ps5shopappkg | [DPIv2](https://github.com/ps5xploit/ps5shopappkg/releases/tag/DPIv2) | Sin verificar | PS5-SHOP-APPKG.pkg | Sin confirmar | El nombre solicitado difiere. El autor documenta un instalador adicional. |
| RecompStore | [v3.0.0](https://github.com/elripalda/RecompStore/releases/tag/v3.0.0) | PPSA92000 | PPSA92000.zip | GPL-3.0 | Incluye app/src/porpoise_jailbreak.cpp. |
| Overdrive | [v1.1.6](https://github.com/MyLuxy/overdrive/releases/tag/v1.1.6) | PPSA99058 | Overdrive.exfat | Sin confirmar para el conjunto | La licencia de ps5-react no acredita la distribución completa. |
| Padrino Store | [v1.57](https://github.com/B4ckd0orl/Padrino-Store/releases/tag/v1.57) | PPSA99059 | PadrinoStore.exfat | Sin confirmar | Sin autorización de distribución acreditada. |
| Wings | [v0.1.3](https://github.com/LaRazaDelSol/wings-app/releases/tag/v0.1.3) | PPSA99178 | PPSA99178.ffpkg | GPL-3.0+ | El auxiliar incluido usa el arranque del SDK v0.42. |
| HLDrive 2.0 | [v2.0.0](https://github.com/louro2023/HLDRIVE/releases/tag/v2.0.0) | HLDR00001 | HLDRIVE.2.0.0.elf | GPL-3.0 | Previa v2.0.0 con elevación en source/backend/src/jailbreak.cpp. Estable v1.0.2. |
| EmuStore PS5 | [v0.4.0](https://github.com/romanocry/EmuStore-PS5/releases/tag/v0.4.0) | PPSA97631 | EmuStore-PS5-v0.4.0.zip | GPL-3.0 | Instalación habilitada. El autor advierte que faltan las fuentes exactas de v0.4.0. Sin latest estable. |
| FuckDLPSTeam | [v1.0.3](https://github.com/ProsperoApps/FuckDLPSTeam/releases/tag/v1.0.3) | PPSA98520 | PPSA98520.zip | MIT | Scraper sin fuentes de contenido autorizado verificadas. |

La búsqueda de ps5shopapppkg solo identificó el candidato ps5shopappkg. Jobee's Lair Homebrew (PPSA99472) es otra edición. HLDR00001 corresponde al lanzador de HLDrive. El ID de ejemplo PPSA01234 de la documentación de PS5Library no se considera real.

## Límites de la compilación

El arranque estándar del [SDK v0.42](https://github.com/ps5-payload-dev/sdk/blob/v0.42/crt/patch.c) cambia permisos del proceso. El [auxiliar de Wings](https://github.com/LaRazaDelSol/wings-app/blob/v0.1.3/app/Makefile) se construye con ese SDK. No se ha comprobado el binario de ese auxiliar en consola.

La compilación de desarrollo omite el arranque estándar y comprueba el mapa de enlace. El ELF requiere un entorno de usuario que resuelva sus importaciones e inicialice las bibliotecas. El enlace por sí solo no acredita que el cargador de PLM pueda hacerlo. El artefacto de desarrollo no constituye una release PLM.

## Interfaz

- L1 y R1 cambian de operación. X aplica la operación a las fichas marcadas o a la actual. Una segunda pulsación confirma la retirada y círculo la cancela. L2 instala todas las compatibles y R2 actualiza todas las elegibles.
- Cruceta para navegar, triángulo para alternar cuadrícula y lista, cuadrado para marcar y círculo para salir.
- Opciones repite la búsqueda y consulta por HTTPS la etiqueta estable de la ficha activa. El resultado nunca autoriza una descarga. Las etiquetas con caracteres no admitidos o los fallos de red dejan el campo sin verificar.
- Se revisan rutas conocidas en memoria interna, USB y EXT. Se muestran hasta dos ubicaciones. Se identifica la versión por SHA-256 de una imagen o por el manifiesto de EmuStore. Las demás carpetas y las imágenes no reconocidas muestran «Versión desconocida». Un nombre coincidente por sí solo no acredita identidad.
- El inventario no consulta la base de datos de aplicaciones del sistema. Una ausencia solo se refiere a las rutas examinadas.
- Seis recursos oficiales están referenciados en icons.txt con revisión y SHA-256. Si no se puede validar una imagen se usan iniciales provisionales. No se incluyen binarios de las tiendas.

## Pruebas

El flujo stores-v2.yml ejecuta test.sh en Ubuntu y compila con el SDK. En local se necesitan un compilador C, libcurl, Python con Pillow y DejaVu Sans. El generador de recursos acepta un directorio con los PNG numerados de icons.txt.

integration.sh usa dos archivos ZIP originales de EmuStore en directorios temporales de Linux. No ejecuta su contenido. tests.c añade dos aplicaciones ficticias para provocar fallos reproducibles. Se comprueban instalación individual y por lotes, actualización y omisión de versiones iguales, desinstalación confirmada, conservación de datos externos, duplicados, SHA-256, fallo de descarga y restauración tras fallo al renombrar. No se simulan cortes de corriente, extracción real de USB ni archivos de configuración internos de un paquete. El lector ZIP se restringe a EmuStore. No hay instalación PKG.

La previsualización comprueba navegación, marcas y bloqueo de operaciones. No hay pruebas físicas en PS5. Quedan pendientes el arranque sin cambios de permisos, VideoOut, DualSense, red y almacenamiento reales.

## Créditos

GPL-3.0-or-later. Reutiliza el planificador de ../src/selection.h, el escáner de tools/patch_5stores_clean.py y el SHA-256 y HTTPS de build-hkl-stores.yml. La disposición de vídeo se basa en el renderer de BlackBearReloaded, GPL-3.0-or-later, distribuido en las fuentes de EmuStore 0.3.1. Véase FONT-LICENSE para DejaVu. Los iconos pertenecen a los proyectos enlazados en icons.txt.

El artefacto de CI incluye el ELF de desarrollo, las previsualizaciones, este informe y la suma del enlace de prueba. Los estados de las fichas son simulados. La suma no debe copiarse al catálogo PLM.
