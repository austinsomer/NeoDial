#include "neodial/glide.h"

int glide_offset(int travel, uint32_t elapsed_ms)
{
    if (travel <= 0) {
        return 0;
    }
    uint32_t out = (uint32_t)travel * GLIDE_PIXEL_MS;
    uint32_t back = out / GLIDE_BACK_SPEED;
    uint32_t round = GLIDE_WAIT_MS + out + GLIDE_HOLD_MS + back;
    if (elapsed_ms / round >= GLIDE_ROUNDS) {
        return 0;
    }
    uint32_t into = elapsed_ms % round;
    if (into < GLIDE_WAIT_MS) {
        return 0;
    }
    into -= GLIDE_WAIT_MS;
    if (into < out) {
        return (int)(into / GLIDE_PIXEL_MS);
    }
    into -= out;
    if (into < GLIDE_HOLD_MS) {
        return travel;
    }
    into -= GLIDE_HOLD_MS;
    int returned = (int)(into * GLIDE_BACK_SPEED / GLIDE_PIXEL_MS);
    return returned < travel ? travel - returned : 0;
}

void glide_follow(Glide *glide, uint32_t key, int travel, uint32_t now_ms)
{
    if (key != glide->key || travel != glide->travel) {
        glide->key = key;
        glide->travel = travel;
        glide->since_ms = now_ms;
    }
    glide->shown = glide_offset(travel, now_ms - glide->since_ms);
}

void glide_restart(Glide *glide, uint32_t now_ms)
{
    glide->since_ms = now_ms;
}

bool glide_due(const Glide *glide, uint32_t now_ms)
{
    return glide_offset(glide->travel, now_ms - glide->since_ms) != glide->shown;
}
