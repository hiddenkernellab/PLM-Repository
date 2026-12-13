# HiddenKernel AI v0.1 · Observación

El módulo organiza la investigación de ChatGPT sobre homebrew de uso general para PS5. Evalúa observaciones documentadas y genera un informe JSON con propuestas individuales. Funciona con Python 3.10 o posterior y la biblioteca estándar. La ejecución local es íntegramente offline. Quedan fuera del radar los exploits, jailbreaks, cargadores y herramientas de evasión o elevación de privilegios.

## Ejecutar

Desde la raíz del repositorio:

```bash
python3 -B hiddenkernel-ai/evaluator.py
python3 -B hiddenkernel-ai/evaluator.py --validate
python3 -B -m unittest discover -s hiddenkernel-ai -p 'test_*.py'
```

`--as-of YYYY-MM-DD` fija la fecha de evaluación para reproducir un informe. Para consultar el JSON desde ChatGPT, adjunta la salida del primer comando o comparte el resultado de la ejecución manual de GitHub Actions. ChatGPT también puede consultar los cuatro JSON y los metadatos de catálogo de los proyectos revisados desde su conector de GitHub, si tiene acceso a la rama.

## Investigación diaria desde ChatGPT

1. Consulta `sources.json` y la cola `projects[].review_due` del último informe. Revisa las releases y cambios públicos de los proyectos pendientes. Para descubrir otros, busca proyectos de este ámbito en los perfiles de referencia, documentación oficial y discusiones públicas. Añade primero la fuente y el proyecto a una propuesta de cambio de `sources.json`.
2. Reutiliza `candidates.json` como caché persistente. Si comprobaste una fuente y sigue igual, basta con actualizar `reviewed_on`. Conserva las URL y notas ya verificadas. Si cambia la versión, vuelve a verificar qué afirmaciones siguen aplicando a la nueva versión. Un fallo de consulta deja la revisión pendiente.
3. Evalúa las observaciones confirmadas. Presenta cada propuesta con su ID, acción, versión observada, versión del catálogo, firmware, evidencias, bloqueos y alternativas. Las propuestas con `needs_evidence` sirven para continuar la investigación. `ready_for_review` indica que se puede valorar la propuesta.
4. Si el usuario decide, Codex añade el registro a `decisions.json` con su autorización. La autorización para modificar una entrada real se solicita para ese cambio concreto. La investigación y la evaluación no aplican cambios.

La cadencia se aplica con el intervalo de revisión configurable, de un día por defecto. ChatGPT puede seguir este procedimiento en el radar diario existente o bajo demanda. Esta rama no programa tareas ni invoca modelos desde Actions.

## Datos y criterios

| Archivo | Contenido |
| --- | --- |
| `config.json` | Pesos, firmwares prioritarios, categorías y umbrales de revisión |
| `sources.json` | Fuentes públicas, identificador del mantenedor, proyectos y enlace opcional al catálogo por ID |
| `candidates.json` | Observaciones por proyecto, familia de comparación, fecha y evidencias |
| `decisions.json` | Historial de decisiones en orden cronológico por huella |

Cada candidato empieza con `id` y `family`. Para añadir observaciones, registra `reviewed_on` en formato ISO `YYYY-MM-DD`. Las evidencias son listas de objetos `{"url": "...", "note": "..."}`. Usa URL públicas directas sin credenciales ni parámetros. Indica en la nota qué quedó comprobado, para qué versión y con qué limitaciones. Evita enlaces de descarga directa, información personal y procedimientos de instalación.

| Campo opcional | Formato |
| --- | --- |
| `release` | `version`, `channel` (`stable` o `prerelease`), `published_on` y `evidence`. Si hay SHA-256 confirmado, añade `sha256` y `artifact_name` juntos |
| `firmware` | Mapa firmware → `status` (`compatible` o `incompatible`) y `evidence`. Omite los desconocidos |
| `criteria` | Mapa criterio → `score` entero de 0 a 5 y `evidence` |
| `capabilities` | Mapa identificador de función → evidencias |
| `conflicts` | Mapa ID de candidato → evidencias de incompatibilidad en las versiones observadas |
| `lifecycle` | `status` (`maintained`, `archived` o `discontinued`), `evidence` y fecha opcional `last_activity_on` |
| `replace` | ID de otro candidato de la misma familia y `evidence` que justifique comparar su sustitución |

| Criterio | Peso | Evidencia orientativa |
| --- | ---: | --- |
| `security_stability` | 25 % | Procedencia, código o cambios auditables e incidencias de estabilidad reproducibles |
| `compatibility` | 20 % | Confirmaciones para 7.20, 11.40 y 11.60, con versión y alcance |
| `differentiation` | 15 % | Funciones adicionales contrastadas con alternativas |
| `reputation_adoption` | 15 % | Trayectoria pública, respuesta a incidencias y adopción verificable |
| `maintenance_outlook` | 15 % | Actividad sustantiva, mantenimiento y continuidad documentada |
| `ease_of_use` | 10 % | Instrucciones, requisitos y experiencia de uso documentada |

Para cada criterio, usa 0–1 ante deficiencias documentadas, 2 para cobertura limitada, 3 para cobertura suficiente, 4 para cobertura sólida y 5 cuando existan evidencias especialmente completas. Deja sin puntuar cualquier aspecto sin evidencia suficiente. La puntuación total sobre 100 solo aparece cuando los seis criterios tienen respaldo. La popularidad por sí sola no acredita calidad y un SHA-256 coincidente solo informa de integridad. El módulo compara el hash con el del catálogo únicamente para el mismo nombre de artefacto y la misma versión.

El informe marca el posible solapamiento funcional y la compatibilidad documentada entre alternativas. Una sustitución requiere que las versiones comparadas estén documentadas, que las funciones y firmwares compatibles del proyecto anterior queden cubiertos y que exista la ventaja de puntuación configurada. La inactividad señala un caso para revisar. Solo un estado documentado de archivo o cese genera una propuesta de retirada.

## Historial de decisiones

Copia `id`, `fingerprint`, `project`, `action` y, en una sustitución, `target` del informe. Añade `status` (`approved`, `rejected` o `deferred`), `decided_on` y `reason`. Conserva los registros anteriores. El último registro por huella prevalece y la propuesta sale de la cola activa. Un proyecto puede reaparecer si cambia la versión, el artefacto, el estado del proyecto o la evidencia estructurada de funciones, incompatibilidades o firmwares. Retocar la redacción, las notas o la fecha de revisión conserva la huella.

## Integración y coste

El evaluador lee de `payloads.json` la versión y los campos de integridad de los IDs enlazados en `sources.json`. Usa `icon_key` para comprobar en `icons.json` si hay un icono. El informe muestra la versión y la presencia del icono. Al evaluar se leen ambas representaciones actuales, sin importar ni ejecutar `actualizador.py`. El actualizador existente obtiene y transforma el catálogo mediante su propia lógica y los cambios de esta rama no se conectan a ella. Una futura integración requeriría decidir por separado cómo coordinar los cambios aprobados con las actualizaciones periódicas del catálogo.

`HiddenKernel AI · Observación` es un workflow independiente con `workflow_dispatch` y acceso de lectura. Ejecuta las pruebas e imprime el JSON en el registro del paso. Requiere que el archivo exista en la rama predeterminada para poder lanzarse. Los scripts locales están disponibles desde la rama de observación mientras la PR siga en revisión. El workflow usa un runner estándar gratuito en este repositorio público, con el job deshabilitado si el repositorio pasa a privado. [Lanzamiento manual](https://docs.github.com/en/actions/how-tos/manage-workflow-runs/manually-run-a-workflow) · [Facturación de Actions](https://docs.github.com/en/actions/concepts/billing-and-usage)

El coste adicional obligatorio es 0 €. La cobertura inicial es una lista corta de proyectos públicos sin puntuaciones ni compatibilidades afirmadas por defecto. El evaluador valida la estructura y aplica reglas reproducibles. La verificación de fuentes, seguridad real y compatibilidad física depende de evidencias externas. Por ahora quedan desactivados el rastreo automático, los servicios externos, la descarga de artefactos, el uso de APIs de IA y la aplicación automática de propuestas.
