# Especificación de Requisitos de Software (SRS)
**Proyecto:** Tactical Heist 2D *(nombre provisorio)*  
**Versión del documento:** 1.0  
**Estado:** Aprobado para Fase de Arquitectura  
**Lenguaje y Stack objetivo:** C (estándar C99/C11) + raylib (capa de presentación desacoplada)  

---

## 1. Propósito y Visión del Producto

### 1.1. Propósito
Definir de manera formal, verificable y estructurada los requisitos funcionales, no funcionales, reglas de dominio y alcance incremental de **Tactical Heist 2D**, un simulador táctico de infiltración y atraco en tiempo real con pausa táctica y reproducción cinematográfica.

### 1.2. Visión General
El sistema es una aplicación de escritorio 2D con vista cenital (*top-down*) donde el jugador comanda a un agente individual o a un escuadrón especializado para infiltrarse en instalaciones vigiladas, vulnerar sistemas de seguridad, recuperar un objetivo y alcanzar una zona de extracción sin ser neutralizado.

El proyecto se diseña bajo principios estrictos de ingeniería de software:
* **Desacoplamiento total** entre el motor de simulación lógica (`core`) y la interfaz gráfica (`ui`).
* **Determinismo y trazabilidad** mediante registro de eventos en memoria para permitir el modo de repetición cinematográfica (*Replay*).
* **Escalabilidad incremental**, permitiendo evolucionar desde un Producto Mínimo Viable (MVP) hacia una versión completa con tutoriales, múltiples roles y niveles de dificultad.

---

## 2. Alcance y Hoja de Ruta (Roadmap)

Para garantizar entregas funcionales tempranas y minimizar riesgos técnicos, el desarrollo se divide en tres hitos de producto:

| Versión | Nombre | Alcance Funcional |
| :--- | :--- | :--- |
| **v0.1 (MVP)** | **Núcleo Táctico** | • 1 escenario táctico jugable.<br>• 2 roles jugables: **Infiltrador** y **Hacker**.<br>• Control híbrido (`WASD` + puntero / clic táctico) y pausa táctica (`Espacio`).<br>• Conos de visión dinámicos (*raycasting*) para agentes y guardias.<br>• 1 minijuego interactivo de hackeo.<br>• IA enemiga con máquina de estados (`Patrulla`, `Sospecha`, `Alerta`) y *pathfinding* (`A*`).<br>• Sistema base de grabación y reproducción de partida (*Replay*). |
| **v0.2** | **Campaña y Roles** | • Misiones de tutorial dedicadas por rol + tutorial de escuadrón.<br>• Incorporación de un 3.er rol: **Especialista** (cerraduras mecánicas y distracciones).<br>• 3 niveles de dificultad configurables.<br>• Carga de mapas desde archivos externos (`.map` / `.json` o formato propio).<br>• Cámara cinematográfica inteligente con seguimiento automático en modo *Replay*. |
| **v1.0** | **Producción** | • Animaciones fluidas por estado de entidad.<br>• Efectos de sonido y audio reactivo al estado de alerta.<br>• Pantalla de estadísticas post-misión (tiempo, sigilo, detecciones).<br>• Suite completa de pruebas unitarias automatizadas sobre el módulo `core`. |

---

## 3. Actores y Entidades del Dominio

### 3.1. Agentes Jugables (Escuadrón)
* **Infiltrador:** Especialista en movilidad y sigilo. Posee mayor velocidad de desplazamiento, menor radio de emisión de ruido al correr, capacidad de neutralizar guardias por la espalda sin ser detectado y capacidad de transportar el objetivo principal.
* **Hacker:** Especialista en sistemas electrónicos. Puede conectarse a terminales, cámaras y puertas electrónicas dentro de su rango de alcance para iniciar un protocolo de intrusión (minijuego lógico).

### 3.2. Entidades Controladas por IA
* **Guardia de Seguridad:** Patrulla rutas predefinidas o dinámicas. Posee un cono de visión frontal bloqueado por muros/puertas y un radio de audición pasiva. Responde a estímulos visuales y sonoros escalando su estado de alerta.
* **Cámara de Seguridad:** Dispositivo fijo o rotatorio con cono de visión continuo. Al detectar a un agente, dispara una alerta al sistema central y notifica a los guardias cercanos.

### 3.3. Elementos del Entorno
* **Muros Estructurales:** Bloquean tanto el movimiento como la línea de visión y propagación directa de sonido.
* **Puertas:** Pueden encontrarse en estado `ABIERTA`, `CERRADA` o `BLOQUEADA_ELECTRONICAMENTE`. Mientras están cerradas, bloquean la línea de visión.
* **Terminal de Seguridad:** Nodo interactivo que controla puertas electrónicas o cámaras de un sector.
* **Objetivo y Zona de Extracción:** Ítem o dato crítico a recuperar y área designada para finalizar la misión con éxito.

---

## 4. Requisitos Funcionales (RF)

### 4.1. Control e Interacción del Jugador
* **RF-01 — Control Híbrido de Agentes:** El jugador podrá controlar al agente seleccionado de forma directa mediante teclado (`WASD` para desplazamiento continuo y puntero del ratón para orientar la dirección de mirada) o de forma táctica haciendo clic sobre el mapa para asignar un destino o punto de acción autónomo.
* **RF-02 — Gestión de Escuadrón y Modos de Misión:** El sistema soportará tanto misiones de agente único como misiones de escuadrón, permitiendo alternar el control activo entre los agentes disponibles en cualquier momento mediante teclado o selección directa.
* **RF-03 — Pausa Táctica:** El jugador podrá alternar entre simulación en tiempo real y pausa táctica (`Barra Espaciadora`). Durante la pausa, la simulación física y de IA se detiene, pero el jugador puede inspeccionar el mapa, cambiar de agente activo y encolar órdenes de movimiento o interacción.

### 4.2. Mecánicas de Sigilo, Visión y Roles
* **RF-04 — Visión Dinámica y Niebla de Guerra:** Cada agente y cada entidad de vigilancia proyectará un cono de visión calculado en tiempo real según su posición, orientación y obstáculos del entorno. Las entidades enemigas fuera de la línea de visión del escuadrón permanecerán ocultas o marcadas en su última posición conocida.
* **RF-05 — Propagación de Ruido y Detección:** El desplazamiento rápido (correr) o ciertas interacciones emitirán ondas de ruido con un radio determinado. Si un guardia se encuentra dentro de dicho radio, pasará a estado de investigación.
* **RF-06 — Minijuego de Hackeo:** Cuando el **Hacker** interactúe con una terminal o puerta electrónica en rango, se desplegará una interfaz de minijuego lógico (ej. enrutamiento de nodos o secuencia temporizada). Completarlo con éxito desbloquea/desactiva el objetivo; fallar o abortar de forma brusca puede disparar una alarma local.
* **RF-07 — Neutralización Sigilosa:** El **Infiltrador** podrá neutralizar a un guardia si se aproxima fuera de su cono de visión (ángulo posterior) y ejecuta la acción de derribo antes de ser detectado.

### 4.3. Inteligencia Artificial y Navegación
* **RF-08 — Navegación Autónoma (Pathfinding):** Tanto los agentes (bajo órdenes tácticas) como los guardias (en patrulla, investigación o persecución) calcularán rutas libres de colisiones utilizando búsqueda de caminos sobre la representación espacial del mapa (`A*`).
* **RF-09 — Máquina de Estados de Guardias:** Cada guardia gestionará su comportamiento mediante una Máquina de Estados Finitos (FSM) con transiciones definidas:
  * `PATRULLANDO`: Sigue puntos de ruta asignados.
  * `SOSPECHANDO`: Se desplaza hacia el último punto donde percibió ruido o movimiento fugaz.
  * `ALERTA`: Persigue activamente al agente detectado y comunica la posición al resto de unidades.
  * `NEUTRALIZADO`: Fuera de combate e inactivo.

```mermaid
stateDiagram-v2
    [*] --> PATRULLANDO
    PATRULLANDO --> SOSPECHANDO : Ruido o detección parcial
    SOSPECHANDO --> PATRULLANDO : Área despejada (timeout)
    SOSPECHANDO --> ALERTA : Confirmación visual
    PATRULLANDO --> ALERTA : Detección directa / Alarma de cámara
    ALERTA --> SOSPECHANDO : Pierde línea de visión
    PATRULLANDO --> NEUTRALIZADO : Derribo sigiloso
    SOSPECHANDO --> NEUTRALIZADO : Derribo sigiloso
```

### 4.4. Grabación y Modo Cinematográfico
* **RF-10 — Registro de Eventos (Flight Recorder):** Durante toda la misión, el motor almacenará en un *buffer* estructurado el estado de las entidades por *tick* (posiciones, ángulos, estados de alerta) y los eventos discretos (puertas abiertas, hackeos, detecciones).
* **RF-11 — Reproducción Táctica y Modo Director:** Al concluir la misión (victoria o derrota), el jugador podrá acceder al modo *Replay* para reproducir la operación completa, con controles de pausa, avance/retroceso en la línea de tiempo, ajuste de velocidad (`0.5x`, `1x`, `2x`) y un modo de cámara automática que enfoca dinámicamente al agente que protagoniza la acción más relevante en cada instante.

### 4.5. Configuración y Dificultad
* **RF-12 — Selector de Dificultad:** Antes de iniciar una misión, el usuario podrá seleccionar entre perfiles de dificultad (*Recluta*, *Táctico*, *Realista*) que parametrizan el ángulo/alcance de visión enemigo, el tiempo de reacción ante detección y el tiempo disponible en los minijuegos de hackeo.

---

## 5. Requisitos No Funcionales (RNF)

* **RNF-01 — Arquitectura Desacoplada:** Ningún archivo dentro de `src/core/` o `src/ai/` podrá incluir cabeceras de `raylib.h` ni dependencias del sistema operativo gráfico. Toda comunicación con la vista se realizará mediante estructuras de estado de solo lectura o interfaces definidas en `include/`.
* **RNF-02 — Gestión de Memoria Segura:** Toda memoria asignada dinámicamente (`malloc`/`calloc`) deberá tener un ciclo de vida explícito y liberarse limpiamente al finalizar la partida o cerrar la aplicación, verificable sin fugas (*zero memory leaks*).
* **RNF-03 — Rendimiento:** El bucle lógico deberá actualizarse a una tasa fija determinista (*fixed timestep*, ej. 60 Hz) manteniendo una ejecución fluida a 60 FPS en hardware estándar.
* **RNF-04 — Portabilidad y Compilación:** El proyecto deberá compilar sin advertencias críticas bajo estándares estrictos (`-Wall -Wextra -std=c99`) mediante GCC sobre Windows (MSYS2 UCRT64) y ser compatible con entornos Linux.
* **RNF-05 — Mantenibilidad y Documentación:** Cada módulo público contará con su archivo `.h` documentado con precondiciones, postcondiciones y descripción de responsabilidades.

---

## 6. Reglas de Negocio y Condiciones de Misión

1. **Condición de Victoria:** El escuadrón obtiene el objetivo principal **y** todos los agentes activos (no neutralizados) alcanzan la zona de extracción.
2. **Condición de Derrota:** Todos los agentes del escuadrón son neutralizados/capturados, o se agota el temporizador de respuesta policial tras dispararse una alarma general (según dificultad).
3. **Coherencia Temporal en Pausa:** Mientras la pausa táctica está activa, el jugador no puede completar minijuegos de hackeo instantáneamente; el hackeo requiere tiempo de ejecución en simulación activa.