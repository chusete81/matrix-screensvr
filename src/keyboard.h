#ifndef KEYBOARD_H
#define KEYBOARD_H

void keyboard_init(void);
void keyboard_exit(void);
void keyboard_clear(void);
int keyboard_has_key(void);
unsigned int keyboard_read_key(void);

#endif
