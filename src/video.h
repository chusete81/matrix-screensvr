#ifndef VIDEO_H
#define VIDEO_H

void video_init(void);
void video_shutdown(void);
void video_clear(void);
void video_put(unsigned char column, unsigned char row,
               unsigned char symbol, unsigned char attribute);

#endif
