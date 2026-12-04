#include <cstdlib>
#include <stdio.h>

#include "font.h"
#include "gl.h"
#include "gldrawarray.h"
#include "fastmath.h"
#include "nGL/gl.h"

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

static char read_pressed_key()
{
#ifdef PICO_BOARD
    char c;
    if(stdio_usb_in_chars(&c, 1) == 1)
        return c;

    return 0;
#else
    SDL_Event event;
    while(SDL_PollEvent(&event))
    {
        switch(event.type)
        {
        case SDL_EVENT_KEY_DOWN:
            return event.key.key;
        case SDL_EVENT_QUIT:
            exit(0);
        }
    }
#endif

    return 0;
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
    constexpr const GLFix tongue_y_min = GLFix(20), tongue_y_max = GLFix(50);
    constexpr const GLFix tongue_length = 112;
    enum { TONGUE_IDLE, TONGUE_GOING_OUT, TONGUE_GOING_IN } tongue_state = TONGUE_IDLE;
    GLFix tongue_out = 0; // Used with fast_sin, 0-90

    // State of gifts
    constexpr const GLFix gift_start_y = 400;
    constexpr const int max_gifts = 3;
    struct { GLFix x, y; GLFix speed; bool grabbed; } gifts[max_gifts];
    int gift_count = 0;

    int gifts_eaten = 0, gifts_missed = 0;

    // To show tongue target area
    /* gifts[gift_count++] = {
        .x = (GLFix(rand() & 0xFF) - GLFix(128)) / 4,
        .y = tongue_y_min,
        .speed = 0,
    };
    gifts[gift_count++] = {
        .x = (GLFix(rand() & 0xFF) - GLFix(128)) / 4,
        .y = tongue_y_max,
        .speed = 0,
    };*/

    auto spawn_gift = [&] () {
        if (gift_count == max_gifts)
            return;

        gifts[gift_count++] = {
            .x = (GLFix(rand() & 0xFF) - GLFix(128)) / 4,
            .y = gift_start_y,
            .speed = GLFix(3.0f) + GLFix(rand() & 0xFF) / GLFix(40),
            .grabbed = false,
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
        nglRotateY(290);

        // Logic
        frame_time += 1;
        if (frame_time >= 360)
            frame_time = 0;
        auto pressed_key = read_pressed_key();
        switch (tongue_state) {
            case TONGUE_IDLE:
                if (pressed_key == ' ')
                    tongue_state = TONGUE_GOING_OUT;
            break;
            case TONGUE_GOING_OUT:
                if (tongue_out < GLFix(90))
                    tongue_out += 4;
                else
                    tongue_state = TONGUE_GOING_IN;
            break;
            case TONGUE_GOING_IN:
                if (tongue_out > GLFix(0))
                    tongue_out -= 4;
                else
                    tongue_state = TONGUE_IDLE;
            break;
        }

        if (gift_count < max_gifts && (rand() & 0xFF) < 10)
            spawn_gift();

        for (int i = 0; i < gift_count;) {
            auto &gift = gifts[i];

            auto tongue_extent = fast_sin(tongue_out) * tongue_length;

            if (gift.y >= tongue_y_min && gift.y <= tongue_y_max
                && tongue_out >= GLFix(10) && gift.x < tongue_extent)
                gift.grabbed = true;

            if (gift.grabbed) {
                if (tongue_out < GLFix(2)) {
                    // Swallowed, remove
                    remove_gift(i);
                    gifts_eaten++;
                } else
                    ++i;
            } else {
                gift.y -= gift.speed;

                if (gift.y < GLFix(-150)) {
                    // Out of sight, remove
                    remove_gift(i);
                    gifts_missed++;
                } else
                    ++i;
            }
        }

        // Show score
        char score_text[256];
        snprintf(score_text, sizeof(score_text), "Eaten: %d", gifts_eaten);
        drawString(score_text, 0b111111, screen_t, 0, 0);
        snprintf(score_text, sizeof(score_text), "Missed: %d", gifts_missed);
        drawString(score_text, 0b111111, screen_t, 0, fontHeight() + 2);

#ifdef FPS_COUNTER
        // .. and FPS
        snprintf(score_text, sizeof(score_text), "FPS: %d", fps);
        drawString(score_text, 0b111111, screen_t, SCREEN_WIDTH - 42, 0);
#endif

        // Render gifts
        for (int i = 0; i < gift_count; ++i) {
            glPushMatrix();

            glTranslatef(30, gifts[i].y, gifts[i].x - 150);
            if (gifts[i].grabbed)
                glTranslatef(0, 0, tongue_length - fast_sin(tongue_out) * tongue_length);

            glScale3f(20, 20, 20);
            nglRotateY(frame_time);

            bool transformed = false;
            for(auto &&obj : objs_gift_h)
            {
                glBindTexture(obj->texture);
                nglDrawArray(obj->vertices, obj->count_vertices, obj->positions, obj->count_positions, processed, obj->draw_mode, !transformed);
                transformed = true;
            }

            glPopMatrix();
        }

        // Everything below wobbles!
        glScale3f(1, GLFix(1) + fast_sin(frame_time*15)*0.2, 1);
        nglRotateZ(fast_sin(frame_time*4) * 7);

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
#endif

        nglDisplay();

        display_fb ^= 1;
    }

    // Deinitialize nGL
    nglUninit();
}
