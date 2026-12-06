# HiddenKernel Save Manager — v0.1.0 DEV
Aplicación nativa experimental en castellano basada en [Garlic Save Companion](https://github.com/earthonion/garlic-save-companion), commit `8eadbe82ff9a1bcb1e0f8efd9e3b327bf543de6a`. Mantiene la licencia y atribuciones GPL-3.0-or-later del proyecto original. Apollo (PS4) se utiliza únicamente como referencia funcional.
 
## Incluye
- Biblioteca con DualSense y carátulas del upstream. Usuario inicial consultado con el servicio de usuarios que ya utiliza el proyecto; si no coincide con la lista de Garlic y hay varias cuentas, se solicita selección. Nunca se deduce el usuario activo del propietario de un archivo montado.
- Copia portátil individual en USB mediante la API existente. Si ya hay una copia identificada en ese USB, no se sobrescribe silenciosamente.
- Copias ZIP cifradas de seguridad en memoria interna (`/data/HiddenKernel-Saves`) o USB (`/mnt/usbN/HiddenKernel-Saves`). Carpetas únicas, archivo temporal, fsync, revisión estructural ZIP y verificación por CRC-32 de cada entrada y del archivo completo. No se descifran ni alteran sus contenidos.
- Al restaurar una copia portátil USB, muestra el usuario destino y comprueba la identidad de la partida con datos recién consultados. Si se va a sustituir una partida: cancelar, copia interna y restaurar, o restaurar sin copia explícitamente. Si la copia falla, no se lanza la restauración.
- La operación de importación se delega exclusivamente a la API existente del motor Garlic. No se implementan mecanismos de firma propios, cambios de identidad de cuentas, claves, parches de privilegios ni evasión de controles.
 
## Límites de esta primera versión
- No se ha probado físicamente. No es una release estable ni debe instalarse sobre Garlic Companion. El ID `PPSA99872` es provisional; se ha elegido uno distinto del upstream, sin garantía de ausencia de colisiones globales.
- Para copias ZIP se reutiliza el endpoint documentado /api/cloud/package, sin el antiguo límite de 64 MiB en el cliente: la recepción escribe por bloques de 16 KiB y comprueba longitud HTTP, CRC y estructura ZIP. El motor Garlic todavía empaqueta esta respuesta en su propia RAM y utiliza ZIP clásico, no ZIP64. Por ello no se garantiza tamaño ilimitado de extremo a extremo. Si falla el motor, la escritura o la validación, se cancela la restauración. En PS5 no se ha verificado todavía una consulta de espacio libre previa. La restauración directa de ZIP internos aún no está integrada; se conservan como archivos de seguridad. La restauración actual usa copias portátiles USB.
- No se afirma que la relectura ZIP garantice su restaurabilidad. La transacción real del juego depende del motor y sistema. Cierra el juego y evita otros clientes Garlic al guardar/restaurar. La app rechaza un montaje activo, pero no puede acreditar que un juego esté cerrado ni bloquear otros clientes.
- Compatibilidad 7.20 / 11.40 / 11.60 pendiente. No se ha modificado el catálogo ni los workflows productivos de PLM.
 
## Compilación de desarrollo
Obtener el commit fijado del proyecto original y copiar `overlay/` sobre él. Antes de ejecutar `make app`, sustituir únicamente el ELF incluido por el de [Garlic SaveMgr v2.0.4](https://github.com/earthonion/garlic-savemgr/releases/tag/v2.0.4), verificando tamaño (1 866 616 bytes) y SHA-256 `b2044181f43c3a5372796f56e2fffe866374b0523ecc985bc5edb9dcb488caf2`. El workflow DEV automatiza y exige esta verificación tanto al descargar como al comprobar el ZIP final. No usar descargas de `latest` ni combinar motores. La versión anterior compilada queda identificada por su commit; no se modifica ninguna release. El workflow de esta rama hace pruebas de escritorio y una compilación nativa de desarrollo; no instala ni ejecuta binarios de PS5.
 
Fuentes: [Garlic SaveMgr](https://github.com/earthonion/garlic-savemgr), [Garlic Companion](https://github.com/earthonion/garlic-save-companion), [Apollo](https://github.com/bucanero/apollo-ps4).

## Diagnóstico y mensajes de estado
El trabajador comunica fases reales (sin porcentajes inventados) y MiB recibidos en las copias ZIP. Las ventanas de resultado permanecen hasta confirmación: distinguen cancelación previa, petición de restauración enviada sin resultado verificable, copia parcial, ZIP verificado y avisos del motor. El texto de error del motor se conserva cuando está disponible. Los errores de escritura incluyen falta de espacio, unidad de solo lectura, permisos, desconexión y tamaño máximo del sistema de archivos. Una respuesta aceptada no garantiza que el juego cargue la partida. No hay reintento automático de una restauración.

## Transferencia entre dos PS5 sin ordenador (experimental)
1. En la consola de origen, cierra el juego, selecciona tu usuario y partida, y elige **Transferir a otra PS5 (USB)**. Elige la unidad. La exportacion usa exclusivamente la API de copia portatil de Garlic ya integrada.
2. La aplicacion vuelve a consultar la biblioteca y comprueba que existe una unica copia de la partida en el USB elegido y que el servicio confirma el desmontaje. Esto no comprueba el contenido ni garantiza que se pueda restaurar. Si hay avisos, no retires la unidad hasta comprobar el estado.
3. En la consola de destino, cierra el juego, conecta el USB y abre HiddenKernel Save Manager. Selecciona la fuente USB, el juego, la partida y el usuario destino. Verifica el Title ID y la compatibilidad; si ya hay una partida, selecciona copia previa y restauracion.
4. Comprueba el progreso dentro del juego antes de borrar copias. No cambies IDs de cuentas ni reutilices firmas o claves. La importacion depende exclusivamente del soporte de Garlic y de la consola; no se garantiza la transferencia entre usuarios o firmwares distintos hasta probarla fisicamente.

La captura de PS5 Save Mounter 2.0.1 demuestra un flujo asistido por PC, no la compatibilidad de esta app nativa. Se toma como referencia de experiencia de usuario, sin integrar su motor. Pendiente: pruebas fisicas de exportacion, USB, restauracion, usuarios, juegos y firmwares; no publicar ni activar autocarga.

## Selección del motor — 2026-12-06
Se conserva la base nativa de Garlic Companion fijada y se actualiza únicamente el motor incluido a Garlic SaveMgr v2.0.4. La revisión de v2.0.2 a v2.0.4 conserva las rutas de API usadas por la app y corrige problemas en upstream; el aumento del límite de subidas en el navegador no acredita un aumento equivalente en la app nativa. PS5Upload, PS5 Backup Center y otras herramientas son referencias funcionales, no dependencias nuevas. Véase [ENGINE_REVIEW.md](ENGINE_REVIEW.md) para criterios, fuentes y pruebas pendientes. No se garantiza compatibilidad física ni se publicará en el catálogo por este cambio.
