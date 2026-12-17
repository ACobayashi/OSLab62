// lab6 Challenge 1 2410933 马禹翔：仅 BENCH=1 编译对照实验。
#ifndef __SCHED_BENCH_H__
#define __SCHED_BENCH_H__
#include <proc.h>
bool bench_hold(struct proc_struct *proc);
void bench_tick(struct proc_struct *proc);
void bench_dispatch(struct proc_struct *proc);
int bench_main(void);
#endif
