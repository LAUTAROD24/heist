#ifndef CORE_REPLAY_H
#define CORE_REPLAY_H

#include "types.h"

typedef struct {
    uint32_t      seed;
    int           level_id;
    HeistApproach approach;
    EntryPoint    entry;
    uint32_t      total_ticks;
    uint32_t      playback_cursor;
    InputCommand  commands[MAX_REPLAY_TICKS];
} ReplayLog;

void replay_init(ReplayLog *log, uint32_t seed);
void replay_set_plan(ReplayLog *log, int level_id, HeistApproach approach, EntryPoint entry);
void replay_record(ReplayLog *log, const InputCommand *cmd);
void replay_start_playback(ReplayLog *log);
bool replay_next_frame(ReplayLog *log, InputCommand *out_cmd);

#endif /* CORE_REPLAY_H */