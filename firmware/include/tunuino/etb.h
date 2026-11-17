/* Copyright (c) 2026 Tunuino. Dual redundant-sensor electronic throttle. */
#ifndef TUNUINO_ETB_H
#define TUNUINO_ETB_H
#include <stdbool.h>
#include <stdint.h>
#define TUNUINO_ETB_PAGE_SIZE 256u
#define TUNUINO_ETB_BLOCK(i) (48u+80u*(i))
typedef struct {uint8_t input;uint16_t rest_mv,full_mv;} tunuino_etb_signal;
typedef struct {
    uint8_t enabled,bridge,invert,no_rpm;
    uint16_t hz,kp,ki,kd,duty_max,deadband,target_min,target_max,slew;
    int16_t i_min,i_max;
    uint16_t disagreement,tracking_error,tracking_ms,max_age_ms,limp;
    int16_t feed_open,feed_close;
} tunuino_etb_config;
typedef struct {tunuino_etb_signal signal[6];uint16_t aps_tolerance;tunuino_etb_config controller[2];} tunuino_etb_settings;
typedef enum {TUNUINO_ETB_DISABLED,TUNUINO_ETB_DISARMED,TUNUINO_ETB_ACTIVE,
 TUNUINO_ETB_ADC,TUNUINO_ETB_PEDAL,TUNUINO_ETB_TPS,TUNUINO_ETB_TRACKING,
 TUNUINO_ETB_CLOCK,TUNUINO_ETB_SUPPLY,TUNUINO_ETB_STOPPED,TUNUINO_ETB_LATCHED,
 TUNUINO_ETB_ARM_PEDAL,TUNUINO_ETB_TUNING,TUNUINO_ETB_TUNE_FAILED} tunuino_etb_reason;
typedef struct {
 uint32_t last_us,tracking_us;int64_t integral;
 int32_t target,position,previous;int16_t duty;
 uint8_t sampled,active,latched,qualified,reason;
} tunuino_etb_state;
/* Millivolts at the connector, independent channels; no assumed inverse track.
 * Page byte 3 is reserved: ETB 1 main reuses the canonical primary TPS input
 * from auxiliary byte 5. Resolve before runtime; never duplicate that wiring. */
void tunuino_etb_defaults(uint8_t page[256]);
bool tunuino_etb_decode(const uint8_t page[256],tunuino_etb_settings *out);
bool tunuino_etb_resolve(const uint8_t page[256],const uint8_t auxiliary[256],tunuino_etb_settings *out);
bool tunuino_etb_allowed(const uint8_t page[256],const uint8_t header[256],const uint8_t auxiliary[256]);
bool tunuino_etb_position(const tunuino_etb_signal *signal,uint16_t mv,int32_t *position);
bool tunuino_etb_pair(const tunuino_etb_signal *signals,const uint16_t mv[2],uint16_t tolerance,int32_t *position);
void tunuino_etb_update(const tunuino_etb_settings *settings,unsigned channel,tunuino_etb_state *state,
 uint32_t now,bool armed,bool running,bool adc_fresh,bool supply_valid,const uint16_t mv[6]);
/* Native bounded relay experiment. Candidate gains remain volatile until an
 * explicit normal configuration write. An experiment never arms engine outputs. */
typedef enum {TUNUINO_ETB_TUNE_IDLE,TUNUINO_ETB_TUNE_SETTLE,TUNUINO_ETB_TUNE_RELAY,
 TUNUINO_ETB_TUNE_DONE,TUNUINO_ETB_TUNE_ABORTED,TUNUINO_ETB_TUNE_ERROR} tunuino_etb_tune_phase;
typedef struct {
 uint32_t start_us,last_us,host_us,last_cross_us,period_sum;
 int32_t minimum,maximum;uint32_t amplitude_sum;
 uint16_t kp,ki,kd,relay;
 uint8_t channel,phase,crossings,cycles,high;int16_t duty;uint8_t reason;
} tunuino_etb_tune;
bool tunuino_etb_tune_start(tunuino_etb_tune *t,unsigned channel,uint32_t now,const tunuino_etb_settings *settings);
void tunuino_etb_tune_stop(tunuino_etb_tune *t,bool fault,uint8_t reason);
void tunuino_etb_tune_update(tunuino_etb_tune *t,const tunuino_etb_settings *settings,
 uint32_t now,bool stationary,bool adc_fresh,bool supply_valid,const uint16_t mv[6]);
#endif
