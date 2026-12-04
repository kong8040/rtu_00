#include <rtthread.h>
#include <at.h>

#include "cellular.h"

/*
 * 4G 模块信息缓存：型号、信号强度、注网状态。
 * 后台线程每 10 秒用 AT 命令刷新一次，设备状态页只读缓存，不会阻塞。
 * AT 客户端要等 at_device 注册完才存在，线程循环重试即可。
 */

#define CELLULAR_AT_CLIENT      "uart4"
#define REFRESH_PERIOD_MS       10000
#define CMD_TIMEOUT_MS          3000

static char cell_model[24];
static int cell_csq = 99;       /* 0~31，99 未知 */
static int cell_reg = 0xFF;     /* 1 已注册，5 漫游，2 搜网，3 拒绝，0 未注册 */

void cellular_module_info(char *model, uint16_t size, int *csq, int *reg)
{
    if(model != RT_NULL && size > 0)
    {
        rt_strncpy(model, cell_model, size - 1);
        model[size - 1] = '\0';
    }
    if(csq != RT_NULL)
    {
        *csq = cell_csq;
    }
    if(reg != RT_NULL)
    {
        *reg = cell_reg;
    }
}

static void read_model(at_client_t client)
{
    at_response_t resp;
    const char *line;
    rt_size_t n, i, cnt;

    resp = at_create_resp(128, 0, rt_tick_from_millisecond(CMD_TIMEOUT_MS));
    if(resp == RT_NULL)
    {
        return;
    }
    if(at_obj_exec_cmd(client, resp, "AT+CGMM") == RT_EOK)
    {
        /* 逐行找第一行非空、不是命令回显和 OK 的内容（模块型号） */
        cnt = resp->line_counts;
        for(i = 0; i < cnt; i++)
        {
            line = at_resp_get_line(resp, i + 1);
            if(line == RT_NULL)
            {
                continue;
            }
            n = rt_strlen(line);
            while(n > 0 && (line[n - 1] == '\r' || line[n - 1] == '\n' || line[n - 1] == ' '))
            {
                n--;
            }
            if(n == 0)
            {
                continue;
            }
            if(n >= 3 && line[0] == 'A' && line[1] == 'T' && line[2] == '+')
            {
                continue;
            }
            if(n == 2 && line[0] == 'O' && line[1] == 'K')
            {
                continue;
            }
            if(n > sizeof(cell_model) - 1)
            {
                n = sizeof(cell_model) - 1;
            }
            rt_memcpy(cell_model, line, n);
            cell_model[n] = '\0';
            break;
        }
    }
    at_delete_resp(resp);
}

static void read_csq(at_client_t client)
{
    at_response_t resp;
    int v;

    resp = at_create_resp(128, 0, rt_tick_from_millisecond(CMD_TIMEOUT_MS));
    if(resp == RT_NULL)
    {
        return;
    }
    if(at_obj_exec_cmd(client, resp, "AT+CSQ") == RT_EOK &&
       at_resp_parse_line_args_by_kw(resp, "+CSQ:", "+CSQ: %d,", &v) > 0)
    {
        cell_csq = v;
    }
    at_delete_resp(resp);
}

static void read_reg(at_client_t client)
{
    at_response_t resp;
    int v;

    resp = at_create_resp(128, 0, rt_tick_from_millisecond(CMD_TIMEOUT_MS));
    if(resp == RT_NULL)
    {
        return;
    }
    if(at_obj_exec_cmd(client, resp, "AT+CEREG?") == RT_EOK)
    {
        if(at_resp_parse_line_args_by_kw(resp, "+CEREG:", "+CEREG: %*d,%d", &v) > 0)
        {
            cell_reg = v;
        }
        else if(at_resp_parse_line_args_by_kw(resp, "+CEREG:", "+CEREG: %d", &v) > 0)
        {
            cell_reg = v;
        }
    }
    at_delete_resp(resp);
}

static void cellular_info_thread(void *arg)
{
    at_client_t client;

    (void)arg;
    for(;;)
    {
        client = at_client_get(CELLULAR_AT_CLIENT);
        if(client != RT_NULL)
        {
            if(cell_model[0] == '\0')
            {
                read_model(client);
            }
            read_csq(client);
            read_reg(client);
        }
        rt_thread_mdelay(REFRESH_PERIOD_MS);
    }
}

static int cellular_info_init(void)
{
    rt_thread_t t = rt_thread_create("cellinfo", cellular_info_thread, RT_NULL, 1024, 20, 10);

    if(t == RT_NULL)
    {
        rt_kprintf("cellular: create info thread failed\n");
        return -1;
    }
    rt_thread_startup(t);
    return 0;
}
INIT_APP_EXPORT(cellular_info_init);
