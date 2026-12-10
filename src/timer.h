#ifndef TIMER_H
#define TIMER_H

void timer_init(unsigned int frequency);
void timer_exit(void);
unsigned char timer_tick_pending(void);

#endif
