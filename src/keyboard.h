#ifndef KEYBOARD_H
#define KEYBOARD_H

void keyboard_init(void);
void keyboard_exit(void);
void keyboard_clear(void);
unsigned char keyboard_key_pending(void);
unsigned char keyboard_read_key(void);

#endif
