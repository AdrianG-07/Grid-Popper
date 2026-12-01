# Grid-Popper
# Enter fills the next square black, right to left, top to bottom.
# Enter on a full grid clears it. Backspace removes the last tile.
#
# Set the MustyV resolution to 320 x 240 before running.
# Follows reference/grid.c, function for function.

# ---- Screen and grid sizes (.equ takes plain numbers only) ----
.equ W, 320                 # screen width
.equ H, 240                 # screen height
.equ CELL, 7                # 6x6 tile + 1-pixel line
.equ N, 32                  # cells per side
.equ TOTAL, 1024            # N * N
.equ SIZE, 225              # N * CELL + 1
.equ X0, 47                 # (W - SIZE) / 2
.equ Y0, 7                  # (H - SIZE) / 2

# ---- Hardware ----
.equ FB, 0x20000000         # framebuffer, 1 byte per pixel
.equ PRESENT, 0x21001008    # any write shows the frame
.equ HELD, 0x40000028       # key held now, 0 if none
.equ KEYS, 0x4000002c       # next buffered key, 0 if empty; read consumes

# ---- Keys and colors (default palette) ----
.equ KEY_ENTER, 13
.equ KEY_BACK, 8
.equ C_BLACK, 0
.equ C_WHITE, 1
.equ C_LINE, 9

.data
count: .word 0              # tiles filled, 0..1024; also the next tile

.text
# ---------------------------------------------------------------
# main: draw the empty grid, then poll the keyboard forever
# ---------------------------------------------------------------
main:
    call draw_grid
main_loop:
    call poll_key
    j    main_loop

# ---------------------------------------------------------------
# fill_rect(a0=x, a1=y, a2=w, a3=h, a4=color)   leaf
# t0 = row start, t1 = pixel pointer, t2 = pixels left in row
# ---------------------------------------------------------------
fill_rect:
    li   t0, W
    mul  t0, a1, t0         # y * W
    add  t0, t0, a0         # + x
    li   t1, FB
    add  t0, t0, t1         # row = FB + y*W + x
fr_row:
    blez a3, fr_done
    mv   t1, t0             # p = row
    mv   t2, a2             # i = w
fr_pixel:
    blez t2, fr_next
    sb   a4, 0(t1)
    addi t1, t1, 1
    addi t2, t2, -1
    j    fr_pixel
fr_next:
    addi t0, t0, W          # next row
    addi a3, a3, -1
    j    fr_row
fr_done:
    ret

# ---------------------------------------------------------------
# draw_grid()   white square, then 33 vertical + 33 horizontal lines
# s0 = offset of this line, s1 = line number (0..N)
# ---------------------------------------------------------------
draw_grid:
    addi sp, sp, -16
    sw   ra, 12(sp)
    sw   s0, 8(sp)
    sw   s1, 4(sp)

    li   a0, X0             # fill_rect(X0, Y0, SIZE, SIZE, white)
    li   a1, Y0
    li   a2, SIZE
    li   a3, SIZE
    li   a4, C_WHITE
    call fill_rect

    li   s0, 0
    li   s1, 0
dg_loop:
    li   t0, N
    bgt  s1, t0, dg_done    # while (i <= N)

    addi a0, s0, X0         # vertical line
    li   a1, Y0
    li   a2, 1
    li   a3, SIZE
    li   a4, C_LINE
    call fill_rect

    li   a0, X0             # horizontal line
    addi a1, s0, Y0
    li   a2, SIZE
    li   a3, 1
    li   a4, C_LINE
    call fill_rect

    addi s0, s0, CELL
    addi s1, s1, 1
    j    dg_loop
dg_done:
    li   t0, PRESENT
    sw   zero, 0(t0)

    lw   s1, 4(sp)
    lw   s0, 8(sp)
    lw   ra, 12(sp)
    addi sp, sp, 16
    ret

# ---------------------------------------------------------------
# fill_tile(a0=n, a1=color)   paint the inside of tile n
# ---------------------------------------------------------------
fill_tile:
    addi sp, sp, -16
    sw   ra, 12(sp)

    mv   a4, a1             # color
    srli t0, a0, 5          # row = n / 32
    andi t1, a0, 31         # n % 32
    li   t2, 31
    sub  t1, t2, t1         # col = 31 - n % 32
    li   t3, CELL
    mul  t1, t1, t3
    mul  t0, t0, t3
    addi a0, t1, X0+1       # x = X0 + col*CELL + 1 (skip the line)
    addi a1, t0, Y0+1       # y = Y0 + row*CELL + 1
    li   a2, CELL-1
    li   a3, CELL-1
    call fill_rect

    li   t0, PRESENT
    sw   zero, 0(t0)

    lw   ra, 12(sp)
    addi sp, sp, 16
    ret

# ---------------------------------------------------------------
# on_enter()   fill the next tile, or clear a full grid
# ---------------------------------------------------------------
on_enter:
    addi sp, sp, -16
    sw   ra, 12(sp)

    la   t0, count
    lw   a0, 0(t0)
    li   t1, TOTAL
    beq  a0, t1, oe_reset

    addi t1, a0, 1          # count = count + 1
    sw   t1, 0(t0)
    li   a1, C_BLACK        # a0 is still the old count
    call fill_tile
    j    oe_done
oe_reset:
    sw   zero, 0(t0)        # count = 0
    call draw_grid
oe_done:
    lw   ra, 12(sp)
    addi sp, sp, 16
    ret

# ---------------------------------------------------------------
# on_backspace()   remove the last tile; nothing if empty
# ---------------------------------------------------------------
on_backspace:
    addi sp, sp, -16
    sw   ra, 12(sp)

    la   t0, count
    lw   a0, 0(t0)
    blez a0, ob_done
    addi a0, a0, -1         # count = count - 1
    sw   a0, 0(t0)
    li   a1, C_WHITE
    call fill_tile
ob_done:
    lw   ra, 12(sp)
    addi sp, sp, 16
    ret

# ---------------------------------------------------------------
# wait_release()   leaf; discard repeats so one press = one action
# ---------------------------------------------------------------
wait_release:
    li   t0, HELD
    li   t1, KEYS
wr_held:
    lw   t2, 0(t0)
    beqz t2, wr_drain
    lw   t2, 0(t1)          # throw away a repeat
    j    wr_held
wr_drain:
    lw   t2, 0(t1)          # repeats queued before the release
    bnez t2, wr_drain
    ret

# ---------------------------------------------------------------
# poll_key()   handle at most one key press
# ---------------------------------------------------------------
poll_key:
    addi sp, sp, -16
    sw   ra, 12(sp)

    li   t0, KEYS
    lw   t0, 0(t0)
    beqz t0, pk_done        # no key

    li   t1, KEY_ENTER
    beq  t0, t1, pk_enter
    li   t1, KEY_BACK
    beq  t0, t1, pk_back
    j    pk_release         # any other key
pk_enter:
    call on_enter
    j    pk_release
pk_back:
    call on_backspace
pk_release:
    call wait_release
pk_done:
    lw   ra, 12(sp)
    addi sp, sp, 16
    ret
