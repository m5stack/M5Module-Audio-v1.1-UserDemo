// Shared LVGL transitions. The panel retains the part of the old scene that
// hasn't been exposed yet. Each reveal step fits in the Basic's 56-row buffer.
namespace motion {

Phase phase;
uint32_t next_frame, started;
int edge, direction, origin, radius, frame, app;
uint32_t tint;
constexpr int feather = 24;
// Ease into the destination. 26 + 24 rows at 320 px fit in one DMA buffer.
constexpr int stops[] = {0, 10, 24, 44, 68, 94, 120, 146, 172, 196, 216, 230, 240};

bool active()
{
    return phase != Phase::Idle;
}
void cancel()
{
    phase = Phase::Idle;
}

int selection_y = -1;

void reset_selection()
{
    lv_anim_delete(&selection_y, nullptr);
    selection_y = -1;
}

void move_selection(int from, int to)
{
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, &selection_y);
    lv_anim_set_values(&anim, selection_y < 0 ? from : selection_y, to);
    lv_anim_set_duration(&anim, 150);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&anim, [](void *, int32_t y) {
        const int old = selection_y;
        selection_y   = y;
        if (old < 0 || old == y) return;
        invalidate(23, std::min(old, int(y)) - 15, 274, 30 + std::abs(old - int(y)));
    });
    lv_anim_start(&anim);
    invalidate(23, from - 15, 274, 30);
    invalidate(23, to - 15, 274, 30);
}

int volume_value  = -1;
int volume_target = -1;

void reset_volume()
{
    lv_anim_delete(&volume_value, nullptr);
    volume_target = volume_value = -1;
}

void adjust_volume(int value)
{
    if (value == volume_target) return;
    if (volume_value < 0) volume_value = value * 100;
    volume_target = value;
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, &volume_value);
    lv_anim_set_values(&anim, volume_value, value * 100);
    lv_anim_set_duration(&anim, 135);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&anim, [](void *, int32_t level) {
        volume_value = level;
        lv_area_t area{46, 102, 272, 113};
        lv_obj_invalidate_area(screen, &area);
    });
    lv_anim_start(&anim);
}

float volume_fraction(int value)
{
    if (volume_value < 0) {
        volume_target = value;
        volume_value  = value * 100;
    }
    return volume_value * .0001f;
}

void launch(int focus, uint32_t now)
{
    phase   = Phase::Launch;
    started = next_frame = now;
    radius               = 19;
    app                  = focus;
    tint                 = assets::kAccents[focus];
}

void reveal(int button, bool closing, uint32_t color, uint32_t now)
{
    reset_volume();
    reset_selection();
    phase      = Phase::Reveal;
    origin     = 54 + 106 * button;
    direction  = closing ? 1 : -1;
    frame      = 0;
    edge       = closing ? 0 : 240;
    tint       = color;
    next_frame = now;
}

// One atomic band per refresh. Advance only after the previous LVGL flush,
// so a slow frame never skips a strip or leaves parts of the old scene behind.
bool advance(uint32_t now)
{
    if (!active() || int32_t(now - next_frame) < 0) return false;
    next_frame = now + 20;
    if (phase == Phase::Launch) {
        const float t = std::min(1.f, (now - started) / 160.f);
        radius        = 19 + int(40 * t * (2.f - t));
        lv_area_t area{160 - radius, 201 - radius, 159 + radius, std::min(239, 200 + radius)};
        lv_obj_invalidate_area(screen, &area);
        lv_refr_now(nullptr);
        if (t < 1.f) return false;
        cancel();
        return true;
    }
    const int previous = edge;
    const int distance = stops[++frame];
    edge               = direction > 0 ? distance : 240 - distance;
    const int top      = direction > 0 ? std::max(0, previous - feather) : edge;
    const int bottom   = direction > 0 ? edge : std::min(240, previous + feather);
    if (edge == 0 || edge == 240) cancel();
    lv_area_t area{0, top, 319, bottom - 1};
    lv_obj_invalidate_area(screen, &area);
    lv_refr_now(nullptr);
    return false;
}

void draw()
{
    if (phase == Phase::Launch) {
        const uint8_t alpha = (radius - 19) * 255 / 40;
        circle(160, 201, radius, tint, 165);
        circle(160, 201, radius - 3, mixc(tint, C_BG, .66f), 255);
        circle(160, 201, 19 + (radius - 19) / 4, W, 255 - alpha);
        tc(160, 201, LV_SYMBOL_OK, icons, C_BG, 255 - alpha);
        menu_art::icon(layer, assets::A_ICON_38_0, app, 141, 182, alpha);
    } else if (phase == Phase::Reveal) {
        // Each rounded layer is erased by the next step. Darken the seam so
        // page text is gradually uncovered behind the moving front.
        const int y          = direction > 0 ? edge - feather : edge;
        const int x          = origin + (160 - origin) * frame / 12;
        const int w          = 30 + (6 - std::abs(6 - frame)) * 19;
        const uint32_t shade = mixc(C_BG, tint, .23f);
        for (int i = 0; i < 6; ++i) {
            const int offset = 4 * i;
            const int top    = direction > 0 ? y + offset : y;
            rrect(0, top, 320, feather - offset, shade, 0, 26 + 19 * i);
        }
        const int cy = direction > 0 ? edge - 9 : edge + 9;
        rrect(x - w, cy - 9, 2 * w, 18, tint, 9, 42);
        rrect(x - w / 2, cy - 6, w, 12, tint, 6, 64);
        rrect(x - 16, cy - 2, 32, 4, W, 2, 210);
    }
}
}  // namespace motion

void draw_language(bool selected_en, bool error)
{
    panel(pick("界面语言", "Language"));
    if (error) tr(288, 38, pick("保存失败", "Save failed"), F13, 0xff807c);
    choice(79, "简体中文", "ZH", !selected_en);
    choice(120, "English", "EN", selected_en);
    controls({LV_SYMBOL_LEFT, pick("上一项", "Previous")}, {LV_SYMBOL_OK, cancel_hint()},
             {LV_SYMBOL_RIGHT, pick("下一项", "Next")});
}
