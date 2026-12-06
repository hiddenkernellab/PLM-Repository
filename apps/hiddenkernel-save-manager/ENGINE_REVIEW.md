# Selección de motor para HiddenKernel Save Manager — 2026-12-06

## Decisión
Conservar un único motor de gestión de partidas y actualizar el ELF fijado de Garlic SaveMgr 2.0.2 a 2.0.4, sin reemplazar la interfaz nativa. Criterios: seguridad de datos, soporte real de restauración, compatibilidad con la interfaz y evidencia física, antes que cantidad de funciones. No asumir que una versión mayor o más reciente es más estable. El cambio está limitado a la rama development/hiddenkernel-save-manager.

| Proyecto | Evidencia y decisión |
| --- | --- |
| [Garlic SaveMgr v2.0.4](https://github.com/earthonion/garlic-savemgr/releases/tag/v2.0.4) | Publicado 2026-12-04; upstream declara 10 pruebas Playwright y compilación correcta. Corrección de cifrado de carpetas en 2.0.3 y límite de subida web de 11 GiB en 2.0.4. Mantiene las rutas de API consultadas. No equivale a prueba física de nuestro flujo. |
| [Garlic Save Companion](https://github.com/earthonion/garlic-save-companion) | Interfaz nativa con mando, motor 2.0.2 en release original. Se conserva el commit fijado por estabilidad de interfaz. |
| [PS5Upload 13.1.7](https://github.com/phantomptr/ps5upload/releases/tag/v13.1.7) y [13.1.9](https://github.com/phantomptr/ps5upload/releases/tag/v13.1.9) | El 5 de diciembre documentó pruebas físicas de transferencia en 13.60 y correcciones de carreras y partidas con componentes vacíos. Buen referente de UX y manejo de errores; requiere cliente externo. No se han comprobado las mismas operaciones en 7.20 ni 11.40. No integrar otro motor. |
| [PS5 Backup Center 3.3.0](https://github.com/consolecenterstudio/ps5-backup-center/releases/tag/v3.3.0) | Nativo, funciones amplias de copias, NAS y sincronización; reutiliza componentes de Garlic. Las funciones declaradas no acreditan estabilidad física en nuestros firmwares. Referencia para historial y confirmación de recuperación. No sustituir por una aplicación multipropósito sin prueba comparable. |
| [PS5 Save Mounter 2.0.1](https://github.com/n0llptr/Playstation-5-Save-Mounter/releases/tag/v2.0.1) | Cliente de PC; no satisface el objetivo de gestionar desde DualSense sin ordenador. |
| [PS5SavesBackup](https://github.com/Sabissimo/PS5SavesBackup), [PS5Save](https://store.brewology.com/ps5/ps5save/), [Save-BKP](https://store.brewology.com/ps5/save-bkp/) | Referencias para copias automáticas, historial y recuperación. No sustituir motor de restauración sin pruebas. |
| [PS5 Save Transfer](https://github.com/Latif17/ps5-save-transfer), [GarlicTransfer](https://github.com/earthonion/GarlicTransfer) | Herramientas enfocadas en transferencia; no adoptar mecanismos de identidad, claves o bypass ni añadir servicios. |
| [Memcard](https://store.brewology.com/ps5/memcard/), [MacheteSaveGameManager](https://store.brewology.com/ps5/machetesavegamemanager/), [Apollo PS4](https://github.com/bucanero/apollo-ps4) | Referencias secundarias; no hay evidencia suficiente para sustituir el motor nativo PS5 existente. |

## Evidencia técnica
- [Comparación upstream v2.0.2...v2.0.4](https://github.com/earthonion/garlic-savemgr/compare/v2.0.2...v2.0.4): cinco commits; cambios limitados en main.c, ui.html, Makefile y workflow. Verificadas las rutas de consulta de usuarios, estado, partidas, USB y empaquetado/importación utilizadas por la interfaz. La existencia de rutas no demuestra compatibilidad de comportamiento en hardware.
- [Metadatos del activo oficial](https://api.github.com/repos/earthonion/garlic-savemgr/releases/tags/v2.0.4): garlic-savemgr.elf, 1 866 616 bytes, SHA-256 b2044181f43c3a5372796f56e2fffe866374b0523ecc985bc5edb9dcb488caf2.
- La compilación DEV debe fallar ante cualquier descarga incorrecta, activo ausente, hash incorrecto o ELF final diferente al fijado. El código de origen no se descarga desde latest y no se modifica el binario de terceros.
- El nuevo máximo de 11 GiB corresponde a subidas web del upstream, no a nuestra interfaz, ni a su empaquetado ZIP ni a memoria disponible.

## Puerta de validación física
Usar solo partidas propias de prueba, conservar la copia original, cerrar el juego y no ejecutar dos gestores simultáneamente. En 7.20, 11.40 y 11.60: listar usuarios y títulos; guardar copia de seguridad; exportar USB; confirmar visibilidad; transferir entre dos consolas; comprobar el progreso dentro del juego y que se puede guardar de nuevo. Comprobar USB lleno/retirado, cancelación, destino ambiguo, error del servicio y conservación de copia previa. Repetir para juegos PS4 y PS5, partidas grandes y títulos con varias ranuras. No dar por verificada una restauración por una respuesta de API ni por CRC. No probar con una partida única sin copia recuperable.

## Próximas decisiones
Primero validar la ruta USB actual y el motor 2.0.4. Después evaluar restauración de los ZIP propios mediante API soportada, historial y transporte autenticado de copias por LAN/NAS; transferencia manual por defecto, sin borrado automático, sin modificación de cuentas. Mantener la aplicación centrada en partidas, en castellano y manejable con DualSense. No publicar ni añadir al catálogo hasta completar la puerta física.
