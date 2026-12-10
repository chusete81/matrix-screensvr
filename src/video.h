#ifndef VIDEO_H
#define VIDEO_H

void video_init(void);
void video_exit(void);
void video_clear(void);
void video_putc(unsigned char column, unsigned char row,
                unsigned char symbol, unsigned char attribute);

#endif
