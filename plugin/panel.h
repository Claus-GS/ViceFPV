// How the menu looks: the sunset at the top, a list of rows, and a foot that says what the row under the cursor does.
// It is ViceUnleashed's menu (mod/panel.lua and mod/letters.lua there), so the two mods look alike. menu.h says which
// rows there are; nothing here knows what a row is for. Sizes are in pixels of a window 720 high.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace panel {

// ---- the letters -----------------------------------------------------------------------------------------------------

// ADV: each letter's width from the space to the tilde, in thousandths of the text's size. MID: where the middle of a
// capital is, from the top of the line, as a part of that size.
struct Letters { float mid; short adv[95]; };
inline constexpr Letters kImpact{0.6135f, {
    176, 270, 370, 626, 547, 693, 576, 185, 313, 313, 281, 533, 168, 294, 185, 396, 536, 381, 502, 530, 500, 537,
    542, 392, 535, 542, 202, 202, 533, 533, 533, 525, 775, 508, 552, 554, 553, 416, 398, 551, 555, 288, 331, 537,
    380, 717, 542, 546, 502, 546, 539, 517, 461, 547, 523, 814, 482, 473, 397, 282, 396, 282, 483, 552, 333, 504,
    520, 495, 520, 511, 289, 519, 524, 274, 280, 478, 274, 771, 523, 511, 519, 518, 358, 471, 305, 522, 437, 669,
    434, 448, 351, 370, 271, 370, 525}};
inline constexpr Letters kRow{0.65f, {
    200, 302, 315, 642, 501, 802, 635, 153, 298, 298, 380, 465, 232, 364, 242, 417, 509, 313, 488, 478, 522, 478,
    479, 440, 484, 480, 304, 266, 465, 465, 465, 456, 789, 552, 542, 533, 545, 513, 489, 537, 557, 243, 512, 549,
    493, 627, 588, 544, 526, 521, 537, 513, 516, 557, 540, 771, 538, 528, 480, 366, 417, 366, 439, 457, 213, 478,
    498, 477, 498, 484, 333, 490, 491, 235, 231, 478, 219, 747, 491, 490, 502, 502, 342, 446, 328, 489, 460, 677,
    466, 446, 412, 334, 180, 334, 501}};
inline constexpr Letters kText{0.65f, {
    200, 295, 286, 634, 495, 808, 619, 141, 272, 272, 379, 468, 227, 360, 238, 395, 507, 309, 480, 471, 505, 471,
    472, 431, 478, 463, 291, 260, 468, 468, 468, 438, 791, 533, 540, 530, 544, 515, 487, 535, 560, 240, 507, 541,
    488, 623, 587, 542, 522, 516, 533, 507, 507, 559, 529, 762, 526, 514, 476, 355, 395, 355, 432, 445, 202, 471,
    492, 470, 492, 478, 326, 483, 487, 233, 227, 467, 213, 742, 487, 490, 497, 497, 341, 437, 322, 485, 445, 659,
    449, 432, 408, 313, 169, 313, 492}};
inline constexpr Letters kTitle{0.66f, {
    208, 327, 338, 543, 434, 667, 451, 191, 366, 366, 366, 415, 238, 317, 232, 378, 427, 228, 376, 411, 439, 388,
    411, 342, 400, 399, 338, 343, 342, 429, 342, 536, 718, 587, 684, 568, 785, 602, 581, 632, 750, 280, 642, 717,
    721, 772, 647, 638, 722, 680, 733, 668, 567, 740, 668, 896, 589, 665, 615, 366, 378, 366, 500, 385, 400, 407,
    373, 365, 412, 317, 360, 418, 393, 203, 221, 368, 258, 608, 391, 366, 391, 409, 349, 368, 215, 396, 364, 554,
    371, 390, 359, 439, 375, 439, 387}};

enum Font { ROWS, SMALL, BIG, kFonts };  // Barlow Semi Condensed SemiBold and Medium, Yellowtail

// A canvas draws in parts of the window:
//   box(x, y, w, h, rgba, round, line)      ROUND: its corners, LINE: only an outline that wide, parts of the height
//   shape(xy, n, rgba)                      a filled polygon
//   text(string, x, y, size, rgba, align, font)
//   image(name, x, y, w, h)                 false: there is no such picture
//   has(font)                               false: it is drawn in Impact
//   shape_of_window()                       its width over its height

enum class Kind { PAGE, ACTION, SWITCH, PICK, SLIDER };
struct Row {
    Kind kind;
    std::string text, value, tip;
    const char* icon = nullptr;
    bool on = false;         // a switch
    float part = -1;         // a slider: how far along, 0 to 1
    float mark = -2;         // a stick: where it is now, -1 to 1, in the middle of the row
};
struct Hint { char button; const char* text; };  // a Cross, b Circle, x Square, < both arrows
enum class Prompts { KEYS, XBOX, PLAYSTATION };
struct Look {
    std::string title, status;   // STATUS: the line under the banner, or none
    uint32_t statusColor = 0;
    std::string tip;             // at the foot
    std::string note;            // in place of the hints, while a row waits for a button
    std::vector<Hint> hints;
    Prompts prompts = Prompts::PLAYSTATION;
    bool live = false;           // the radio's sticks and channels, moving, under the banner
    bool radio = false;
    std::string missing;         // what is wrong while there is no radio
    float sticks[4] = {};        // roll, pitch, throttle, yaw, as they fly the drone
    float channels[8] = {};      // CH1 to CH8 as they come in
};

constexpr uint32_t kGood = 0x7DF5B0FF, kWarn = 0xFFB000FF;

namespace in {
constexpr float X = 48, Y = 40, W = 360, BANNER = 84, STATUS = 36, LIST = 352, ROW = 44, FOOT = 66, LIVE = 128;
constexpr uint32_t WHITE = 0xFFF4F8FF, SUN = 0xFFD45AFF, TIP = 0xFFD3E4FF, HINT = 0xE8BFD4FF, BACK = 0x1C0B26F2, DARK = 0x120619FF,
                   HOT = 0xD01870FF, OFF = 0xB98AA8FF, TRACK = 0xFFFFFF33, INK = 0x1C0B26FF, SHADE = 0x3A1040FF, BAR = 0x8A4A80FF;
}

// The first row shown of N, so that the cursor's is: as few rows as it takes go by.
inline int scroll(int first, int hot, int n) {
    const int fit = int(in::LIST / in::ROW);
    if (hot < first) first = hot;
    if (hot >= first + fit) first = hot - fit + 1;
    return std::max(0, std::min(first, n - fit));
}

template <class Canvas>
class Painter {
public:
    explicit Painter(Canvas& to) : to_(to), kx_(1 / (720 * to.shape_of_window())) {}

    void draw(const Look& look, const std::vector<Row>& rows, int hot, int first) {
        using namespace in;
        const int n = int(rows.size()), shown = std::min(int(LIST / ROW), n);
        const float top = Y + BANNER + (look.status.empty() ? 0 : STATUS) + (look.live ? LIVE : 0) + 6, h = ROW * float(shown), foot = top + h + 6;
        box(X, Y + 4, W, foot + FOOT - Y - 4, BACK, 10);
        banner(look.title);
        if (!look.status.empty()) {
            const float mid = Y + BANNER + 21;
            box(X + 18, mid - 4, 8, 8, look.statusColor, 4);
            const Fit t = fit(ROWS, look.status, 15, 12, W - 54);
            words(ROWS, t.text, X + 36, mid, t.size, look.statusColor);
        }
        if (look.live) live(look, Y + BANNER + (look.status.empty() ? 0 : STATUS));
        for (int i = 0; i < shown; i++) row(rows[size_t(first + i)], top + ROW * float(i), first + i == hot);
        if (n > shown) box(X + W - 5, top + h * float(first) / float(n), 3, h * float(shown) / float(n), BAR, 1.5f);
        box(X, foot, W, FOOT, DARK, 10), box(X, foot, W, 20, DARK);  // (its upper corners are square)
        if (!look.tip.empty()) {
            const Fit t = fit(SMALL, look.tip, 15, 12, W - 36);
            words(SMALL, t.text, X + 18, foot + 19, t.size, TIP);
        }
        const float mid = foot + 45;
        if (!look.note.empty()) return words(ROWS, look.note, X + 18, mid, 14, HINT);
        float x = X + 18;
        for (const Hint& i : look.hints) {
            x += glyph(i.button, look.prompts, x, mid) + 6;
            words(ROWS, i.text, x, mid, 14, HINT);
            x += width(ROWS, i.text, 14) + 18;
        }
    }

    float width(Font font, const std::string& t, float size) const {
        const Letters& l = letters(font);
        int w = 0;
        for (const char ch : t) {  // (a letter that isn't in the list, the degree sign, counts as a narrow one)
            const auto c = static_cast<unsigned char>(ch);
            w += c < 128 ? (c >= 32 && c < 127 ? l.adv[c - 32] : 500) : c >= 192 ? 400 : 0;
        }
        return float(w) * size / 1000;
    }

private:
    struct Fit { std::string text; float size, w; };
    // T and the size it goes into ROOM at: smaller, down to LEAST, and then cut short
    Fit fit(Font font, std::string t, float size, float least, float room) const {
        float w = width(font, t, size);
        if (w <= room) return {t, size, w};
        size = std::max(least, size * room / w), w = width(font, t, size);
        if (w <= room + 0.01f) return {t, size, w};
        while (t.size() > 1 && width(font, t + "..", size) > room) {
            do t.pop_back(); while (t.size() > 1 && (static_cast<unsigned char>(t.back()) & 0xC0) == 0xC0);  // (no half letter)
        }
        t += "..";
        return {t, size, width(font, t, size)};
    }
    const Letters& letters(Font f) const { return !to_.has(f) ? kImpact : f == ROWS ? kRow : f == SMALL ? kText : kTitle; }

    void box(float x, float y, float w, float h, uint32_t rgba, float round = 0, float line = 0) {
        to_.box(x * kx_, y * ky_, w * kx_, h * ky_, rgba, round * ky_, line * ky_);
    }
    void shape(uint32_t rgba, std::initializer_list<float> xy) {
        float p[16];
        int n = 0;
        for (const float v : xy) p[n] = v * (n % 2 ? ky_ : kx_), n++;
        to_.shape(p, n / 2, rgba);
    }
    void stroke(float x1, float y1, float x2, float y2, float w, uint32_t rgba) {
        const float dx = x2 - x1, dy = y2 - y1, n = w / 2 / std::sqrt(dx * dx + dy * dy), nx = -dy * n, ny = dx * n;
        shape(rgba, {x1 + nx, y1 + ny, x2 + nx, y2 + ny, x2 - nx, y2 - ny, x1 - nx, y1 - ny});
    }
    // The middle of its capitals at MID; ALIGN: X is its left (0), middle (1) or right (2)
    void words(Font font, const std::string& t, float x, float mid, float size, uint32_t rgba, int align = 0) {
        to_.text(t.c_str(), x * kx_, (mid - letters(font).mid * size) * ky_, size * ky_, rgba, align, font);
    }
    bool image(const std::string& name, float x, float y, float w, float h) {
        return to_.image(name.c_str(), x * kx_, y * ky_, w * kx_, h * ky_);
    }

    void banner(const std::string& title) {
        using namespace in;
        if (!image("banner.png", X, Y, W, BANNER)) box(X, Y, W, BANNER, 0xD63A86FF, 10);
        const Fit t = fit(BIG, title, 37, 24, W - 96);
        const float mid = Y + 39;
        words(BIG, t.text, X + 18, mid + 2, t.size, SHADE), words(BIG, t.text, X + 19, mid + 1, t.size, SHADE);
        words(BIG, t.text, X + 18, mid, t.size, WHITE);
    }

    // The radio as it is now: both sticks as in mode 2 (left: throttle and yaw), and every channel between them.
    void live(const Look& look, float y) {
        using namespace in;
        constexpr float SIZE = 100;
        const float top = y + 14;
        if (!look.radio) {
            box(X + 18, top, W - 36, SIZE, TRACK, 8, 1.5f);
            words(ROWS, look.missing, X + W / 2, top + 36, 17, kWarn, 1);
            return words(SMALL, "Plug it in, turn it on, pick USB Joystick", X + W / 2, top + 63, 15, TIP, 1);
        }
        stick(X + 18, top, SIZE, look.sticks[3], look.sticks[2]), stick(X + W - 18 - SIZE, top, SIZE, look.sticks[0], look.sticks[1]);
        const float left = X + 18 + SIZE + 12, wide = W - 36 - 2 * SIZE - 24, from = left + 13, track = wide - 13;
        for (int i = 0; i < 8; i++) {
            const float mid = top + 6 + 12.57f * float(i), v = std::clamp(look.channels[i], -1.f, 1.f), zero = from + track / 2;
            words(ROWS, std::string(1, char('1' + i)), left, mid, 12, TIP);
            box(from, mid - 3, track, 6, TRACK, 3);
            const float to = zero + track / 2 * v, w = std::fabs(to - zero);
            if (w >= 1) box(std::min(zero, to), mid - 3, w, 6, SUN);
            box(zero - 0.75f, mid - 4, 1.5f, 8, WHITE);
        }
    }
    void stick(float x, float y, float size, float across, float up) {
        using namespace in;
        const float half = size / 2, reach = half - 11, cx = x + half, cy = y + half;
        const float px = cx + reach * std::clamp(across, -1.f, 1.f), py = cy - reach * std::clamp(up, -1.f, 1.f);
        box(x, y, size, size, DARK, 12), box(x, y, size, size, BAR, 12, 1.5f);
        box(cx - 0.75f, y + 8, 1.5f, size - 16, TRACK), box(x + 8, cy - 0.75f, size - 16, 1.5f, TRACK);
        if (std::hypot(px - cx, py - cy) > 2) stroke(cx, cy, px, py, 5, HOT);
        box(px - 9, py - 9, 18, 18, HOT, 9), box(px - 9, py - 9, 18, 18, SUN, 9, 2.5f);
    }

    void row(const Row& r, float y, bool hot) {
        using namespace in;
        float x = X + 18, right = X + W - 18;
        const float mid = y + ROW / 2;
        const uint32_t ink = hot ? WHITE : SUN;
        if (hot) box(X + 8, y, W - 16, ROW, HOT, 6);
        if (r.icon) image(std::string("icon-") + r.icon + (hot ? "-on.png" : ".png"), x, y + 10, 24, 24), x += 36;
        if (r.kind == Kind::SWITCH) {
            const float at = X + W - 56;
            const uint32_t c = r.on ? SUN : hot ? TIP : OFF;
            box(at, y + 12, 38, 20, c, 10, r.on ? 0.f : 2.f);
            box(r.on ? at + 22 : at + 4, y + 16, 12, 12, r.on ? INK : c, 6);
            right = at - 10;
        } else if (r.kind == Kind::PAGE) {
            stroke(right - 7, mid - 6, right - 1, mid, 2, WHITE), stroke(right - 1, mid, right - 7, mid + 6, 2, WHITE);
            right -= 20;
        }
        float room = right - x;
        const float wide = width(ROWS, r.text, 17);
        if (r.kind == Kind::PICK || r.kind == Kind::SLIDER) {
            // (the value between two arrows; its box is 44 wide at the least, so a number that grows moves nothing)
            const Fit t = fit(ROWS, r.value, 16, 12, std::max(60.f, W - 36 - wide - 58));
            const float w = std::max(44.f, t.w), edge = X + W - 8, less = edge - 56 - w;
            shape(ink, {edge - 18, mid - 7, edge - 18, mid + 7, edge - 10, mid});
            shape(ink, {less + 18, mid - 7, less + 18, mid + 7, less + 10, mid});
            words(ROWS, t.text, edge - 28 - w / 2, mid, t.size, ink, 1);
            room = less - x + 4;
        } else if (!r.value.empty()) {
            const Font font = r.icon ? SMALL : ROWS;
            const Fit t = fit(font, r.value, 15, 12, std::max(room * 0.4f, room - wide - 12));
            words(font, t.text, right, mid, t.size, ink, 2);
            room -= t.w + 10;
        }
        const Fit t = fit(ROWS, r.text, 17, 13, room);
        words(ROWS, t.text, x, mid, t.size, WHITE);
        const float track = W - 36;
        if (r.part >= 0) {
            box(X + 18, y + ROW - 7, track, 3, TRACK, 1.5f);
            const float w = track * std::min(1.f, r.part);
            if (w >= 1) box(X + 18, y + ROW - 7, w, 3, ink, w >= 3 ? 1.5f : 0.f);
        } else if (r.mark >= -1.5f) {
            const float at = X + 130, half = 36;
            box(at - half, mid - 2, half * 2, 4, TRACK, 2);
            box(at + (half - 2) * std::clamp(r.mark, -1.f, 1.f) - 2, mid - 8, 4, 16, ink, 2);
        }
    }

    // The foot's little pictures of the buttons, as on the pad in use, or the keys' names. Gives its width.
    float glyph(char b, Prompts how, float x, float mid) {
        using namespace in;
        if (b == '<') {
            shape(WHITE, {x + 7, mid - 6, x + 7, mid + 6, x, mid}), shape(WHITE, {x + 11, mid - 6, x + 11, mid + 6, x + 18, mid});
            return 18;
        }
        if (how == Prompts::KEYS) {
            const char* const name = b == 'a' ? "Enter" : b == 'b' ? "Esc" : "Del";
            words(ROWS, name, x, mid, 14, WHITE);
            return width(ROWS, name, 14);
        }
        if (how == Prompts::XBOX) {
            box(x, mid - 8, 16, 16, WHITE, 8, 1.5f);
            words(ROWS, b == 'a' ? "A" : b == 'b' ? "B" : "X", x + 8, mid, 11, WHITE, 1);
            return 16;
        }
        if (b == 'a') {
            stroke(x + 2, mid - 4.5f, x + 11, mid + 4.5f, 2, WHITE), stroke(x + 11, mid - 4.5f, x + 2, mid + 4.5f, 2, WHITE);
            return 13;
        }
        box(x, mid - (b == 'b' ? 7 : 6), b == 'b' ? 14 : 12, b == 'b' ? 14 : 12, WHITE, b == 'b' ? 7 : 1, 2);
        return b == 'b' ? 14 : 12;
    }

    Canvas& to_;
    float kx_;
    static constexpr float ky_ = 1 / 720.f;
};

}  // namespace panel
