#include <cstdlib>

#include "gl.h"
#include "gldrawarray.h"
#include "fastmath.h"

#ifdef PICO_BOARD
#include "vga-pio.h"
#include "pico/stdlib.h"

extern "C" int stdio_usb_in_chars(char *buf, int length);
#else
#include <SDL3/SDL.h>
#endif

#include "geeko/geeko.h"
#include "geeko/gift.h"

static COLOR framebuffer[2][SCREEN_WIDTH * SCREEN_HEIGHT];

static ProcessedPosition processed[1024];

void fillRectangle(TEXTURE &tex, const unsigned int x, const unsigned int y, unsigned int w, unsigned int h, const COLOR c)
{
    for(int y1 = y; y1 < y + h; ++y1)
        for(int x1 = x; x1 < x + w; ++x1)
            tex.bitmap[y1 * tex.width + x1] = c;
}

bool key_was_pressed()
{
    bool pressed = false;

#ifndef PICO_BOARD
    SDL_Event event;
    while(SDL_PollEvent(&event))
    {
        switch(event.type)
        {
        case SDL_EVENT_KEY_DOWN:
            printf("Pressed!\n");
            pressed = true;
            break;
        case SDL_EVENT_QUIT:
            exit(0);
        }
    }
#endif

    return pressed;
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

    GLFix frame_time = 0;

    TEXTURE screen_t = {
        .width = SCREEN_WIDTH,
        .height = SCREEN_HEIGHT,
        .has_transparency = false,
        .transparent_color = 0,
        .bitmap = nullptr,
    };

    // Tongue state
    constexpr const int tongue_length = 112;
    enum { TONGUE_IDLE, TONGUE_GOING_OUT, TONGUE_GOING_IN } tongue_state = TONGUE_IDLE;
    GLFix tongue_out = 0;

    // State of gifts
    constexpr const GLFix gift_start_y = 400;
    constexpr const int max_gifts = 2;
    struct { GLFix x, y; GLFix speed; } gifts[max_gifts];
    int gift_count = 0;

    auto spawn_gift = [&] () {
        if (gift_count == max_gifts)
            return;

        gifts[gift_count++] = {
            .x = (GLFix(rand() & 0xFF) - GLFix(128)) / 4,
            .y = gift_start_y,
            .speed = GLFix(3.0f) + GLFix(rand() & 0xFF) / GLFix(40),
        };
    };

    auto remove_gift = [&] (int i) {
        memmove(&gifts[i], &gifts[i+1], (gift_count - i - 1) * sizeof(gifts[i]));
        gift_count--;
    };

    while(true)
    {
        nglSetBuffer(&framebuffer[display_fb ^ 1][0]);
        screen_t.bitmap = &framebuffer[display_fb ^ 1][0];

        glColor3f(0.4f, 0.7f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glPushMatrix();

        glTranslatef(-50, -160, 400);
        nglRotateY(270);

        // Logic
        frame_time += 1;
        switch (tongue_state) {
            case TONGUE_IDLE:
                if (key_was_pressed())
                    tongue_state = TONGUE_GOING_OUT;
            break;
            case TONGUE_GOING_OUT:
                key_was_pressed(); // Ignore
                if (tongue_out < GLFix(90))
                    tongue_out += 4;
                else
                    tongue_state = TONGUE_GOING_IN;
            break;
            case TONGUE_GOING_IN:
                key_was_pressed(); // Ignore
                if (tongue_out > GLFix(0))
                    tongue_out -= 4;
                else
                    tongue_state = TONGUE_IDLE;
            break;
        }

        if ((rand() & 0xFF) < 10)
            spawn_gift();

        for (int i = 0; i < gift_count;) {
            printf("Gift %d: %d\n", i, int(gifts[i].y));
            gifts[i].y -= gifts[i].speed;
            if (gifts[i].y < GLFix(-150)) {
                // Out of sight, remove
                remove_gift(i);
            } else
                ++i;
        }

        // Render gifts
        for (int i = 0; i < gift_count; ++i) {
            glPushMatrix();

            glTranslatef(100, gifts[i].y, gifts[i].x - 200);
            glScale3f(20, 20, 20);

            bool transformed = false;
            for(auto &&obj : objs_gift_h)
            {
                glBindTexture(obj->texture);
                nglDrawArray(obj->vertices, obj->count_vertices, obj->positions, obj->count_positions, processed, obj->draw_mode, true);
                transformed = true;
            }

            glPopMatrix();
        }

        // Everything below wobbles!
        glScale3f(1, GLFix(1) + fast_sin(frame_time*15)*0.2, 1);

        // Render geeko
        auto *obj = &obj_Geeko;
        glPushMatrix();
        glBindTexture(obj->texture);
        glScale3f(100, GLFix(100), 100);
        nglDrawArray(obj->vertices, obj->count_vertices, obj->positions, obj->count_positions, processed, obj->draw_mode, true);
        glPopMatrix();

        // Render tongue
        obj = &obj_Zunge;
        glPushMatrix();
        glBindTexture(obj->texture);
        glTranslatef(0, 52, -52);
        glTranslatef(0, 0, GLFix(tongue_length) - fast_sin(tongue_out) * tongue_length);
        glScale3f(100, 100, 100);
        nglDrawArray(obj->vertices, obj->count_vertices, obj->positions, obj->count_positions, processed, obj->draw_mode, true);
        glPopMatrix();

        // Render hat
        obj = &obj_Hut;
        glBindTexture(obj->texture);
        glTranslatef(0, 101, -43);
        nglRotateX(fast_sin(frame_time * 15 + 45) * 10);
        glTranslatef(0, -101, 43);
        glScale3f(100, GLFix(100), 100);
        nglDrawArray(obj->vertices, obj->count_vertices, obj->positions, obj->count_positions, processed, obj->draw_mode, true);    

        glPopMatrix();

#ifdef PICO_BOARD
        vga_pio_set_framebuffer(&framebuffer[display_fb ^ 1][0]);
        vga_pio_wait_vblank();
#else
        nglDisplay();
#endif

        display_fb ^= 1;
    }

    // Deinitialize nGL
    nglUninit();
}
