#ifndef UI_RENDER_H
#define UI_RENDER_H

#include "core/simulation.h"

/* Renderiza el mapa, conos de visión, entidades y HUD táctico */
void ui_render(const WorldState *world);

/* Libera las texturas y fuentes cargadas en VRAM al cerrar la interfaz */
void ui_unload_textures(void);

#endif /* UI_RENDER_H */