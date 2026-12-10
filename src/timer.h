#ifndef TIMER_H
#define TIMER_H

void timer_start(int frequency);
void timer_set_hz(int frequency);
int timer_tick_pending(void);
void timer_stop(void);

#endif
