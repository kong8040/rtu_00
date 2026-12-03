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
#include "cellular.h"

#define CELLULAR_NETDEV_NAME   "ec800"
#define CELLULAR_AT_CLIENT     "uart4"
#define CELLULAR_RECV_LINE_NUM 512

#define APN_FIELD_SIZE   24     /* 配置里每项 20 字节，留余量 */

static char apn_text[APN_FIELD_SIZE];
static char apn_user[APN_FIELD_SIZE];
static char apn_pwd[APN_FIELD_SIZE];
static volatile int apn_valid;

/* 字段里不能有双引号、反斜杠和不可打印字符，否则拼出来的 AT 命令会被破坏 */
static int apn_field_ok(const char *s)
{
    for (; *s != '\0'; s++)
    {
        if (*s == '"' || *s == '\\' || *s < 0x20 || *s > 0x7E)
            return 0;
    }
    return 1;
}

void cellular_set_apn(const char *apn, const char *user, const char *password)
{
    apn_valid = 0;
    if (apn == RT_NULL || apn[0] == '\0')
        return;
    if (user == RT_NULL)
        user = "";
    if (password == RT_NULL)
        password = "";
    if (!apn_field_ok(apn) || !apn_field_ok(user) || !apn_field_ok(password) ||
        rt_strlen(apn) >= APN_FIELD_SIZE || rt_strlen(user) >= APN_FIELD_SIZE ||
        rt_strlen(password) >= APN_FIELD_SIZE)
    {
        rt_kprintf("cellular: apn config has illegal characters or is too long, ignored\n");
        return;
    }
    rt_strncpy(apn_text, apn, APN_FIELD_SIZE - 1);
    rt_strncpy(apn_user, user, APN_FIELD_SIZE - 1);
    rt_strncpy(apn_pwd, password, APN_FIELD_SIZE - 1);
    apn_valid = 1;
}

int cellular_apn_command(char *buf, int size)
{
    int n, auth;

    if (!apn_valid || buf == RT_NULL || size <= 0)
        return 0;
    auth = (apn_user[0] != '\0' || apn_pwd[0] != '\0') ? 3 : 0;
    n = rt_snprintf(buf, size, "AT+QICSGP=1,1,\"%s\",\"%s\",\"%s\",%d",
                    apn_text, apn_user, apn_pwd, auth);
    return (n > 0 && n < size) ? n : 0;
}

/* ---- 模块自带的 NTP ---- */

#define NTP_WAIT_MS     20000

static struct rt_semaphore ntp_sem;
static char ntp_text[40];
static volatile int ntp_err;
static int ntp_ready;

/* URC：+QNTP: <err>,"YYYY/MM/DD,HH:MM:SS+zz"（时间数值是 UTC，zz 是时区信息，单位 15 分钟） */
static void urc_qntp(struct at_client *client, const char *data, rt_size_t size)
{
    int err = -1;
    char text[40];

    (void)client;
    (void)size;
    text[0] = '\0';
    rt_sscanf(data, "+QNTP: %d,\"%39[^\"]", &err, text);
    rt_strncpy(ntp_text, text, sizeof(ntp_text) - 1);
    ntp_text[sizeof(ntp_text) - 1] = '\0';
    ntp_err = err;
    rt_sem_release(&ntp_sem);
}

static const struct at_urc ntp_urc = { "+QNTP:", "\r\n", urc_qntp };

int cellular_ntp(const char *server, cellular_time_t *out)
{
    at_client_t client;
    at_response_t resp;
    int ret, n;

    if (server == RT_NULL || out == RT_NULL)
        return -1;
    client = at_client_get(CELLULAR_AT_CLIENT);
    if (client == RT_NULL)
        return -1;
    if (!ntp_ready)
    {
        rt_sem_init(&ntp_sem, "qntp", 0, RT_IPC_FLAG_FIFO);
        if (at_obj_set_urc_table(client, &ntp_urc, 1) != RT_EOK)
            return -1;
        ntp_ready = 1;
    }
    /* 丢掉上一次可能迟到的结果 */
    while (rt_sem_trytake(&ntp_sem) == RT_EOK)
    {
    }

    resp = at_create_resp(128, 0, rt_tick_from_millisecond(5000));
    if (resp == RT_NULL)
        return -1;
    ret = at_obj_exec_cmd(client, resp, "AT+QNTP=1,\"%s\",123", server);
    at_delete_resp(resp);
    if (ret != RT_EOK)
        return -1;

    if (rt_sem_take(&ntp_sem, rt_tick_from_millisecond(NTP_WAIT_MS)) != RT_EOK)
        return -2;
    if (ntp_err != 0)
        return -3;
    n = rt_sscanf(ntp_text, "%d/%d/%d,%d:%d:%d%d", &out->year, &out->mon, &out->day, &out->hour,
                  &out->min, &out->sec, &out->tz_quarters);
    return n == 7 ? 0 : -3;
}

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
