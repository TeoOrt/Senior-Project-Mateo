#ifndef EV2G_BOARD_PINS_H
#define EV2G_BOARD_PINS_H

#include "driver/gpio.h"
#include "hal/adc_types.h"

/*
 * Single source of truth for ESP32 EV2G pin assignments.
 *
 * Electrical / Strapping Pin Notes (ESP32 WROOM-32):
 * - GPIO 2  : Onboard status LED (strapping pin: must be LOW/floating at boot).
 * - GPIO 5  : Grid/Charge relay  (strapping pin: outputs PWM glitch at boot;
 *             drive LOW immediately during HAL init).
 * - GPIO 18 : House 1 Grid relay (safe general-purpose output).
 * - GPIO 19 : House 2 Grid relay (safe general-purpose output).
 * - ADC1 CH4..7 (GPIO 32..35): Input-only pins, safe with Wi-Fi active
 *             (never use ADC2 channels while Wi-Fi SoftAP is running).
 */

#define EV2G_PIN_STATUS_LED       GPIO_NUM_2
#define EV2G_PIN_RELAY_GRID       GPIO_NUM_5
#define EV2G_PIN_RELAY_HOUSE_1    GPIO_NUM_18
#define EV2G_PIN_RELAY_HOUSE_2    GPIO_NUM_19

#define EV2G_ADC_CH_BATTERY       ADC_CHANNEL_6  /* GPIO 34 */
#define EV2G_ADC_CH_HOUSE_1       ADC_CHANNEL_4  /* GPIO 32 */
#define EV2G_ADC_CH_HOUSE_2       ADC_CHANNEL_5  /* GPIO 33 */
#define EV2G_ADC_CH_AUX           ADC_CHANNEL_7  /* GPIO 35 */

#endif /* EV2G_BOARD_PINS_H */
