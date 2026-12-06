/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Lightweight frame statistics in launch.log, for on-device tuning:
 * one line every 10 s with the tick rate (target 50/s) and tick cost. */
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <time.h>

static unsigned long long usec(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (unsigned long long)t.tv_sec*1000000ull+(unsigned long long)t.tv_nsec/1000;
}
static unsigned long long window_at, begun, total, worst;
static unsigned ticks, late;

void q2_perf_begin(void)
{
    begun=usec();
    if (!window_at) window_at=begun;
}
void q2_perf_end(void)
{
    unsigned long long now=usec(), spent=now-begun;
    total+=spent; ticks++;
    if (spent>worst) worst=spent;
    if (spent>20000) late++;
    if (now-window_at>=10000000ull) {
        double secs=(double)(now-window_at)/1e6;
        fprintf(stderr,"q2 perf: %.1f ticks/s, tick avg %.2f ms max %.2f ms, %u over 20 ms\n",
                ticks/secs,ticks?total/1000.0/ticks:0.0,worst/1000.0,late);
        window_at=now; total=worst=0; ticks=late=0;
    }
}
