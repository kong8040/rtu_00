
#include <stdint.h>
#include <time.h>

#include "sys/log.h"
#include "sys/delay_m.h"
#include "sys/task.h"
#include "sys/sys_tick.h"
#include "sys/sys_time.h"
#include "sys/sys_reset.h"
#include "config/config.h"
#include "config/config_store.h"
#include "base/indicator.h"
#include "base/soft_wdg.h"
#include "base/power.h"
#include "board_gpio.h"
#include "board_wdt.h"
#include "idle_bll.h"

#define IDLE_TASK_STACK         1536    /* LOG 本身约占 500 字节，1024 实测用到 72% */
#define IDLE_TASK_PRIORITY      25      /* 比业务任务低：业务任务把它饿住，硬件狗就会复位 */
#define IDLE_LOOP_MS            250     /* 一圈的时间，也是喂硬件狗的周期 */
#define LED_TOGGLE_LOOPS        2       /* 每 2 圈（500ms）翻转一次运行灯，1Hz 闪烁 */
#define KEY_HOLD_LOOPS          20      /* 连续按住 20 圈（约 5 秒）才算长按 */
#define RESTART_GUARD_MS        60000   /* 开机 60 秒内不做定时重启，避免重启循环 */
#define RESET_DELAY_MS          200     /* 日志、应答发出去需要的时间，复位前等一下 */

static int key_hold_loops;      /* 连续按住的圈数 */
static int key_armed;           /* 已按满 5 秒，等松手 */

/* 扫描按键。要求连续按住，中途松开就清零；按满 5 秒后运行灯常亮，松手时返回 1 */
static int scan_key(void)
{
    int fire;

    if(board_key_pressed())
    {
        if(key_hold_loops < KEY_HOLD_LOOPS)
        {
            key_hold_loops++;
        }
        if(key_hold_loops >= KEY_HOLD_LOOPS)
        {
            key_armed = 1;
        }
        return 0;
    }
    fire = key_armed;
    key_hold_loops = 0;
    key_armed = 0;
    return fire;
}

/* 恢复默认配置。保存成功才重启，失败只记日志；恢复默认只写入存储，必须重启才会生效 */
static void restore_default(void)
{
    int ret;

    /* 写 Flash 要一段时间，先喂一次硬件狗 */
    board_wdt_feed();
    ret = config_restore_default();
    if(ret != CFG_STORE_OK)
    {
        LOG(ERR, "restore default failed (%d), not restart\n", ret);
        return;
    }
    LOG(INFO, "key held 5s, config restored to default, restart\n");
    delay_ms(RESET_DELAY_MS);
    sys_reset();
}

/* 定时重启：开关打开、时间已设置、开机满 60 秒，并且正好是设定的时分秒 */
static void check_timed_restart(void)
{
    struct tm t;

    if(!system_cfg.enable_restart)
    {
        return;
    }
    if(sys_tick_ms() < RESTART_GUARD_MS)
    {
        return;
    }
    /* 时间还没有设置过时不触发 */
    if(sys_time_get(&t) != SYS_TIME_OK)
    {
        return;
    }
    if(t.tm_hour == system_cfg.restart_hour && t.tm_min == system_cfg.restart_minute &&
       t.tm_sec == system_cfg.restart_second)
    {
        LOG(INFO, "timed restart at %02d:%02d:%02d\n", t.tm_hour, t.tm_min, t.tm_sec);
        delay_ms(RESET_DELAY_MS);
        sys_reset();
    }
}

static void idle_task(void *arg)
{
    const char *name = NULL;
    int loops = 0, led_on = 0;

    (void)arg;
    /* 任务已经跑起来了，由应用接管硬件狗：先停掉开机时的定时喂狗，马上自己喂一次 */
    board_wdt_stop();
    board_wdt_feed();

    while(1)
    {
        /* 软件狗有任务超时就复位，不再喂硬件狗；全部正常才喂 */
        if(soft_wdg_check(&name))
        {
            LOG(ERR, "task %s not responding, reset\n", name);
            delay_ms(RESET_DELAY_MS);
            sys_reset();
        }
        else
        {
            board_wdt_feed();
        }

        if(scan_key())
        {
            restore_default();
        }

        if(key_armed)
        {
            indicator_run(1);
        }
        else if(++loops >= LED_TOGGLE_LOOPS)
        {
            loops = 0;
            led_on = !led_on;
            indicator_run(led_on);
        }

        power_poll();
        check_timed_restart();
        delay_ms(IDLE_LOOP_MS);
    }
}

int init_idle_bll(void)
{
    return task_create("idle_bll", idle_task, NULL, IDLE_TASK_STACK, IDLE_TASK_PRIORITY);
}
