
#include <string.h>

#include "pulse.h"

void pulse_init(pulse_t *p, int level)
{
    memset(p, 0, sizeof(pulse_t));
    p->stable = level ? 1 : 0;
    p->cand = p->stable;
}

int pulse_step(pulse_t *p, int level, uint32_t now_ms, uint32_t debounce_ms, int count_level)
{
    level = level ? 1 : 0;

    /* 回到已确认的电平，说明刚才的变化只是毛刺 */
    if(level == p->stable)
    {
        p->cand = p->stable;
        return 0;
    }
    if(p->cand != level)
    {
        p->cand = (uint8_t)level;
        p->t0 = now_ms;
    }
    if((uint32_t)(now_ms - p->t0) >= debounce_ms)
    {
        p->stable = (uint8_t)level;
        if(level == (count_level ? 1 : 0))
        {
            p->count++;
            return 1;
        }
    }
    return 0;
}
