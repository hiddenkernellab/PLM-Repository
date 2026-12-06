# Transferencia LAN — diseño pendiente de implementación

Objetivo: entre dos consolas del mismo usuario con HiddenKernel Saves abierto, sin PC ni USB. No abrir puertos del router, no UPnP ni acceso desde Internet.

1. Descubrimiento UDP 49182, implementado en DEV, con anuncios de versión e identificador efímero. Son candidatos no autenticados; no confiar en nombre/IP como identidad.
2. En la consola destino, modo Recibir, limitado en tiempo y cancelable. Mostrar un código de emparejamiento; utilizar un protocolo estándar de autenticación mutua y cifrado, con límites de intentos y sesión única. No inventar criptografía ni usar un PIN como token en HTTP sin cifrar. Verificar soporte de la biblioteca criptográfica en el SDK antes de elegir protocolo.
3. En origen elegir juego/partidas y destino, confirmar cantidad y tamaño. Crear ZIP cifrados de seguridad con el flujo existente, sin montar la partida. Verificar archivo y original. Enviar exclusivamente archivos de copia generados por la aplicación, nunca rutas arbitrarias ni acceso a archivos del sistema.
4. Receptor acepta explícitamente. Transferir por bloques con límite de tamaño, espacio libre, timeout, identificadores de transferencia y verificación SHA-256. Guardar temporalmente, comprobar ZIP sin extraer archivos a rutas arbitrarias, finalizar de forma atómica en un directorio de recepción único. No sobrescribir ni borrar originales. No aceptar conexiones si se cierra la ventana de recepción.
5. Restauración separada y explícita con el usuario de destino. Mientras no exista un flujo de restauración ZIP probado, los archivos recibidos solo serían respaldos, no partidas listas para jugar. Mantener el bloqueo de exportación portátil mientras no esté probada la conservación del original.

Pruebas: detección en Ethernet/Wi-Fi de la misma LAN, aislamiento de clientes, puerto ocupado, salida de app, rechazo de mensajes inválidos y expiración; posteriormente emparejamiento erróneo, envío interrumpido, ZIP corrupto, disco lleno, duplicados y origen intacto. Hardware 7.20 y 11.40 pendiente. Esta revisión no abre ningún puerto TCP ni implementa el envío.
