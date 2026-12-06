# Auditoria de restauracion y seguridad — 2026-12-06

## Resultado

La aplicacion conserva Garlic SaveMgr 2.0.4 y la base nativa fijada. No se ha sustituido el motor ni se han anadido mecanismos de firma, claves o evasion. Una respuesta positiva del motor se presenta ahora como **restauracion pendiente de validar**, nunca como partida validada. La validacion exige abrir la partida en el juego y volver a guardar.

## Incidencia PFS `0xffffffe7`

- La incidencia upstream 34 reproduce el mismo error en firmwares bajos y comunica que 1.82b funciona, pero no identifica una causa ni ofrece un parche revisado.
- En 2.0.4, `/api/import_usb_save` crea y formatea una imagen PFS temporal antes de copiarla a la ubicacion final. Este paso se ejecuta tanto si existe una partida previa como si no. Por ello, la ausencia de destino no es la causa directa demostrada.
- El fallo ocurre durante la creacion/formateo PFS, antes de instalar la imagen. La evidencia disponible apunta a una incompatibilidad entre la ruta de creacion del motor y firmwares bajos; no demuestra que crear antes una partida desde el juego lo solucione.
- La interfaz conserva el error original, indica si ya existia un destino y desaconseja reintentar sin inspeccion. No se declara resuelto en 7.20.

Prueba fisica segura pendiente: con una partida propia recuperable, registrar por separado 7.20 con destino ausente y existente, conservar USB y ZIP previo, y comprobar en el juego. Repetir en 11.40 y 11.60. No probar con el unico original.

## Hallazgos corregidos

- Resultado de restauracion ambiguo: una respuesta aceptada por Garlic ya no usa estado visual de exito.
- Diagnostico PFS: mensaje contextual y prueba de regresion para `0xffffffe7`, sin ocultar el error del motor.
- Interfaz: traduccion de ayudas, estados vacios, tablas, navegacion, montaje, errores y cierre que permanecian en ingles.
- Se conserva la copia previa obligatoria por defecto al sobrescribir, la revalidacion de usuario/origen/destino y la distincion entre ZIP verificado, copia localizada y restauracion validada.

## LAN

El transporte sigue deliberadamente deshabilitado. La base fijada no contiene una biblioteca de TLS/PAKE autenticado (ni libsodium, mbedTLS, OpenSSL o equivalente) y no se ha demostrado una API criptografica compatible del SDK en los tres firmwares. Implementarlo ahora incumpliria el requisito de usar protocolos estandar sin inventar criptografia.

Puerta para implementarlo: seleccionar una biblioteca mantenida y compilable para 7.20/11.40/11.60; protocolo autenticado con confirmacion en ambas consolas, limite de intentos y sesion; SHA-256; archivos temporales, limites, fsync y publicacion atomica; pruebas de interrupcion, disco lleno, duplicados y mensajes hostiles. La recepcion solo publicara ZIP generados por la aplicacion y la restauracion seguira siendo separada.

## Riesgos pendientes

- **Bloqueante:** restauracion PFS en 7.20 no demostrada; incidencia upstream abierta.
- **Alto:** los ZIP internos son copias verificadas, no tienen restauracion directa soportada en la interfaz.
- **Alto:** transferencia LAN autenticada no implementada.
- **Medio:** la verificacion CRC/estructura acredita el archivo, no que el motor o el juego puedan restaurarlo.
- **Medio:** espacio libre previo solo se consulta donde `statvfs` esta disponible; en PS5 se depende del error de escritura y de conservar el original.
- **Bajo:** las caratulas dependen de permisos y metadatos presentes en cada consola.

## Validacion de escritorio

- `c++ -std=c++20 -Wall -Wextra -Werror ... test_hkl_saves.cpp`.
- Casos: seleccion de usuario, identidad, duplicados, lotes, ZIP/CRC, desconexion, limpieza de parciales, errores de almacenamiento, descubrimiento LAN y ZIP real de mas de 64 MiB.
- Sintaxis de `client.cpp` y `worker.cpp` contra Garlic Companion `8eadbe82ff9a1bcb1e0f8efd9e3b327bf543de6a`.

La compilacion nativa y su ZIP deben obtenerse del workflow DEV, que fija y verifica el ELF 2.0.4 por tamano y SHA-256. Ninguna de estas pruebas acredita compatibilidad fisica.
