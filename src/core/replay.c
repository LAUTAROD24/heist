#include "core/replay.h"
#include <string.h>

void replay_init(ReplayLog *log, uint32_t seed) {
    memset(log, 0, sizeof(ReplayLog));
    log->seed = seed;
}

bool replay_record(ReplayLog *log, const InputCommand *cmd) {
    if (log->total_ticks >= MAX_REPLAY_TICKS) return false;
    log->frames[log->total_ticks] = *cmd;
    log->frames[log->total_ticks].tick = log->total_ticks;
    log->total_ticks++;
    return true;
}

void replay_start_playback(ReplayLog *log) {
    log->playback_cursor = 0;
}

bool replay_next_frame(ReplayLog *log, InputCommand *out_cmd) {
    if (log->playback_cursor >= log->total_ticks) return false;
    *out_cmd = log->frames[log->playback_cursor];
    log->playback_cursor++;
    return true;
}