/*
 * On-chip ADC1 input check.
 *
 *   ADC1 channel 12 : PC2, ADC_VIN (external power supply voltage detection)
 *
 * 12 bit, 3.3V reference. The pin is configured as analog input in
 * HAL_ADC_MspInit (stm32f4xx_hal_msp.c).
 * msh command: board_adc [channel]   (default channel 12)
 */

#include <rtthread.h>
#include <rtdevice.h>
#include <stdlib.h>

#define BOARD_ADC_DEV_NAME     "adc1"
#define BOARD_ADC_VIN_CHANNEL  12
#define BOARD_ADC_VREF_MV      3300
#define BOARD_ADC_MAX_VALUE    4095

static void board_adc(int argc, char **argv)
{
    rt_adc_device_t dev;
    int channel = BOARD_ADC_VIN_CHANNEL;
    rt_uint32_t value;
    rt_uint32_t mv;

    if (argc >= 2)
        channel = atoi(argv[1]);

    dev = (rt_adc_device_t)rt_device_find(BOARD_ADC_DEV_NAME);
    if (dev == RT_NULL)
    {
        rt_kprintf("can't find %s\n", BOARD_ADC_DEV_NAME);
        return;
    }

    if (rt_adc_enable(dev, channel) != RT_EOK)
    {
        rt_kprintf("enable channel %d failed\n", channel);
        return;
    }

    value = rt_adc_read(dev, channel);
    mv = value * BOARD_ADC_VREF_MV / BOARD_ADC_MAX_VALUE;
    rt_kprintf("adc1 ch%d: raw=%u, %u mV\n", channel, (unsigned int)value, (unsigned int)mv);

    rt_adc_disable(dev, channel);
}
MSH_CMD_EXPORT(board_adc, read on-chip ADC1: board_adc [channel]);
