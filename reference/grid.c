/* Grid-Popper: C reference for the assembly version.
 * Written with simple statements so each maps to a few instructions.
 * Hardware values were checked against MustyV-Playground.html.
 * The monitor size is read at startup, so no resolution setting is needed.
 */
#include <stdint.h>

#define N          8        /* cells per side */
#define TOTAL      64       /* N * N */
#define KEY_ENTER  13
#define KEY_BACK   8        /* Backspace */
#define C_BLACK    0        /* tile */
#define C_WHITE    1        /* empty cell */
#define C_LINE     9        /* light gray grid line */

#ifndef FB                  /* a PC test can override these */
#define FB         ((volatile uint8_t  *)0x20000000)
#define VGA_W()    (*(volatile uint32_t *)0x21001000)   /* monitor width, read only */
#define VGA_H()    (*(volatile uint32_t *)0x21001004)   /* monitor height, read only */
#define PRESENT()  (*(volatile uint32_t *)0x21001008 = 1)
#define READ_KEY() (*(volatile uint32_t *)0x4000002c)   /* 0 if empty; consumes */
#define READ_HELD() (*(volatile uint32_t *)0x40000028)  /* 0 if no key is down */
#endif

int count = 0;              /* tiles filled, 0..TOTAL; also the next tile */
int scr_w = 0;              /* monitor width = row stride */
int cell = 0;               /* pixels per cell: tile + 1-pixel line */
int size = 0;               /* grid square side = N * cell + 1 */
int x0 = 0;                 /* grid left edge, centered */
int y0 = 0;                 /* grid top edge, centered */

/* once at startup: fit the grid to the monitor and center it */
void setup_grid(void) {
    int w = VGA_W();
    int h = VGA_H();
    int m = w < h ? w : h;
    scr_w = w;
    cell = (m - 1) / N;     /* largest cell that fits */
    size = N * cell + 1;
    x0 = (w - size) / 2;
    y0 = (h - size) / 2;
}

/* leaf: fill a w x h rectangle at (x, y) */
void fill_rect(int x, int y, int w, int h, int color) {
    volatile uint8_t *row = FB + y * scr_w + x;
    while (h > 0) {
        volatile uint8_t *p = row;
        int i = w;
        while (i > 0) { *p = color; p = p + 1; i = i - 1; }
        row = row + scr_w;
        h = h - 1;
    }
}

/* non-leaf: white square, then N+1 vertical and N+1 horizontal lines */
void draw_grid(void) {
    fill_rect(x0, y0, size, size, C_WHITE);
    int offset = 0;
    int i = 0;
    while (i <= N) {
        fill_rect(x0 + offset, y0, 1, size, C_LINE);
        fill_rect(x0, y0 + offset, size, 1, C_LINE);
        offset = offset + cell;
        i = i + 1;
    }
    PRESENT();
}

/* non-leaf: paint the interior of tile n, right to left, top to bottom */
void fill_tile(int n, int color) {
    int row = n / N;
    int col = (N - 1) - (n % N);
    fill_rect(x0 + col * cell + 1, y0 + row * cell + 1,
              cell - 1, cell - 1, color);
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
    setup_grid();
    draw_grid();
    while (1) poll_key();
}
#endif
