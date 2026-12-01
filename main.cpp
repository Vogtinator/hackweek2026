#include "gl.h"
#include "vga-pio.h"

const VERTEX triangle[] =
{
        {0, 0, 0, 0, 0, 0}, // 1
        {0, 100, 0, 0, 0, 0}, // 2
        {100, 0, 0, 0, 0, 0}, // 3

        {0, 100, 0, 0, 0, 0}, // 2
        {0, 0, 0, 0, 0, 0}, // 1
        {100, 0, 0, 0, 0, 0}, //3
};


static COLOR framebuffer[2][SCREEN_WIDTH * SCREEN_HEIGHT];

int main()
{
    int display_fb = 0;

    memset(framebuffer, 0xFF, sizeof(framebuffer));

    vga_pio_set_framebuffer(&framebuffer[display_fb ^ 1][0]);

    vga_pio_init();
    nglInit();

    GLFix angle = 0;
    while(true)
    {
        nglSetBuffer(&framebuffer[display_fb ^ 1][0]);

        glPushMatrix();
        glColor3f(0.4f, 0.7f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glTranslatef(0, 0, 1000);
        angle += 1;
        nglRotateY(angle.normaliseAngle());
        glBegin(GL_TRIANGLES);
            nglAddVertices(angle < GLFix(90) || angle > GLFix(270) ? triangle : (triangle + 3), 3);
        glEnd();
        glPopMatrix();

        vga_pio_wait_vblank();
        display_fb ^= 1;
        vga_pio_set_framebuffer(&framebuffer[display_fb ^ 1][0]);
    }

    // Deinitialize nGL
    nglUninit();
}
