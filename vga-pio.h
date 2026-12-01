extern "C" {
    void vga_pio_set_framebuffer(unsigned char *ptr);
    void vga_pio_init();
    void vga_pio_wait_vblank();
}
