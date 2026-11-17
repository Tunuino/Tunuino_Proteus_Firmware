/* Copyright (c) 2026 Tunuino. */
#ifndef TUNUINO_DEVICE_H
#define TUNUINO_DEVICE_H
#include <stdbool.h>
#include "tunuino/dispatch.h"
#include "tunuino/afr_target.h"
#include "tunuino/analog.h"
#include "tunuino/input_filter.h"
#include "tunuino/vss.h"
#include "tunuino/cam2_input.h"
#include "tunuino/engine_math.h"
#include "tunuino/position.h"

#define TUNUINO_IO_SIGNATURE "Tunuino Proteus v0.7 F427 IO v2"
#define TUNUINO_IO_VERSION "Tunuino 0.2.0 Proteus v0.7 engine configuration"
/* Serial protocol discovery version. 001 supports the CRC-wrapped envelope.
 * Independent of the application firmware version and INI revision. */
#define TUNUINO_IO_TS_SERIAL_VERSION "001"
#define TUNUINO_IO_CAPABILITIES UINT32_C(4194303)
#define TUNUINO_IO_OUTPUT_SIZE 100u
/* Native read-only TUNUINO:E response: status, format, valid, reasons,
 * VE centi-percent, ignition centi-degrees (signed), RPM milli, MAP milli,
 * configuration generation. Never permits physical actuation. */
#define TUNUINO_ENGINE_PREVIEW_SIZE 20u
/* Read-only TUNUINO:T: status/version/valid/reasons plus dry-run timing,
 * relative air-load index, signed spark-to-reference interval, generation. */
#define TUNUINO_ENGINE_TIMING_SIZE 32u
#define TUNUINO_ENGINE_NO_RPM 0x01u
#define TUNUINO_ENGINE_NO_MAP 0x02u
#define TUNUINO_ENGINE_TRIGGER_DISABLED 0x04u
#define TUNUINO_ENGINE_NO_SYNC 0x08u
#define TUNUINO_ENGINE_BAD_ADC 0x10u
#define TUNUINO_ENGINE_RPM_LIMIT 0x20u
#define TUNUINO_ENGINE_OUT_OF_TABLE 0x40u
#define TUNUINO_ENGINE_UNCALIBRATED 0x80u
#define TUNUINO_CONFIG_SCHEMA UINT32_C(1)
#define TUNUINO_CONFIG_TRIGGER UINT32_C(2)
#define TUNUINO_CONFIG_MAP UINT32_C(4)
#define TUNUINO_CONFIG_LAMBDA UINT32_C(8)
#define TUNUINO_CONFIG_COOLANT UINT32_C(16)
#define TUNUINO_CONFIG_ADC UINT32_C(32)
#define TUNUINO_CONFIG_VE UINT32_C(64)
#define TUNUINO_CONFIG_IGNITION UINT32_C(128)
#define TUNUINO_CONFIG_ENGINE UINT32_C(256)
#define TUNUINO_CONFIG_AUTONOMOUS UINT32_C(512)
#define TUNUINO_CONFIG_FUELING UINT32_C(1024)
#define TUNUINO_CONFIG_AUX UINT32_C(2048)
#define TUNUINO_CONFIG_PRESSURE UINT32_C(4096)
#define TUNUINO_CONFIG_INPUT_FILTER UINT32_C(8192)
#define TUNUINO_CONFIG_VTEC UINT32_C(16384)
#define TUNUINO_CONFIG_VVT UINT32_C(32768)
#define TUNUINO_CONFIG_ETB UINT32_C(65536)
#define TUNUINO_ENGINE_POLICY_OFFSET 102u
#define TUNUINO_ENGINE_PROFILE_OFFSET 128u
#define TUNUINO_IO_CONFIG_SIZE 256u
#define TUNUINO_IO_MAP_SIZE 576u
#define TUNUINO_IO_LEGACY_SIZE 1408u
#define TUNUINO_IO_AUX_OFFSET 1408u
#define TUNUINO_IO_V4_SIZE 1664u
#define TUNUINO_IO_AFR_OFFSET 1664u
#define TUNUINO_IO_V5_SIZE 2240u
#define TUNUINO_IO_VTEC_OFFSET 2240u
#define TUNUINO_IO_V7_SIZE 2496u
#define TUNUINO_IO_VVT_TARGET_OFFSET 2496u
#define TUNUINO_IO_V8_SIZE 3072u
#define TUNUINO_IO_VVT_TARGET2_OFFSET 3072u
#define TUNUINO_IO_V9_SIZE 3648u
#define TUNUINO_IO_VVT2_CONTROL_OFFSET 3648u
#define TUNUINO_IO_VVT2_TARGET_OFFSET 3904u
#define TUNUINO_IO_VVT2_TARGET2_OFFSET 4480u
#define TUNUINO_IO_V10_SIZE 5056u
#define TUNUINO_IO_ETB_OFFSET 5056u
#define TUNUINO_IO_SETTINGS_SIZE 5312u
#define TUNUINO_IO_MAP_DIM 16u
#define TUNUINO_IO_SCHEMA 2u
#define TUNUINO_IO_CHANNELS 16u

typedef bool (*tunuino_device_save)(void *user, const uint8_t *bytes, size_t length);
typedef uint64_t (*tunuino_device_clock)(void *user);
typedef bool (*tunuino_device_output_command)(void *user,const uint8_t *request,
    size_t length,uint8_t *response,size_t capacity,size_t *written);
typedef struct tunuino_device {
    uint8_t active[TUNUINO_IO_SETTINGS_SIZE], staged[TUNUINO_IO_SETTINGS_SIZE];
    tunuino_map_snapshot ve, ignition;
    tunuino_map scratch;
    tunuino_live_sample live;
    uint16_t raw[TUNUINO_IO_CHANNELS], tooth;
    uint16_t etb_raw[11];
    uint32_t etb_adc_stamp;
    uint32_t generation, trigger_errors;
    uint32_t pressure_generation, pressure_milli_kpa[2];
    uint8_t pressure_valid_mask;
    tunuino_input_filter input_filter;
    tunuino_vss_reading vss;uint32_t vss_generation;
    tunuino_vss_reading cam2;uint32_t cam2_generation;
    tunuino_vss_reading cam1_pulses;uint32_t cam1_pulse_generation;
    tunuino_cam_reading cam2_phase;
    bool adc_valid, trigger_valid, dirty, persisted, etb_adc_fresh;
    tunuino_device_save save;
    tunuino_device_clock clock;
    void *user;
    tunuino_device_output_command output_command;
    void *output_user;
    tunuino_device_output_command scope_command;
    void *scope_user;
    tunuino_device_output_command service_command;
    void *service_user;
    bool (*configuration_writable)(void);
    tunuino_cam_reading cam;
    uint64_t position_time_us;
    uint8_t position_flags;
} tunuino_device;

void tunuino_device_init(tunuino_device *device, tunuino_device_save save,
    tunuino_device_clock clock, void *user);
bool tunuino_device_restore(tunuino_device *device, const uint8_t *bytes, size_t length);
bool tunuino_device_validate(const uint8_t *bytes, size_t length);
/* Reports every invalid configuration group; reads only, never alters state. */
uint32_t tunuino_device_validation_errors(const uint8_t *bytes, size_t length);
void tunuino_device_sample(tunuino_device *device, uint64_t time_ms,
    const uint16_t raw[TUNUINO_IO_CHANNELS], bool adc_valid,
    uint32_t rpm_milli, bool rpm_valid, uint16_t tooth, uint32_t errors);
tunuino_dispatch_status tunuino_device_reply(tunuino_device *device,
    const tunuino_identity *identity, const uint8_t *request, size_t length,
    uint8_t *response, size_t capacity, size_t *written);
uint16_t tunuino_device_u16(const uint8_t *bytes);
bool tunuino_device_engine_values(tunuino_device *device,uint16_t *ve_centi,int16_t *advance_centi);
/* Read-only acquisition snapshot. Call after device_sample on each board cycle. */
void tunuino_device_position(tunuino_device *device,uint64_t now_us,
    const tunuino_position_reading *position,const tunuino_cam_reading *cam);
#endif
