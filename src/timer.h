#ifndef TIMER_H
#define TIMER_H

void timer_start(int frequency);
void timer_set_hz(int frequency);
void timer_adjust_hz(int delta);
int timer_tick_pending(void);
int timer_color_cycle_pending(void);
void timer_reset_color_cycle(void);
void timer_stop(void);

#endif
