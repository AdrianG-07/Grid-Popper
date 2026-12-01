/* Grid-Popper: C reference for the assembly version.
 * Written with simple statements so each maps to a few instructions.
 * Hardware values were checked against MustyV-Playground.html.
 */
#include <stdint.h>

#define WIDTH      320      /* MustyV preset 320x240 */
#define HEIGHT     240
#define CELL       7        /* 6x6 tile + 1-pixel line; largest that fits */
#define N          32
#define TOTAL      1024
#define SIZE       (N * CELL + 1)
#define X0         ((WIDTH  - SIZE) / 2)
#define Y0         ((HEIGHT - SIZE) / 2)
#define KEY_ENTER  13
#define KEY_BACK   8        /* Backspace */
#define C_BLACK    0        /* tile */
#define C_WHITE    1        /* empty cell */
#define C_LINE     9        /* light gray grid line */

#ifndef FB                  /* a PC test can override these */
#define FB         ((volatile uint8_t  *)0x20000000)
#define PRESENT()  (*(volatile uint32_t *)0x21001008 = 1)
#define READ_KEY() (*(volatile uint32_t *)0x4000002c)   /* 0 if empty; consumes */
#define READ_HELD() (*(volatile uint32_t *)0x40000028)  /* 0 if no key is down */
#endif

int count = 0;              /* tiles filled, 0..1024; also the next tile */

/* leaf: fill a w x h rectangle at (x, y) */
void fill_rect(int x, int y, int w, int h, int color) {
    volatile uint8_t *row = FB + y * WIDTH + x;
    while (h > 0) {
        volatile uint8_t *p = row;
        int i = w;
        while (i > 0) { *p = color; p = p + 1; i = i - 1; }
        row = row + WIDTH;
        h = h - 1;
    }
}

/* non-leaf: white square, then 33 vertical and 33 horizontal lines */
void draw_grid(void) {
    fill_rect(X0, Y0, SIZE, SIZE, C_WHITE);
    int offset = 0;
    int i = 0;
    while (i <= N) {
        fill_rect(X0 + offset, Y0, 1, SIZE, C_LINE);
        fill_rect(X0, Y0 + offset, SIZE, 1, C_LINE);
        offset = offset + CELL;
        i = i + 1;
    }
    PRESENT();
}

/* non-leaf: paint the interior of tile n, right to left, top to bottom */
void fill_tile(int n, int color) {
    int row = n >> 5;
    int col = 31 - (n & 31);
    fill_rect(X0 + col * CELL + 1, Y0 + row * CELL + 1,
              CELL - 1, CELL - 1, color);
    PRESENT();
}

/* one Enter press. On a full grid it only clears: no tile is placed */
void on_enter(void) {
    if (count == TOTAL) {
        draw_grid();
        count = 0;
    } else {
        fill_tile(count, C_BLACK);
        count = count + 1;
    }
}

/* add-on: one Backspace press removes the last tile; does nothing when empty */
void on_backspace(void) {
    if (count > 0) {
        count = count - 1;
        fill_tile(count, C_WHITE);
    }
}

/* one press = one action: discard key repeats until the key is released */
void wait_release(void) {
    while (READ_HELD() != 0) READ_KEY();
    while (READ_KEY() != 0) { }     /* repeats queued before the release */
}

/* one pass of the main loop */
void poll_key(void) {
    int k = READ_KEY();
    if (k == 0) return;
    if (k == KEY_ENTER) on_enter();
    if (k == KEY_BACK)  on_backspace();
    wait_release();
}

#ifndef TEST
int main(void) {
    draw_grid();
    while (1) poll_key();
}
#endif
