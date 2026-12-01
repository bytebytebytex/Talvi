#include "gfx.hpp"

const ImVec4 ACCENTS[8] = {
    {0, 0, 0, 0},                                   // «как в теме»
    {0.22f, 0.50f, 0.93f, 1}, {0.47f, 0.38f, 0.86f, 1}, {0.84f, 0.32f, 0.56f, 1}, {0.85f, 0.31f, 0.28f, 1},
    {0.88f, 0.51f, 0.16f, 1}, {0.20f, 0.60f, 0.38f, 1}, {0.10f, 0.56f, 0.62f, 1}};

//                 bg        bg2       panel     field     hover     text      muted     accent    onAccent  in        out       textOut   mutedOut  border    danger    pattern
static Palette make(const uint32_t (&c)[16]) {
    Palette p;
    ImVec4 *v = &p.bg;
    for (int i = 0; i < PALETTE_COLORS; i++) v[i] = rgb(c[i]);
    return p;
}

const std::vector<ThemeInfo> &themes() {
    static const std::vector<ThemeInfo> list = {
        {"snow", "Снег", false, make({0xEAF0F6, 0xDFE8F3, 0xFFFFFF, 0xF1F4F8, 0xEDF1F6, 0x17212B, 0x74828F, 0x2F7CE0, 0xFFFFFF, 0xFFFFFF, 0x3B82E0, 0xFFFFFF, 0xD3E4FA, 0xDDE3EA, 0xD64545, 0x5A7FA8})},
        {"graphite", "Графит", false, make({0x17191C, 0x1C1F24, 0x202329, 0x2A2E35, 0x2D323A, 0xE8EAED, 0x8D949E, 0x5B93E8, 0xFFFFFF, 0x262A31, 0x35609F, 0xFFFFFF, 0xC3D5F0, 0x31353D, 0xE5675F, 0x9AA5B5})},
        {"midnight", "Полночь", false, make({0x0E1621, 0x121D2D, 0x17212F, 0x222F40, 0x243447, 0xE4ECF5, 0x7F91A8, 0x4EA3D9, 0xFFFFFF, 0x1A2738, 0x2B5278, 0xFFFFFF, 0xAFCBE6, 0x263548, 0xE76A6F, 0x6C8DB5})},
        {"forest", "Лес", false, make({0x121A16, 0x16231B, 0x18231D, 0x223128, 0x26372D, 0xE3EDE5, 0x85988B, 0x5FAF7A, 0x0D1A11, 0x1D2B23, 0x2F5A41, 0xF2FBF4, 0xB6D6C0, 0x29382F, 0xE4786C, 0x7FAE8C})},
        {"peach", "Персик", false, make({0xFBEBE1, 0xF8E0DC, 0xFFFAF6, 0xF8EEE7, 0xF7E9E0, 0x35251F, 0x93786D, 0xD9653B, 0xFFFFFF, 0xFFFFFF, 0xE0764C, 0xFFFFFF, 0xFFE3D6, 0xEEDDD3, 0xC93D3D, 0xC47A5A})},
        {"lavender", "Лаванда", false, make({0xEFEBFA, 0xE6E7FA, 0xFBFAFF, 0xF0EDF9, 0xEDE9F8, 0x251F3A, 0x7D7596, 0x7558D0, 0xFFFFFF, 0xFFFFFF, 0x8064D6, 0xFFFFFF, 0xE2D9FA, 0xE0DAF0, 0xCC4560, 0x8A74C4})},
        {"coffee", "Кофе", false, make({0x1B1512, 0x241B15, 0x261E19, 0x352A23, 0x3A2E26, 0xF0E6DC, 0xA39083, 0xD29A63, 0x23160B, 0x2D231D, 0x6B4A31, 0xFFF5EA, 0xE0C5AC, 0x3C3028, 0xE57A68, 0xB08B6C})},
        {"black", "Чёрная", false, make({0x000000, 0x000000, 0x0C0C0D, 0x1A1A1C, 0x1C1C1F, 0xEDEDEF, 0x82828A, 0x6E8BD8, 0xFFFFFF, 0x151517, 0x2C3F73, 0xFFFFFF, 0xB9C6EA, 0x222226, 0xE2605F, 0x5C5C66})},
        {"parchment", "Пергамент", true, make({0xE9DCB9, 0xDFCDA2, 0xF2E8CB, 0xE6D7AE, 0xE3D3A8, 0x3B2C16, 0x84704A, 0x8C4A1F, 0xFBF1D6, 0xF6EDD3, 0x7A5B30, 0xFBF1D6, 0xE2CFA4, 0xD1BD8E, 0xA8322A, 0x7A5B30})},
    };
    return list;
}

const ThemeInfo &themeById(const std::string &id) {
    for (const auto &t : themes()) if (id == t.id) return t;
    return themes().front();
}

Palette withAccent(const Palette &base, ImVec4 a) {
    Palette p = base;
    bool light = luminance(base.panel) > .5f;
    p.accent = a;
    p.onAccent = luminance(a) > .65f ? rgb(0x14161A) : rgb(0xFFFFFF);
    p.bubbleOut = light ? mix(a, rgb(0xFFFFFF), .06f) : mix(a, base.panel, .42f);
    p.textOut = luminance(p.bubbleOut) > .65f ? rgb(0x14161A) : rgb(0xFFFFFF);
    p.mutedOut = mix(p.textOut, p.bubbleOut, .22f);
    return p;
}
