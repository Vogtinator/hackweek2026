#include <cstdlib>
#include <cstring>
#include <ctype.h>
#include <stdio.h>

#include "font.h"
#include "gl.h"
#include "gldrawarray.h"
#include "fastmath.h"
#include "nGL/gl.h"
#include "nGL/texturetools.h"

#ifdef PICO_BOARD
#include "vga-pio.h"
#include "pico/stdlib.h"

extern "C" int stdio_usb_in_chars(char *buf, int length);
#else
#include <SDL3/SDL.h>
#endif

#include "geeko/geeko.h"
#include "geeko/gift.h"
#include "geeko/bomb.h"
#include "geeko/coffee.h"
#include "geeko/hackweek.h"

static COLOR framebuffer[2][SCREEN_WIDTH * SCREEN_HEIGHT];

static ProcessedPosition processed[1024];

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

    // Game state
    enum { GAME_START_SCREEN, GAME_STARTING, GAME_RUNNING, GAME_OVER } game_state = GAME_START_SCREEN;

    // Start screen
    char player_name[16] = "";

    constexpr const int highscore_count = 5;
    struct Score {
        char player_name[16] = "Nobody";
        int score = 0;
    } highscores[highscore_count];

    // Timer for GAME_STARTING
    GLFix frame_time_starting = 0;

    // Tongue state
    constexpr const GLFix tongue_y_min = GLFix(20), tongue_y_max = GLFix(50);
    constexpr const GLFix tongue_length = 112;
    enum { TONGUE_IDLE, TONGUE_GOING_OUT, TONGUE_GOING_IN } tongue_state = TONGUE_IDLE;
    GLFix tongue_out = 0; // Used with fast_sin, 0-90

    // State of gifts
    constexpr const GLFix gift_start_y = 400;
    constexpr const int max_gifts = 1;
    struct Gift {
        GLFix x, y;
        GLFix speed;
        bool grabbed;
        enum { GIFT, BOMB, COFFEE } type;
    } gifts[max_gifts];
    int gift_count = 0;

    int gifts_eaten = 0, gifts_missed = 0, bomb_progress = 0, coffees_eaten = 0;

    auto new_game = [&] () {
        memset(player_name, 0, sizeof(player_name));
        tongue_state = TONGUE_IDLE;
        tongue_out = 0;
        gifts_eaten = gift_count = gifts_missed = bomb_progress = coffees_eaten = 0;
    };

    new_game();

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

        auto typerand = rand() & 0xFF;
        gifts[gift_count++] = {
            .x = (GLFix(rand() & 0xFF) - GLFix(128)) / 4,
            .y = gift_start_y,
            .speed = GLFix(3.0f) + GLFix(rand() & 0xFF) / GLFix(800) * gifts_eaten + GLFix(0.2f) * gifts_eaten,
            .grabbed = false,
            .type = typerand < 50 ? Gift::BOMB : Gift::GIFT, // TODO: Fix coffee
        };
    };

    auto remove_gift = [&] (int i) {
        memmove(&gifts[i], &gifts[i+1], (gift_count - i - 1) * sizeof(gifts[i]));
        gift_count--;
    };

    while(true)
    {
#ifdef PICO_BOARD
        vga_pio_set_framebuffer(&framebuffer[display_fb ^ 1][0]);
        vga_pio_wait_vblank();
#endif

        nglDisplay();

        display_fb ^= 1;

        nglSetBuffer(&framebuffer[display_fb ^ 1][0]);
        screen_t.bitmap = &framebuffer[display_fb ^ 1][0];

        glColor3f(0.4f, 0.7f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Common logic
        auto pressed_key = read_pressed_key();
        frame_time += 1;

        switch (game_state) {
            case GAME_START_SCREEN:
            {
                // Logic
                if (pressed_key == '\r') {
                    game_state = GAME_RUNNING;
                    frame_time_starting = frame_time;
                    if (!player_name[0])
                        strcat(player_name, "Player");
                } else if (isprint(pressed_key) && strlen(player_name) < sizeof(player_name) - 1)
                    player_name[strlen(player_name)] = pressed_key;

                // Render
                drawStringCenter("SUSE Hackweek 2026!", 0b111111, screen_t, SCREEN_WIDTH / 2, 0);

                char title_text[256] = "How to play:\n\nPress space to eat presents.\nAvoid bombs.\nThe game is over once you missed 10 presents.\n";
                drawString(title_text, 0b111111, screen_t, 0, 2 * fontHeight());

                int row = 8;
                snprintf(title_text, sizeof(title_text), "---- HIGH SCORES ----");
                drawString(title_text, 0b111111, screen_t, 0, row * fontHeight());

                for (auto &highscore : highscores) {
                    row++;
                    snprintf(title_text, sizeof(title_text), "%-16s %d", highscore.player_name, highscore.score);
                    drawString(highscore.player_name, 0b111111, screen_t, 0, row * fontHeight());

                    snprintf(title_text, sizeof(title_text), "%d", highscore.score);
                    drawString(title_text, 0b111111, screen_t, 100, row * fontHeight());
                }

                row += 2;
                char cursor = (int(frame_time / 32) & 1) ? '_' : ' ';
                snprintf(title_text, sizeof(title_text), "Enter your name to start: %s%c", player_name, cursor);
                drawString(title_text, 0b111111, screen_t, 0, row * fontHeight());

                drawTexture(tex_hackweek, screen_t,
                            0, 0, tex_hackweek.width, tex_hackweek.height,
                            SCREEN_WIDTH - tex_hackweek.width, SCREEN_HEIGHT - tex_hackweek.height, tex_hackweek.width, tex_hackweek.height);

                continue;
            }
            case GAME_STARTING:
            {
                // Logic
                int frames_remaining = 180 - int(frame_time - frame_time_starting);
                if (frames_remaining <= 0)
                    game_state = GAME_RUNNING;

                // Render
                char title_text[256];
                snprintf(title_text, sizeof(title_text), "SUSE Hackweek 2026!\nGame starts in %d...", (frames_remaining + 59) / 60);
                drawString(title_text, 0b111111, screen_t, 0, 0);
                continue;
            }
            case GAME_RUNNING:
                if (gifts_missed >= 10 || bomb_progress >= 45) {
                    game_state = GAME_OVER;

                    // Insert high score entry
                    for (int i = 0; i < highscore_count; ++i) {
                        if (gifts_eaten < highscores[i].score)
                            continue;

                        memmove(highscores + i + 1, highscores + i, sizeof(highscores[0]) * (highscore_count - i - 1));

                        strcpy(highscores[i].player_name, player_name);
                        highscores[i].score = gifts_eaten;
                        break;
                    }
                }

                // Continue with rest of function
                break;
            case GAME_OVER:
            {
                // Logic
                if (pressed_key == '\r') {
                    new_game();
                    game_state = GAME_START_SCREEN;
                }

                // Render
                char title_text[256];
                snprintf(title_text, sizeof(title_text),
                         "SUSE Hackweek 2026!\nGAME OVER!\n %s, you fed %d presents to the geeko!\n\n"
                         "Press return to continue.", player_name, gifts_eaten);
                drawString(title_text, 0b111111, screen_t, 0, 0);

                // Render gifts
                int x = 0, y = 0;
                for (int i = 0; i < gifts_eaten; ++i) {
                    glPushMatrix();

                    glTranslatef(x - 200, y + 30, 400);

                    glScale3f(15, 15, 15);
                    nglRotateY(frame_time);

                    x += 50;
                    if (x >= 440) {
                        x = 0;
                        y -= 50;
                    }

                    bool transformed = false;
                    for(auto &&obj : objs_gift_h)
                    {
                        glBindTexture(obj->texture);
                        nglDrawArray(obj->vertices, obj->count_vertices, obj->positions, obj->count_positions, processed, obj->draw_mode, !transformed);
                        transformed = true;
                    }

                    glPopMatrix();
                }
                continue;
            }
        }

        glPushMatrix();

        glTranslatef(-50, -160, 400);
        nglRotateY(290);

        // Logic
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

                    switch (gift.type) {
                        case Gift::GIFT:
                            gifts_eaten++;
                            break;
                        case Gift::COFFEE:
                            coffees_eaten++;
                            break;
                        case Gift::BOMB:
                            bomb_progress = 1;
                            break;
                    }
                } else
                    ++i;
            } else {
                gift.y -= gift.speed;

                if (gift.y < GLFix(-150)) {
                    // Out of sight, remove
                    remove_gift(i);

                    if (gift.type == Gift::GIFT)
                        gifts_missed++;
                } else
                    ++i;
            }
        }

        if (bomb_progress > 0)
            bomb_progress += 2;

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
            auto &gift = gifts[i];

            glPushMatrix();

            glTranslatef(30, gift.y, gift.x - 150);
            if (gift.grabbed)
                glTranslatef(0, 0, tongue_length - fast_sin(tongue_out) * tongue_length);

            glScale3f(20, 20, 20);
            nglRotateY(frame_time);

            bool transformed = false;
            switch(gift.type) {
                case Gift::GIFT:
                    for(auto &&obj : objs_gift_h)
                    {
                        glBindTexture(obj->texture);
                        nglDrawArray(obj->vertices, obj->count_vertices, obj->positions, obj->count_positions, processed, obj->draw_mode, !transformed);
                        transformed = true;
                    }
                    break;
                case Gift::BOMB:
                    for(auto &&obj : objs_bomb_h)
                    {
                        glBindTexture(obj->texture);
                        nglDrawArray(obj->vertices, obj->count_vertices, obj->positions, obj->count_positions, processed, obj->draw_mode, !transformed);
                        transformed = true;
                    }
                    break;
                case Gift::COFFEE:
                    for(auto &&obj : objs_coffee_h)
                    {
                        glBindTexture(obj->texture);
                        nglDrawArray(obj->vertices, obj->count_vertices, obj->positions, obj->count_positions, processed, obj->draw_mode, !transformed);
                        transformed = true;
                    }
                    break;
            }

            glPopMatrix();
        }

        // Everything below wobbles!
        glScale3f(1, GLFix(1) + fast_sin(frame_time*15)*0.2, 1);
        nglRotateZ(fast_sin(frame_time*4) * 7);

        // Render geeko
        auto bomb_scale = fast_sin(bomb_progress) * 15 + 1;
        glScale3f(bomb_scale, fast_sin(bomb_progress/2) * 12 + 1, bomb_scale);

        auto *obj = &obj_Geeko;
        glPushMatrix();
        glBindTexture(obj->texture);
        glScale3f(100, 100, 100);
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
        glScale3f(100, 100, 100);
        nglDrawArray(obj->vertices, obj->count_vertices, obj->positions, obj->count_positions, processed, obj->draw_mode, true);

        glPopMatrix();
    }

    // Deinitialize nGL
    nglUninit();
}
