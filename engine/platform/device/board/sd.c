#include "sd.h"

#include <stddef.h>

#include "board.h"
#include "cru.h"
#include "device/card_write.h"
#include "device/sd_card.h"
#include "gpio.h"
#include "hal/clock.h"
#include "hal/system.h"
#include "mmc.h"
#include "registers.h"

#define CRU_SD_IDENTIFY 0x009F009Fu
#define CRU_SD_TRANSFER 0x009F0080u
/* A quarter of the processor's PLL: 50 MHz while it runs at 200 MHz. */
#define CRU_SD_FAST 0x009F0003u
#define SWITCH_TO_HIGH_SPEED 0x80FFFFF1u
#define SWITCH_TO_DEFAULT_SPEED 0x80FFFFF0u
#define GRF_SD_MUX_LOW 0x20u
#define GRF_SD_MUX_LOW_VALUE 0xFC005400u
#define GRF_SD_MUX_HIGH 0x24u
#define GRF_SD_MUX_HIGH_VALUE 0x003F0015u
#define GRF_DETECT_MUX 0x04u
#define GRF_DETECT_MUX_VALUE 0x00C00000u
#define GRF_DETECT_PULL 0x14u
#define GRF_DETECT_PULL_VALUE 0x00080008u
#define CRU_MMC_DIVIDERS 0x30u

enum {
    GATE_SD_BUS = 0x18,
    GATE_SD_CARD_CLOCK = 0x6B,
    RESET_SD = 0x12,
    POWER_SETTLE_MS = 1,
    DETECT_SETTLE_MS = 1,
    STREAM_TIMEOUT_MS = 500,
    CMD_SWITCH_FUNCTION = 6,
    SWITCH_STATUS_BYTES = 64,
    SWITCH_RESULT_BYTE = 16,
    FAST_CLOCK_MHZ = 200,
    FAST_TEST_READS = 16
};

static const GpioPin CARD_DETECT = {0, 11};
static uint32_t sd_fifo_depth;
static const MmcHost SD_HOST = {SD_BASE, CRU_SD_IDENTIFY, CRU_SD_TRANSFER, &sd_fifo_depth};

typedef struct CardTransfer {
    uint32_t lba;
    uint32_t count;
    uint32_t *words;
    const uint32_t *source;
} CardTransfer;

static SdCard card;
static bool ready;
static SdHealth health;
static bool fast_clock;
static bool fast_timing;

static bool host_command(void *context, SdCommand command, uint32_t response[4])
{
    (void)context;
    return mmc_command(&SD_HOST, command, response);
}

static void host_set_clock(void *context, SdClock clock)
{
    (void)context;
    mmc_set_clock(&SD_HOST, clock);
}

static void host_set_bus_width(void *context, uint8_t bits)
{
    (void)context;
    mmc_set_bus_width(&SD_HOST, bits);
}

static void host_delay(void *context, uint32_t milliseconds)
{
    (void)context;
    board_delay_ms(milliseconds);
}

static bool host_card_present(void *context)
{
    (void)context;
    return !gpio_read(CARD_DETECT);
}

static void host_stop(void *context)
{
    (void)context;
    cru_gate(GATE_SD_CARD_CLOCK, true);
    mmc_stop_clock(&SD_HOST);
    cru_gate(GATE_SD_CARD_CLOCK, false);
    cru_gate(GATE_SD_BUS, false);
}

static uint32_t host_now_ms(void *context)
{
    (void)context;
    return hal_clock_milliseconds();
}

static const SdHost HOST = {host_command,      host_set_clock, host_set_bus_width, host_delay,
                            host_card_present, host_stop,      host_now_ms,        NULL};

static void start_card_detect(void)
{
    register_write(GRF_BASE + GRF_DETECT_MUX, GRF_DETECT_MUX_VALUE);
    gpio_input(CARD_DETECT);
    register_write(GRF_BASE + GRF_DETECT_PULL, GRF_DETECT_PULL_VALUE);
    board_delay_ms(DETECT_SETTLE_MS);
}

static void power_controller(void)
{
    cru_gate(GATE_SD_BUS, true);
    cru_gate(GATE_SD_CARD_CLOCK, true);
    cru_reset(RESET_SD, false);
    cru_write(CRU_MMC_DIVIDERS, CRU_SD_IDENTIFY);
    register_write(GRF_BASE + GRF_SD_MUX_LOW, GRF_SD_MUX_LOW_VALUE);
    register_write(GRF_BASE + GRF_SD_MUX_HIGH, GRF_SD_MUX_HIGH_VALUE);
    board_delay_ms(POWER_SETTLE_MS);
    mmc_reset_controller(&SD_HOST);
    mmc_set_clock(&SD_HOST, SD_CLOCK_IDENTIFY);
    board_delay_ms(POWER_SETTLE_MS);
}

static bool start_card(void)
{
    fast_clock = false;
    fast_timing = false;
    start_card_detect();
    if (!host_card_present(NULL)) {
        return false;
    }
    power_controller();
    bool started = sd_card_init(&card, &HOST);
    if (started) {
        health.starts++;
    }
    return started;
}

static bool in_transfer_state(void)
{
    return sd_card_in_transfer(&HOST, &card);
}

static bool wait_for_transfer_state(void)
{
    return sd_card_wait_transfer(&HOST, &card);
}

static void note_card_failure(void)
{
    health.failure = mmc_last_failure();
    health.failures++;
}

/* After any failure the card goes on at the normal clock. */
static void leave_fast_clock(void)
{
    if (fast_clock) {
        fast_clock = false;
        mmc_set_clock(&SD_HOST, SD_CLOCK_TRANSFER);
    }
}

static bool resume_card(void *context)
{
    (void)context;
    bool resumed = in_transfer_state();
    if (!resumed) {
        mmc_stop(&SD_HOST, sd_card_rca_argument(&card));
        leave_fast_clock();
        return wait_for_transfer_state();
    }
    leave_fast_clock();
    return true;
}

static bool restart_card(void *context)
{
    (void)context;
    ready = start_card();
    return ready;
}

static bool read_now(void *context)
{
    const CardTransfer *transfer = context;
    bool read = mmc_read_blocks(&SD_HOST, sd_card_address(&card, transfer->lba), transfer->count,
                                sd_card_rca_argument(&card), transfer->words);
    if (!read) {
        note_card_failure();
    }
    return read;
}

static bool fits(uint32_t lba, uint32_t count)
{
    return ready && count > 0 && lba < card.sector_count && count <= card.sector_count - lba;
}

bool sd_read(void *context, uint32_t lba, uint32_t count, void *buffer)
{
    (void)context;
    if (!fits(lba, count)) {
        return false;
    }
    CardTransfer transfer = {lba, count, buffer, NULL};
    SdRetry retry = {read_now, resume_card, restart_card, &transfer};
    return sd_card_retry(&retry, &health.retry);
}

bool sd_start(BlockDevice *device)
{
    if (!ready) {
        ready = start_card();
    }
    *device = (BlockDevice){sd_read, NULL, sd_write};
    return ready;
}

bool sd_prepare(BlockDevice *device)
{
    if (ready && (!host_card_present(NULL) || !resume_card(NULL))) {
        ready = false;
    }
    return sd_start(device);
}

bool sd_present(void)
{
    return host_card_present(NULL);
}

SdHealth sd_health(void)
{
    return health;
}

static bool write_data(void *context, uint8_t command, uint32_t address, uint32_t count,
                       const uint32_t *words)
{
    (void)context;
    return mmc_write_blocks(&SD_HOST, command, address, count, words);
}

static bool stop_writing(void *context)
{
    (void)context;
    return mmc_stop(&SD_HOST, sd_card_rca_argument(&card));
}

static bool wait_until_ready(void *context)
{
    (void)context;
    if (wait_for_transfer_state()) {
        return true;
    }
    mmc_note_failure(&SD_HOST, MMC_STEP_TRANSFER_STATE);
    return false;
}

static const CardWriter WRITER = {write_data, stop_writing, wait_until_ready, NULL};

static bool write_now(void *context)
{
    const CardTransfer *transfer = context;
    bool written = card_write(&WRITER, sd_card_address(&card, transfer->lba), transfer->count,
                              transfer->source);
    if (!written) {
        note_card_failure();
    }
    return written;
}

bool sd_write(void *context, uint32_t lba, uint32_t count, const void *buffer)
{
    (void)context;
    if (!fits(lba, count)) {
        return false;
    }
    CardTransfer transfer = {lba, count, NULL, buffer};
    SdRetry retry = {write_now, resume_card, restart_card, &transfer};
    return sd_card_retry(&retry, &health.retry);
}

static uint32_t stream_moved_ms;

static bool stream_started(bool started)
{
    if (!started) {
        note_card_failure();
        (void)resume_card(NULL);
    }
    return started;
}

static bool stream_begin(uint32_t lba, uint32_t count)
{
    stream_moved_ms = hal_clock_milliseconds();
    return fits(lba, count) && stream_started(mmc_write_start(&SD_HOST, CARD_WRITE_MULTIPLE_BLOCK,
                                                              sd_card_address(&card, lba), count));
}

/* A stream's data moves in small parts; it failed when none moved for a while. */
static int32_t stream_moved(int32_t taken)
{
    uint32_t now = hal_clock_milliseconds();
    if (taken > 0) {
        stream_moved_ms = now;
    } else if (taken < 0 || now - stream_moved_ms > STREAM_TIMEOUT_MS) {
        mmc_note_failure(&SD_HOST, MMC_STEP_FIFO);
        note_card_failure();
        return WRITE_STREAM_FAILED;
    }
    return taken;
}

static int32_t stream_push(const uint32_t *words, uint32_t count)
{
    return stream_moved(mmc_write_push(&SD_HOST, words, count));
}

static bool read_stream_start(uint32_t lba, uint32_t count)
{
    stream_moved_ms = hal_clock_milliseconds();
    return fits(lba, count) &&
           stream_started(mmc_read_start(&SD_HOST, sd_card_address(&card, lba), count));
}

static int32_t read_stream_pull(uint32_t *words, uint32_t count)
{
    return stream_moved(mmc_read_pull(&SD_HOST, words, count));
}

static bool read_stream_finish(void)
{
    bool read = mmc_read_end(&SD_HOST, sd_card_rca_argument(&card));
    if (!read) {
        note_card_failure();
        (void)resume_card(NULL);
    }
    return read;
}

static void read_stream_stop(void)
{
    mmc_read_abort(&SD_HOST, sd_card_rca_argument(&card));
    leave_fast_clock();
    (void)wait_for_transfer_state();
}

const ReadStreamDrive SD_READ_STREAM = {read_stream_start, read_stream_pull, read_stream_finish,
                                        read_stream_stop};

static bool stream_finish(void)
{
    bool written = mmc_write_end(&SD_HOST);
    written = stop_writing(NULL) && written;
    written = wait_until_ready(NULL) && written;
    if (!written) {
        note_card_failure();
        (void)resume_card(NULL);
    }
    return written;
}

static void stream_abort(void)
{
    (void)stop_writing(NULL);
    leave_fast_clock();
    (void)wait_for_transfer_state();
}

const WriteStreamDrive SD_WRITE_STREAM = {stream_begin, stream_push, stream_finish, stream_abort};

static bool switch_function(uint32_t argument)
{
    uint32_t status[SWITCH_STATUS_BYTES / 4] = {0};
    return mmc_read_status(&SD_HOST, CMD_SWITCH_FUNCTION, argument, SWITCH_STATUS_BYTES, status) &&
           (status[SWITCH_RESULT_BYTE / 4] & 0xFu) == (argument & 0xFu) &&
           wait_for_transfer_state();
}

/* The fast clock comes from the processor's PLL, so it is only for a USB session, which keeps
   the processor's clock. `words` holds `sectors` sectors for reading a part of the card. */
bool sd_speed_up(uint32_t *words, uint32_t sectors)
{
    if (!ready || card.bus_width != 4 || hal_system_clock_mhz() != FAST_CLOCK_MHZ) {
        return false;
    }
    fast_timing = true;
    if (!switch_function(SWITCH_TO_HIGH_SPEED)) {
        sd_slow_down();
        return false;
    }
    fast_clock = true;
    mmc_set_clock_source(&SD_HOST, CRU_SD_FAST, 0);
    for (uint32_t index = 0; index < FAST_TEST_READS && fast_clock; index++) {
        (void)sd_read(NULL, index * sectors, sectors, words);
    }
    if (!fast_clock) {
        sd_slow_down();
    }
    return fast_clock;
}

void sd_slow_down(void)
{
    leave_fast_clock();
    if (ready && fast_timing) {
        fast_timing = false;
        if (!switch_function(SWITCH_TO_DEFAULT_SPEED)) {
            ready = start_card();
        }
    }
}

uint32_t sd_sector_count(void)
{
    return ready ? card.sector_count : 0;
}
