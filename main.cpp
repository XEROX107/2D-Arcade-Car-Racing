#include "raylib.h"
#include <string>
#include <vector>
#include <cstdlib>
#include <ctime>
#include <cmath>

const int SCREEN_WIDTH = 1000;
const int SCREEN_HEIGHT = 700;

// Fullscreen presentation: the game is still rendered at its original
// virtual resolution, then uniformly scaled and centred on the monitor.
float gGameScale = 1.0f;
float gGameOffsetX = 0.0f;
float gGameOffsetY = 0.0f;

Vector2 GetVirtualMousePosition()
{
    Vector2 mouse = GetMousePosition();
    mouse.x = (mouse.x - gGameOffsetX) / gGameScale;
    mouse.y = (mouse.y - gGameOffsetY) / gGameScale;
    return mouse;
}

const float ROAD_LEFT = 270.0f;
const float ROAD_RIGHT = 775.0f;
const float ROAD_CENTER = (ROAD_LEFT + ROAD_RIGHT) / 2.0f;

// ---------- gameplay tuning ----------
const float BASE_SPEED = 250.0f;
const float MAX_THROTTLE = 180.0f;    // accelerator bonus speed
const float MIN_THROTTLE = -90.0f;    // brake penalty speed
const float FUEL_RELOAD_TIME = 20.0f; // seconds between nitro reloads
const float LEVEL_TIME = 35.0f;       // seconds per level ...
const float LEVEL_DISTANCE = 800.0f;  // ... or metres per level (whichever first)
const int MAX_LEVEL = 10;
const int MAX_HEALTH = 3;
const float PICKUP_INTERVAL = 15.0f;    // seconds between bonus drops
const float PICKUP_FUEL_AMOUNT = 50.0f; // nitro fuel given by a fuel can

const Color DARK_BG = {5, 8, 22, 255};
const Color PANEL_BG = {10, 18, 42, 245};
const Color NEON_BLUE = {0, 190, 255, 255};
const Color NEON_PINK = {255, 0, 200, 255};
const Color NEON_PURPLE = {120, 50, 255, 255};
const Color NEON_GREEN = {0, 255, 140, 255};
const Color NEON_ORANGE = {255, 150, 0, 255};
const Color NEON_RED = {255, 60, 80, 255};

// Every level gets its own neon accent colour
const Color LEVEL_COLORS[6] = {
    NEON_BLUE, NEON_PINK, NEON_GREEN,
    NEON_ORANGE, NEON_PURPLE, NEON_RED};

// Traffic vehicle types
enum VehicleType
{
    VEH_SEDAN = 0,
    VEH_TAXI,
    VEH_SPORTS,
    VEH_BIKE,
    VEH_TRUCK,
    VEH_BUS,
    VEH_POLICE
};

struct TrafficCar
{
    Rectangle body;
    float speed;
    Color color;
    int type;
};

struct HealthPickup
{
    Rectangle body;
    float speed;
    bool active;
};

// Bonus items that drop onto the road
enum PickupType
{
    PICKUP_FUEL = 0,
    PICKUP_LIFE
};

struct Pickup
{
    Rectangle body;
    int type;
};

enum GameState
{
    MENU,
    CONTROLS,
    PLAYING,
    PAUSED,
    GAME_OVER
};

// ==========================================
// SMALL HELPERS
// ==========================================

float ClampF(float v, float lo, float hi)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

float MoveToward(float current, float target, float maxDelta)
{
    if (current < target)
    {
        current += maxDelta;
        if (current > target)
            current = target;
    }
    else if (current > target)
    {
        current -= maxDelta;
        if (current < target)
            current = target;
    }
    return current;
}

unsigned int HashInt(int n)
{
    unsigned int x = (unsigned int)n;
    x = (x << 13) ^ x;
    return (x * (x * x * 15731u + 789221u) + 1376312589u) & 0x7fffffffu;
}

Color GetLevelColor(int level)
{
    int index = (level - 1) % 6;
    if (index < 0)
        index = 0;
    return LEVEL_COLORS[index];
}

// DrawTriangle needs counter-clockwise vertices, this
// helper fixes the order automatically.
void DrawTriSafe(Vector2 a, Vector2 b, Vector2 c, Color color)
{
    float area = (b.x - a.x) * (c.y - a.y) -
                 (c.x - a.x) * (b.y - a.y);

    if (area > 0)
        DrawTriangle(a, c, b, color);
    else
        DrawTriangle(a, b, c, color);
}

// ==========================================
// UI HELPER FUNCTIONS
// ==========================================

void DrawNeonText(
    const char *text, int x, int y, int size, Color color)
{
    float a = color.a / 255.0f;

    Color glow = Fade(color, 0.22f * a);
    Color glow2 = Fade(color, 0.35f * a);

    DrawText(text, x - 2, y, size, glow);
    DrawText(text, x + 2, y, size, glow);
    DrawText(text, x, y - 2, size, glow);
    DrawText(text, x, y + 2, size, glow);
    DrawText(text, x - 1, y, size, glow2);
    DrawText(text, x + 1, y, size, glow2);

    DrawText(text, x, y, size, color);
}

void DrawNeonTextCentered(
    const char *text, int centerX, int y, int size, Color color)
{
    DrawNeonText(
        text, centerX - MeasureText(text, size) / 2,
        y, size, color);
}

void DrawNeonPanel(
    Rectangle bounds, Color fill, Color glow = NEON_BLUE)
{
    DrawRectangleRounded(
        {bounds.x + 5, bounds.y + 5,
         bounds.width, bounds.height},
        0.12f, 8, Color{0, 0, 0, 160});

    DrawRectangleRounded(
        bounds, 0.12f, 8, fill);

    DrawRectangleRoundedLines(
        {bounds.x - 2, bounds.y - 2,
         bounds.width + 4, bounds.height + 4},
        0.12f, 8, Fade(glow, 0.25f));

    DrawRectangleRoundedLines(
        bounds, 0.12f, 8, glow);

    DrawRectangleRoundedLines(
        {bounds.x + 4, bounds.y + 4,
         bounds.width - 8, bounds.height - 8},
        0.12f, 8, Fade(glow, 0.35f));
}

void DrawNeonButton(
    Rectangle bounds,
    const char *label,
    bool selected)
{
    Color background = selected
                           ? Color{0, 75, 115, 255}
                           : Color{12, 18, 42, 255};

    Color border = selected ? NEON_PINK : NEON_BLUE;
    Color textColor = selected ? WHITE : SKYBLUE;

    DrawRectangleRounded(
        {bounds.x + 4, bounds.y + 4,
         bounds.width, bounds.height},
        0.2f, 10, Color{0, 0, 0, 170});

    DrawRectangleRounded(
        bounds, 0.2f, 10, background);

    if (selected)
    {
        DrawRectangleRoundedLines(
            {bounds.x - 2, bounds.y - 2,
             bounds.width + 4, bounds.height + 4},
            0.2f, 10, Fade(NEON_PINK, 0.35f));
    }

    DrawRectangleRoundedLines(
        bounds, 0.2f, 10, border);

    int textWidth = MeasureText(label, 25);

    DrawText(
        label,
        (int)(bounds.x + (bounds.width - textWidth) / 2),
        (int)(bounds.y + 13),
        25,
        textColor);

    if (selected)
    {
        DrawText(
            ">",
            (int)bounds.x + 18,
            (int)bounds.y + 12,
            27,
            NEON_PINK);
    }
}
void DrawNeonBar(
    int x, int y, int width, int height,
    float value, Color barColor)
{
    if (value < 0)
        value = 0;
    if (value > 100)
        value = 100;

    DrawRectangle(
        x, y, width, height,
        Color{35, 40, 60, 255});

    DrawRectangle(
        x, y,
        (int)(width * value / 100.0f),
        height,
        barColor);

    // bright top edge for a glossy neon look
    DrawRectangle(
        x, y,
        (int)(width * value / 100.0f),
        2,
        Fade(WHITE, 0.35f));

    // segment ticks
    for (int s = 1; s < 10; s++)
    {
        int tx = x + width * s / 10;
        DrawLine(tx, y, tx, y + height, Fade(BLACK, 0.45f));
    }

    DrawRectangleLines(
        x, y, width, height,
        Color{100, 150, 190, 255});
}
bool IsButtonClicked(Rectangle bounds)
{
    return CheckCollisionPointRec(
               GetVirtualMousePosition(), bounds) &&
           IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

// ==========================================
// CITY NEON BACKGROUND
// ==========================================

// One column of neon rooftops that scrolls with the road.
// Every row is generated from a hash, so the city looks
// different but never needs to be stored.
void DrawCityColumn(
    float x0, float colWidth, float scroll,
    Color accent, float time, int salt,
    bool roadOnRight, bool nearRoad)
{
    const float ROW = 140.0f;

    int baseRow = (int)(scroll / ROW);
    float off = fmodf(scroll, ROW);

    Color fills[3] = {
        {14, 18, 40, 255},
        {20, 14, 44, 255},
        {10, 22, 44, 255}};

    Color trims[4] = {NEON_BLUE, NEON_PINK, NEON_PURPLE, accent};

    for (int i = -1; i < 6; i++)
    {
        int rowId = baseRow - i;
        unsigned int h = HashInt(rowId * 7 + salt * 131);

        float y = i * ROW + off;
        float bh = 94.0f + (float)(h % 30);
        float bw = colWidth - 14.0f - (float)((h >> 3) % 14);

        float bx = roadOnRight
                       ? (x0 + colWidth - 7.0f - bw)
                       : (x0 + 7.0f);

        float by = y + (ROW - bh) / 2.0f;

        Color fill = fills[(h >> 5) % 3];
        Color trim = trims[(h >> 9) % 4];

        DrawRectangle(
            (int)bx, (int)by, (int)bw, (int)bh, fill);

        DrawRectangleLines(
            (int)bx, (int)by, (int)bw, (int)bh,
            Fade(trim, 0.85f));

        DrawRectangleLines(
            (int)bx + 2, (int)by + 2,
            (int)bw - 4, (int)bh - 4,
            Fade(trim, 0.25f));

        // rooftop machinery
        DrawRectangle(
            (int)bx + 8, (int)by + 8, 22, 14,
            Color{26, 32, 62, 255});

        DrawRectangleLines(
            (int)bx + 8, (int)by + 8, 22, 14,
            Fade(trim, 0.5f));

        DrawCircle(
            (int)(bx + bw - 18), (int)by + 16, 8,
            Color{24, 30, 58, 255});

        DrawCircleLines(
            (int)(bx + bw - 18), (int)by + 16, 8,
            Fade(trim, 0.5f));

        // glowing skylights
        int cols = (int)((bw - 16.0f) / 14.0f);

        for (int r = 0; r < 5; r++)
        {
            float wy = by + 30.0f + r * 12.0f;

            if (wy + 7.0f > by + bh - 6.0f)
                break;

            for (int c = 0; c < cols; c++)
            {
                unsigned int wh =
                    HashInt(rowId * 53 + c * 11 + r * 17 + salt);

                bool lit = (wh % 5) < 3;

                if (lit && (wh % 17) == 0)
                    lit = sinf(time * 3.0f + (float)(wh % 10)) > 0.0f;

                Color wc = lit
                               ? Fade(trim, 0.75f)
                               : Color{24, 28, 52, 255};

                DrawRectangle(
                    (int)(bx + 8.0f + c * 14.0f),
                    (int)wy, 8, 6, wc);
            }
        }

        // vertical neon sign facing the road
        if (nearRoad && (h % 3) == 0)
        {
            Color sc = trims[(h >> 12) % 4];

            float sx = roadOnRight ? (bx + bw - 3.0f) : (bx - 1.0f);

            DrawRectangle(
                (int)sx - 4, (int)by + 12,
                10, (int)bh - 24, Fade(sc, 0.15f));

            DrawRectangle(
                (int)sx, (int)by + 12,
                3, (int)bh - 24, sc);
        }
    }
}

void DrawCityBackground(float scroll, float time, Color accent)
{
    DrawRectangleGradientV(
        0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
        Color{4, 6, 20, 255},
        Color{18, 8, 42, 255});

    // left side of the city
    DrawCityColumn(0, 125, scroll, accent, time, 1, true, false);
    DrawCityColumn(125, 125, scroll, accent, time, 2, true, true);

    // right side of the city
    DrawCityColumn(790, 105, scroll, accent, time, 3, false, true);
    DrawCityColumn(895, 105, scroll, accent, time, 4, false, false);

    // sidewalks
    DrawRectangle(250, 0, 20, SCREEN_HEIGHT, Color{28, 30, 52, 255});
    DrawRectangle(775, 0, 15, SCREEN_HEIGHT, Color{28, 30, 52, 255});

    // street lamps
    float lampOffset = fmodf(scroll, 100.0f);

    for (int i = -1; i < 8; i++)
    {
        int y = (int)(i * 100 + lampOffset);

        DrawCircle(258, y, 16, Fade(accent, 0.10f));
        DrawCircle(258, y, 8, Fade(accent, 0.30f));
        DrawCircle(258, y, 3, WHITE);

        DrawCircle(783, y, 16, Fade(NEON_PINK, 0.10f));
        DrawCircle(783, y, 8, Fade(NEON_PINK, 0.30f));
        DrawCircle(783, y, 3, WHITE);
    }
}

void DrawRoad(
    float roadOffset, float scroll,
    Color accent, float speedFx)
{
    DrawRectangle(
        (int)ROAD_LEFT, 0,
        (int)(ROAD_RIGHT - ROAD_LEFT),
        SCREEN_HEIGHT,
        Color{22, 23, 38, 255});

    // glow near both road edges
    DrawRectangleGradientH(
        (int)ROAD_LEFT, 0, 70, SCREEN_HEIGHT,
        Fade(accent, 0.28f), Fade(accent, 0.0f));

    DrawRectangleGradientH(
        (int)ROAD_RIGHT - 70, 0, 70, SCREEN_HEIGHT,
        Fade(NEON_PINK, 0.0f), Fade(NEON_PINK, 0.28f));

    // light spilled on the road by the street lamps
    float lampOffset = fmodf(scroll, 100.0f);

    for (int i = -1; i < 8; i++)
    {
        int y = (int)(i * 100 + lampOffset);

        DrawRectangleGradientH(
            (int)ROAD_LEFT, y - 16, 50, 32,
            Fade(accent, 0.18f), Fade(accent, 0.0f));

        DrawRectangleGradientH(
            (int)ROAD_RIGHT - 50, y - 16, 50, 32,
            Fade(NEON_PINK, 0.0f), Fade(NEON_PINK, 0.18f));
    }

    // neon road edges
    DrawRectangle((int)ROAD_LEFT, 0, 5, SCREEN_HEIGHT, accent);
    DrawRectangle((int)ROAD_RIGHT - 5, 0, 5, SCREEN_HEIGHT, NEON_PINK);

    // dashed lane dividers (3 lanes)
    float laneWidth = (ROAD_RIGHT - ROAD_LEFT) / 3.0f;

    for (int lane = 1; lane <= 2; lane++)
    {
        float x = ROAD_LEFT + laneWidth * lane;

        for (int i = -1; i < 8; i++)
        {
            float lineY = i * 100 + roadOffset;

            DrawRectangle(
                (int)x - 3, (int)lineY, 6, 50,
                Color{190, 200, 230, 200});
        }
    }

    // speed streaks when accelerating / using nitro
    if (speedFx > 0.02f)
    {
        for (int i = 0; i < 18; i++)
        {
            unsigned int h = HashInt(i * 17 + 3);

            float x = ROAD_LEFT + 10.0f + (float)(h % 480);
            float len = 30.0f + (float)((h / 7) % 50);
            float y = fmodf(
                          (float)((h / 13) % 760) + scroll * 1.6f,
                          780.0f) -
                      60.0f;

            DrawRectangle(
                (int)x, (int)y, 2, (int)len,
                Fade(WHITE, 0.25f * speedFx));
        }
    }
}

// ==========================================
// TRAFFIC VEHICLES
// ==========================================

// Which vehicle types can appear depends on the level
int PickTrafficType(int level)
{
    int pool[16];
    int n = 0;

    pool[n++] = VEH_SEDAN;
    pool[n++] = VEH_SEDAN;
    pool[n++] = VEH_TAXI;
    pool[n++] = VEH_BIKE;

    if (level >= 2)
    {
        pool[n++] = VEH_SPORTS;
        pool[n++] = VEH_SPORTS;
    }

    if (level >= 3)
    {
        pool[n++] = VEH_TRUCK;
        pool[n++] = VEH_POLICE;
    }

    if (level >= 4)
    {
        pool[n++] = VEH_BUS;
        pool[n++] = VEH_SPORTS;
    }

    return pool[std::rand() % n];
}

TrafficCar MakeTrafficCar(
    int type, float centerX, float gameSpeed)
{
    static const Color sedanColors[5] = {
        RED, ORANGE, PURPLE, {0, 200, 120, 255}, {255, 70, 140, 255}};

    static const Color sportsColors[3] = {
        {0, 255, 140, 255}, {255, 60, 120, 255}, {255, 150, 0, 255}};

    static const Color bikeColors[3] = {
        {255, 230, 0, 255}, {0, 255, 200, 255}, {255, 90, 0, 255}};

    static const Color truckColors[3] = {
        {200, 60, 60, 255}, {60, 110, 200, 255}, {230, 140, 30, 255}};

    static const Color busColors[3] = {
        {0, 170, 140, 255}, {70, 120, 255, 255}, {200, 60, 200, 255}};

    TrafficCar car;
    car.type = type;

    float w = 46.0f;
    float h = 82.0f;

    switch (type)
    {
    case VEH_SPORTS:
        w = 44.0f;
        h = 78.0f;
        break;
    case VEH_BIKE:
        w = 24.0f;
        h = 60.0f;
        break;
    case VEH_TRUCK:
        w = 56.0f;
        h = 130.0f;
        break;
    case VEH_BUS:
        w = 58.0f;
        h = 150.0f;
        break;
    default:
        break;
    }

    car.body = {centerX - w / 2.0f, -h, w, h};

    switch (type)
    {
    case VEH_TAXI:
        car.speed = gameSpeed + 20.0f + (float)(std::rand() % 60);
        car.color = {255, 200, 0, 255};
        break;

    case VEH_SPORTS:
        car.speed = gameSpeed + 90.0f + (float)(std::rand() % 80);
        car.color = sportsColors[std::rand() % 3];
        break;

    case VEH_BIKE:
        car.speed = gameSpeed + 60.0f + (float)(std::rand() % 80);
        car.color = bikeColors[std::rand() % 3];
        break;

    case VEH_TRUCK: // slow, same direction as the player
        car.speed = gameSpeed - 70.0f + (float)(std::rand() % 20);
        car.color = truckColors[std::rand() % 3];
        break;

    case VEH_BUS: // slow, same direction as the player
        car.speed = gameSpeed - 90.0f + (float)(std::rand() % 20);
        car.color = busColors[std::rand() % 3];
        break;

    case VEH_POLICE:
        car.speed = gameSpeed + 70.0f + (float)(std::rand() % 50);
        car.color = {235, 238, 245, 255};
        break;

    default: // sedan
        car.speed = gameSpeed + (float)(std::rand() % 100);
        car.color = sedanColors[std::rand() % 5];
        break;
    }

    return car;
}

void DrawHeadlights(int x, int y, int w, int h)
{
    DrawCircle(x + 9, y + h - 5, 9, Fade(YELLOW, 0.15f));
    DrawCircle(x + w - 9, y + h - 5, 9, Fade(YELLOW, 0.15f));

    DrawRectangle(x + 5, y + h - 8, 8, 5, YELLOW);
    DrawRectangle(x + w - 13, y + h - 8, 8, 5, YELLOW);
}

void DrawTaillights(int x, int y, int w, int h)
{
    DrawCircle(x + 8, y + h - 3, 8, Fade(RED, 0.18f));
    DrawCircle(x + w - 8, y + h - 3, 8, Fade(RED, 0.18f));

    DrawRectangle(x + 3, y + h - 6, 10, 4, RED);
    DrawRectangle(x + w - 13, y + h - 6, 10, 4, RED);
}

void DrawTrafficVehicle(const TrafficCar &car, float time)
{
    Rectangle b = car.body;

    int x = (int)b.x;
    int y = (int)b.y;
    int w = (int)b.width;
    int h = (int)b.height;

    Color dark = {5, 15, 35, 255};

    switch (car.type)
    {
    case VEH_TAXI:
        DrawRectangleRounded(b, 0.2f, 8, car.color);
        DrawRectangle(x + 8, y + 15, w - 16, 22, dark);

        // roof sign
        DrawRectangle(x + 14, y + 40, 18, 7, WHITE);
        DrawRectangle(x + 16, y + 42, 14, 3, Color{255, 120, 0, 255});

        // checker stripe
        for (int k = 0; k < 5; k++)
        {
            DrawRectangle(
                x + 3 + k * 8, y + 56, 8, 4,
                (k % 2 == 0) ? BLACK : WHITE);
        }

        DrawHeadlights(x, y, w, h);
        break;

    case VEH_SPORTS:
        DrawRectangleRounded(b, 0.35f, 8, car.color);

        DrawRectangle(x + w / 2 - 6, y + 4, 4, h - 8, WHITE);
        DrawRectangle(x + w / 2 + 2, y + 4, 4, h - 8, WHITE);

        DrawRectangle(x + 9, y + 24, w - 18, 14, dark);

        DrawCircle(x + 9, y + h - 5, 9, Fade(WHITE, 0.15f));
        DrawCircle(x + w - 9, y + h - 5, 9, Fade(WHITE, 0.15f));
        DrawRectangle(x + 4, y + h - 7, 12, 4, WHITE);
        DrawRectangle(x + w - 16, y + h - 7, 12, 4, WHITE);
        break;

    case VEH_BIKE:
    {
        int cx = x + w / 2;

        DrawRectangleRounded(b, 0.5f, 6, car.color);

        DrawRectangle(x - 6, y + h - 24, w + 12, 4,
                      Color{60, 60, 70, 255});

        DrawCircle(cx, y + 26, 8, Color{20, 20, 30, 255});
        DrawCircle(cx, y + 22, 6, ColorBrightness(car.color, 0.3f));

        DrawCircle(cx, y + h - 3, 10, Fade(YELLOW, 0.18f));
        DrawRectangle(cx - 4, y + h - 6, 8, 5, YELLOW);
        break;
    }

    case VEH_TRUCK:
        // cab (front is the top because it drives away from you)
        DrawRectangleRounded(
            {b.x, b.y, b.width, 36.0f}, 0.25f, 6, car.color);
        DrawRectangle(x + 6, y + 6, w - 12, 12, dark);

        // cargo box
        DrawRectangle(x + 2, y + 40, w - 4, h - 42,
                      Color{175, 178, 190, 255});
        DrawRectangleLines(x + 2, y + 40, w - 4, h - 42,
                           Color{90, 92, 110, 255});

        for (int k = 1; k < 4; k++)
        {
            DrawLine(x + 2, y + 40 + k * 22,
                     x + w - 2, y + 40 + k * 22,
                     Color{110, 112, 130, 255});
        }

        DrawTaillights(x, y, w, h);
        break;

    case VEH_BUS:
        DrawRectangleRounded(b, 0.15f, 6, car.color);
        DrawRectangle(x + 6, y + 5, w - 12, 12, dark);

        for (int k = 0; k < 5; k++)
        {
            DrawRectangle(
                x + 8, y + 26 + k * 22, w - 16, 12,
                ColorBrightness(car.color, 0.25f));
        }

        DrawRectangle(x + 3, y + 22, 2, h - 34, Fade(WHITE, 0.5f));
        DrawRectangle(x + w - 5, y + 22, 2, h - 34, Fade(WHITE, 0.5f));

        DrawTaillights(x, y, w, h);
        break;

    case VEH_POLICE:
    {
        bool flash = ((int)(time * 8.0f)) % 2 == 0;

        Color left = flash ? Color{255, 30, 30, 255}
                           : Color{40, 60, 255, 255};
        Color right = flash ? Color{40, 60, 255, 255}
                            : Color{255, 30, 30, 255};

        DrawRectangleRounded(b, 0.2f, 8, car.color);
        DrawRectangle(x + 4, y + 44, w - 8, 16,
                      Color{20, 20, 30, 255});
        DrawRectangle(x + 8, y + 15, w - 16, 22, dark);

        DrawCircle(x + 13, y + 40, 12, Fade(left, 0.25f));
        DrawCircle(x + w - 13, y + 40, 12, Fade(right, 0.25f));
        DrawRectangle(x + 6, y + 38, 14, 6, left);
        DrawRectangle(x + w - 20, y + 38, 14, 6, right);

        DrawHeadlights(x, y, w, h);
        break;
    }

    default: // sedan
        DrawRectangleRounded(b, 0.15f, 8, car.color);
        DrawRectangle(x + 8, y + 15, w - 16, 22, dark);
        DrawRectangle(x + 10, y + 40, w - 20, 16,
                      ColorBrightness(car.color, -0.3f));
        DrawHeadlights(x, y, w, h);
        break;
    }
}

// ==========================================
// BONUS PICKUPS
// ==========================================

void DrawPickup(const Pickup &p, float time)
{
    float cx = p.body.x + p.body.width / 2.0f;
    float cy = p.body.y + p.body.height / 2.0f;

    float pulse = 0.5f + 0.5f * sinf(time * 6.0f);

    Color c = (p.type == PICKUP_LIFE)
                  ? Color{255, 60, 120, 255}
                  : NEON_GREEN;

    // pulsing glow
    DrawCircle((int)cx, (int)cy, 30.0f + 4.0f * pulse, Fade(c, 0.12f));
    DrawCircle((int)cx, (int)cy, 22.0f + 3.0f * pulse, Fade(c, 0.25f));

    if (p.type == PICKUP_LIFE)
    {
        // heart
        DrawCircle((int)cx - 7, (int)cy - 4, 9, c);
        DrawCircle((int)cx + 7, (int)cy - 4, 9, c);
        DrawTriSafe(
            {cx - 15.5f, cy - 1.0f},
            {cx + 15.5f, cy - 1.0f},
            {cx, cy + 17.0f}, c);

        // white plus sign
        DrawRectangle((int)cx - 1, (int)cy - 6, 3, 11, WHITE);
        DrawRectangle((int)cx - 5, (int)cy - 2, 11, 3, WHITE);
    }
    else
    {
        // fuel can
        DrawRectangleRounded(
            {cx - 13, cy - 13, 26, 28}, 0.25f, 6, c);
        DrawRectangle((int)cx + 3, (int)cy - 19, 8, 7, c);
        DrawText("F", (int)cx - 6, (int)cy - 10, 22,
                 Color{5, 15, 35, 255});
    }

    DrawCircleLines((int)cx, (int)cy, 19.0f, Fade(WHITE, 0.5f));
}

// ==========================================
// RESET GAME
// ==========================================

void ResetGame(
    float &playerX,
    float &roadOffset,
    std::vector<TrafficCar> &trafficCars,
    std::vector<HealthPickup> &healthPickups,
    float &healthSpawnTimer,
    float &spawnTimer,
    float &score,
    float &distance,
    float &gameSpeed,
    float &currentSpeed,
    int &health,
    float &damageCooldown,
    float &nitroFuel,
    float &nitroHeat,
    bool &nitroActive,
    bool &overheated,
    float &throttle,
    int &level,
    float &levelTimer,
    float &nextLevelDistance,
    float &fuelTimer,
    float &levelBanner,
    float &reloadFlash)
{
    playerX = SCREEN_WIDTH / 2.0f;
    roadOffset = 0.0f;
    healthPickups.clear();
    trafficCars.clear();

    spawnTimer = 0.0f;
    healthSpawnTimer = 0.0f;

    score = 0.0f;
    distance = 0.0f;

    gameSpeed = BASE_SPEED;
    currentSpeed = BASE_SPEED;

    health = MAX_HEALTH;
    damageCooldown = 0.0f;

    nitroFuel = 100.0f;
    nitroHeat = 0.0f;

    nitroActive = false;
    overheated = false;

    throttle = 0.0f;

    level = 1;
    levelTimer = 0.0f;
    nextLevelDistance = LEVEL_DISTANCE;

    fuelTimer = 0.0f;
    levelBanner = 0.0f;
    reloadFlash = 0.0f;
}

// ==========================================
// DRAW PLAYER CAR
// ==========================================

void DrawPlayerCar(
    float playerX,
    float playerY,
    float playerWidth,
    float playerHeight,
    bool nitroActive,
    bool showPlayer,
    bool accelerating,
    Color glow,
    float time)
{
    if (!showPlayer)
        return;

    float x = playerX - playerWidth / 2.0f;
    float y = playerY - playerHeight / 2.0f;
    float w = playerWidth;
    float h = playerHeight;
    float bottom = y + h;

    Rectangle playerBody = {x, y, w, h};

    // ---------- exhaust flames ----------
    if (nitroActive)
    {
        float len = 40.0f + 14.0f * sinf(time * 45.0f);

        DrawTriSafe(
            {playerX - 13, bottom - 2},
            {playerX + 13, bottom - 2},
            {playerX, bottom + len},
            Color{0, 140, 255, 210});

        DrawTriSafe(
            {playerX - 7, bottom - 2},
            {playerX + 7, bottom - 2},
            {playerX, bottom + len * 0.6f},
            Color{210, 240, 255, 255});
    }
    else if (accelerating)
    {
        float len = 14.0f + 5.0f * sinf(time * 35.0f);

        DrawTriSafe(
            {playerX - 9, bottom - 2},
            {playerX + 9, bottom - 2},
            {playerX, bottom + len},
            Color{255, 140, 0, 210});
    }

    // ---------- headlight beams ----------
    DrawTriSafe({x + 9, y + 2}, {x + 1, y - 55}, {x + 17, y - 55},
                Fade(WHITE, 0.07f));
    DrawTriSafe({x + w - 9, y + 2}, {x + w - 17, y - 55},
                {x + w - 1, y - 55}, Fade(WHITE, 0.07f));

    // ---------- underglow ----------
    if (nitroActive)
    {
        DrawRectangleRounded(
            {x - 12, y - 10, w + 24, h + 20},
            0.4f, 10, Color{0, 100, 255, 80});
    }

    DrawRectangleRounded(
        {x - 8, y - 6, w + 16, h + 12},
        0.4f, 10, Fade(glow, 0.18f));

    DrawRectangleRounded(
        {x - 4, y - 3, w + 8, h + 6},
        0.35f, 10, Fade(glow, 0.30f));

    // ---------- tyres ----------
    Color tire = {8, 8, 14, 255};

    DrawRectangle((int)x - 4, (int)y + 10, 6, 16, tire);
    DrawRectangle((int)(x + w) - 2, (int)y + 10, 6, 16, tire);
    DrawRectangle((int)x - 4, (int)(y + h) - 26, 6, 16, tire);
    DrawRectangle((int)(x + w) - 2, (int)(y + h) - 26, 6, 16, tire);

    // ---------- body ----------
    DrawRectangleRounded(
        playerBody, 0.35f, 10, Color{0, 190, 255, 255});

    DrawRectangle((int)x + 3, (int)y + 10, 3, (int)h - 20,
                  Color{0, 120, 190, 255});
    DrawRectangle((int)(x + w) - 6, (int)y + 10, 3, (int)h - 20,
                  Color{0, 120, 190, 255});

    // hood stripe
    DrawRectangle((int)playerX - 3, (int)y + 6, 6, 14, NEON_PINK);

    // windshield
    DrawRectangle((int)x + 7, (int)y + 21, (int)w - 14, 16,
                  Color{5, 15, 35, 255});
    DrawRectangle((int)x + 9, (int)y + 23, (int)w - 28, 4,
                  Fade(WHITE, 0.35f));

    // roof
    DrawRectangle((int)x + 7, (int)y + 37, (int)w - 14, 14,
                  Color{0, 140, 215, 255});

    // rear window
    DrawRectangle((int)x + 8, (int)y + 51, (int)w - 16, 12,
                  Color{5, 15, 35, 255});

    // trunk stripe
    DrawRectangle((int)playerX - 3, (int)y + 66, 6, 10, NEON_PINK);

    // headlights
    DrawRectangle((int)x + 4, (int)y + 2, 10, 6, WHITE);
    DrawRectangle((int)(x + w) - 14, (int)y + 2, 10, 6, WHITE);

    // tail lights
    DrawRectangle((int)x + 4, (int)(y + h) - 10, 9, 4, RED);
    DrawRectangle((int)(x + w) - 13, (int)(y + h) - 10, 9, 4, RED);

    // spoiler
    DrawRectangle((int)x + 2, (int)(y + h) - 4, (int)w - 4, 5,
                  Color{70, 20, 150, 255});
    DrawRectangle((int)x + 2, (int)(y + h) - 4, (int)w - 4, 1,
                  NEON_PINK);
}

// ==========================================
// MAIN
// ==========================================

int main()
{
    SetConfigFlags(FLAG_FULLSCREEN_MODE);
    int windowWidth = GetMonitorWidth(0);
    int windowHeight = GetMonitorHeight(0);

    InitWindow(
        windowWidth,
        windowHeight,
        "TURBO RUSH: Neon Street Racing");

    // Render the complete game at its original 1000 x 700 layout.
    // It is scaled uniformly and centred when displayed on the monitor.
    RenderTexture2D gameTarget =
        LoadRenderTexture(SCREEN_WIDTH, SCREEN_HEIGHT);
    SetTextureFilter(gameTarget.texture, TEXTURE_FILTER_BILINEAR);

    // ESC is used for pause / back, so it must not close the window
    SetExitKey(KEY_NULL);

    SetTargetFPS(60);

    // AUDIO SYSTEM
    InitAudioDevice();

    Music backgroundMusic =
        LoadMusicStream("assets/background_music.wav");

    Sound nitroSound =
        LoadSound("assets/nitro.wav");

    Sound collisionSound =
        LoadSound("assets/collision.wav");

    bool musicStarted = false;
    bool previousNitroActive = false;

    SetMusicVolume(backgroundMusic, 0.5f);
    SetSoundVolume(nitroSound, 0.7f);
    SetSoundVolume(collisionSound, 0.8f);

    std::srand((unsigned int)std::time(nullptr));

    // PLAYER
    float playerX = SCREEN_WIDTH / 2.0f;
    float playerY = SCREEN_HEIGHT - 150.0f;

    const float playerWidth = 46.0f;
    const float playerHeight = 82.0f;
    const float playerSpeed = 350.0f;

    // ROAD
    float roadOffset = 0.0f;
    float cityScroll = 0.0f;

    // TRAFFIC
    std::vector<TrafficCar> trafficCars;
    // HEALTH PICKUP SYSTEM
    std::vector<HealthPickup> healthPickups;

    float healthSpawnTimer = 0.0f;
    float healthSpawnInterval = 10.0f;

    float spawnTimer = 0.0f;
    float spawnInterval = 1.5f;

    // SCORE
    float score = 0.0f;
    float distance = 0.0f;
    int highScore = 0;
    bool newBest = false;

    float gameSpeed = BASE_SPEED;
    float currentSpeed = BASE_SPEED;

    // ACCELERATOR
    float throttle = 0.0f;
    bool accelDown = false;
    bool brakeDown = false;

    // LEVELS
    int level = 1;
    float levelTimer = 0.0f;
    float nextLevelDistance = LEVEL_DISTANCE;
    float levelBanner = 0.0f;
    bool bannerHealth = false;

    // HEALTH
    int health = 3;
    float damageCooldown = 0.0f;

    // NITRO
    float nitroFuel = 100.0f;
    float nitroHeat = 0.0f;

    bool nitroActive = false;
    bool overheated = false;
    bool nitroLocked = false;

    // FUEL RELOAD
    float fuelTimer = 0.0f;
    float reloadFlash = 0.0f;

    // BONUS PICKUPS
    std::vector<Pickup> pickups;
    float pickupTimer = 0.0f;
    float pickupMsgTimer = 0.0f;
    int pickupMsg = 0; // 1 = fuel, 2 = life, 3 = bonus score

    // GAME STATE
    GameState state = MENU;

    int menuSelection = 0;
    int pauseSelection = 0;
    int gameOverSelection = 0;

    // MENU BUTTONS
    Rectangle menuButtons[3] = {
        {330, 330, 340, 52},
        {330, 395, 340, 52},
        {330, 460, 340, 52}};

    // PAUSE BUTTONS
    Rectangle pauseButtons[3] = {
        {330, 335, 340, 48},
        {330, 395, 340, 48},
        {330, 455, 340, 48}};

    // GAME OVER BUTTONS
    Rectangle gameOverButtons[2] = {
        {310, 400, 380, 48},
        {310, 460, 380, 48}};

    // CONTROLS BACK BUTTON
    Rectangle controlsBackButton = {
        330, 560, 340, 48};

    // ON-SCREEN ACCELERATOR BUTTON
    Rectangle accelButton = {790, 560, 195, 66};

    // Starts a fresh run (used by menu, pause, game over and R key)
    auto startNewGame = [&]()
    {
        ResetGame(
            playerX, roadOffset, trafficCars,
            healthPickups, healthSpawnTimer,
            spawnTimer, score, distance,
            gameSpeed, currentSpeed, health,
            damageCooldown, nitroFuel, nitroHeat,
            nitroActive, overheated,
            throttle, level, levelTimer, nextLevelDistance,
            fuelTimer, levelBanner, reloadFlash);

        previousNitroActive = false;
        nitroLocked = IsKeyDown(KEY_SPACE);
        bannerHealth = false;
        newBest = false;
        spawnInterval = 1.5f;

        pickups.clear();
        pickupTimer = 0.0f;
        pickupMsgTimer = 0.0f;

        state = PLAYING;
        ResumeMusicStream(backgroundMusic);
    };

    // ======================================
    // GAME LOOP
    // ======================================

    while (!WindowShouldClose())
    {
        gGameScale = fminf(
            (float)GetScreenWidth() / (float)SCREEN_WIDTH,
            (float)GetScreenHeight() / (float)SCREEN_HEIGHT);

        if (gGameScale <= 0.0f)
            gGameScale = 1.0f;

        gGameOffsetX =
            (GetScreenWidth() - SCREEN_WIDTH * gGameScale) / 2.0f;
        gGameOffsetY =
            (GetScreenHeight() - SCREEN_HEIGHT * gGameScale) / 2.0f;

        float deltaTime = GetFrameTime();

        if (deltaTime > 0.05f)
            deltaTime = 0.05f;

        float time = (float)GetTime();

        // Input is handled for the state the frame STARTED in, so
        // one key press can never trigger two screens at once.
        GameState frameState = state;

        // ==================================
        // MUSIC MANAGEMENT
        // ==================================

        if (state == PLAYING)
        {
            if (!musicStarted)
            {
                PlayMusicStream(backgroundMusic);
                musicStarted = true;
            }

            UpdateMusicStream(backgroundMusic);

            if (!IsMusicStreamPlaying(backgroundMusic))
                PlayMusicStream(backgroundMusic);
        }
        else if (musicStarted &&
                 IsMusicStreamPlaying(backgroundMusic))
        {
            PauseMusicStream(backgroundMusic);
        }

        // ==================================
        // MENU INPUT
        // ==================================

        if (frameState == MENU)
        {
            Vector2 mouse = GetVirtualMousePosition();

            if (IsKeyPressed(KEY_ESCAPE))
                break;

            // Keyboard navigation
            if (IsKeyPressed(KEY_DOWN))
                menuSelection++;

            if (IsKeyPressed(KEY_UP))
                menuSelection--;

            if (menuSelection < 0)
                menuSelection = 2;

            if (menuSelection > 2)
                menuSelection = 0;

            // Mouse hover selection
            for (int i = 0; i < 3; i++)
            {
                if (CheckCollisionPointRec(mouse, menuButtons[i]))
                {
                    menuSelection = i;
                }
            }

            // Keyboard or mouse confirmation
            bool confirm =
                IsKeyPressed(KEY_ENTER) ||
                IsKeyPressed(KEY_SPACE);

            bool mouseConfirm =
                IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

            bool clicked = false;

            if (mouseConfirm)
            {
                for (int i = 0; i < 3; i++)
                {
                    if (CheckCollisionPointRec(
                            mouse, menuButtons[i]))
                    {
                        menuSelection = i;
                        clicked = true;
                        break;
                    }
                }
            }

            if (confirm || clicked)
            {
                if (menuSelection == 0)
                {
                    startNewGame();
                }
                else if (menuSelection == 1)
                {
                    state = CONTROLS;
                }
                else if (menuSelection == 2)
                {
                    break;
                }
            }
        }

        // ==================================
        // CONTROLS INPUT
        // ==================================

        if (frameState == CONTROLS)
        {
            if (IsKeyPressed(KEY_ESCAPE) ||
                IsKeyPressed(KEY_BACKSPACE) ||
                IsKeyPressed(KEY_ENTER) ||
                IsButtonClicked(controlsBackButton))
            {
                state = MENU;
            }
        }

        // ==================================
        // PLAYING INPUT + UPDATE
        // ==================================

        if (frameState == PLAYING)
        {
            // PAUSE
            if (IsKeyPressed(KEY_P) ||
                IsKeyPressed(KEY_ESCAPE))
            {
                state = PAUSED;
                pauseSelection = 0;
            }

            // QUICK RESTART
            if (IsKeyPressed(KEY_R))
            {
                startNewGame();
            }

            // STEERING
            if (IsKeyDown(KEY_LEFT) ||
                IsKeyDown(KEY_A))
            {
                playerX -= playerSpeed * deltaTime;
            }

            if (IsKeyDown(KEY_RIGHT) ||
                IsKeyDown(KEY_D))
            {
                playerX += playerSpeed * deltaTime;
            }

            // ROAD LIMITS
            if (playerX < ROAD_LEFT + playerWidth / 2)
                playerX = ROAD_LEFT + playerWidth / 2;

            if (playerX > ROAD_RIGHT - playerWidth / 2)
                playerX = ROAD_RIGHT - playerWidth / 2;

            // ==================================
            // ACCELERATOR / BRAKE
            // ==================================

            accelDown =
                IsKeyDown(KEY_W) ||
                IsKeyDown(KEY_UP) ||
                (IsMouseButtonDown(MOUSE_BUTTON_LEFT) &&
                 CheckCollisionPointRec(
                     GetVirtualMousePosition(), accelButton));

            brakeDown =
                IsKeyDown(KEY_S) ||
                IsKeyDown(KEY_DOWN);

            float targetThrottle = 0.0f;
            float throttleRate = 160.0f;

            if (accelDown && !brakeDown)
            {
                targetThrottle = MAX_THROTTLE;
                throttleRate = 200.0f;
            }
            else if (brakeDown)
            {
                targetThrottle = MIN_THROTTLE;
                throttleRate = 320.0f;
            }

            throttle = MoveToward(
                throttle, targetThrottle,
                throttleRate * deltaTime);

            // ==================================
            // NITRO SYSTEM
            // ==================================

            if (!IsKeyDown(KEY_SPACE))
                nitroLocked = false;

            float nitroBoost = 0.0f;
            nitroActive = false;

            if (IsKeyDown(KEY_SPACE) &&
                !nitroLocked &&
                nitroFuel > 0 &&
                !overheated)
            {
                nitroActive = true;

                if (!previousNitroActive)
                    PlaySound(nitroSound);

                nitroBoost = 300.0f;

                nitroFuel -= 30.0f * deltaTime;
                nitroHeat += 45.0f * deltaTime;
            }
            else
            {
                nitroFuel += 4.0f * deltaTime;
                nitroHeat -= 25.0f * deltaTime;
            }

            currentSpeed = gameSpeed + throttle + nitroBoost;

            if (currentSpeed < 80.0f)
                currentSpeed = 80.0f;

            if (nitroFuel > 100)
                nitroFuel = 100;

            if (nitroFuel < 0)
                nitroFuel = 0;

            if (nitroHeat > 100)
                nitroHeat = 100;

            if (nitroHeat < 0)
                nitroHeat = 0;

            if (nitroHeat >= 100)
                overheated = true;

            if (nitroHeat <= 0)
                overheated = false;

            previousNitroActive = nitroActive;

            // ==================================
            // TIMED FUEL RELOAD
            // ==================================

            fuelTimer += deltaTime;

            if (fuelTimer >= FUEL_RELOAD_TIME)
            {
                fuelTimer = 0.0f;

                nitroFuel = 100.0f;
                nitroHeat = 0.0f;
                overheated = false;

                reloadFlash = 2.0f;
            }

            if (reloadFlash > 0)
                reloadFlash -= deltaTime;

            // ==================================
            // ROAD MOVEMENT
            // ==================================

            roadOffset += currentSpeed * deltaTime;

            if (roadOffset >= 100)
                roadOffset -= 100;

            cityScroll += currentSpeed * deltaTime;

            distance += currentSpeed * deltaTime / 10.0f;
            score += currentSpeed * deltaTime / 10.0f;

            // ==================================
            // LEVEL UP (time OR distance)
            // ==================================

            if (level < MAX_LEVEL)
            {
                levelTimer += deltaTime;

                bool timeUp = levelTimer >= LEVEL_TIME;
                bool distanceUp = distance >= nextLevelDistance;

                if (timeUp || distanceUp)
                {
                    level++;
                    levelTimer = 0.0f;
                    nextLevelDistance = distance + LEVEL_DISTANCE;

                    gameSpeed += 25.0f;
                    score += 250.0f;

                    bannerHealth = false;

                    // bonus repair every 3rd level
                    if (level % 3 == 0 && health < 3)
                    {
                        health++;
                        bannerHealth = true;
                    }

                    levelBanner = 3.0f;
                }
            }

            if (levelBanner > 0)
                levelBanner -= deltaTime;

            // ==================================
            // TRAFFIC SPAWNING
            // ==================================

            spawnInterval = 1.5f - 0.1f * (level - 1);

            if (spawnInterval < 0.65f)
                spawnInterval = 0.65f;

            spawnTimer += deltaTime;

            if (spawnTimer >= spawnInterval)
            {
                float laneWidth =
                    (ROAD_RIGHT - ROAD_LEFT) / 3.0f;

                int lane = std::rand() % 3;

                float enemyX =
                    ROAD_LEFT +
                    laneWidth * lane +
                    laneWidth / 2.0f;

                // do not stack vehicles on top of each other
                bool blocked = false;

                for (int i = 0;
                     i < (int)trafficCars.size();
                     i++)
                {
                    float carCenter =
                        trafficCars[i].body.x +
                        trafficCars[i].body.width / 2.0f;

                    if (fabsf(carCenter - enemyX) < 30.0f &&
                        trafficCars[i].body.y < 230.0f)
                    {
                        blocked = true;
                        break;
                    }
                }

                if (!blocked)
                {
                    spawnTimer = 0;

                    int type = PickTrafficType(level);

                    trafficCars.push_back(
                        MakeTrafficCar(type, enemyX, gameSpeed));
                }
                else
                {
                    // try again very soon in another lane
                    spawnTimer = spawnInterval * 0.8f;
                }
            }

            // TRAFFIC MOVEMENT
            // (accelerating / nitro makes traffic approach faster)
            float closing = (currentSpeed - gameSpeed) * 0.5f;

            for (int i = 0;
                 i < (int)trafficCars.size();
                 i++)
            {
                float screenSpeed = trafficCars[i].speed + closing;

                if (screenSpeed < 100.0f)
                    screenSpeed = 100.0f;

                trafficCars[i].body.y += screenSpeed * deltaTime;

                if (trafficCars[i].body.y > SCREEN_HEIGHT)
                {
                    trafficCars.erase(
                        trafficCars.begin() + i);

                    score += 25;
                    i--;
                }
            }
            // ==================================
            // HEALTH PICKUP MOVEMENT & COLLECTION
            // ==================================

            for (int i = 0; i < (int)healthPickups.size(); i++)
            {
                healthPickups[i].body.y +=
                    healthPickups[i].speed * deltaTime;

                if (healthPickups[i].body.y > SCREEN_HEIGHT)
                {
                    healthPickups.erase(healthPickups.begin() + i);
                    i--;
                    continue;
                }

                Rectangle playerBody = {
                    playerX - playerWidth / 2.0f,
                    playerY - playerHeight / 2.0f,
                    playerWidth,
                    playerHeight};

                if (CheckCollisionRecs(
                        playerBody,
                        healthPickups[i].body))
                {
                    if (health < MAX_HEALTH)
                    {
                        health++;

                        // Pickup notification
                        // Add a sound here later if desired.
                    }

                    healthPickups.erase(
                        healthPickups.begin() + i);

                    i--;
                }
            }
            // ==================================
            // HEALTH PICKUP SPAWNING
            // ==================================

            healthSpawnTimer += deltaTime;

            if (healthSpawnTimer >= healthSpawnInterval)
            {
                healthSpawnTimer = 0.0f;

                float laneWidth =
                    (ROAD_RIGHT - ROAD_LEFT) / 3.0f;

                int lane = std::rand() % 3;

                float pickupX =
                    ROAD_LEFT + laneWidth * lane + laneWidth / 2.0f;

                HealthPickup pickup;

                pickup.body = {
                    pickupX - 18,
                    -60,
                    36,
                    36};

                pickup.speed = gameSpeed;
                pickup.active = true;

                healthPickups.push_back(pickup);
            }
            // ==================================
            // COLLISION SYSTEM
            // ==================================

            Rectangle playerBody = {
                playerX - playerWidth / 2,
                playerY - playerHeight / 2,
                playerWidth,
                playerHeight};

            // ==================================
            // BONUS PICKUPS (fuel can / extra life)
            // ==================================

            pickupTimer += deltaTime;

            if (pickupMsgTimer > 0)
                pickupMsgTimer -= deltaTime;

            if (pickupTimer >= PICKUP_INTERVAL)
            {
                float laneWidth =
                    (ROAD_RIGHT - ROAD_LEFT) / 3.0f;

                int lane = std::rand() % 3;

                float px =
                    ROAD_LEFT + laneWidth * lane + laneWidth / 2.0f;

                bool blocked = false;

                for (int i = 0;
                     i < (int)trafficCars.size();
                     i++)
                {
                    float carCenter =
                        trafficCars[i].body.x +
                        trafficCars[i].body.width / 2.0f;

                    if (fabsf(carCenter - px) < 40.0f &&
                        trafficCars[i].body.y < 200.0f)
                    {
                        blocked = true;
                        break;
                    }
                }

                if (!blocked)
                {
                    pickupTimer = 0.0f;

                    Pickup p;

                    // a heart can only drop if you are missing health
                    p.type =
                        (health < 3 && std::rand() % 2 == 0)
                            ? PICKUP_LIFE
                            : PICKUP_FUEL;

                    p.body = {px - 18.0f, -40.0f, 36.0f, 36.0f};

                    pickups.push_back(p);
                }
                else
                {
                    pickupTimer = PICKUP_INTERVAL - 0.3f;
                }
            }

            // pickups sit on the road, so they move with the road
            for (int i = 0;
                 i < (int)pickups.size();
                 i++)
            {
                pickups[i].body.y += currentSpeed * deltaTime;

                if (CheckCollisionRecs(playerBody, pickups[i].body))
                {
                    if (pickups[i].type == PICKUP_FUEL)
                    {
                        nitroFuel += PICKUP_FUEL_AMOUNT;

                        if (nitroFuel > 100)
                            nitroFuel = 100;

                        nitroHeat = 0.0f;
                        overheated = false;

                        pickupMsg = 1;
                    }
                    else if (health < 3)
                    {
                        health++;
                        pickupMsg = 2;
                    }
                    else
                    {
                        score += 150.0f;
                        pickupMsg = 3;
                    }

                    score += 50.0f;
                    pickupMsgTimer = 1.8f;

                    pickups.erase(pickups.begin() + i);
                    i--;
                }
                else if (pickups[i].body.y > SCREEN_HEIGHT)
                {
                    pickups.erase(pickups.begin() + i);
                    i--;
                }
            }

            if (damageCooldown > 0)
                damageCooldown -= deltaTime;

            if (damageCooldown <= 0)
            {
                for (int i = 0;
                     i < (int)trafficCars.size();
                     i++)
                {
                    // slightly forgiving hitbox
                    Rectangle hit = {
                        trafficCars[i].body.x + 3,
                        trafficCars[i].body.y + 3,
                        trafficCars[i].body.width - 6,
                        trafficCars[i].body.height - 6};

                    if (CheckCollisionRecs(playerBody, hit))
                    {
                        health--;

                        PlaySound(collisionSound);

                        damageCooldown = 1.5f;

                        // crash slows you down
                        if (throttle > -60.0f)
                            throttle = -60.0f;

                        trafficCars.erase(
                            trafficCars.begin() + i);

                        break;
                    }
                }
            }

            // GAME OVER
            if (health <= 0)
            {
                health = 0;
                nitroActive = false;

                if ((int)score > highScore)
                {
                    highScore = (int)score;
                    newBest = true;
                }

                gameOverSelection = 0;
                state = GAME_OVER;
            }
        }

        if (state != PLAYING)
        {
            accelDown = false;
            brakeDown = false;
        }

        // ==================================
        // PAUSE INPUT
        // ==================================

        if (frameState == PAUSED)
        {
            Vector2 mouse = GetVirtualMousePosition();

            if (IsKeyPressed(KEY_DOWN))
                pauseSelection = (pauseSelection + 1) % 3;

            if (IsKeyPressed(KEY_UP))
                pauseSelection = (pauseSelection + 2) % 3;

            for (int i = 0; i < 3; i++)
            {
                if (CheckCollisionPointRec(mouse, pauseButtons[i]))
                    pauseSelection = i;
            }

            bool confirm =
                IsKeyPressed(KEY_ENTER) ||
                IsButtonClicked(pauseButtons[0]) ||
                IsButtonClicked(pauseButtons[1]) ||
                IsButtonClicked(pauseButtons[2]);

            if (confirm)
            {
                if (pauseSelection == 0)
                {
                    state = PLAYING;
                    ResumeMusicStream(backgroundMusic);
                }
                else if (pauseSelection == 1)
                {
                    startNewGame();
                }
                else
                {
                    state = MENU;
                    menuSelection = 0;
                }
            }
            else if (IsKeyPressed(KEY_R))
            {
                startNewGame();
            }
            else if (IsKeyPressed(KEY_ESCAPE) ||
                     IsKeyPressed(KEY_P))
            {
                state = PLAYING;
                ResumeMusicStream(backgroundMusic);
            }
        }

        // ==================================
        // GAME OVER INPUT
        // ==================================

        if (frameState == GAME_OVER)
        {
            Vector2 mouse = GetVirtualMousePosition();

            if (IsKeyPressed(KEY_DOWN) ||
                IsKeyPressed(KEY_UP))
            {
                gameOverSelection =
                    1 - gameOverSelection;
            }

            for (int i = 0; i < 2; i++)
            {
                if (CheckCollisionPointRec(
                        mouse, gameOverButtons[i]))
                {
                    gameOverSelection = i;
                }
            }

            bool confirm =
                IsKeyPressed(KEY_ENTER) ||
                IsButtonClicked(gameOverButtons[0]) ||
                IsButtonClicked(gameOverButtons[1]);

            if (confirm)
            {
                if (gameOverSelection == 0)
                {
                    startNewGame();
                }
                else
                {
                    state = MENU;
                    menuSelection = 0;
                }
            }
            else if (IsKeyPressed(KEY_R))
            {
                startNewGame();
            }
            else if (IsKeyPressed(KEY_ESCAPE))
            {
                state = MENU;
                menuSelection = 0;
            }
        }

        // The city keeps gliding by behind the menus
        if (state == MENU || state == CONTROLS)
        {
            roadOffset += 140.0f * deltaTime;

            if (roadOffset >= 100)
                roadOffset -= 100;

            cityScroll += 140.0f * deltaTime;
        }

        // ==================================
        // DRAWING
        // ==================================

        Color accent =
            (state == MENU || state == CONTROLS)
                ? LEVEL_COLORS[((int)(time / 3.0f)) % 6]
                : GetLevelColor(level);

        float speedFx = 0.0f;

        if (state == PLAYING)
            speedFx = ClampF(
                (currentSpeed - gameSpeed - 60.0f) / 250.0f,
                0.0f, 1.0f);

        BeginTextureMode(gameTarget);

        ClearBackground(DARK_BG);

        // ==================================
        // CITY BACKGROUND + ROAD
        // ==================================

        DrawCityBackground(cityScroll, time, accent);

        DrawRoad(roadOffset, cityScroll, accent, speedFx);

        // ==================================
        // DRAW TRAFFIC
        // ==================================

        if (state == PLAYING ||
            state == PAUSED ||
            state == GAME_OVER)
        {
            for (int i = 0;
                 i < (int)trafficCars.size();
                 i++)
            {
                DrawTrafficVehicle(trafficCars[i], time);
            }

            for (int i = 0;
                 i < (int)pickups.size();
                 i++)
            {
                DrawPickup(pickups[i], time);
            }
        }
        // ==================================
        // DRAW HEALTH PICKUPS
        // ==================================

        if (state == PLAYING ||
            state == PAUSED ||
            state == GAME_OVER)
        {
            for (const auto &pickup : healthPickups)
            {
                float x = pickup.body.x;
                float y = pickup.body.y;

                // Green glow
                DrawCircle(
                    (int)(x + 18),
                    (int)(y + 18),
                    25,
                    Color{0, 255, 80, 45});

                // Green pickup box
                DrawRectangleRounded(
                    pickup.body,
                    0.2f,
                    8,
                    Color{0, 180, 70, 255});

                // White medical cross
                DrawRectangle(
                    (int)x + 14,
                    (int)y + 6,
                    8,
                    24,
                    WHITE);

                DrawRectangle(
                    (int)x + 6,
                    (int)y + 14,
                    24,
                    8,
                    WHITE);
            }
        }
        // ==================================
        // DRAW PLAYER
        // ==================================

        bool showPlayer = true;

        if (damageCooldown > 0)
        {
            showPlayer =
                ((int)(damageCooldown * 10) % 2 == 0);
        }

        if (state == PLAYING ||
            state == PAUSED ||
            state == GAME_OVER)
        {
            DrawPlayerCar(
                playerX,
                playerY,
                playerWidth,
                playerHeight,
                nitroActive,
                showPlayer,
                accelDown,
                accent,
                time);
        }
        // ==================================
        // NEON GAMEPLAY HUD
        // ==================================
        if (state == PLAYING ||
            state == PAUSED ||
            state == GAME_OVER)
        {
            // ---------- LEFT PANEL ----------
            DrawNeonPanel(
                {15, 15, 235, 565},
                Color{7, 12, 32, 215},
                accent);

            DrawNeonText(
                "TURBO RUSH",
                35, 32, 27, accent);

            DrawText(
                "NEON STREET RACING",
                37, 67, 15, NEON_PINK);

            DrawLine(
                35, 95, 225, 95,
                accent);

            // SCORE
            DrawText(
                "SCORE",
                35, 108, 16, YELLOW);

            DrawText(
                std::to_string((int)score).c_str(),
                35, 128, 30, WHITE);

            // DISTANCE
            DrawText(
                "DISTANCE",
                35, 168, 16, NEON_BLUE);

            DrawText(
                (std::to_string((int)distance) + " m").c_str(),
                35, 188, 22, WHITE);

            // LEVEL
            std::string levelText =
                "LEVEL " + std::to_string(level);

            if (level >= MAX_LEVEL)
                levelText += "  MAX";

            DrawNeonText(
                levelText.c_str(),
                35, 222, 20, accent);

            float levelProgress = 1.0f;

            if (level < MAX_LEVEL)
            {
                float timeProgress = levelTimer / LEVEL_TIME;

                float distanceProgress =
                    (distance - (nextLevelDistance - LEVEL_DISTANCE)) /
                    LEVEL_DISTANCE;

                levelProgress = ClampF(
                    fmaxf(timeProgress, distanceProgress),
                    0.0f, 1.0f);
            }

            DrawNeonBar(
                35, 248, 180, 10,
                levelProgress * 100.0f, accent);

            // HEALTH

            // ==================================
            // HEALTH SYSTEM HUD
            // ==================================

            DrawText(
                "CAR HEALTH",
                35, 285, 16, WHITE);

            DrawNeonBar(
                35, 304, 180, 16,
                health * 100.0f / MAX_HEALTH,
                GREEN);

            DrawText(
                (std::to_string(health) + " / " +
                 std::to_string(MAX_HEALTH))
                    .c_str(),
                35, 324, 16, WHITE);

            // HEALTH STATUS
            if (health == MAX_HEALTH)
            {
                DrawText(
                    "HEALTH FULL",
                    130, 324, 13, GREEN);
            }
            else if (health > 0)
            {
                DrawText(
                    "COLLECT HEALTH BONUS",
                    35, 338, 12, NEON_GREEN);
            }

            // NITRO FUEL
            DrawText(
                "NITRO FUEL",
                35, 352, 16, NEON_BLUE);

            DrawNeonBar(
                35, 371, 180, 16,
                nitroFuel, BLUE);

            DrawText(
                (std::to_string((int)nitroFuel) + "%").c_str(),
                35, 391, 16, WHITE);

            // HEAT
            DrawText(
                "NITRO HEAT",
                35, 418, 16, ORANGE);

            DrawNeonBar(
                35, 437, 180, 16,
                nitroHeat, RED);

            if (overheated)
            {
                DrawText(
                    "OVERHEATED!",
                    35, 460, 16, RED);
            }
            else if (nitroActive)
            {
                DrawText(
                    "NITRO ACTIVE!",
                    35, 460, 16, NEON_BLUE);
            }
            else
            {
                DrawText(
                    "SPACE : NITRO",
                    35, 460, 16, WHITE);
            }

            // FUEL RELOAD TIMER
            int secondsLeft =
                (int)ceilf(FUEL_RELOAD_TIME - fuelTimer);

            DrawText(
                "FUEL RELOAD IN",
                35, 492, 16, NEON_GREEN);

            DrawText(
                (std::to_string(secondsLeft) + " s").c_str(),
                185, 492, 16, WHITE);

            DrawNeonBar(
                35, 512, 180, 10,
                fuelTimer / FUEL_RELOAD_TIME * 100.0f,
                NEON_GREEN);

            // BONUS DROP TIMER
            int bonusLeft =
                (int)ceilf(PICKUP_INTERVAL - pickupTimer);

            if (bonusLeft < 0)
                bonusLeft = 0;

            DrawText(
                "BONUS DROP IN",
                35, 536, 16, NEON_PINK);

            DrawText(
                (std::to_string(bonusLeft) + " s").c_str(),
                185, 536, 16, WHITE);

            DrawNeonBar(
                35, 556, 180, 10,
                pickupTimer / PICKUP_INTERVAL * 100.0f,
                NEON_PINK);

            // ---------- RIGHT SPEED PANEL ----------
            DrawNeonPanel(
                {790, 15, 195, 150},
                Color{7, 12, 32, 215},
                NEON_PINK);

            DrawText(
                "SPEED",
                810, 28, 16, NEON_PINK);

            int kmh = (int)(currentSpeed * 0.45f);

            DrawNeonText(
                std::to_string(kmh).c_str(),
                810, 48, 38, WHITE);

            DrawText(
                "KM/H",
                900, 70, 16, NEON_BLUE);

            DrawText(
                "THROTTLE",
                810, 112, 14, accent);

            DrawNeonBar(
                810, 132, 155, 12,
                (throttle - MIN_THROTTLE) /
                    (MAX_THROTTLE - MIN_THROTTLE) * 100.0f,
                accent);

            // ---------- ACCELERATOR BUTTON ----------
            DrawNeonButton(
                accelButton,
                "ACCEL",
                accelDown);

            DrawText(
                "W / UP / HOLD MOUSE",
                802, 634, 13, SKYBLUE);

            DrawText(
                "A/D OR ARROWS : STEER",
                295, 650, 16, WHITE);

            DrawText(
                "W / UP : ACCEL    S / DOWN : BRAKE",
                295, 672, 14, NEON_GREEN);

            DrawText(
                "P : PAUSE",
                795, 655, 16, NEON_BLUE);
        }

        // ==================================
        // LEVEL UP / FUEL RELOAD BANNERS
        // ==================================

        if (state == PLAYING && levelBanner > 0.0f)
        {
            float a = ClampF(levelBanner / 0.8f, 0.0f, 1.0f);

            DrawRectangle(
                (int)ROAD_LEFT, 0,
                (int)(ROAD_RIGHT - ROAD_LEFT),
                SCREEN_HEIGHT,
                Fade(accent, 0.10f * a));

            std::string lv = "LEVEL " + std::to_string(level);

            DrawNeonTextCentered(
                lv.c_str(), (int)ROAD_CENTER,
                215, 64, Fade(accent, a));

            const char *subText =
                (level >= MAX_LEVEL)
                    ? "MAX LEVEL - GOOD LUCK!"
                    : "TRAFFIC GETS FASTER";

            DrawNeonTextCentered(
                subText, (int)ROAD_CENTER,
                290, 22, Fade(WHITE, a));

            if (bannerHealth)
            {
                DrawNeonTextCentered(
                    "+1 CAR HEALTH", (int)ROAD_CENTER,
                    322, 20, Fade(GREEN, a));
            }
        }

        if (state == PLAYING && reloadFlash > 0.0f)
        {
            float a = ClampF(reloadFlash / 0.6f, 0.0f, 1.0f);

            DrawNeonTextCentered(
                "NITRO FUEL RELOADED!", (int)ROAD_CENTER,
                380, 26, Fade(NEON_GREEN, a));
        }

        if (state == PLAYING && pickupMsgTimer > 0.0f)
        {
            float a = ClampF(pickupMsgTimer / 0.6f, 0.0f, 1.0f);

            const char *msg = "+ FUEL";
            Color msgColor = NEON_GREEN;

            if (pickupMsg == 2)
            {
                msg = "+1 LIFE";
                msgColor = Color{255, 60, 120, 255};
            }
            else if (pickupMsg == 3)
            {
                msg = "LIFE FULL  +150 SCORE";
                msgColor = YELLOW;
            }

            DrawNeonTextCentered(
                msg, (int)ROAD_CENTER,
                425, 30, Fade(msgColor, a));
        }

        // ==================================
        // MAIN MENU - NEON CITY DESIGN
        // ==================================

        if (state == MENU)
        {
            DrawRectangle(
                0, 0,
                SCREEN_WIDTH,
                SCREEN_HEIGHT,
                Color{0, 0, 0, 150});

            // Decorative lines
            for (int i = 0; i < 10; i++)
            {
                DrawRectangle(
                    i * 120, 0, 2, SCREEN_HEIGHT,
                    Fade(accent, 0.12f));
            }

            // TITLE PANEL
            DrawNeonPanel(
                {220, 65, 560, 190},
                PANEL_BG,
                accent);

            DrawNeonTextCentered(
                "TURBO RUSH",
                SCREEN_WIDTH / 2,
                105, 55, accent);

            DrawNeonTextCentered(
                "NEON STREET RACING",
                SCREEN_WIDTH / 2,
                180, 22, NEON_PINK);

            DrawLine(
                260, 215, 740, 215,
                Fade(accent, 0.6f));

            DrawText(
                "CITY NEON EDITION",
                SCREEN_WIDTH / 2 -
                    MeasureText("CITY NEON EDITION", 16) / 2,
                226, 16, GRAY);

            DrawText(
                "READY TO RULE THE ROAD?",
                SCREEN_WIDTH / 2 -
                    MeasureText("READY TO RULE THE ROAD?", 18) / 2,
                272, 18, WHITE);

            if (highScore > 0)
            {
                std::string best =
                    "BEST SCORE: " + std::to_string(highScore);

                DrawText(
                    best.c_str(),
                    SCREEN_WIDTH / 2 -
                        MeasureText(best.c_str(), 16) / 2,
                    298, 16, YELLOW);
            }

            const char *menuLabels[3] = {
                "START GAME",
                "CONTROLS",
                "EXIT GAME"};

            Vector2 mouse = GetVirtualMousePosition();

            for (int i = 0; i < 3; i++)
            {
                bool selected =
                    (i == menuSelection) ||
                    CheckCollisionPointRec(
                        mouse, menuButtons[i]);

                DrawNeonButton(
                    menuButtons[i],
                    menuLabels[i],
                    selected);
            }

            DrawText(
                "UP / DOWN : SELECT",
                375, 540, 18, GRAY);

            DrawText(
                "ENTER : CONFIRM",
                375, 568, 18, GRAY);

            DrawText(
                "ACCELERATOR  |  FUEL RELOAD  |  10 LEVELS",
                SCREEN_WIDTH / 2 -
                    MeasureText(
                        "ACCELERATOR  |  FUEL RELOAD  |  10 LEVELS",
                        14) /
                        2,
                615, 14, accent);

            DrawText(
                "TURBO RUSH | CITY NEON EDITION",
                SCREEN_WIDTH / 2 -
                    MeasureText(
                        "TURBO RUSH | CITY NEON EDITION", 16) /
                        2,
                655, 16,
                Color{0, 180, 220, 180});
        }

        // ==================================
        // CONTROLS SCREEN
        // ==================================

        if (state == CONTROLS)
        {
            DrawRectangle(
                0, 0,
                SCREEN_WIDTH,
                SCREEN_HEIGHT,
                Color{0, 0, 0, 175});

            DrawNeonPanel(
                {200, 65, 600, 555},
                PANEL_BG,
                accent);

            DrawNeonTextCentered(
                "GAME CONTROLS",
                SCREEN_WIDTH / 2,
                95, 40, accent);

            DrawLine(
                300, 150, 700, 150,
                NEON_PINK);

            DrawText(
                "A / LEFT ARROW : STEER LEFT",
                280, 175, 20, WHITE);

            DrawText(
                "D / RIGHT ARROW : STEER RIGHT",
                280, 214, 20, WHITE);

            DrawText(
                "W / UP ARROW / ACCEL BUTTON : ACCELERATE",
                280, 253, 20, NEON_GREEN);

            DrawText(
                "S / DOWN ARROW : BRAKE",
                280, 292, 20, ORANGE);

            DrawText(
                "SPACE : NITRO BOOST",
                280, 331, 20, NEON_BLUE);

            DrawText(
                "P / ESC : PAUSE",
                280, 370, 20, YELLOW);

            DrawText(
                "R : RESTART",
                280, 409, 20, NEON_PINK);

            DrawLine(
                300, 450, 700, 450,
                Fade(accent, 0.6f));

            DrawText(
                "NITRO FUEL IS RELOADED EVERY 20 SECONDS",
                280, 468, 17, NEON_GREEN);

            DrawText(
                "LEVEL UP EVERY 35 SECONDS OR 800 METRES",
                280, 495, 17, accent);

            DrawText(
                "BONUS EVERY 15 S: GREEN CAN = FUEL, HEART = LIFE",
                280, 522, 17, WHITE);

            DrawNeonButton(
                controlsBackButton,
                "BACK TO MENU",
                CheckCollisionPointRec(
                    GetVirtualMousePosition(),
                    controlsBackButton));

            DrawText(
                "PRESS ENTER OR ESC TO RETURN",
                SCREEN_WIDTH / 2 -
                    MeasureText(
                        "PRESS ENTER OR ESC TO RETURN", 15) /
                        2,
                630, 15, GRAY);
        }

        // ==================================
        // PAUSE MENU
        // ==================================

        if (state == PAUSED)
        {
            DrawRectangle(
                0, 0,
                SCREEN_WIDTH,
                SCREEN_HEIGHT,
                Color{0, 0, 0, 190});

            DrawNeonPanel(
                {250, 210, 500, 340},
                PANEL_BG,
                accent);

            DrawNeonTextCentered(
                "GAME PAUSED",
                SCREEN_WIDTH / 2,
                250, 42, accent);

            const char *pauseLabels[3] = {
                "RESUME",
                "RESTART",
                "MAIN MENU"};

            for (int i = 0; i < 3; i++)
            {
                DrawNeonButton(
                    pauseButtons[i],
                    pauseLabels[i],
                    i == pauseSelection ||
                        CheckCollisionPointRec(
                            GetVirtualMousePosition(),
                            pauseButtons[i]));
            }

            DrawText(
                "P / ESC : RESUME",
                SCREEN_WIDTH / 2 -
                    MeasureText("P / ESC : RESUME", 16) / 2,
                570, 16, GRAY);
        }

        // ==================================
        // GAME OVER
        // ==================================

        if (state == GAME_OVER)
        {
            DrawRectangle(
                0, 0,
                SCREEN_WIDTH,
                SCREEN_HEIGHT,
                Color{0, 0, 0, 200});

            DrawNeonPanel(
                {230, 180, 540, 370},
                PANEL_BG,
                NEON_RED);

            DrawNeonTextCentered(
                "GAME OVER",
                SCREEN_WIDTH / 2,
                215, 50, RED);

            std::string finalScore =
                "FINAL SCORE: " + std::to_string((int)score);

            DrawText(
                finalScore.c_str(),
                SCREEN_WIDTH / 2 -
                    MeasureText(finalScore.c_str(), 25) / 2,
                285, 25, YELLOW);

            std::string runInfo =
                "LEVEL " + std::to_string(level) +
                "   |   " + std::to_string((int)distance) + " m";

            DrawText(
                runInfo.c_str(),
                SCREEN_WIDTH / 2 -
                    MeasureText(runInfo.c_str(), 20) / 2,
                325, 20, accent);

            std::string bestText = newBest
                                       ? "NEW BEST SCORE!"
                                       : "BEST: " + std::to_string(highScore);

            DrawText(
                bestText.c_str(),
                SCREEN_WIDTH / 2 -
                    MeasureText(bestText.c_str(), 18) / 2,
                360, 18, newBest ? NEON_GREEN : GRAY);

            const char *gameOverLabels[2] = {
                "PLAY AGAIN",
                "MAIN MENU"};

            for (int i = 0; i < 2; i++)
            {
                DrawNeonButton(
                    gameOverButtons[i],
                    gameOverLabels[i],
                    i == gameOverSelection ||
                        CheckCollisionPointRec(
                            GetVirtualMousePosition(),
                            gameOverButtons[i]));
            }

            DrawText(
                "ENTER : CONFIRM    R : RESTART",
                SCREEN_WIDTH / 2 -
                    MeasureText(
                        "ENTER : CONFIRM    R : RESTART", 16) /
                        2,
                525, 16, GRAY);
        }

        EndTextureMode();

        // Present the virtual game screen, preserving aspect ratio.
        BeginDrawing();
        ClearBackground(BLACK);

        Rectangle source = {
            0.0f,
            0.0f,
            (float)SCREEN_WIDTH,
            -(float)SCREEN_HEIGHT};

        Rectangle destination = {
            gGameOffsetX,
            gGameOffsetY,
            SCREEN_WIDTH * gGameScale,
            SCREEN_HEIGHT * gGameScale};

        DrawTexturePro(
            gameTarget.texture,
            source,
            destination,
            Vector2{0.0f, 0.0f},
            0.0f,
            WHITE);

        EndDrawing();
    }

    // ======================================
    // CLOSE GAME
    // ======================================

    StopMusicStream(backgroundMusic);

    UnloadMusicStream(backgroundMusic);
    UnloadSound(nitroSound);
    UnloadSound(collisionSound);

    CloseAudioDevice();
    UnloadRenderTexture(gameTarget);
    CloseWindow();

    return 0;
}