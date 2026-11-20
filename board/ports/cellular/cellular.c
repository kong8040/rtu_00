/*
 * 4G module (Quectel EC801E / EG800Z, LTE Cat.1) on UART4 through the at_device EC200X driver.
 *
 *   UART4      : PC10 TX / PC11 RX, 115200
 *   LTE_PWR_EN : PA0, active high, switched through board_lte_power()
 *
 * The netdev is named "ec800" to stay compatible with the rtu_s application code.
 * With AT_DEVICE_EC200X_INIT_ASYN the driver brings the module up in its own thread,
 * so registration does not block start-up.
 *
 * msh: cell_at <AT command>   send one AT command through the driver's AT client
 */

#include <rtthread.h>
#include <string.h>
#include <at.h>
#include <at_device_ec200x.h>
#include <netdev.h>
#include "board_gpio.h"

#define CELLULAR_NETDEV_NAME   "ec800"
#define CELLULAR_AT_CLIENT     "uart4"
#define CELLULAR_RECV_LINE_NUM 512

static void cellular_power_ctrl(int is_on)
{
    board_lte_power(is_on);
}

static struct at_device_ec200x cellular_dev =
{
    CELLULAR_NETDEV_NAME,
    CELLULAR_AT_CLIENT,
    -1,                       /* power_pin: power is switched through power_ctrl */
    -1,                       /* power_status_pin: not connected */
    -1,                       /* wakeup_pin: not connected */
    CELLULAR_RECV_LINE_NUM,
    cellular_power_ctrl,
};

static void cellular_status_change(struct netdev *netdev, enum netdev_cb_type type)
{
    rt_kprintf("cellular: netdev %s status %d\n", netdev->name, (int)type);
}

static int cellular_init(void)
{
    struct netdev *netdev;
    int ret;

    ret = at_device_register(&cellular_dev.device,
                             cellular_dev.device_name,
                             cellular_dev.client_name,
                             AT_DEVICE_CLASS_EC200X,
                             (void *)&cellular_dev);
    if (ret != RT_EOK)
    {
        rt_kprintf("cellular: register failed %d\n", ret);
        return ret;
    }

    netdev = netdev_get_by_name(CELLULAR_NETDEV_NAME);
    if (netdev != RT_NULL)
        netdev->status_callback = cellular_status_change;

    return RT_EOK;
}
INIT_APP_EXPORT(cellular_init);

static void cell_at(int argc, char **argv)
{
    at_client_t client;
    at_response_t resp;
    char cmd[128];
    rt_size_t len = 0;
    int i;

    if (argc < 2)
    {
        rt_kprintf("usage: cell_at <AT command>   e.g. cell_at AT+CEREG?\n");
        return;
    }

    cmd[0] = '\0';
    for (i = 1; i < argc; i++)
    {
        len += rt_snprintf(cmd + len, sizeof(cmd) - len, "%s%s", (i > 1) ? " " : "", argv[i]);
        if (len >= sizeof(cmd) - 1)
            break;
    }

    client = at_client_get(CELLULAR_AT_CLIENT);
    if (client == RT_NULL)
    {
        rt_kprintf("cellular: AT client %s not ready\n", CELLULAR_AT_CLIENT);
        return;
    }

    resp = at_create_resp(512, 0, rt_tick_from_millisecond(5000));
    if (resp == RT_NULL)
    {
        rt_kprintf("cellular: no memory\n");
        return;
    }

    if (at_obj_exec_cmd(client, resp, "%s", cmd) != RT_EOK)
        rt_kprintf("cellular: %s -> no OK (timeout or error)\n", cmd);

    for (i = 1; i <= (int)resp->line_counts; i++)
        rt_kprintf("  %s\n", at_resp_get_line(resp, i));

    at_delete_resp(resp);
}
MSH_CMD_EXPORT(cell_at, send an AT command to the 4G module: cell_at <AT command>);
