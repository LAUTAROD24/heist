#ifndef CORE_REPLAY_H
#define CORE_REPLAY_H

#include "types.h"

typedef struct {
    uint32_t     seed;
    uint32_t     total_ticks;
    uint32_t     playback_cursor;
    InputCommand frames[MAX_REPLAY_TICKS];
} ReplayLog;

/* Reinicia el log para una nueva grabación */
void replay_init(ReplayLog *log, uint32_t seed);

/* Graba el comando correspondiente al tick actual; devuelve false si se llenó el buffer */
bool replay_record(ReplayLog *log, const InputCommand *cmd);

/* Prepara el cursor al tick 0 para iniciar la reproducción */
void replay_start_playback(ReplayLog *log);

/* Extrae el siguiente comando grabado; devuelve false al llegar al final */
bool replay_next_frame(ReplayLog *log, InputCommand *out_cmd);

#endif /* CORE_REPLAY_H */