// Input order follows audio_out::Input.
namespace source_sheet {
constexpr uint32_t accents[] = {0x63e4d2, 0xffb463, 0xbfa2ff};
constexpr int row(int i)
{
    return 70 + 34 * i;
}
constexpr int jack(int i)
{
    return i == 2 ? 132 : 50;
}
int travel;
uint32_t started;

void reset()
{
    started = 0;
    travel  = 0;
}

void select(int old, int current)
{
    reset();
    motion::move_selection(row(old), row(current));
    invalidate(14, 25, 116, 137);
    invalidate(134, 23, 162, 31);
}

void tick(uint32_t now, int current)
{
    if (!started) started = now;
    const auto phase = (now - started) % 1850;
    const float t    = phase < 320    ? 0.f
                       : phase < 750  ? (phase - 320) / 430.f
                       : phase < 1140 ? 1.f
                       : phase < 1650 ? (1650 - phase) / 510.f
                                      : 0.f;
    // Stop the 67 px plug inside the socket, leaving a 3 px inset.
    constexpr int max_travel = 103 + 14 - 3 - 25 - 67;
    const int next           = int(max_travel * t * t * (3 - 2 * t) + .5f);
    if (next == travel) return;
    travel = next;
    invalidate(16, jack(current) - 16, 102, 32);
}

void symbol(int x, int y, int input)
{
    constexpr uint32_t ink = 0x151928;
    if (input == 0) {
        constexpr int heights[] = {4, 10, 16, 8, 12, 4};
        for (int i = 0; i < 6; ++i) rrect(x - 8 + 3 * i, y - heights[i] / 2, 2, heights[i], ink, 1);
    } else if (input == 1) {
        rrect(x - 3, y - 8, 6, 10, ink, 3);
        rrect(x - 6, y - 2, 12, 8, ink, 4);
        rrect(x - 4, y - 2, 8, 6, accents[input], 3);
        rrect(x - 3, y - 7, 6, 9, ink, 3);
        rrect(x - 1, y + 5, 2, 3, ink);
        rrect(x - 4, y + 7, 8, 2, ink, 1);
    } else {
        circle(x, y, 8, ink);
        circle(x, y, 6, accents[input]);
        rrect(x - 9, y, 18, 9, accents[input]);
        rrect(x - 9, y - 1, 5, 8, ink, 2);
        rrect(x + 4, y - 1, 5, 8, ink, 2);
    }
}

void draw(int input)
{
    const uint32_t color = accents[input];
    const int y          = jack(input);
    const int x          = 25 + travel;
    rrect(0, 0, 320, 240, C_BG, 0, 76);
    rrect(12, 12, 296, 158, 0x141924, 16);
    rrect(124, 27, 1, 128, W, 0, 38);
    tl(139, 36, pick("输入声源", "Audio input"), FD20, W);
    tr(293, 36, input == 2 ? "TRRS" : "TRS", F11, color);
    const int focus = motion::selection_y < 0 ? row(input) : motion::selection_y;
    rrect(134, focus - 15, 163, 30, color, 9, 45);
    for (int i = 0; i < 3; ++i) {
        const bool on = i == input;
        tl(144, row(i), ui_language::sources[i].get(), F15, on ? color : W, on ? 255 : 176);
        tr(267, row(i), i == 2 ? "J2" : "J1", F11, on ? color : W, on ? 255 : 140);
        if (on) tc(283, row(i), LV_SYMBOL_OK, &lv_font_montserrat_14, color);
    }
    // Gold contacts with two insulating bands on TRS, three on TRRS.
    rrect(17, y - 3, x - 16, 6, 0x788191, 3);
    rrect(x - 6, y - 6, 12, 12, 0x98a2af, 2);
    rrect(x, y - 12, 32, 24, color, 5);
    symbol(x + 16, y, input);
    rrect(x + 31, y - 8, 4, 16, W, 1);
    rrect(x + 35, y - 5, 30, 10, 0xe5b869, 2);
    rrect(x + 35, y - 4, 28, 2, 0xffedbd, 1);
    rrect(x + 64, y - 3, 3, 6, 0xffdc90, 1);
    for (int i = 0; i < (input == 2 ? 3 : 2); ++i) rrect(x + 56 - 8 * i, y - 5, 3, 10, C_BG);
    for (int port : {50, 132}) {
        const bool on = y == port;
        rrect(103, port - 15, 14, 30, on ? color : 0x495163, 4);
        rrect(103, port - 8, 7, 16, C_BG, 2);
        if (!on) tr(96, port, port == 50 ? "J1" : "J2", F11, W, 125);
    }
    tc(67, 91, input == 2 ? "J2  ·  TRRS" : "J1  ·  TRS", F13, color);
    controls({LV_SYMBOL_UP, pick("上一项", "Previous")}, {LV_SYMBOL_OK, cancel_hint()},
             {LV_SYMBOL_DOWN, pick("下一项", "Next")});
}
}  // namespace source_sheet
