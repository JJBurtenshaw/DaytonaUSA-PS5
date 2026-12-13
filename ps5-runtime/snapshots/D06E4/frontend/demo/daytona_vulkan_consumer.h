#ifndef DAYTONA_VULKAN_CONSUMER_H
#define DAYTONA_VULKAN_CONSUMER_H
#include <stdio.h>
#include "real-frame-wire.h"
#ifdef __cplusplus
extern "C" {
#endif
/* All callbacks synchronous, on the calling thread, no retention or exceptions across C ABI.
 * Producer owns bytes; submit borrows them only until return. Stop on any nonzero result.
 * Caller owns pacing, engine, audio, input, EEPROM and report stream.
 * Start at frame 1, advance exactly once per successful submit, no retry after error. */
typedef int (*DaytonaVulkanSubmit)(void *,const RealPin *,const uint8_t *,size_t,unsigned);
/* Menu pixels are borrowed BGRA8 496x384, synchronous, no engine frame or fingerprint. */
typedef int (*DaytonaVulkanMenu)(void *,const uint32_t *,size_t);
typedef int (*DaytonaVulkanSession)(void *,DaytonaVulkanSubmit,DaytonaVulkanMenu,void *);
typedef struct {
 uint32_t presented,image_mask,last_nonblack,gpu_uncertain,last_readback_frame;
 uint64_t last_gpu_fnv;
 uint32_t menu_presented;
} DaytonaVulkanStats;
enum { DAYTONA_VULKAN_OK=0, DAYTONA_VULKAN_FAILURE=1, DAYTONA_VULKAN_GPU_UNCERTAIN=2 };
/* One session per process. On GPU_UNCERTAIN do not destroy GPU-dependent runtime resources. */
int daytona_vulkan_run(FILE *,DaytonaVulkanSession,void *,DaytonaVulkanStats *);
#ifdef __cplusplus
}
#endif
#endif
