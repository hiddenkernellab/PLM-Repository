# Revisión independiente para Codex
Revisar la rama development/hiddenkernel-save-manager en hiddenkernellab/PLM-Repository. Base upstream fijada: earthonion/garlic-save-companion @ 8eadbe82ff9a1bcb1e0f8efd9e3b327bf543de6a. No tocar main, el catálogo ni workflows de producción. Revisar únicamente el gestor de copias de datos propios, interfaz y robustez; no desarrollar mecanismos de firma, claves, escalada, parches ni evasión.
 
## Checklist
1. Reconstruir overlay contra el commit upstream; compilar host y PS5, verificar ZIP del artefacto. No instalar ni ejecutar en PS5.
2. Revisar concurrencia del Worker, callbacks y estado de UI; garantizar que una ventana de resultado no provoque una segunda operación accidental. Revisar selección de usuario único, cambios de lista, errores de API y cuentas ambiguas; no asumir compatibilidad de firmware.
3. Revisar escritura por bloques, Content-Length, CRC y ZIP clásico, archivos parciales, errores ENOSPC, EIO, EROFS, EFBIG, permisos, USB retirado, enlaces y rutas. Comprobar si existe una API soportada por el SDK usado para espacio libre y reserva en PS5. Si no existe, documentar y no declarar protección garantizada.
4. Revisar que ningún error de copia previa permita iniciar una sustitución; distinguir petición enviada con resultado desconocido de fallo antes de enviar. No hacer reintentos automáticos. Una lista actualizada no acredita la carga en juego.
5. Revisar la limitación RAM del motor Garlic, formato ZIP clásico y restauración de archivos internos pendiente; no cambiar el motor ni implementar acceso privilegiado. Evaluar opciones de backup local ya soportadas por upstream, sin modificar configuración del usuario ni activar servicios externos.
6. Ejecutar pruebas reales de escritorio y registrar los comandos, resultados, SHA y fallos; añadir casos de error reproducibles. Verificar licencia y atribuciones; no publicar release ni incorporar al catálogo sin prueba física y autorización.
7. Emitir informe con bloqueantes, riesgos altos/medios/bajos y cambios mínimos propuestos. Corregir sólo problemas de UI, validación o gestión normal de archivos; preservar alcance y datos.

Pruebas adicionales: verificar copia ZIP válida de 65 MiB de extremo a extremo en almacenamiento de escritorio, fases de progreso, limpieza de archivos parciales y errores de disco. Revisar si la actualización de biblioteca tras cerrar el resultado se produce una sola vez. No confundir intento de envío de orden con recepción confirmada.
