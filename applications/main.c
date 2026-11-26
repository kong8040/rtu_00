
#include "sys/log.h"
#include "sys/delay_m.h"
#include "sys/sys_time.h"
#include "config/config.h"
#include "base/io.h"
#include "base/ai.h"
#include "net/net_if.h"
#include "bll/udp_bll.h"
#include "bll/tcp_server_bll.h"
#include "bll/serial_port_bll.h"
#include "board_gpio.h"

/* config.h 中声明，上位机读取版本时使用 */
char version[20] = "v1.00";
int version_code = 2544;

int main(void)
{
    int ret;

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

    /* 其它模块（空闲任务、MQTT 等）随后分批迁移，在这里按顺序加入 */

    while(1)
    {
        board_led_toggle(0);
        delay_ms(500);
    }
    return 0;
}
