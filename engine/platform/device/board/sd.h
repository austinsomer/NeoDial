#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "device/block_device.h"
#include "device/read_stream.h"
#include "device/sd_card.h"
#include "device/write_stream.h"
#include "mmc.h"

typedef struct SdHealth {
    SdRetryStats retry;
    MmcFailure failure;
    uint32_t failures;
    uint32_t starts;
} SdHealth;

bool sd_start(BlockDevice *device);
bool sd_prepare(BlockDevice *device);
bool sd_present(void);
SdHealth sd_health(void);
uint32_t sd_sector_count(void);
bool sd_speed_up(uint32_t *words, uint32_t sectors);
void sd_slow_down(void);
bool sd_read(void *context, uint32_t lba, uint32_t count, void *buffer);
extern const WriteStreamDrive SD_WRITE_STREAM;
extern const ReadStreamDrive SD_READ_STREAM;
bool sd_write(void *context, uint32_t lba, uint32_t count, const void *buffer);
