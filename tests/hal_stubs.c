#include "hal_stubs.h"

#include <string.h>

#include <stddef.h>

#include "hal/audio.h"
#include "hal/bluetooth.h"
#include "hal/clock.h"
#include "hal/display.h"
#include "hal/system.h"

void hal_audio_set_equalizer(const EqualizerCurve *curve)
{
    (void)curve;
}

void hal_audio_set_gain(HalAudioGain gain)
{
    (void)gain;
}

void hal_audio_set_filter(uint8_t filter)
{
    (void)filter;
}

static StubListen listen_source;

void stub_listen(StubListen source)
{
    listen_source = source;
}

bool hal_audio_listen(int16_t *mono, uint32_t count, uint32_t rate)
{
    if (listen_source == NULL) {
        return false;
    }
    listen_source(mono, count, rate);
    return true;
}

void hal_audio_set_balance(uint8_t balance)
{
    (void)balance;
}

void hal_audio_set_output(HalAudioOutput output)
{
    (void)output;
}

void hal_audio_set_bluetooth_level(HalAudioBluetoothLevel level)
{
    (void)level;
}

void hal_audio_set_replay_gain_mode(HalReplayGain mode)
{
    (void)mode;
}

void hal_display_set_brightness(uint8_t level)
{
    (void)level;
}

void hal_system_set_usb_mode(HalUsbMode mode)
{
    (void)mode;
}

void hal_system_set_dac_volume(uint8_t level)
{
    (void)level;
}

void hal_system_set_usb_prompt(bool ask)
{
    (void)ask;
}

uint32_t hal_clock_milliseconds(void)
{
    return 0;
}

StubAudio stub_audio;

bool hal_audio_play(const char *path, uint32_t start_ms, uint32_t token)
{
    (void)start_ms;
    if (!stub_audio.works) {
        return false;
    }
    strncpy(stub_audio.path, path, sizeof stub_audio.path - 1);
    stub_audio.status = (HalAudioStatus){.state = HAL_AUDIO_PLAYING, .token = token};
    return true;
}

bool hal_audio_queue_next(const char *path, uint32_t token)
{
    stub_audio.next_token = path != NULL ? token : 0;
    return stub_audio.works;
}

void hal_audio_pause(void)
{
    stub_audio.status.state = HAL_AUDIO_PAUSED;
}

void hal_audio_resume(void)
{
}

void hal_audio_seek(uint32_t position_ms)
{
    (void)position_ms;
}

void hal_audio_set_volume(uint8_t level)
{
    stub_audio.volume = level;
    stub_audio.volume_changes++;
}

void hal_audio_set_replay_gain(int8_t track_half_db, int8_t album_half_db, bool album_known)
{
    (void)track_half_db;
    (void)album_half_db;
    (void)album_known;
}

HalAudioStatus hal_audio_status(void)
{
    return stub_audio.status;
}

HalAudioJack hal_audio_jack(void)
{
    return stub_audio.jack;
}

HalAudioRefusal hal_audio_refusal(void)
{
    return (HalAudioRefusal){0};
}

static uint32_t scene_wipes;

void stub_wipe_scene(void);

void stub_wipe_scene(void)
{
    scene_wipes++;
}

uint32_t hal_system_scene_wipes(void)
{
    return scene_wipes;
}

static HalBluetoothStatus bluetooth;

HalBluetoothStatus *stub_bluetooth(void);

HalBluetoothStatus *stub_bluetooth(void)
{
    return &bluetooth;
}

void hal_bluetooth_set_power(bool on)
{
    bluetooth.state = on ? HAL_BLUETOOTH_STARTING : HAL_BLUETOOTH_OFF;
}

void hal_bluetooth_scan(void)
{
    bluetooth.state = HAL_BLUETOOTH_SCANNING;
}

void hal_bluetooth_stop_scan(void)
{
}

void hal_bluetooth_connect(const HalBluetoothDevice *device)
{
    bluetooth.connected = *device;
    bluetooth.state = HAL_BLUETOOTH_CONNECTING;
}

void hal_bluetooth_disconnect(void)
{
    bluetooth.state = HAL_BLUETOOTH_READY;
}

void hal_bluetooth_set_stream(bool on)
{
    bluetooth.streaming = on;
}

void hal_bluetooth_service(void)
{
}

const HalBluetoothStatus *hal_bluetooth_status(void)
{
    return &bluetooth;
}

void hal_audio_service(void)
{
}

void hal_system_keep_alive(void)
{
}
