// Backlight chip KTZ8864B of the Galaxy M23 on two GPIO pins (19 = SDA, 20 = SCL), I2C address 0x11. No Windows calls: test.c runs it on the PC.
#pragma once
enum { SDA, SCL };
typedef struct
{
    void *c; void (*low) (void *c, int pin, int low); int (*get) (void *c, int pin); void (*half) (void *c);        // low = 1 pulls the line down, 0 lets it go
    int level, first, off;      // wanted brightness 1-1555, the one found at the start, screen switched off
} bl_t;
#define BL_MAX 1555             // Samsung's own maximum
#define BL_MIN 40
int bl_open (bl_t *b);          // reads only; 0 = this is the lit backlight chip
int bl_show (bl_t *b);          // sends level and off to the chip and checks them
int bl_level (int percent);     // 1-100, evenly spaced for the eye
int bl_percent (int level);
