/**
 * Hunter Adams (vha3@cornell.edu)
 * 
 * VGA driver using PIO assembler
 *
 * HARDWARE CONNECTIONS
 *  - GPIO 16 ---> VGA Hsync
 *  - GPIO 17 ---> VGA Vsync
 *  - GPIO 18 ---> 330 ohm resistor ---> VGA Red
 *  - GPIO 19 ---> 330 ohm resistor ---> VGA Green
 *  - GPIO 20 ---> 330 ohm resistor ---> VGA Blue
 *  - RP2040 GND ---> VGA GND
 *
 * RESOURCES USED
 *  - PIO state machines 0, 1, and 2 on PIO instance 0
 *  - DMA channels 0 and 1
 *  - 153.6 kBytes of RAM (for pixel color data)
 *
 * HOW TO USE THIS CODE
 *  This code uses one DMA channel to send pixel data to a PIO state machine
 *  that is driving the VGA display, and a second DMA channel to reconfigure
 *  and restart the first. As such, changing any value in the pixel color
 *  array will be automatically reflected on the VGA display screen.
 *  
 *  To help with this, I have included a function called drawPixel which takes,
 *  as arguments, a VGA x-coordinate (int), a VGA y-coordinate (int), and a
 *  pixel color (char). Only 3 bits are used for RGB, so there are only 8 possible
 *  colors. If you keep all of the code above line 200, this interface will work.
 *
 */
#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/dma.h"
// Our assembled programs:
// Each gets the name <pio_filename.pio.h>
#include "hsync.pio.h"
#include "vsync.pio.h"
#include "rgb.pio.h"

#define SCREEN_WIDTH 320
#define SCREEN_HEIGHT 480

// VGA timing constants
#define H_ACTIVE   655    // (active + frontporch - 1) - one cycle delay for mov
#define V_ACTIVE   479    // (active - 1)
#define RGB_ACTIVE (SCREEN_WIDTH-1)    // (horizontal active)/2 - 1

// Pointer to the next framebuffer
static const unsigned char *address_pointer = NULL;

// Number of the DMA channel used for RGB data
static int dma_nr_rowdata = -1;

// Pointer to the currently used framebuffer
static const unsigned char * volatile current_address_pointer = NULL;
// Next screen line to display
static volatile int line = 0;

// Give the I/O pins that we're using some names that make sense
#define HSYNC_PIN 14
#define VSYNC_PIN 15
#define RGB_PIN   16

void vga_pio_set_framebuffer(const unsigned char *framebuffer)
{
    // TODO: atomic?
    address_pointer = framebuffer;
}

void vga_pio_wait_vblank(void)
{
    while (current_address_pointer != address_pointer) {};
}

static void row_end_handler(void)
{
    // Ack IRQ
    dma_channel_acknowledge_irq0(dma_nr_rowdata);

    // Send data for current row. / 2 for scanline doubling.
    dma_channel_set_read_addr(dma_nr_rowdata, current_address_pointer + SCREEN_WIDTH * (line / 2), true);

    // Switch to next row
    line++;
    if (line == SCREEN_HEIGHT) {
        line = 0;
        current_address_pointer = address_pointer;
    }
}

void vga_pio_init() {

    // Initialize stdio
    stdio_init_all();

    // Choose which PIO instance to use (there are two instances, each with 4 state machines)
    PIO pio = pio0;

    // Our assembled program needs to be loaded into this PIO's instruction
    // memory. This SDK function will find a location (offset) in the
    // instruction memory where there is enough space for our program. We need
    // to remember these locations!
    //
    // We only have 32 instructions to spend! If the PIO programs contain more than
    // 32 instructions, then an error message will get thrown at these lines of code.
    //
    // The program name comes from the .program part of the pio file
    // and is of the form <program name_program>
    uint hsync_offset = pio_add_program(pio, &hsync_program);
    uint vsync_offset = pio_add_program(pio, &vsync_program);
    uint rgb_offset = pio_add_program(pio, &rgb_program);

    // Manually select a few state machines from pio instance pio0.
    uint hsync_sm = 0;
    uint vsync_sm = 1;
    uint rgb_sm = 2;

    // Call the initialization functions that are defined within each PIO file.
    // Why not create these programs here? By putting the initialization function in
    // the pio file, then all information about how to use/setup that state machine
    // is consolidated in one place. Here in the C, we then just import and use it.
    hsync_program_init(pio, hsync_sm, hsync_offset, HSYNC_PIN);
    vsync_program_init(pio, vsync_sm, vsync_offset, VSYNC_PIN);
    rgb_program_init(pio, rgb_sm, rgb_offset, RGB_PIN);


    /////////////////////////////////////////////////////////////////////////////////////////////////////
    // ===========================-== DMA Data Channels =================================================
    /////////////////////////////////////////////////////////////////////////////////////////////////////

    // DMA channel for RGB data per row
    dma_nr_rowdata = dma_claim_unused_channel(true);

    // Channel Zero (sends row data to PIO VGA machine)
    dma_channel_config dma_rowdata = dma_channel_get_default_config(dma_nr_rowdata); // default configs
    channel_config_set_transfer_data_size(&dma_rowdata, DMA_SIZE_8);             // 8-bit txfers
    channel_config_set_read_increment(&dma_rowdata, true);                       // yes read incrementing
    channel_config_set_write_increment(&dma_rowdata, false);                     // no write incrementing
    channel_config_set_dreq(&dma_rowdata, DREQ_PIO0_TX2);                        // DREQ_PIO0_TX2 pacing (FIFO)

    dma_channel_configure(
        dma_nr_rowdata,             // Channel to be configured
        &dma_rowdata,               // The configuration we just created
        &pio->txf[rgb_sm],          // write address (RGB PIO TX FIFO)
        NULL,                       // Pointer to the RGB data (filled by row_end_handler)
        SCREEN_WIDTH,               // Number of transfers; in this case each is 1 byte.
        false                       // Don't start immediately.
    );

    // Raise IRQ on stop, to switch to the next row
    dma_channel_set_irq0_enabled(dma_nr_rowdata, true);
    irq_set_exclusive_handler(DMA_IRQ_0, row_end_handler);
    irq_set_priority(DMA_IRQ_0, PICO_HIGHEST_IRQ_PRIORITY);
    irq_set_enabled(DMA_IRQ_0, true);

    /////////////////////////////////////////////////////////////////////////////////////////////////////
    /////////////////////////////////////////////////////////////////////////////////////////////////////

    // Initialize PIO state machine counters. This passes the information to the state machines
    // that they retrieve in the first 'pull' instructions, before the .wrap_target directive
    // in the assembly. Each uses these values to initialize some counting registers.
    pio_sm_put_blocking(pio, hsync_sm, H_ACTIVE);
    pio_sm_put_blocking(pio, vsync_sm, V_ACTIVE);
    pio_sm_put_blocking(pio, rgb_sm, RGB_ACTIVE);

    // Start RGB transfer
    current_address_pointer = address_pointer;
    row_end_handler();

    // Start the two pio machine IN SYNC
    // Note that the RGB state machine is running at full speed,
    // so synchronization doesn't matter for that one. But, we'll
    // start them all simultaneously anyway.
    pio_enable_sm_mask_in_sync(pio, ((1u << hsync_sm) | (1u << vsync_sm) | (1u << rgb_sm)));
}
