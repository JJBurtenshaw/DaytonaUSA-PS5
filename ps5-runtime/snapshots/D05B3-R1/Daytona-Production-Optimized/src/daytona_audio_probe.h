#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct daytona_audio_probe_stats {
 uint64_t writes, reads, short_reads, missing_frames, real_frames, device_calls, device_errors, anomalies;
};
void daytona_probe_mark_write(int active);
struct daytona_audio_probe_stats daytona_probe_snapshot(void);
#ifdef __cplusplus
}
#endif
