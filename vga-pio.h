extern "C" {
    void vga_pio_set_framebuffer(const unsigned char *framebuffer);
    void vga_pio_init(void);
    void vga_pio_wait_vblank(void);
}
