#include "neodial/window.h"

#include <stddef.h>

#include "hal/system.h"
#include "neodial/fonts.h"

#ifdef NEODIAL_WINDOW_SECTIONS
static const NeoDialWindow *current;
#else
extern const NeoDialWindow NEODIAL_WINDOW;
static const NeoDialWindow *current = &NEODIAL_WINDOW;
#endif
static uint32_t current_wipes;

const NeoDialWindow *window_load(void)
{
#ifdef NEODIAL_WINDOW_SECTIONS
    return hal_system_load_faces();
#else
    return &NEODIAL_WINDOW;
#endif
}

void window_follow(const NeoDialWindow *window)
{
    current = window;
    current_wipes = hal_system_scene_wipes();
}

bool window_ready(void)
{
    if (current != NULL && hal_system_scene_wipes() != current_wipes) {
        current = NULL;
    }
    return current != NULL;
}

const NeoDialWindow *window_current(void)
{
    return window_ready() ? current : NULL;
}

void lock_view_draw(Canvas *canvas, const LockLook *look)
{
    const NeoDialWindow *window = window_current();
    if (window == NULL) {
        canvas_clear(canvas, look->palette->bg);
        return;
    }
    window->draw_lock(canvas, look);
}

const Font *window_font_medium_24(void)
{
    return window_ready() ? current->medium_24 : &FONT_NEODIAL_MEDIUM_15;
}
