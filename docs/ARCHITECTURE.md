# Arquitectura del Sistema (SAD)
**Proyecto:** Tactical Heist 2D *(nombre provisional)*  
**Versión:** 1.0  
**Estado:** Aprobado para Implementación (MVP v0.1)

---

## 1. Visión Arquitectónica y Regla de Dependencias

El sistema implementa una arquitectura en capas con **separación estricta entre lógica de dominio (`core`) y capa de presentación/entrada (`ui`)**, garantizando determinismo absoluto para el modo *Replay* y permitiendo pruebas unitarias automatizadas sin contexto gráfico.

    +-------------------------------------------------------------------+
    |                        CAPA DE PRESENTACIÓN (ui/)                 |
    |  - Renderizado 2D cenital (raylib.h)                              |
    |  - Captura de teclado/ratón -> Traducción a InputCommand          |
    +---------------------------------+---------------------------------+
                                      |
                 Lee WorldState (const) | Envía InputCommand
                                      v
    +-------------------------------------------------------------------+
    |                     MOTOR DE SIMULACIÓN (core/)                   |
    |  - C11 Estándar puro (CERO dependencias de raylib.h)              |
    |  - Bucle de tiempo fijo (FIXED_DT = 1/60 s)                       |
    |  - Física 2D, Raycasting LOS, FSM de Guardias y ReplayLog         |
    +-------------------------------------------------------------------+

### Regla de Oro (Inversión de Control)
* **`include/core/*` y `src/core/*`** solo pueden incluir encabezados de la biblioteca estándar de C (`<stdint.h>`, `<stdbool.h>`, `<math.h>`, `<stdlib.h>`, `<string.h>`) y otros encabezados dentro de `include/core/`.
* **`include/ui/*` y `src/ui/*`** son los únicos módulos autorizados a incluir `<raylib.h>`.

---

## 2. Estructura de Módulos

| Módulo | Archivos | Responsabilidad Principal |
| :--- | :--- | :--- |
| **Primitivas** | `core/types.h` | Vectores 2D (`Vec2`), constantes físicas, enumeraciones de roles y estados. |
| **Mapa y Visión** | `core/map.h`, `core/map.c` | Grilla de celdas (`TileType`), colisiones AABB/círculo contra muros y *raycasting* de línea de visión (LOS). |
| **Entidades e IA** | `core/entity.h`, `core/entity.c` | Agentes controlables (`Infiltrator`, `Hacker`), guardias enemigos con máquina de estados finitos (`PATROL`, `SUSPICIOUS`, `ALERT`) y terminales/objetivos. |
| **Determinismo** | `core/replay.h`, `core/replay.c` | Registro secuencial de comandos por *tick* (`InputCommand`) para reproducción exacta sin almacenar estados completos por cuadro. |
| **Simulación** | `core/simulation.h`, `core/simulation.c` | Orquestador del estado maestro (`WorldState`), gestión de pausa táctica y avance determinista `sim_step()`. |
| **Entrada y Render** | `ui/input.h`, `ui/render.h` | Mapeo de eventos de `raylib` a `InputCommand` y dibujo de mapa, conos de visión, HUD y cámara de *Replay*. |

---

## 3. Estructuras de Datos Principales (`core`)

```c
typedef struct {
    float x;
    float y;
} Vec2;

typedef enum {
    ROLE_INFILTRATOR = 0,
    ROLE_HACKER      = 1
} AgentRole;

typedef enum {
    GUARD_PATROL     = 0,
    GUARD_SUSPICIOUS = 1,
    GUARD_ALERT      = 2
} GuardState;

typedef struct {
    uint32_t tick;
    uint8_t  active_agent;
    Vec2     move_dir;
    bool     action_interact;
    bool     toggle_pause;
} InputCommand;
```

---

## 4. Ciclo de Ejecución (Fixed Timestep)

1. **`ui_poll_input()`** captura el estado del hardware en el cuadro actual y construye un `InputCommand` normalizado.
2. Si el juego no está en **Pausa Táctica**, el acumulador de tiempo ejecuta **`sim_step(&world, &cmd, FIXED_DT)`** en pasos constantes de `1/60` segundos.
3. En modo normal, `sim_step()` guarda `cmd` en `ReplayLog` asociándolo al `tick` actual; en modo **Replay**, `sim_step()` ignora el teclado y lee el `InputCommand` grabado para ese `tick`.
4. **`ui_render(&world)`** dibuja el estado resultante interpolado en pantalla.