#ifndef UI_AUDIO_H
#define UI_AUDIO_H

#include "core/simulation.h"

void ui_audio_init(void);
void ui_audio_update(const WorldState *world, float dt);
void ui_audio_play_sfx(SfxEvent ev);
void ui_audio_shutdown(void);

#endif /* UI_AUDIO_H */