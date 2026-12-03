#include <rtthread.h>
#include <stdint.h>

#include "task.h"
#include "log.h"

#define TASK_TIME_SLICE     10

/*
 * 任务栈区：放在 CCM（link.sct 里把 task.o 的 ZI 指到 RW_IRAM2），用一个独立的小内存堆管理。
 * CCM 只有 CPU 能访问，DMA 访问不到，所以只放任务栈和线程控制块，不放任何会交给 DMA 的缓冲。
 * 栈区不够时回退到主堆（rt_thread_create），任务照常创建。
 */
#define CCM_STACK_ARENA_SIZE    (24 * 1024)

static uint8_t ccm_arena[CCM_STACK_ARENA_SIZE] __attribute__((aligned(8)));
static rt_smem_t ccm_heap = RT_NULL;

/* 首次使用时初始化栈区；任务都是开机时从 main 依次创建，临界区只是保险 */
static rt_smem_t ccm_heap_get(void)
{
    if(ccm_heap == RT_NULL)
    {
        rt_enter_critical();
        if(ccm_heap == RT_NULL)
        {
            ccm_heap = rt_smem_init("ccm", ccm_arena, sizeof(ccm_arena));
        }
        rt_exit_critical();
    }
    return ccm_heap;
}

/* 在 CCM 栈区里建线程：线程控制块和栈都从栈区分配。成功返回 0，失败返回负数 */
static int task_create_ccm(const char *name, void (*entry)(void *), void *arg,
                           uint32_t stack_size, uint8_t priority)
{
    rt_smem_t heap;
    struct rt_thread *thread;
    void *stack;

    heap = ccm_heap_get();
    if(heap == RT_NULL)
    {
        return -1;
    }
    thread = (struct rt_thread *)rt_smem_alloc(heap, sizeof(struct rt_thread));
    if(thread == RT_NULL)
    {
        return -2;
    }
    stack = rt_smem_alloc(heap, stack_size);
    if(stack == RT_NULL)
    {
        rt_smem_free(thread);
        return -2;
    }
    if(rt_thread_init(thread, name, entry, arg, stack, stack_size, priority, TASK_TIME_SLICE) != RT_EOK)
    {
        rt_smem_free(stack);
        rt_smem_free(thread);
        return -3;
    }
    if(rt_thread_startup(thread) != RT_EOK)
    {
        rt_thread_detach(thread);
        rt_smem_free(stack);
        rt_smem_free(thread);
        return -4;
    }
    return 0;
}

int task_create(const char *name, void (*entry)(void *), void *arg,
                uint32_t stack_size, uint8_t priority)
{
    if(name == NULL || entry == NULL)
    {
        return -1;
    }

    /* 优先放 CCM；这些任务都是一直运行的，不会退出，所以栈区不做回收 */
    if(task_create_ccm(name, entry, arg, stack_size, priority) == 0)
    {
        return 0;
    }
    LOG(INFO, "task %s: CCM stack arena unavailable, fall back to heap\n", name);

    return task_create_temp(name, entry, arg, stack_size, priority);
}

int task_create_temp(const char *name, void (*entry)(void *), void *arg,
                     uint32_t stack_size, uint8_t priority)
{
    rt_thread_t tid;

    if(name == NULL || entry == NULL)
    {
        return -1;
    }
    tid = rt_thread_create(name, entry, arg, stack_size, priority, TASK_TIME_SLICE);
    if(tid == RT_NULL)
    {
        return -2;
    }
    if(rt_thread_startup(tid) != RT_EOK)
    {
        rt_thread_delete(tid);
        return -3;
    }
    return 0;
}

/* 查看 CCM 栈区用量 */
static int ccm_info(int argc, char **argv)
{
    rt_smem_t heap = ccm_heap_get();

    (void)argc;
    (void)argv;
    if(heap == RT_NULL)
    {
        rt_kprintf("ccm stack arena init failed\n");
        return -1;
    }
    rt_kprintf("ccm arena: addr 0x%08x total %u used %u maximum %u\n",
               (unsigned int)(uintptr_t)ccm_arena, (unsigned int)heap->total,
               (unsigned int)heap->used, (unsigned int)heap->max);
    return 0;
}
MSH_CMD_EXPORT(ccm_info, show CCM task stack arena usage);
