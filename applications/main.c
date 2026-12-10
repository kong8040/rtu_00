
#include <stdio.h>

#include "sys/log.h"
#include "sys/device_status.h"
#include "sys/delay_m.h"
#include "sys/sys_time.h"
#include "config/config.h"
#include "config/config_tool.h"
#include "config/upgrade.h"
#include "base/io.h"
#include "base/ai.h"
#include "net/net_if.h"
#include "net/net_egress.h"
#include "net/ntp_sync.h"
#include "bll/udp_bll.h"
#include "bll/tcp_server_bll.h"
#include "bll/serial_port_bll.h"
#include "bll/mqtt_bll.h"
#include "bll/condition_control.h"
#include "bll/mb_master_bll.h"
#include "bll/mb_serial_master_bll.h"
#include "bll/idle_bll.h"
#include "cellular.h"

/* config.h 中声明，上位机读取版本时使用 */
char version[20] = "v1.00";
int version_code = 2544;

/*
 * 版本号用构建时间，格式 yymmddHHMM，例如 2612101037。
 * 用 __DATE__ / __TIME__ 在编译时定下来，每次重新编译自动更新，
 * 不用手工维护，也不会出现源码和固件版本对不上的情况。
 */
static void version_stamp(char *out, int size)
{
    static const char mon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char *d = __DATE__;       /* "Dec 10 2026" */
    const char *t = __TIME__;       /* "10:37:00" */
    int m, day, year;

    for(m = 0; m < 12; m++)
    {
        if(d[0] == mon[m * 3] && d[1] == mon[m * 3 + 1] && d[2] == mon[m * 3 + 2])
        {
            break;
        }
    }
    m += 1;
    day = (d[4] == ' ') ? (d[5] - '0') : ((d[4] - '0') * 10 + (d[5] - '0'));
    year = (d[7] - '0') * 1000 + (d[8] - '0') * 100 + (d[9] - '0') * 10 + (d[10] - '0');

    /* yy mm dd HH MM，共 10 个字符 */
    snprintf(out, (size_t)size, "%02d%02d%02d%c%c%c%c",
             year % 100, m, day, t[0], t[1], t[3], t[4]);
}

int main(void)
{
    int ret;

    /* 版本号取构建时间，先填好，后面 CONNECT 和状态页都会用到 */
    version_stamp(version, sizeof(version));

    LOG(INFO, "start running, version:%s\n", version);

    /* 必须最先执行：其它模块都依赖已加载的配置 */
    ret = config_init();
    if(ret < 0)
    {
        LOG(ERR, "config_init failed (%d)\n", ret);
    }
    else if(ret > 0)
    {
        LOG(INFO, "config: some parts use default values\n");
    }

    /*
     * 清掉外部 Flash 里的升级头。能跑到这里说明 boot 已经把镜像装进内部 Flash 了，
     * download 分区里那个「待安装」标志不再需要。boot 自己也会擦，这里再兜一次底：
     * 万一将来 boot 的擦除又出问题，app 起来就把标志清掉，不会每次开机重装一遍。
     */
    upgrade_clear_pending();

    /* 设备状态页：把状态采集挂到配置协议上（4G、以太网、MQTT、Modbus 主从站） */
    config_tool_set_status_hook(device_status_fill);

    /* 4G 专用卡的 APN：为空不设置，填写了由 4G 初始化线程在激活数据通道之前发 AT+QICSGP */
    cellular_set_apn(apn_cfg.apn, apn_cfg.user, apn_cfg.password);

    ret = sys_time_init();
    if(ret != 0)
    {
        LOG(ERR, "sys_time_init returned %d\n", ret);
    }

    ret = init_io();
    if(ret != 0)
    {
        LOG(ERR, "init_io failed (%d)\n", ret);
    }

    ret = init_ai();
    if(ret != 0)
    {
        LOG(ERR, "init_ai failed (%d)\n", ret);
    }

    ret = net_if_init();
    if(ret != 0)
    {
        LOG(ERR, "net_if_init failed (%d)\n", ret);
    }

    /* 默认网卡固定 e0，上行连接建立时由 net_egress 临时切换；要在所有创建 socket 的模块之前 */
    ret = net_egress_init();
    if(ret != 0)
    {
        LOG(ERR, "net_egress_init failed (%d)\n", ret);
    }

    ret = init_udp_bll();
    if(ret != 0)
    {
        LOG(ERR, "init_udp_bll failed (%d)\n", ret);
    }

    /* Modbus TCP 从站：要在 init_io、init_ai 之后，数据源要用硬件通道数 */
    ret = init_tcp_server_bll();
    if(ret != 0)
    {
        LOG(ERR, "init_tcp_server_bll failed (%d)\n", ret);
    }

    /* 串口业务线程：Modbus RTU 从站和上位机配置口，同样要在 init_io、init_ai 之后 */
    ret = init_serial_port_bll();
    if(ret != 0)
    {
        LOG(ERR, "init_serial_port_bll failed (%d)\n", ret);
    }

    /* NTP 校时：开机联网后校一次，会退出的短任务；要在 net_egress_init 之后 */
    ret = init_ntp_sync();
    if(ret != 0)
    {
        LOG(ERR, "init_ntp_sync failed (%d)\n", ret);
    }

    /* 串口 Modbus 主站：mode 为 MASTER_MODE 的业务口，要在 init_serial_port_bll 之后（端口已打开），
     * 同样要在空闲任务之前创建，让它先注册软件看门狗 */
    ret = init_mb_serial_master_bll();
    if(ret != 0)
    {
        LOG(ERR, "init_mb_serial_master_bll failed (%d)\n", ret);
    }

    /* MQTT 上云：配置里没有启用时直接返回 0，要在空闲任务之前创建，让它先注册软件看门狗 */
    ret = init_mqtt_bll();
    if(ret != 0)
    {
        LOG(ERR, "init_mqtt_bll failed (%d)\n", ret);
    }

    /*
     * 条件控制：按配置的规则自动控制 DO。第一版不启用（用户决定，代码保留）：
     * 把 ENABLE_CONDITION_CONTROL 改成 1 就会创建任务；要在空闲任务之前创建，让它先注册软件看门狗。
     */
#define ENABLE_CONDITION_CONTROL    0
#if ENABLE_CONDITION_CONTROL
    ret = init_condition_control();
    if(ret != 0)
    {
        LOG(ERR, "init_condition_control failed (%d)\n", ret);
    }
#endif

    /* Modbus TCP 主站：配置里没有启用时直接返回 0，同样要在空闲任务之前创建，让它先注册软件看门狗 */
    ret = init_mb_master_bll();
    if(ret != 0)
    {
        LOG(ERR, "init_mb_master_bll failed (%d)\n", ret);
    }

    /* 空闲任务：软件看门狗检查、喂硬件狗、运行灯、按键、定时重启。
     * 必须放在所有要上报的任务之后创建，它启动时会停掉开机时的定时喂狗 */
    ret = init_idle_bll();
    if(ret != 0)
    {
        LOG(ERR, "init_idle_bll failed (%d)\n", ret);
    }

    /* 其它模块（MQTT 等）随后分批迁移，在这里按顺序加入 */

    while(1)
    {
        delay_ms(1000);
    }
    return 0;
}
