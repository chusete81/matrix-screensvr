#ifndef DROPS_H
#define DROPS_H

void drops_init(void);
void drops_reset_settings(void);
void drops_adjust_density(int delta);
void drops_cycle_color(void);
void drops_toggle_rain(void);
void drops_request_quit(void);
int drops_is_empty(void);
void drops_draw(void);
void drops_update(void);

#endif
