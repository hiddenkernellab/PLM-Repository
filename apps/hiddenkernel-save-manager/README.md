# HiddenKernel Save Manager — desarrollo experimental
Objetivo: interfaz nativa sencilla para copias propias de partidas PS5, en castellano, reutilizando la API local existente de Garlic SaveMgr. Inspiración de experiencia de usuario: Apollo Save Tool (PS4). No se implementan claves, cambios de identidad de cuentas, parches de privilegios ni mecanismos de firma propios.

Base GPL-3.0-or-later: Garlic Save Companion, commit 8eadbe82ff9a1bcb1e0f8efd9e3b327bf543de6a. Se preservarán las atribuciones del proyecto original. Esta rama es independiente del catálogo PLM.
 
Esta primera etapa incluye primitivas de selección de usuario sin adivinar, localización inequívoca de partidas, comprobación estructural de ZIP y copias con nombre único, escritura sincronizada y verificación byte a byte. El ZIP se trata como dato opaco; no garantiza que el sistema pueda restaurarlo.

La integración nativa, la prueba de restauración y la compatibilidad con 7.20/11.40/11.60 requieren pruebas adicionales. No instalar en una PS5 con partidas importantes mientras no se valide.
 
Fuentes:
- https://github.com/earthonion/garlic-save-companion
- https://github.com/earthonion/garlic-savemgr
- https://github.com/bucanero/apollo-ps4
 
Coste previsto: 0 €; sin servicios externos adicionales.
