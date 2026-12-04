/* Unit tests for reference/grid.c.
 *
 * grid.c is included directly. Its hardware macros (framebuffer, monitor size,
 * PRESENT, key buffer) are replaced with a fake machine, so the tests run on the
 * host with no emulator. Build and run with tests/run_tests.sh.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* ---- fake hardware ---------------------------------------------------- */
static uint8_t  fb[1024 * 1024];
static uint32_t hw_w = 160, hw_h = 120;
static int      presents = 0;
static uint32_t keys[256];
static int      nkeys = 0, kpos = 0;
static uint32_t held = 0;

static uint32_t hw_read_key(void) {
    if (kpos < nkeys) return keys[kpos++];
    held = 0;                       /* queue empty: the held key is released */
    return 0;
}
static uint32_t hw_read_held(void) { return held; }
static void hw_present(void) { presents++; }

#define FB         ((volatile uint8_t *)fb)
#define VGA_W()    (hw_w)
#define VGA_H()    (hw_h)
#define PRESENT()  hw_present()
#define READ_KEY() hw_read_key()
#define READ_HELD() hw_read_held()
#define TEST 1                      /* leaves main() out of grid.c */
#include "../../reference/grid.c"

/* ---- test harness ----------------------------------------------------- */
static int failures = 0;
static int test_failed = 0;

#define CHECK(cond, ...)                                              \
    do {                                                              \
        if (!(cond)) {                                                \
            failures++; test_failed = 1;                              \
            fprintf(stderr, "    line %d: ", __LINE__);               \
            fprintf(stderr, __VA_ARGS__);                             \
            fprintf(stderr, "\n");                                    \
        }                                                             \
    } while (0)

static void hw_reset(uint32_t w, uint32_t h) {
    memset(fb, 0, sizeof fb);
    hw_w = w; hw_h = h;
    presents = 0;
    nkeys = 0; kpos = 0; held = 0;
    setup_grid();
    count = 0;
}

static uint8_t px(int x, int y) { return fb[y * hw_w + x]; }

/* the 8x8 tile n, in reference order: row = n / N, col = N-1 - n % N */
static uint8_t tile_color(int n) {
    int row = n / N, col = (N - 1) - (n % N);
    return px(x0 + col * cell + cell / 2, y0 + row * cell + cell / 2);
}

/* true when the grid square matches: lines everywhere, and the first
 * `filled` tiles (in placement order) black, the rest white */
static int frame_matches(int filled) {
    int y, x;
    for (y = y0; y < y0 + size; y++) {
        for (x = x0; x < x0 + size; x++) {
            int lx = x - x0, ly = y - y0, want;
            if (lx % cell == 0 || ly % cell == 0) {
                want = C_LINE;
            } else {
                int n = (ly / cell) * N + (N - 1 - lx / cell);
                want = n < filled ? C_BLACK : C_WHITE;
            }
            if (px(x, y) != want) return 0;
        }
    }
    return 1;
}

static int count_black_in_grid(void) {
    int y, x, n = 0;
    for (y = y0; y < y0 + size; y++)
        for (x = x0; x < x0 + size; x++)
            if (px(x, y) == C_BLACK) n++;
    return n;
}

/* queue one key and run one pass of the main loop */
static void press(uint32_t code) {
    keys[0] = code; nkeys = 1; kpos = 0;
    poll_key();
}

/* ---- tests ------------------------------------------------------------ */
static void test_setup_layout_160x120(void) {
    hw_reset(160, 120);
    setup_grid();
    CHECK(cell == 14,  "cell = %d, want 14", cell);
    CHECK(size == 113, "size = %d, want 113", size);
    CHECK(x0 == 23,    "x0 = %d, want 23", x0);
    CHECK(y0 == 3,     "y0 = %d, want 3", y0);
    CHECK(scr_w == 160, "scr_w = %d, want 160", scr_w);
}

static void test_setup_layout_128x96(void) {
    hw_reset(128, 96);
    setup_grid();
    CHECK(cell == 11 && size == 89, "cell/size = %d/%d, want 11/89", cell, size);
    CHECK(x0 == 19 && y0 == 3, "origin = %d,%d, want 19,3", x0, y0);
}

static void test_setup_layout_320x240(void) {
    hw_reset(320, 240);
    setup_grid();
    CHECK(cell == 29 && size == 233, "cell/size = %d/%d, want 29/233", cell, size);
    CHECK(x0 == 43 && y0 == 3, "origin = %d,%d, want 43,3", x0, y0);
}

static void test_setup_always_fits_and_centers(void) {
    static const uint32_t dims[] = { 16, 32, 64, 96, 128, 160, 192, 320, 640 };
    unsigned i, j;
    for (i = 0; i < sizeof dims / sizeof dims[0]; i++) {
        for (j = 0; j < sizeof dims / sizeof dims[0]; j++) {
            uint32_t w = dims[i], h = dims[j];
            uint32_t m = w < h ? w : h;
            hw_reset(w, h);
            setup_grid();
            CHECK(size <= (int)m, "%ux%u: size %d exceeds %u", w, h, size, m);
            CHECK(x0 >= 0 && y0 >= 0, "%ux%u: negative origin", w, h);
            CHECK(x0 + size <= (int)w && y0 + size <= (int)h,
                  "%ux%u: grid runs off the screen", w, h);
            CHECK(cell >= 1, "%ux%u: cell %d", w, h, cell);
        }
    }
}

static void test_draw_grid_draws_lines_and_empty_cells(void) {
    hw_reset(160, 120);
    setup_grid();
    presents = 0;
    draw_grid();
    CHECK(presents == 1, "draw_grid presented %d times, want 1", presents);
    CHECK(frame_matches(0), "empty grid pixels do not match the layout");
    CHECK(px(x0, y0) == C_LINE, "top-left corner is not a grid line");
    CHECK(px(x0 + size - 1, y0 + size - 1) == C_LINE,
          "bottom-right corner is not a grid line");
}

static void test_draw_grid_clears_outside_grid_square_untouched(void) {
    hw_reset(160, 120);
    setup_grid();
    draw_grid();
    CHECK(px(0, 0) == 0 && px(159, 119) == 0,
          "pixels outside the grid were touched");
}

static void test_fill_tile_maps_right_to_left_top_to_bottom(void) {
    int n;
    for (n = 0; n < TOTAL; n++) {
        int m;
        hw_reset(160, 120);
        setup_grid();
        draw_grid();
        fill_tile(n, C_BLACK);
        for (m = 0; m < TOTAL; m++) {
            uint8_t want = (m == n) ? C_BLACK : C_WHITE;
            CHECK(tile_color(m) == want, "after fill_tile(%d): tile %d is %d",
                  n, m, tile_color(m));
            if (tile_color(m) != want) break;
        }
    }
    /* spot checks from the spec */
    hw_reset(160, 120); setup_grid(); draw_grid();
    fill_tile(0, C_BLACK);
    CHECK(px(x0 + 7 * cell + cell / 2, y0 + cell / 2) == C_BLACK,
          "tile 0 is not the top-right cell");
    hw_reset(160, 120); setup_grid(); draw_grid();
    fill_tile(63, C_BLACK);
    CHECK(px(x0 + cell / 2, y0 + 7 * cell + cell / 2) == C_BLACK,
          "tile 63 is not the bottom-left cell");
}

static void test_fill_tile_covers_interior_only(void) {
    hw_reset(160, 120);
    setup_grid();
    draw_grid();
    fill_tile(10, C_BLACK);
    CHECK(count_black_in_grid() == (cell - 1) * (cell - 1),
          "black pixels = %d, want %d", count_black_in_grid(), (cell - 1) * (cell - 1));
    CHECK(frame_matches(0) == 0, "tile was painted over a grid line");
}

static void test_enter_fills_tiles_in_order(void) {
    int k;
    hw_reset(160, 120);
    setup_grid();
    draw_grid();
    for (k = 1; k <= TOTAL; k++) {
        on_enter();
        CHECK(count == k, "after %d enters count = %d", k, count);
        CHECK(frame_matches(k), "after %d enters the frame is wrong", k);
        if (count != k) break;
    }
}

static void test_enter_on_full_grid_clears_without_placing_tile(void) {
    int before;
    hw_reset(160, 120);
    setup_grid();
    draw_grid();
    for (before = 0; before < TOTAL; before++) on_enter();
    before = presents;
    on_enter();
    CHECK(count == 0, "count = %d after clear, want 0", count);
    CHECK(frame_matches(0), "grid not blank after clear");
    CHECK(presents > before, "clear did not present the frame");
    on_enter();
    CHECK(count == 1 && frame_matches(1),
          "first Enter after clear should fill the top-right tile");
}

static void test_backspace_removes_last_tile(void) {
    int before;
    hw_reset(160, 120);
    setup_grid();
    draw_grid();
    on_enter(); on_enter(); on_enter();
    on_backspace();
    CHECK(count == 2, "count = %d after backspace, want 2", count);
    CHECK(frame_matches(2), "tile 2 was not erased");
    CHECK(tile_color(2) == C_WHITE, "tile 2 is not white");

    on_backspace(); on_backspace();
    CHECK(count == 0 && frame_matches(0), "grid not empty after removing all tiles");

    before = presents;
    on_backspace();
    CHECK(count == 0, "backspace on empty grid changed count to %d", count);
    CHECK(presents == before, "backspace on empty grid presented a frame");
}

static void test_enter_after_backspace_reuses_tile(void) {
    hw_reset(160, 120);
    setup_grid();
    draw_grid();
    on_enter(); on_enter();
    on_backspace();
    on_enter();
    CHECK(count == 2 && frame_matches(2), "Enter did not refill the removed tile");
}

static void test_backspace_on_blank_after_clear_does_nothing(void) {
    int i;
    hw_reset(160, 120);
    setup_grid();
    draw_grid();
    for (i = 0; i < TOTAL; i++) on_enter();
    on_enter();                      /* clear */
    on_backspace();
    CHECK(count == 0 && frame_matches(0), "backspace after clear changed the grid");
}

static void test_poll_with_no_key_does_nothing(void) {
    int before;
    hw_reset(160, 120);
    setup_grid();
    draw_grid();
    before = presents;
    poll_key();
    CHECK(count == 0 && presents == before, "poll with empty buffer changed state");
}

static void test_poll_enter_fills_one_tile(void) {
    hw_reset(160, 120);
    setup_grid();
    draw_grid();
    press(KEY_ENTER);
    CHECK(count == 1 && frame_matches(1), "Enter key did not fill one tile");
}

static void test_poll_backspace_key_removes_tile(void) {
    hw_reset(160, 120);
    setup_grid();
    draw_grid();
    press(KEY_ENTER);
    press(KEY_ENTER);
    press(KEY_BACK);
    CHECK(count == 1 && frame_matches(1), "Backspace key did not remove one tile");
}

static void test_poll_other_key_is_ignored(void) {
    hw_reset(160, 120);
    setup_grid();
    draw_grid();
    press('a');
    CHECK(count == 0 && frame_matches(0), "a non-action key changed the grid");
    CHECK(kpos == 1, "the non-action key was not consumed");
}

static void test_held_key_repeats_count_as_one_press(void) {
    hw_reset(160, 120);
    setup_grid();
    draw_grid();
    /* Enter is held: the buffer holds its auto-repeats */
    keys[0] = KEY_ENTER; keys[1] = KEY_ENTER; keys[2] = KEY_ENTER;
    nkeys = 3; kpos = 0; held = KEY_ENTER;
    poll_key();
    CHECK(count == 1, "held Enter with repeats placed %d tiles, want 1", count);
    CHECK(kpos == 3, "repeats were not drained (consumed %d)", kpos);
}

static void test_queued_repeats_after_release_are_drained(void) {
    hw_reset(160, 120);
    setup_grid();
    draw_grid();
    keys[0] = KEY_ENTER; keys[1] = KEY_ENTER; keys[2] = KEY_ENTER;
    nkeys = 3; kpos = 0; held = 0;
    poll_key();
    CHECK(count == 1, "placed %d tiles, want 1", count);
    CHECK(kpos == 3, "queued repeats were left in the buffer");
}

static void test_full_grid_at_320x240(void) {
    int i;
    hw_reset(320, 240);
    setup_grid();
    draw_grid();
    for (i = 0; i < TOTAL; i++) on_enter();
    CHECK(frame_matches(TOTAL), "full 320x240 grid is wrong");
    CHECK(count_black_in_grid() == TOTAL * (cell - 1) * (cell - 1),
          "full grid black pixels = %d", count_black_in_grid());
}

static void test_random_key_sequence_matches_model(void) {
    /* model: count only, as the spec says. Enter clears a full grid;
     * Backspace does nothing when empty. */
    uint32_t seed = 12345;
    int model = 0, step;
    hw_reset(160, 120);
    setup_grid();
    draw_grid();
    for (step = 0; step < 3000; step++) {
        uint32_t r;
        uint32_t code;
        seed = seed * 1103515245u + 12345u;
        r = (seed >> 16) % 10;
        code = r < 6 ? KEY_ENTER : (r < 9 ? KEY_BACK : 'x');
        if (code == KEY_ENTER)     model = (model == TOTAL) ? 0 : model + 1;
        else if (code == KEY_BACK) { if (model > 0) model--; }
        press(code);
        CHECK(count == model, "step %d: count %d, model %d", step, count, model);
        if (count != model) return;
        if (!frame_matches(model)) {
            CHECK(0, "step %d: frame does not match model %d", step, model);
            return;
        }
    }
}

/* ---- runner ----------------------------------------------------------- */
typedef void (*test_fn)(void);
static const struct { const char *name; test_fn fn; } tests[] = {
    { "setup: layout at 160x120",               test_setup_layout_160x120 },
    { "setup: layout at 128x96",                test_setup_layout_128x96 },
    { "setup: layout at 320x240",               test_setup_layout_320x240 },
    { "setup: grid always fits and is centred", test_setup_always_fits_and_centers },
    { "draw_grid: lines and empty cells",       test_draw_grid_draws_lines_and_empty_cells },
    { "draw_grid: leaves outside pixels alone", test_draw_grid_clears_outside_grid_square_untouched },
    { "fill_tile: right-to-left, top-to-bottom", test_fill_tile_maps_right_to_left_top_to_bottom },
    { "fill_tile: interior only",               test_fill_tile_covers_interior_only },
    { "on_enter: fills 64 tiles in order",      test_enter_fills_tiles_in_order },
    { "on_enter: full grid clears, no tile",    test_enter_on_full_grid_clears_without_placing_tile },
    { "on_backspace: removes last tile",        test_backspace_removes_last_tile },
    { "on_enter: refills after backspace",      test_enter_after_backspace_reuses_tile },
    { "on_backspace: blank grid after clear",   test_backspace_on_blank_after_clear_does_nothing },
    { "poll_key: no key",                       test_poll_with_no_key_does_nothing },
    { "poll_key: Enter",                        test_poll_enter_fills_one_tile },
    { "poll_key: Backspace",                    test_poll_backspace_key_removes_tile },
    { "poll_key: other key ignored",            test_poll_other_key_is_ignored },
    { "poll_key: held key counts once",         test_held_key_repeats_count_as_one_press },
    { "poll_key: queued repeats drained",       test_queued_repeats_after_release_are_drained },
    { "full grid at 320x240",                   test_full_grid_at_320x240 },
    { "random key sequence matches model",      test_random_key_sequence_matches_model },
};

int main(void) {
    size_t i, n = sizeof tests / sizeof tests[0];
    int failed_tests = 0;
    for (i = 0; i < n; i++) {
        int before = failures;
        test_failed = 0;
        tests[i].fn();
        if (failures == before) {
            printf("PASS  %s\n", tests[i].name);
        } else {
            printf("FAIL  %s\n", tests[i].name);
            failed_tests++;
        }
    }
    printf("\n%zu tests, %d failed\n", n, failed_tests);
    return failed_tests ? 1 : 0;
}
