#include <rtthread.h>

/* 自测命令总开关，rtconfig.h 的 ENABLE_SELF_TEST 为 0 时整个文件不编译 */
#if ENABLE_SELF_TEST
#include <string.h>

#include "sys/event.h"
#include "sys/delay_m.h"
#include "config/config.h"
#include "serial_port.h"

/*
 * 板上测试命令：serial_test [init|loop|port1|all]
 * loop 需要把 UART2 的 TX 和 RX 短接。
 */

static int inited;

static int check(const char *name, int ok)
{
    rt_kprintf("  %-40s %s\n", name, ok ? "PASS" : "FAIL");
    return ok;
}

static int test_init(void)
{
    int i, n;

    if(!inited)
    {
        for(i = 0; i < SERIAL_PORT_TOTAL; i++)
            init_event(SERIAL_RECV_EVENT_0 + i);
        n = init_serial_port();
        inited = 1;
    }
    else
    {
        n = serial_port_is_ready(0);
    }
    rt_kprintf("serial_num=%d ready=%d cfg_port_share_console=%d\n",
               option.serial_num, n, CFG_PORT_SHARE_CONSOLE);
    return check("business port 0 is ready", serial_port_is_ready(0));
}

static int test_loop(void)
{
    static uint8_t tx[300];
    const char *msg = "hello serial";
    int pass = 1, n, i;
    uint32_t drop;

    if(!serial_port_is_ready(0))
        return check("port 0 ready (run init first)", 0);

    /* 清掉可能的残留 */
    recv_event(SERIAL_RECV_EVENT_0, 10);
    serial_port_recv(0);

    serial_port_send(0, (const uint8_t *)msg, (uint16_t)strlen(msg));
    n = recv_event(SERIAL_RECV_EVENT_0, 500);
    pass &= check("normal frame: event arrives", n == 0);
    n = serial_port_recv(0);
    pass &= check("normal frame: length and content",
                  n == (int)strlen(msg) && memcmp(serial_port_mng[0].recv_buf, msg, n) == 0);

    for(i = 0; i < (int)sizeof(tx); i++) tx[i] = (uint8_t)i;
    drop = serial_port_mng[0].drop_cnt;
    serial_port_send(0, tx, sizeof(tx));
    recv_event(SERIAL_RECV_EVENT_0, 500);
    n = serial_port_recv(0);
    pass &= check("oversize frame: rejected", n < 0);
    pass &= check("oversize frame: drop counter +1", serial_port_mng[0].drop_cnt == drop + 1);

    serial_port_send(0, (const uint8_t *)msg, (uint16_t)strlen(msg));
    recv_event(SERIAL_RECV_EVENT_0, 500);
    n = serial_port_recv(0);
    pass &= check("normal frame again after drop", n == (int)strlen(msg));
    return pass;
}

static int test_port1(void)
{
    uint8_t b = 0;
    int pass = 1;

    pass &= check("reserved port 1 is not ready", !serial_port_is_ready(1));
    pass &= check("send on port 1 fails", serial_port_send(1, &b, 1) < 0);
    pass &= check("recv on port 1 fails", serial_port_recv(1) < 0);
    pass &= check("send on bad id fails", serial_port_send(9, &b, 1) < 0);
    return pass;
}

static int serial_test(int argc, char **argv)
{
    const char *cmd = argc > 1 ? argv[1] : "all";
    int pass = 1;

    if(strcmp(cmd, "init") == 0)
        pass = test_init();
    else if(strcmp(cmd, "loop") == 0)
        pass = test_loop();
    else if(strcmp(cmd, "port1") == 0)
        pass = test_port1();
    else if(strcmp(cmd, "all") == 0)
        pass = test_init() & test_loop() & test_port1();
    else
    {
        rt_kprintf("usage: serial_test [init|loop|port1|all]\n");
        return 0;
    }
    rt_kprintf("serial_test: %s\n", pass ? "ALL PASS" : "FAILED");
    return 0;
}
MSH_CMD_EXPORT(serial_test, serial port test);

#endif /* ENABLE_SELF_TEST */
