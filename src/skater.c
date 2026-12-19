#include <stdint.h>
#include <string.h>
#include <zos_errors.h>
#include <zos_sys.h>
#include <zos_vfs.h>
#include <zvb_dma.h>
#include <zvb_hardware.h>
#include <zvb_sprite.h>

#include "skater.h"

/*
 * Page 0 holds the OS, page 1 (0x4000) the program and page 3 (0xC000) the
 * stack, so the frame pages are mapped through page 2 while they are filled.
 */
#define PAGE_WINDOW 0x8000
#define PAGE_SIZE   0x4000

/* Two blocks of 9 tiles: one is displayed while DMA fills the other */
#define BLOCK_A_TILE 16
#define BLOCK_B_TILE 32

typedef struct {
    char magic[4];
    uint16_t count;
    uint8_t cols;
    uint8_t rows;
} frame_table_header_t;

static uint8_t page_index[SKATER_MAX_PAGES];
static uint32_t page_phys[SKATER_MAX_PAGES];
static uint8_t page_count;
static uint8_t descriptor_storage[2 * sizeof(zvb_dma_descriptor_t)];
static gfx_sprite sprites[SKATER_SPRITES];
static uint8_t hidden_block; /* 0 = A, 1 = B */

static uint8_t block_tile(uint8_t block) {
    return block ? BLOCK_B_TILE : BLOCK_A_TILE;
}

/* A descriptor must not straddle a 16KB page, as the DMA reads it by physical address */
static zvb_dma_descriptor_t* page_safe_descriptor(void) {
    uint8_t* storage = descriptor_storage;
    uint16_t page_left = PAGE_SIZE - ((uintptr_t) storage & (PAGE_SIZE - 1));
    if (page_left < sizeof(zvb_dma_descriptor_t)) storage += page_left;
    return (zvb_dma_descriptor_t*) storage;
}

/* read() may return fewer bytes than asked, so keep going until the buffer is full */
static zos_err_t read_full(zos_dev_t dev, uint8_t* buffer, uint16_t bytes) {
    while (bytes) {
        uint16_t size = bytes;
        zos_err_t err = read(dev, buffer, &size);
        if (err != ERR_SUCCESS) return err;
        if (size == 0) return ERR_FAILURE;
        buffer += size;
        bytes -= size;
    }
    return ERR_SUCCESS;
}

/* Read the frames into newly allocated pages, one page at a time through the page window */
static zos_err_t load_pages(zos_dev_t dev, uint8_t frames, uint8_t* window) {
    while (frames) {
        uint8_t p = page_count;
        uint8_t in_page = frames < SKATER_FRAMES_PER_PAGE ? frames : SKATER_FRAMES_PER_PAGE;
        zos_err_t err = palloc(&page_index[p]);
        if (err != ERR_SUCCESS) return err;

        page_count++;
        err = pmap(page_index[p], window);
        if (err != ERR_SUCCESS) return err;

        page_phys[p] = zvb_dma_virt_to_phys(window);
        err = read_full(dev, window, (uint16_t) in_page * SKATER_FRAME_BYTES);
        if (err != ERR_SUCCESS) return err;
        frames -= in_page;
    }
    return ERR_SUCCESS;
}

uint8_t skater_init(const char* path, zos_err_t* error) {
    uint8_t* window = (uint8_t*) PAGE_WINDOW;
    uint32_t original = zvb_dma_virt_to_phys(window);
    frame_table_header_t header;
    uint16_t size = sizeof(header);
    zos_err_t err;
    zos_dev_t dev;

    hidden_block = 1;
    if (path) {
        dev = open(path, O_RDONLY);
    } else {
        dev = open(SKATER_FRAME_FILE_1, O_RDONLY);
        if (dev < 0) dev = open(SKATER_FRAME_FILE_2, O_RDONLY);
    }
    if (dev < 0) {
        *error = (zos_err_t) -dev;
        return 0;
    }

    err = read(dev, &header, &size);
    if (err == ERR_SUCCESS
        && (size != sizeof(header) || memcmp(header.magic, "ZFR1", 4) != 0
            || header.cols != SKATER_COLS || header.rows != SKATER_ROWS
            || header.count == 0 || header.count > SKATER_MAX_PAGES * SKATER_FRAMES_PER_PAGE)) {
        err = ERR_INVALID_PARAMETER;
    }
    if (err == ERR_SUCCESS) {
        err = load_pages(dev, (uint8_t) header.count, window);
    }

    /* The DMA reads by physical address, so the pages need not stay mapped */
    map(window, original);
    close(dev);

    if (err != ERR_SUCCESS) {
        *error = err;
        skater_deinit();
        return 0;
    }
    return (uint8_t) header.count;
}

void skater_deinit(void) {
    uint8_t p;
    for (p = 0; p < page_count; p++) {
        pfree(page_index[p]);
    }
    page_count = 0;
}

void skater_stream(uint8_t frame) {
    zvb_dma_descriptor_t* desc = page_safe_descriptor();
    uint32_t src = page_phys[frame / SKATER_FRAMES_PER_PAGE]
                   + (uint16_t) (frame % SKATER_FRAMES_PER_PAGE) * SKATER_FRAME_BYTES;
    uint32_t dst = VID_MEM_TILESET_ADDR + (uint32_t) block_tile(hidden_block) * SKATER_TILE_BYTES;
    uint8_t bank = zvb_config_dev_idx;

    memset(desc, 0, sizeof(*desc));
    desc->flags.raw = DMA_DESC_LAST;
    desc->length = SKATER_FRAME_BYTES;
    zvb_dma_set_read(desc, src);
    zvb_dma_set_write(desc, dst);
    zvb_dma_start_transfer(desc);
    zvb_config_dev_idx = bank;
}

gfx_error skater_present(gfx_context* ctx, uint16_t x, uint16_t y, uint8_t facing_left) {
    uint8_t col;
    uint8_t tile = block_tile(hidden_block);
    gfx_sprite* s = sprites;

    for (col = 0; col < SKATER_COLS; col++) {
        /* Mirroring flips each 16 px tile, so a left-facing skater also reverses the columns */
        uint16_t sx = x + 16 * (facing_left ? SKATER_COLS - 1 - col : col);
        uint8_t flags = facing_left ? SPRITE_FLIP_X : SPRITE_NONE;

        s->x = sx;
        s->y = y;
        s->tile = tile + col * 3;
        s->flags = flags;
        s->options = SPRITE_OPTION_32PX;
        s++;

        s->x = sx;
        s->y = y + 32;
        s->tile = tile + col * 3 + 2;
        s->flags = flags;
        s->options = SPRITE_OPTION_NONE;
        s++;
    }

    hidden_block ^= 1;
    return gfx_sprite_render_array(ctx, 0, sprites, SKATER_SPRITES);
}

void skater_hide(gfx_context* ctx) {
    uint8_t i;
    for (i = 0; i < SKATER_SPRITES; i++) {
        gfx_sprite_set_y(ctx, i, 0);
    }
}
