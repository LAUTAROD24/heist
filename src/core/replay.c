#include "core/replay.h"
#include <string.h>

void replay_init(ReplayLog *log, uint32_t seed) {
    memset(log, 0, sizeof(ReplayLog));
    log->seed = seed;
    log->level_id = 1;
}

void replay_set_plan(ReplayLog *log, int level_id, HeistApproach approach, EntryPoint entry) {
    log->level_id = level_id;
    log->approach = approach;
    log->entry    = entry;
}

void replay_record(ReplayLog *log, const InputCommand *cmd) {
    if (log->total_ticks >= MAX_REPLAY_TICKS) return;
    log->commands[log->total_ticks] = *cmd;
    log->total_ticks++;
}

void replay_start_playback(ReplayLog *log) {
    log->playback_cursor = 0;
}

bool replay_next_frame(ReplayLog *log, InputCommand *out_cmd) {
    if (log->playback_cursor >= log->total_ticks) {
        return false;
    }
    *out_cmd = log->commands[log->playback_cursor];
    log->playback_cursor++;
    return true;
}