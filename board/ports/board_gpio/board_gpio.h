#ifndef _BOARD_GPIO_H_
#define _BOARD_GPIO_H_

/* LED0..LED3 = PE2..PE5, active high */
#define BOARD_LED_NUM    4

void board_led_set(int idx, int on);
void board_led_toggle(int idx);

/* KEY = PE6, active low. Returns 1 while the key is pressed. */
int board_key_pressed(void);

/* LTE_PWR_EN = PA0, active high. Off after boot. */
void board_lte_power(int on);

#endif
