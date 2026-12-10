#ifndef UI_INPUT_H
#define UI_INPUT_H

#include "core/types.h"

InputCommand ui_poll_input(uint8_t current_agent_idx);
void ui_poll_planning(HeistApproach *approach, EntryPoint *entry, bool *start_heist);

bool ui_wants_restart(void);
bool ui_wants_replay(void);

#endif /* UI_INPUT_H */