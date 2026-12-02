#include "gl.h"
#include "gldrawarray.h"

#ifdef PICO_BOARD
#include "vga-pio.h"
#endif

#include "SpongeBob SquarePants/spongebob.h"

const VERTEX triangle[] =
{
        {0, 0, 0, 0, 0, 1}, // 1
        {0, 100, 0, 0, 0, 1}, // 2
        {100, 0, 0, 0, 0, 1}, // 3

        {0, 100, 0, 0, 0, 2}, // 2
        {0, 0, 0, 0, 0, 2}, // 1
        {100, 0, 0, 0, 0, 2}, //3
};

static COLOR framebuffer[2][SCREEN_WIDTH * SCREEN_HEIGHT];

static ProcessedPosition processed[1024];

void fillRectangle(TEXTURE &tex, const unsigned int x, const unsigned int y, unsigned int w, unsigned int h, const COLOR c)
{
    for(int y1 = y; y1 < y + h; ++y1)
        for(int x1 = x; x1 < x + w; ++x1)
            tex.bitmap[y1 * tex.width + x1] = c;
}

int main()
{
    int display_fb = 0;

    memset(framebuffer, 0xFF, sizeof(framebuffer));

#ifdef PICO_BOARD
    vga_pio_set_framebuffer(&framebuffer[display_fb][0]);

    vga_pio_init();
#endif
    nglInit();

    GLFix angle = 0;

    TEXTURE screen_t = {
        .width = SCREEN_WIDTH,
        .height = SCREEN_HEIGHT,
        .has_transparency = false,
        .transparent_color = 0,
        .bitmap = nullptr,
    };

    while(true)
    {
        nglSetBuffer(&framebuffer[display_fb ^ 1][0]);
        screen_t.bitmap = &framebuffer[display_fb ^ 1][0];

        glPushMatrix();
		glColor3f(0.4f, 0.7f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
		glTranslatef(0, -100, 400);
		angle += 1;
		nglRotateY(angle.normaliseAngle());

        glScale3f(200, 200, 200);

        int x = 0;
        for(int r = 0; r <= 0b11; ++r)
            for(int g = 0; g <= 0b11; ++g)
                for(int b = 0; b <= 0b11; ++b) {
                    fillRectangle(screen_t, x, 0, SCREEN_WIDTH / 64, SCREEN_HEIGHT, r | (g << 2) | (b << 4));
                    x += SCREEN_WIDTH / 64;
                }

        bool transformed = false;
        for(auto &&obj : objs_spongebob_h)
        {
            glBindTexture(obj->texture);
            nglDrawArray(obj->vertices, obj->count_vertices, obj->positions, obj->count_positions, processed, obj->draw_mode, !transformed);
            transformed = true;
        }

        glPopMatrix();

#ifdef PICO_BOARD
        vga_pio_wait_vblank();
        vga_pio_set_framebuffer(&framebuffer[display_fb ^ 1][0]);
#else
        nglDisplay();
#endif

        display_fb ^= 1;
    }

    // Deinitialize nGL
    nglUninit();
}
