#include <SFML/Graphics.hpp>
#include <iostream>
#include <fstream>
#include <cstdlib>
#include <ctime>
#include <string>
#include <cmath>
#include <cstdint>
using namespace std;

// =====================================================================
//  SHARED NAMES - used by all three parts of the program
// =====================================================================

// ---- Game values (named constants, no magic numbers) ----
const int ROWS = 8, COLS = 8;
const float CELL = 70.f;                     // one cell is 70 x 70 pixels
const float BOARD_X = 20.f, BOARD_Y = 100.f; // top-left corner of the board
const int POINTS_PER_CANDY = 10;

// ---- Game states ----
const int MENU = 0, PLAYING = 1, GAME_OVER = 2;

// ---- Keys (saved in pressedKey) ----
const int NONE = 0, ESCAPE = 1, ENTER = 2, UP = 3, DOWN = 4;

// ---- Game data ----
int  board[ROWS][COLS];        // 0 = empty, 1..6 = candy colours
bool marked[ROWS][COLS];       // filled by findMatches
int  score = 0, movesLeft = 0, target = 0;
int  selRow = -1, selCol = -1; // -1 means nothing is selected
int  gameState = MENU;
bool playerWon = false;        // decides "YOU WIN" or "GAME OVER" text

// ---- Input saved by handleInput, used by updateGame ----
bool clicked = false;
int  clickX = 0, clickY = 0;
int  pressedKey = NONE;
int  menuSelection = 0;        // which menu button is highlighted

// ---- Menu / error flags ----
bool levelMissing = false;     // true if loadLevel() failed, drawGame() shows the error instead of the board
bool noSavedGame = false;      // true if Continue was chosen but there is no save, the menu shows a message

// ---- Font for all text (Rayan) ----
sf::Font font;

// declared here because trySwap (above Rayan's section) calls it
void checkGameEnd();

// =====================================================================
//  GRAPHICS HELPERS  (written with AI help, as the project rules allow)
//  These functions only DRAW things. None of them changes board, score,
//  movesLeft, selRow, selCol or any other game data.
// =====================================================================

// ---- Graphics values ----
const int CANDY_TYPES = 6;                   // candies are the numbers 1..6
const unsigned int WINDOW_W = 600, WINDOW_H = 680;
const float HUD_HEIGHT = 80.f;               // the strip at the top for score/moves/target
const float CANDY_RADIUS = 26.f;             // a candy is about 52 px wide inside a 70 px cell
const float CELL_GAP = 4.f;                  // space between cells, so the grid shows
const float PI = 3.14159265f;

// ---- Menu button layout ----
const int MENU_BUTTONS = 3;                  // New Game, Continue, Exit
const float MENU_BUTTON_W = 280.f, MENU_BUTTON_H = 58.f;
const float MENU_FIRST_Y = 330.f;            // top of the first button
const float MENU_GAP = 76.f;                 // distance from one button to the next

// ---- Candy colours: candyColors[1] is candy 1, and so on ----
const sf::Color candyColors[CANDY_TYPES + 1] = {
    sf::Color(0, 0, 0, 0),         // 0: empty (never drawn)
    sf::Color(235, 45, 70),        // 1: red
    sf::Color(255, 140, 25),       // 2: orange
    sf::Color(255, 210, 40),       // 3: yellow
    sf::Color(55, 200, 85),        // 4: green
    sf::Color(45, 125, 255),       // 5: blue
    sf::Color(175, 85, 245) };     // 6: purple

// ---- Looks-only counters ----
int frameCount = 0;            // counts every frame, used for pulsing / bobbing
int gameOverFrames = 0;        // frames since the game ended (for the fade-in)
int lastDrawnState = MENU;     // lets drawGame notice the moment a game ends

// Particles: small dots that fly out when candies pop, and confetti when you win.
// Parallel arrays: particle i is partX[i], partY[i], ... A particle is alive while partLife > 0
const int MAX_PARTICLES = 500;
float     partX[MAX_PARTICLES], partY[MAX_PARTICLES];
float     partVX[MAX_PARTICLES], partVY[MAX_PARTICLES];   // speed in pixels per frame
int       partLife[MAX_PARTICLES], partMaxLife[MAX_PARTICLES];
sf::Color partColor[MAX_PARTICLES];
bool      partPaper[MAX_PARTICLES];                       // true = falling paper square, false = round dot

// the centre of a cell in pixels
float cellCenterX(int col) { return BOARD_X + col * CELL + CELL / 2; }
float cellCenterY(int row) { return BOARD_Y + row * CELL + CELL / 2; }

// random decimal number between low and high
float randomFloat(float low, float high)
{
    return low + (high - low) * (rand() % 1000) / 999.f;
}

// keeps a number between 0 and 1
float clamp01(float value)
{
    if (value < 0.f) return 0.f;
    if (value > 1.f) return 1.f;
    return value;
}

// mixes two colours: t = 0 gives a, t = 1 gives b, t = 0.5 is half-half
sf::Color mixColor(sf::Color a, sf::Color b, float t)
{
    return sf::Color(static_cast<std::uint8_t>(a.r + (b.r - a.r) * t),
                     static_cast<std::uint8_t>(a.g + (b.g - a.g) * t),
                     static_cast<std::uint8_t>(a.b + (b.b - a.b) * t),
                     static_cast<std::uint8_t>(a.a + (b.a - a.a) * t));
}

// makes a colour more see-through: alpha 1 = unchanged, alpha 0 = invisible
sf::Color fade(sf::Color color, float alpha)
{
    color.a = static_cast<std::uint8_t>(color.a * clamp01(alpha));
    return color;
}

// puts one confetti piece in the first free slot (if all 500 are busy, it is skipped)
void spawnParticle(float x, float y, float vx, float vy, int life, sf::Color color, bool paper)
{
    for (int i = 0; i < MAX_PARTICLES; i++)
    {
        if (partLife[i] <= 0)
        {
            partX[i] = x;    partY[i] = y;
            partVX[i] = vx;  partVY[i] = vy;
            partLife[i] = life;
            partMaxLife[i] = life;
            partColor[i] = color;
            partPaper[i] = paper;
            return;
        }
    }
}

// colourful paper falling from the top of the window (when the player wins)
void spawnConfetti()
{
    const int PIECES = 160;
    for (int i = 0; i < PIECES; i++)
    {
        sf::Color color = candyColors[rand() % CANDY_TYPES + 1];
        spawnParticle(randomFloat(0.f, (float)WINDOW_W), randomFloat(-200.f, 0.f),
                      randomFloat(-1.5f, 1.5f), randomFloat(1.f, 4.f),
                      (int)randomFloat(150.f, 240.f), color, true);
    }
}

// moves every live confetti piece and pulls it down a little (gravity)
void updateParticles()
{
    for (int i = 0; i < MAX_PARTICLES; i++)
    {
        if (partLife[i] > 0)
        {
            partX[i] += partVX[i];
            partY[i] += partVY[i];
            if (partPaper[i])
                partVY[i] += 0.03f;     // paper falls slowly
            else
                partVY[i] += 0.25f;     // candy bits fall fast
            partVX[i] *= 0.98f;         // a little air friction
            partLife[i]--;
        }
    }
}

void drawParticles(sf::RenderWindow& window)
{
    sf::CircleShape dot;
    sf::RectangleShape paper({9.f, 5.f});
    paper.setOrigin({4.5f, 2.5f});

    for (int i = 0; i < MAX_PARTICLES; i++)
    {
        if (partLife[i] <= 0)
            continue;

        float lifeLeft = (float)partLife[i] / partMaxLife[i];   // 1 -> 0 as it gets older
        if (partPaper[i])
        {
            paper.setPosition({partX[i], partY[i]});
            paper.setRotation(sf::degrees(partLife[i] * 7.f + i * 37.f));  // spins while falling
            paper.setFillColor(fade(partColor[i], lifeLeft * 2.f));
            window.draw(paper);
        }
        else
        {
            float radius = 1.5f + 4.f * lifeLeft;                  // shrinks as it gets older
            dot.setRadius(radius);
            dot.setOrigin({radius, radius});
            dot.setPosition({partX[i], partY[i]});
            dot.setFillColor(fade(partColor[i], lifeLeft));
            window.draw(dot);
        }
    }
}

// A rectangle with round corners. SFML has no such shape, so we build it
// from points: a quarter circle for each corner, going clockwise.
sf::ConvexShape makeRoundedRect(float width, float height, float radius)
{
    const int POINTS_PER_CORNER = 6;
    sf::ConvexShape shape(POINTS_PER_CORNER * 4);

    // the corners must not touch each other, or two points would land on
    // the same spot and the outline would get spikes
    float smallerSide = (width < height) ? width : height;
    if (radius > smallerSide / 2 - 1)
        radius = smallerSide / 2 - 1;

    // centre of each corner's circle: top-right, bottom-right, bottom-left, top-left
    float cornerX[4] = { width - radius, width - radius, radius, radius };
    float cornerY[4] = { radius, height - radius, height - radius, radius };
    float startAngle[4] = { -90.f, 0.f, 90.f, 180.f };   // in degrees

    int index = 0;
    for (int corner = 0; corner < 4; corner++)
    {
        for (int i = 0; i < POINTS_PER_CORNER; i++)
        {
            float degrees = startAngle[corner] + 90.f * i / (POINTS_PER_CORNER - 1);
            float angle = degrees * PI / 180.f;
            shape.setPoint(index, { cornerX[corner] + radius * cos(angle),
                                    cornerY[corner] + radius * sin(angle) });
            index++;
        }
    }
    return shape;
}

void drawRoundedRect(sf::RenderWindow& window, float x, float y, float width, float height,
                     float radius, sf::Color fill, sf::Color outline, float outlineThickness)
{
    sf::ConvexShape shape = makeRoundedRect(width, height, radius);
    shape.setPosition({x, y});
    shape.setFillColor(fill);
    shape.setOutlineColor(outline);
    shape.setOutlineThickness(outlineThickness);
    window.draw(shape);
}

// -1 for negative numbers, +1 otherwise
float signOf(float value)
{
    return value < 0.f ? -1.f : 1.f;
}

// One point on the outline of a candy: where the edge is at a given angle.
// Every candy colour has its own shape, so candies are easy to tell apart.
// Only the distance from the centre (0, 0) changes between the shapes.
sf::Vector2f candyPoint(int type, float angle, float radius)
{
    float cx = cos(angle), sy = sin(angle);

    if (type == 1)          // red: round jawbreaker
    {
        return sf::Vector2f(radius * cx, radius * sy);
    }
    if (type == 2)          // orange: soft hexagon
    {
        // distance to a hexagon's edge depends on the angle inside each 60 degree slice
        float slice = PI / 3;
        float a = fmod(angle, slice);
        if (a < 0) a += slice;
        if (a > slice / 2) a -= slice;
        float hexagon = radius * cos(PI / 6) / cos(a);
        float r = 0.7f * hexagon + 0.3f * radius * 0.92f;   // mix with a circle to soften it
        return sf::Vector2f(r * cx, r * sy);
    }
    if (type == 3)          // yellow: wide lemon drop
    {
        return sf::Vector2f(radius * 1.12f * cx, radius * 0.80f * sy);
    }
    if (type == 4)          // green: rounded square ("squircle")
    {
        return sf::Vector2f(radius * 0.92f * signOf(cx) * pow(fabs(cx), 0.5f),
                            radius * 0.92f * signOf(sy) * pow(fabs(sy), 0.5f));
    }
    if (type == 5)          // blue: tall rounded diamond
    {
        return sf::Vector2f(radius * 0.95f * signOf(cx) * pow(fabs(cx), 1.35f),
                            radius * 1.15f * signOf(sy) * pow(fabs(sy), 1.35f));
    }

    // purple: soft five-point star
    float wave = (1 + cos(5 * (angle + PI / 2))) / 2;   // 1 at each tip, 0 between tips
    float r = radius * (0.58f + 0.47f * wave * wave);
    return sf::Vector2f(r * cx, r * sy);
}

// Builds a candy by walking once around the centre and placing a point every few degrees
sf::ConvexShape makeCandyShape(int type, float radius)
{
    const int SHAPE_POINTS = 48;
    sf::ConvexShape shape(SHAPE_POINTS);

    for (int i = 0; i < SHAPE_POINTS; i++)
    {
        float angle = 2 * PI * i / SHAPE_POINTS - PI / 2;   // start at the top
        shape.setPoint(i, candyPoint(type, angle, radius));
    }
    return shape;
}

// the shiny white spot on a candy (closer to the centre on the star, so it stays inside it)
void drawCandyShine(sf::RenderWindow& window, int type, float x, float y, float radius, float alpha)
{
    float shineDistance = (type == 6) ? 0.6f : 1.f;
    float shineRadius = radius * 0.2f;
    sf::CircleShape shine(shineRadius);
    shine.setOrigin({shineRadius, shineRadius});
    shine.setScale({1.5f, 0.8f});
    shine.setRotation(sf::degrees(-35.f));
    shine.setFillColor(fade(sf::Color(255, 255, 255, 190), alpha));
    shine.setPosition({x - radius * 0.32f * shineDistance, y - radius * 0.42f * shineDistance});
    window.draw(shine);
}

// Draws one candy centred at (x, y). scale makes it bigger/smaller,
// alpha 0..1 makes it see-through.
// A number that is not 1..6 is simply not drawn, so a bad level file cannot crash the drawing.
void drawCandy(sf::RenderWindow& window, int type, float x, float y, float scale, float alpha)
{
    if (type < 1 || type > CANDY_TYPES)
        return;

    sf::Color base = candyColors[type];
    float radius = CANDY_RADIUS * scale;
    sf::ConvexShape shape = makeCandyShape(type, radius);

    // 1. soft shadow, a little lower and to the right
    shape.setFillColor(fade(sf::Color(0, 0, 0, 90), alpha));
    shape.setPosition({x + 2.f, y + 4.f});
    window.draw(shape);

    // 2. the candy itself, with a darker edge
    shape.setFillColor(fade(base, alpha));
    shape.setOutlineColor(fade(mixColor(base, sf::Color::Black, 0.45f), alpha));
    shape.setOutlineThickness(2.f);
    shape.setPosition({x, y});
    window.draw(shape);

    // 3. a lighter, smaller copy towards the top-left makes it look round (3D)
    shape.setOutlineThickness(0.f);
    shape.setFillColor(fade(mixColor(base, sf::Color::White, 0.3f), alpha));
    shape.setScale({0.66f, 0.66f});
    shape.setPosition({x - radius * 0.1f, y - radius * 0.12f});
    window.draw(shape);

    // 4. a shiny white spot
    drawCandyShine(window, type, x, y, radius, alpha);
}

// Draws text with its CENTRE at (x, y).
void drawText(sf::RenderWindow& window, const string& str, unsigned int size, float x, float y,
              sf::Color fill, sf::Color outline = sf::Color::Transparent,
              float outlineThickness = 0.f, float scale = 1.f)
{
    sf::Text text(font, str, size);
    text.setFillColor(fill);
    text.setOutlineColor(outline);
    text.setOutlineThickness(outlineThickness);

    // move the origin to the middle of the text, so (x, y) is its centre
    sf::FloatRect bounds = text.getLocalBounds();
    text.setOrigin({bounds.position.x + bounds.size.x / 2.f,
                    bounds.position.y + bounds.size.y / 2.f});
    text.setPosition({x, y});
    text.setScale({scale, scale});
    window.draw(text);
}

// purple-to-blue sky
void drawSky(sf::RenderWindow& window)
{
    float w = (float)WINDOW_W, h = (float)WINDOW_H;
    sf::Color top(122, 44, 150), bottom(30, 20, 84);

    // a rectangle made of 4 corners; SFML blends the colours between them
    sf::VertexArray sky(sf::PrimitiveType::TriangleStrip, 4);
    sky[0].position = {0.f, 0.f};  sky[0].color = top;
    sky[1].position = {w, 0.f};    sky[1].color = top;
    sky[2].position = {0.f, h};    sky[2].color = bottom;
    sky[3].position = {w, h};      sky[3].color = bottom;
    window.draw(sky);
}

// soft bubbles floating up
void drawBubbles(sf::RenderWindow& window)
{
    float h = (float)WINDOW_H;
    const int BUBBLE_COUNT = 14;
    for (int i = 0; i < BUBBLE_COUNT; i++)
    {
        // each bubble gets its own size, speed and column from its number i
        float radius = 12.f + (i * 37) % 40;
        float speed = 0.25f + (i % 4) * 0.12f;
        float x = (float)((i * 173) % WINDOW_W) + sin(frameCount * 0.01f + i) * 20.f;
        float travel = h + 2 * radius;                       // bottom edge to top edge
        float y = h + radius - fmod(i * 97.f + frameCount * speed, travel);

        sf::CircleShape bubble(radius);
        bubble.setOrigin({radius, radius});
        bubble.setPosition({x, y});
        bubble.setFillColor(sf::Color(255, 255, 255, 14));
        bubble.setOutlineColor(sf::Color(255, 255, 255, 30));
        bubble.setOutlineThickness(1.5f);
        window.draw(bubble);
    }
}

// the sky with the bubbles on top
void drawBackground(sf::RenderWindow& window)
{
    drawSky(window);
    drawBubbles(window);
}

// =====================================================================
//  ANIMATION  (written with AI help - looks only)
//  board[][] is always correct straight away. The numbers below only say
//  how far each candy is DRAWN away from its real cell, so it can slide
//  or fall into place over a few frames. The game logic does not read them.
//  The small calls to gfx... functions inside the logic functions are marked [GFX].
// =====================================================================

// ---- Timing (the game runs at 60 frames every second) ----
const int   POPUP_FRAMES = 70;       // how long "Sweet!" stays on screen
const int   SAVED_FRAMES = 110;      // how long "Game saved!" stays on the menu
const int   SHAKE_FRAMES = 18;       // wrong swap: the candies shake this long
const float FALL_SPEED = 12.f;       // pixels a falling candy moves every frame
const float SLIDE_SPEED = 10.f;      // pixels a swapped candy moves every frame

// How far each candy is drawn away from its real cell, in pixels.
// Example: offsetY = -140 means "draw it 2 cells higher, it is still falling".
float offsetX[ROWS][COLS];
float offsetY[ROWS][COLS];

int chainRounds = 0;                 // how many rounds the last move needed
int moveStartScore = 0;              // score before the last move (to show "+30")

// "Sweet!" message in the middle of the board
string    popupText = "";
int       popupPoints = 0;
sf::Color popupColor = sf::Color::White;
int       popupTimer = 0;

// a wrong swap makes these two candies shake
int shakeTimer = 0;
int shakeR1 = 0, shakeC1 = 0, shakeR2 = 0, shakeC2 = 0;

// "Game saved!" on the menu after Esc
int savedTimer = 0;

// ---- BONUS: hint ----
const int HINT_FRAMES = 300;         // 5 seconds at 60 frames per second
int  idleFrames = 0;                 // frames since the player last clicked
bool hintShown = false;              // true while the hint is highlighted
int  hintR1 = 0, hintC1 = 0, hintR2 = 0, hintC2 = 0;   // the two cells of the hint

// moves a number one step closer to 0 without jumping past it
float moveTowardZero(float value, float step)
{
    if (value > step)  return value - step;
    if (value < -step) return value + step;
    return 0.f;
}

// true while any candy is still sliding or falling into its place
bool isAnimating()
{
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++)
            if (offsetX[r][c] != 0.f || offsetY[r][c] != 0.f)
                return true;
    return false;
}

// every frame: candies slide a bit closer to their cells, timers count down
void updateAnimations()
{
    for (int r = 0; r < ROWS; r++)
    {
        for (int c = 0; c < COLS; c++)
        {
            offsetX[r][c] = moveTowardZero(offsetX[r][c], SLIDE_SPEED);
            offsetY[r][c] = moveTowardZero(offsetY[r][c], FALL_SPEED);
        }
    }
    if (popupTimer > 0) popupTimer--;
    if (shakeTimer > 0) shakeTimer--;
    if (savedTimer > 0) savedTimer--;
}

// the whole board starts above the window and rains down, column by column
void dropInWholeBoard()
{
    const float COLUMN_DELAY = 25.f;   // each column starts a little higher -> a wave
    for (int r = 0; r < ROWS; r++)
    {
        for (int c = 0; c < COLS; c++)
        {
            offsetX[r][c] = 0.f;
            offsetY[r][c] = -(ROWS * CELL + c * COLUMN_DELAY);
        }
    }
}

void showPopup(string text, int points, sf::Color color)
{
    popupText = text;
    popupPoints = points;
    popupColor = color;
    popupTimer = POPUP_FRAMES;
}

// picks a nice word for a move: bigger chains and more candies = better word
void showMoveMessage(int points)
{
    string word = "";
    sf::Color color(255, 225, 80);              // gold
    if (chainRounds >= 3)
    {
        word = "SUGAR RUSH!";
        color = sf::Color(255, 120, 200);       // pink
    }
    else if (chainRounds == 2)
        word = "Sweet Chain!";
    else if (points >= 50)
        word = "Amazing!";
    else if (points >= 40)
        word = "Great!";
    showPopup(word, points, color);
}

// a small explosion of dots where a candy was removed
void spawnBurst(float x, float y, sf::Color color)
{
    const int DOTS = 7;
    for (int i = 0; i < DOTS; i++)
    {
        spawnParticle(x, y, randomFloat(-4.f, 4.f), randomFloat(-6.f, 1.f),
                      (int)randomFloat(25.f, 40.f), color, false);
    }
}

// ---- The calls that are placed inside the logic functions ----
// Each one only changes the numbers above, never board, score or movesLeft.

// removeMatches: this candy is about to be removed -> pop effect
void gfxPop(int r, int c)
{
    if (board[r][c] >= 1 && board[r][c] <= CANDY_TYPES)
        spawnBurst(cellCenterX(c) + offsetX[r][c], cellCenterY(r) + offsetY[r][c],
                   candyColors[board[r][c]]);
    offsetX[r][c] = 0.f;
    offsetY[r][c] = 0.f;
}

// removeMatches: one round of the chain is done -> choose the message
void gfxMatchRound()
{
    chainRounds++;
    showMoveMessage(score - moveStartScore);
}

// dropCandies: the candy that was in row fromRow is now in row toRow -> it falls
void gfxFall(int fromRow, int toRow, int col)
{
    offsetX[toRow][col] = offsetX[fromRow][col];
    offsetY[toRow][col] = offsetY[fromRow][col] + (fromRow - toRow) * CELL;
}

// refill: a new candy appeared -> it falls in from above the board
void gfxNew(int row, int col)
{
    offsetX[row][col] = 0.f;
    offsetY[row][col] = -(row + 1) * CELL;
}

// trySwap, swap accepted: the two candies slide from each other's cell
void gfxSwapAccepted(int r1, int c1, int r2, int c2)
{
    offsetX[r1][c1] = (c2 - c1) * CELL;   offsetY[r1][c1] = (r2 - r1) * CELL;
    offsetX[r2][c2] = (c1 - c2) * CELL;   offsetY[r2][c2] = (r1 - r2) * CELL;
    chainRounds = 0;
    moveStartScore = score;
}

// trySwap, swap rejected: the two candies shake
void gfxSwapRejected(int r1, int c1, int r2, int c2)
{
    shakeR1 = r1;  shakeC1 = c1;
    shakeR2 = r2;  shakeC2 = c2;
    shakeTimer = SHAKE_FRAMES;
}

// "Sweet!" and "+30" in the middle of the board after a move
void drawPopup(sf::RenderWindow& window)
{
    if (popupTimer <= 0)
        return;

    int age = POPUP_FRAMES - popupTimer;          // frames since it appeared
    float scale = 0.5f + 0.05f * age;             // grows quickly ...
    if (scale > 1.f) scale = 1.f;                 // ... up to normal size
    float alpha = clamp01(popupTimer / 20.f);     // fades out in the last 20 frames
    float centerX = BOARD_X + COLS * CELL / 2;
    float y = BOARD_Y + ROWS * CELL / 2 - age * 0.7f;   // floats upwards

    if (popupText != "")
    {
        drawText(window, popupText, 46, centerX, y, fade(popupColor, alpha),
                 fade(sf::Color(90, 15, 70), alpha), 5.f, scale);
    }
    if (popupPoints > 0)
    {
        float pointsY = (popupText != "") ? y + 50.f : y;
        drawText(window, "+" + to_string(popupPoints), 32, centerX, pointsY,
                 fade(sf::Color::White, alpha), fade(sf::Color(90, 15, 70), alpha), 4.f, scale);
    }
}

// BONUS (hint): the player clicked or a new game started -> the hint goes away
// and the 5 second timer starts again
void resetHint()
{
    idleFrames = 0;
    hintShown = false;
}

// BONUS (hint): a pulsing gold frame around the two cells of the hint swap
void drawHint(sf::RenderWindow& window)
{
    if (!hintShown)
        return;

    float pulse = 0.65f + 0.35f * sin(frameCount * 0.15f);
    int hintRows[2] = { hintR1, hintR2 };
    int hintCols[2] = { hintC1, hintC2 };

    for (int i = 0; i < 2; i++)
    {
        drawRoundedRect(window,
                        BOARD_X + hintCols[i] * CELL + CELL_GAP / 2,
                        BOARD_Y + hintRows[i] * CELL + CELL_GAP / 2,
                        CELL - CELL_GAP, CELL - CELL_GAP, 10.f,
                        sf::Color(255, 215, 70, 40),
                        fade(sf::Color(255, 215, 70), pulse), 4.f);
    }
}

// =====================================================================
//  UBAID - finding matches, clearing, falling, refilling
//  (written first because Saim's trySwap calls these)
// =====================================================================

// Clears marked[][], checks every group of 3 in rows and columns,
// marks them, and returns how many candies are marked
int findMatches()
{
    // 1. clear the marks from the last check
    for (int r = 0; r < ROWS; r++)
    {
        for (int c = 0; c < COLS; c++)
        {
            marked[r][c] = false;
        }
    }

    // 2. look for 3 in a row, left to right
    //    (c + 2 < COLS so c + 2 never goes past the last column)
    for (int r = 0; r < ROWS; r++)
    {
        for (int c = 0; c + 2 < COLS; c++)
        {
            // 0 is an empty cell, so it can never be part of a match
            if (board[r][c] != 0 && board[r][c] == board[r][c + 1] && board[r][c] == board[r][c + 2])
            {
                marked[r][c] = true;
                marked[r][c + 1] = true;
                marked[r][c + 2] = true;
            }
        }
    }

    // 3. look for 3 in a column, top to bottom
    //    (r + 2 < ROWS so r + 2 never goes past the last row)
    for (int r = 0; r + 2 < ROWS; r++)
    {
        for (int c = 0; c < COLS; c++)
        {
            if (board[r][c] != 0 && board[r][c] == board[r + 1][c] && board[r + 1][c] == board[r + 2][c])
            {
                marked[r][c] = true;
                marked[r + 1][c] = true;
                marked[r + 2][c] = true;
            }
        }
    }

    // 4. count the marked cells; a candy in both a row and a column
    //    is counted once, because it is only marked once
    int count = 0;
    for (int r = 0; r < ROWS; r++)
    {
        for (int c = 0; c < COLS; c++)
        {
            if (marked[r][c])
            {
                count++;
            }
        }
    }
    return count;
}

// Sets every marked cell to 0 and adds POINTS_PER_CANDY for each one
// Returns how many candies were removed
int removeMatches()
{
    int removed = 0;

    for (int r = 0; r < ROWS; r++)
    {
        for (int c = 0; c < COLS; c++)
        {
            if (marked[r][c])
            {
                gfxPop(r, c);                 // [GFX] pop effect, must run before the cell is cleared
                board[r][c] = 0;              // 0 = empty
                score += POINTS_PER_CANDY;    // 10 points for every candy
                removed++;
            }
        }
    }

    gfxMatchRound();   // [GFX] one round of the chain is done
    return removed;
}

// One column at a time, bottom-up, using writeRow, so candies fall into gaps
void dropCandies()
{
    for (int c = 0; c < COLS; c++)
    {
        // writeRow is the lowest row that is still waiting for a candy
        int writeRow = ROWS - 1;

        // 1. walk up the column; every candy found moves down to writeRow
        for (int r = ROWS - 1; r >= 0; r--)
        {
            if (board[r][c] != 0)
            {
                board[writeRow][c] = board[r][c];
                gfxFall(r, writeRow, c);   // [GFX] the candy falls from row r to writeRow
                writeRow--;                // the next candy lands one row higher
            }
        }

        // 2. everything above the last landed candy is now empty
        for (int r = 0; r <= writeRow; r++)
        {
            board[r][c] = 0;
        }
    }
}

// Every cell that is still 0 gets rand() % 6 + 1
void refill()
{
    for (int r = 0; r < ROWS; r++)
    {
        for (int c = 0; c < COLS; c++)
        {
            if (board[r][c] == 0)
            {
                board[r][c] = rand() % 6 + 1;   // a random candy from 1 to 6
                gfxNew(r, c);                   // [GFX] the new candy falls in from above
            }
        }
    }
}

// Repeats remove, drop, refill while findMatches() > 0 (chains)
void resolveMatches()
{
    // refilled candies can make new matches, so keep going until the board is calm
    while (findMatches() > 0)
    {
        removeMatches();
        dropCandies();
        refill();
    }
}

// BONUS: tries every right and down swap, returns true if one makes a match
// and puts the two cells in r1, c1, r2, c2
// Every swap is undone after it is tested, so the board is never changed
bool findWorkingSwap(int& r1, int& c1, int& r2, int& c2)
{
    int temp, result;   // declared ONCE here, so no more "redeclaration" error

    for (int r = 0; r < ROWS; r++)
    {
        for (int c = 0; c < COLS; c++)
        {
            // 1. try swapping with the right neighbour
            if (c + 1 < COLS)
            {
                // swap, test, swap back
                temp = board[r][c];
                board[r][c] = board[r][c + 1];
                board[r][c + 1] = temp;

                result = findMatches();

                temp = board[r][c];
                board[r][c] = board[r][c + 1];
                board[r][c + 1] = temp;

                if (result > 0)
                {
                    r1 = r;   c1 = c;       // first cell
                    r2 = r;   c2 = c + 1;   // second cell (the right neighbour)
                    return true;
                }
            }

            // 2. try swapping with the neighbour below
            if (r + 1 < ROWS)
            {
                // same steps, but swap board[r][c] with board[r + 1][c]
                temp = board[r][c];
                board[r][c] = board[r + 1][c];
                board[r + 1][c] = temp;

                result = findMatches();

                temp = board[r][c];
                board[r][c] = board[r + 1][c];
                board[r + 1][c] = temp;

                if (result > 0)
                {
                    r1 = r;       c1 = c;   // first cell
                    r2 = r + 1;   c2 = c;   // second cell (the neighbour below)
                    return true;
                }
            }
        }
    }

    // no swap on the whole board makes a match
    return false;
}

// BONUS: fills the whole board with new random candies, and keeps doing it
// until the board has no match AND at least one swap works
void shuffleBoard()
{
    int r1, c1, r2, c2;   // only needed to call findWorkingSwap

    do
    {
        for (int r = 0; r < ROWS; r++)
        {
            for (int c = 0; c < COLS; c++)
            {
                board[r][c] = rand() % 6 + 1;   // a random candy from 1 to 6
            }
        }
        // try again if the new board already has a match,
        // or if it is stuck again (no swap works)
    } while (findMatches() > 0 || !findWorkingSwap(r1, c1, r2, c2));
}

// BONUS: if no swap works at all, shuffle the board and tell the player.
// Called at the start of a game and after every move.
void checkShuffle()
{
    int r1, c1, r2, c2;

    if (!findWorkingSwap(r1, c1, r2, c2))
    {
        shuffleBoard();
        dropInWholeBoard();                                   // [GFX] the new candies rain down
        showPopup("Shuffling...", 0, sf::Color(130, 220, 255));   // [GFX] tell the player what happened
        selRow = -1;                                          // nothing stays selected
        selCol = -1;
    }
}

// BONUS: counts the frames without a click. After 5 seconds (300 frames)
// it finds the first working swap and shows it as a hint.
// Called once per frame while playing.
void updateHint()
{
    if (hintShown)
        return;

    // candies still falling or sliding: the player cannot move yet, so do not count
    if (isAnimating())
    {
        idleFrames = 0;
        return;
    }

    idleFrames++;
    if (idleFrames >= HINT_FRAMES)
    {
        hintShown = findWorkingSwap(hintR1, hintC1, hintR2, hintC2);
    }
}

// =====================================================================
//  SAIM - board from file, selecting and swapping, saving
// =====================================================================

// Reads rows, cols, moves, target and the board from level.txt
// Returns false if the file is missing
bool loadLevel()
{
    ifstream fin("level.txt");
    if (!fin)               // file is missing or cannot be opened
    {
        return false;
    }

    // Line 1: rows and cols. We read them only to move past them,
    // the board size is fixed by ROWS and COLS
    int rows, cols;
    fin >> rows >> cols;

    // Line 2: number of moves and the target score
    fin >> movesLeft >> target;

    // The rest: the 8 x 8 board, read row by row, left to right.
    // >> skips spaces and newlines, so each read takes the next number
    for (int r = 0; r < ROWS; r++)
    {
        for (int c = 0; c < COLS; c++)
        {
            fin >> board[r][c];
        }
    }

    if (!fin)               // file was incomplete or had a non-number in it
    {
        return false;
    }
    return true;
}

// Nested loops: dark square for each cell, candy on top,
// white ring on the selected candy, gold frame for the hint
void drawBoard(sf::RenderWindow& window)
{
    float boardWidth = COLS * CELL, boardHeight = ROWS * CELL;
    const float FRAME = 8.f;   // the board panel sticks out this much around the cells

    // 1. one big panel behind the whole board
    drawRoundedRect(window, BOARD_X - FRAME, BOARD_Y - FRAME,
                    boardWidth + 2 * FRAME, boardHeight + 2 * FRAME, 18.f,
                    sf::Color(20, 10, 45, 200), sf::Color(255, 255, 255, 70), 2.f);

    // 2. a square for every cell (two shades like a chess board), with a gap so the grid shows
    for (int r = 0; r < ROWS; r++)
    {
        for (int c = 0; c < COLS; c++)
        {
            // top-left pixel of this cell: start of the board + c cells right, r cells down
            float x = BOARD_X + c * CELL;
            float y = BOARD_Y + r * CELL;

            sf::Color cellColor = ((r + c) % 2 == 0) ? sf::Color(72, 50, 125, 215)
                                                     : sf::Color(56, 38, 102, 215);
            if (r == selRow && c == selCol)
                cellColor = sf::Color(150, 115, 230, 235);   // lighter square under the selected candy

            drawRoundedRect(window, x + CELL_GAP / 2, y + CELL_GAP / 2,
                            CELL - CELL_GAP, CELL - CELL_GAP, 10.f,
                            cellColor, sf::Color::Transparent, 0.f);
        }
    }

    // 3. the candies on top: the colour/shape comes from the number in board[][]
    for (int r = 0; r < ROWS; r++)
    {
        for (int c = 0; c < COLS; c++)
        {
            if (board[r][c] == 0)
                continue;

            // centre of the cell, plus how far the candy still has to slide
            float x = cellCenterX(c) + offsetX[r][c];
            float y = cellCenterY(r) + offsetY[r][c];

            // a wrong swap shakes the two candies left and right
            bool shaking = shakeTimer > 0 &&
                           ((r == shakeR1 && c == shakeC1) || (r == shakeR2 && c == shakeC2));
            if (shaking)
                x += sin(shakeTimer * 1.3f) * 5.f;

            // candies coming in from above the board fade in
            float alpha = 1.f;
            float firstRowCenter = BOARD_Y + CELL / 2;
            if (y < firstRowCenter)
            {
                alpha = 1.f - (firstRowCenter - y) / CELL;
                if (alpha <= 0.f)
                    continue;
            }

            // the selected candy pulses a little
            bool selected = (r == selRow && c == selCol);
            float scale = 1.f;
            if (selected)
                scale = 1.f + 0.07f * sin(frameCount * 0.15f);

            drawCandy(window, board[r][c], x, y, scale, alpha);

            // white ring around the selected candy
            if (selected)
            {
                float ringRadius = CANDY_RADIUS + 6.f;
                sf::CircleShape ring(ringRadius);
                ring.setOrigin({ringRadius, ringRadius});
                ring.setPosition({x, y});
                ring.setFillColor(sf::Color::Transparent);
                ring.setOutlineThickness(4.f);
                ring.setOutlineColor(sf::Color::White);
                window.draw(ring);
            }
        }
    }

    // 4. BONUS: the hint frame on top (only drawn while a hint is showing)
    drawHint(window);
}

// Turns a click in pixels into a row and column
// Returns false if the click is outside the board
bool cellFromClick(int x, int y, int& row, int& col)
{
    // the four edges of the board, in pixels
    float leftEdge   = BOARD_X;
    float topEdge    = BOARD_Y;
    float rightEdge  = BOARD_X + COLS * CELL;   // 20 + 8 * 70 = 580
    float bottomEdge = BOARD_Y + ROWS * CELL;   // 100 + 8 * 70 = 660

    // clicks outside the board are ignored
    // (>= because the right and bottom edge pixels are already off the board)
    if (x < leftEdge || x >= rightEdge || y < topEdge || y >= bottomEdge)
    {
        return false;
    }

    // pixels into the board / cell size = cell number
    // (int) cuts off the decimal, e.g. 145 / 70 = 2.07 -> column 2
    col = (int)((x - leftEdge) / CELL);   // how many whole cells across
    row = (int)((y - topEdge) / CELL);    // how many whole cells down
    return true;
}

// Swaps two candies. If findMatches() is 0, swaps them back (no move used).
// Otherwise: movesLeft--, resolveMatches(), checkGameEnd(),
// and the board is shuffled if no swap works any more
void trySwap(int r1, int c1, int r2, int c2)
{
    // 1. swap the two candies; temp keeps the first candy safe
    //    so it isn't lost when board[r1][c1] is overwritten
    int temp = board[r1][c1];
    board[r1][c1] = board[r2][c2];
    board[r2][c2] = temp;

    // 2. the swap made no match -> swap them back, no move is used
    if (findMatches() == 0)
    {
        temp = board[r1][c1];
        board[r1][c1] = board[r2][c2];
        board[r2][c2] = temp;
        gfxSwapRejected(r1, c1, r2, c2);   // [GFX] shake (looks only)
    }
    else
    {
        // 3. the swap made a match -> it costs one move, then the matches
        //    are removed, candies fall and refill (chains included),
        //    and we check whether the player has won or lost
        gfxSwapAccepted(r1, c1, r2, c2);   // [GFX] slide (looks only)
        movesLeft--;
        resolveMatches();
        checkGameEnd();

        // BONUS: the game goes on, but no swap works -> shuffle
        if (gameState == PLAYING)
        {
            checkShuffle();
        }
    }

    // 4. either way, nothing is selected after a swap
    selRow = -1;
    selCol = -1;
}

// First click selects, second click on a neighbour calls trySwap,
// second click anywhere else on the board selects the new candy
void handleBoardClick()
{
    // 1. turn the click into a cell; ignore clicks off the board
    //    (cellFromClick fills r and c through its & parameters)
    int r, c;
    if (!cellFromClick(clickX, clickY, r, c))
    {
        return;
    }

    // 2. nothing selected yet (-1) -> select this candy
    if (selRow == -1 || selCol == -1)
    {
        selRow = r;
        selCol = c;
        return;
    }

    // 3. a candy is already selected -> is the clicked one a neighbour?
    //    neighbours are 1 step up, down, left or right, so the two
    //    distances add up to exactly 1 (diagonal = 2, same cell = 0)
    int rowDiff = r - selRow;
    int colDiff = c - selCol;
    if (abs(rowDiff) + abs(colDiff) == 1)
    {
        // neighbour -> swap the selected candy with the clicked one
        trySwap(selRow, selCol, r, c);
    }
    else
    {
        // not a neighbour -> select the clicked candy instead
        selRow = r;
        selCol = c;
    }
}

// Writes score, movesLeft, target and the board to savegame.txt
// Opening an ofstream wipes the old save, so each save replaces the last one.
// The order written here must match the order loadSave() reads.
void saveGame()
{
    ofstream fout("savegame.txt");
    if (!fout)              // the file could not be created
    {
        return;
    }

    // line 1: score, moves left and target, separated by spaces
    fout << score << " " << movesLeft << " " << target << endl;

    // the 8 board rows, one line per row
    // (selRow and selCol are not saved, so nothing is selected after Continue)
    for (int r = 0; r < ROWS; r++)
    {
        for (int c = 0; c < COLS; c++)
        {
            fout << board[r][c] << " ";   // the space keeps the numbers apart
        }
        fout << endl;   // new line after each row
    }
}

// Reads savegame.txt in the same order saveGame wrote it.
// Reads into temporary variables first, so a bad or empty file
// leaves the current game untouched.
// Returns false if there is no saved game
bool loadSave()
{
    ifstream fin("savegame.txt");
    if (!fin)               // no save file at all
    {
        return false;
    }

    // line 1: score, moves left and target, same order as saveGame wrote them
    int savedScore, savedMoves, savedTarget;
    fin >> savedScore >> savedMoves >> savedTarget;
    if (!fin)               // the file is empty (a finished game was cleared)
    {
        return false;
    }

    // the 8 x 8 board, read row by row into a temporary board
    // (>> skips the spaces and newlines that saveGame wrote)
    int savedBoard[ROWS][COLS];
    for (int r = 0; r < ROWS; r++)
    {
        for (int c = 0; c < COLS; c++)
        {
            fin >> savedBoard[r][c];
        }
    }
    if (!fin)               // the file was cut short or damaged
    {
        return false;
    }

    // everything was read fine -> copy it into the real game
    score = savedScore;
    movesLeft = savedMoves;
    target = savedTarget;
    for (int r = 0; r < ROWS; r++)
    {
        for (int c = 0; c < COLS; c++)
        {
            board[r][c] = savedBoard[r][c];
        }
    }

    // nothing is selected after Continue
    selRow = -1;
    selCol = -1;
    return true;
}

// Empties savegame.txt so a finished game cannot be continued.
// Opening an ofstream wipes the old contents, and we write nothing,
// so the file is left empty. loadSave() then returns false for it.
void clearSave()
{
    ofstream fout("savegame.txt");
    fout.close();   // close straight away, leaving the file empty
}

// =====================================================================
//  RAYAN - HUD, menu, game states, game over screen
// =====================================================================

// Loads a .ttf font file from the project folder into font.
// If font.ttf is not there, it tries fonts that come with Windows.
bool loadFont()
{
    const int FONT_FILES = 5;
    string fontFiles[FONT_FILES] = { "arial.ttf",
                                     "font.ttf",
                                     "C:/Windows/Fonts/arialbd.ttf",
                                     "C:/Windows/Fonts/arial.ttf",
                                     "C:/Windows/Fonts/segoeui.ttf" };
    for (int i = 0; i < FONT_FILES; i++)
    {
        if (font.openFromFile(fontFiles[i]))
        {
            return true;
        }
    }
    cout << "font loading failed !" << endl;
    return false;
}

// one column of the HUD: small label on top, big number under it
void drawStat(sf::RenderWindow& window, string label, int value, float centerX, sf::Color valueColor)
{
    drawText(window, label, 13, centerX, 20.f, sf::Color(255, 220, 245, 210));
    drawText(window, to_string(value), 28, centerX, 41.f, valueColor, sf::Color(80, 20, 70), 3.f);
}

// Top 80-pixel strip: score, moves left, target
void drawHUD(sf::RenderWindow& window)
{
    const float MARGIN = 10.f;
    float panelWidth = WINDOW_W - 2 * MARGIN;

    // glass panel
    drawRoundedRect(window, MARGIN, 6.f, panelWidth, HUD_HEIGHT - 12.f, 16.f,
                    sf::Color(255, 255, 255, 32), sf::Color(255, 255, 255, 80), 2.f);

    // three columns: each one is a third of the panel wide
    float third = panelWidth / 3;
    float scoreX  = MARGIN + third / 2;
    float movesX  = MARGIN + third * 1.5f;
    float targetX = MARGIN + third * 2.5f;

    // thin lines between the columns
    sf::RectangleShape divider({2.f, 34.f});
    divider.setFillColor(sf::Color(255, 255, 255, 50));
    divider.setPosition({MARGIN + third, 16.f});
    window.draw(divider);
    divider.setPosition({MARGIN + 2 * third, 16.f});
    window.draw(divider);

    // moves turn red when only a few are left
    const int FEW_MOVES = 5;
    sf::Color movesColor = (movesLeft <= FEW_MOVES) ? sf::Color(255, 100, 110) : sf::Color::White;

    drawStat(window, "SCORE", score, scoreX, sf::Color::White);
    drawStat(window, "MOVES", movesLeft, movesX, movesColor);
    drawStat(window, "TARGET", target, targetX, sf::Color(255, 225, 90));

    // progress bar: how close the score is to the target
    float barX = MARGIN + 20.f, barY = 61.f, barWidth = panelWidth - 40.f, barHeight = 7.f;
    drawRoundedRect(window, barX, barY, barWidth, barHeight, 3.5f,
                    sf::Color(0, 0, 0, 90), sf::Color::Transparent, 0.f);

    float progress = 0.f;
    if (target > 0)
        progress = clamp01((float)score / target);
    if (progress > 0.f)
    {
        float fillWidth = barWidth * progress;
        if (fillWidth < barHeight) fillWidth = barHeight;    // keep the round ends visible
        sf::Color barColor = (progress >= 1.f) ? sf::Color(255, 215, 70) : sf::Color(255, 105, 185);
        drawRoundedRect(window, barX, barY, fillWidth, barHeight, 3.5f,
                        barColor, sf::Color::Transparent, 0.f);
    }
}

// If score >= target: player wins. Else if movesLeft == 0: game over.
// Sets gameState and playerWon, and calls clearSave()
void checkGameEnd()
{
    // 1. target reached -> the player wins
    if (score >= target)
    {
        gameState = GAME_OVER;
        playerWon = true;
        clearSave();        // a finished game cannot be continued
    }
    // 2. target not reached and no moves left -> the player loses
    //    (<= 0 instead of == 0, so it still works if movesLeft ever goes below 0)
    else if (movesLeft <= 0)
    {
        gameState = GAME_OVER;
        playerWon = false;
        clearSave();
    }
    // 3. otherwise nothing happens and the game goes on
}

// score = 0, nothing selected, calls loadLevel(), gameState = PLAYING
void startNewGame()
{
    score = 0;
    selRow = -1;            // -1 means nothing is selected
    selCol = -1;

    // loadLevel() returns false if level.txt is missing, so levelMissing
    // becomes true and drawGame() shows the error instead of the board
    levelMissing = !loadLevel();

    // BONUS: a fresh game starts without a hint, and the board must have a move
    resetHint();
    if (!levelMissing)
    {
        checkShuffle();
    }

    noSavedGame = false;    // hide the "No saved game" message
    gameState = PLAYING;
}

// New Game / Continue / Exit with the selected option highlighted,
// and the "No saved game" message when needed
void drawMenu(sf::RenderWindow& window)
{
    float centerX = WINDOW_W / 2.f;

    // title, bobbing up and down slowly, with a shadow under it
    float titleY = 120.f + sin(frameCount * 0.05f) * 6.f;
    drawText(window, "Candy Crush", 66, centerX + 3, titleY + 6, sf::Color(40, 5, 40, 120));
    drawText(window, "Candy Crush", 66, centerX, titleY, sf::Color(255, 125, 195),
             sf::Color(110, 20, 80), 5.f);
    drawText(window, "Match 3 or more sweets!", 18, centerX, titleY + 62, sf::Color(255, 230, 245));

    // the six candies in a row, bouncing one after another
    for (int type = 1; type <= CANDY_TYPES; type++)
    {
        float x = centerX + (type - 3.5f) * 70.f;
        float y = 255.f + sin(frameCount * 0.08f + type * 0.8f) * 8.f;
        drawCandy(window, type, x, y, 0.9f, 1.f);
    }

    // the three buttons
    string labels[MENU_BUTTONS] = { "New Game", "Continue", "Exit" };
    for (int i = 0; i < MENU_BUTTONS; i++)
    {
        float x = centerX - MENU_BUTTON_W / 2;
        float y = MENU_FIRST_Y + i * MENU_GAP;

        if (i == menuSelection)
        {
            // highlighted: a bit bigger, pink, white border, a candy on each side
            const float GROW = 4.f;
            drawRoundedRect(window, x - GROW, y - GROW, MENU_BUTTON_W + 2 * GROW,
                            MENU_BUTTON_H + 2 * GROW, 22.f,
                            sf::Color(255, 95, 170), sf::Color::White, 3.f);
            drawText(window, labels[i], 28, centerX, y + MENU_BUTTON_H / 2, sf::Color::White,
                     sf::Color(120, 20, 80), 3.f);

            float wobble = sin(frameCount * 0.12f) * 4.f;
            drawCandy(window, 6, x + 32 + wobble, y + MENU_BUTTON_H / 2, 0.5f, 1.f);
            drawCandy(window, 6, x + MENU_BUTTON_W - 32 - wobble, y + MENU_BUTTON_H / 2, 0.5f, 1.f);
        }
        else
        {
            drawRoundedRect(window, x, y, MENU_BUTTON_W, MENU_BUTTON_H, 20.f,
                            sf::Color(255, 255, 255, 38), sf::Color(255, 255, 255, 90), 2.f);
            drawText(window, labels[i], 26, centerX, y + MENU_BUTTON_H / 2,
                     sf::Color(255, 255, 255, 210));
        }
    }

    // a small message under the buttons: "No saved game" (Continue found nothing)
    // or "Game saved!" (after Esc in a game)
    string message = "";
    sf::Color messageColor(255, 225, 90);
    if (noSavedGame)
    {
        message = "No saved game";
    }
    else if (savedTimer > 0)
    {
        message = "Game saved!";
        messageColor = sf::Color(130, 235, 150);
    }
    if (message != "")
    {
        const float PILL_W = 360.f, PILL_H = 40.f, PILL_Y = 572.f;
        float alpha = (noSavedGame) ? 1.f : clamp01(savedTimer / 20.f);   // "saved" fades out
        drawRoundedRect(window, centerX - PILL_W / 2, PILL_Y, PILL_W, PILL_H, 20.f,
                        fade(sf::Color(0, 0, 0, 120), alpha), fade(messageColor, alpha), 2.f);
        drawText(window, message, 20, centerX, PILL_Y + PILL_H / 2, fade(messageColor, alpha));
    }

    drawText(window, "Up / Down: choose     Enter: select     Esc in game: save",
             14, centerX, 648.f, sf::Color(255, 255, 255, 160));
}

// Draws an error message on screen if level.txt is missing or invalid
void drawLevelError(sf::RenderWindow& window)
{
    float centerX = WINDOW_W / 2.f;
    sf::Color errorColor(255, 110, 120);

    drawRoundedRect(window, centerX - 260.f, 230.f, 520.f, 180.f, 22.f,
                    sf::Color(20, 10, 45, 220), errorColor, 3.f);
    drawText(window, "Error: level.txt not found!", 28, centerX, 280.f, errorColor);
    drawText(window, "Place it next to app.exe and restart.", 20, centerX, 330.f, sf::Color::White);
    drawText(window, "Esc: back to the menu", 16, centerX, 375.f, sf::Color(255, 255, 255, 160));
}

// "YOU WIN" or "GAME OVER", the final score, and "Press Enter"
void drawGameOver(sf::RenderWindow& window)
{
    if (gameOverFrames == 0)     // candies are still landing: show the board first
        return;

    float appear = clamp01(gameOverFrames / 30.f);   // 0 -> 1 in half a second

    // dark layer over the board
    sf::RectangleShape dim({(float)WINDOW_W, (float)WINDOW_H});
    dim.setFillColor(sf::Color(10, 5, 25, static_cast<std::uint8_t>(185 * appear)));
    window.draw(dim);

    float centerX = WINDOW_W / 2.f;
    const float PANEL_W = 440.f, PANEL_H = 330.f;
    float panelY = 175.f + (1 - appear) * 40.f;     // slides up a little while appearing

    drawRoundedRect(window, centerX - PANEL_W / 2, panelY, PANEL_W, PANEL_H, 26.f,
                    fade(sf::Color(48, 26, 92, 245), appear), fade(sf::Color(255, 255, 255, 130), appear), 3.f);

    string title = playerWon ? "YOU WIN!" : "GAME OVER";
    string subtitle = playerWon ? "Target reached!" : "Out of moves";
    sf::Color titleColor = playerWon ? sf::Color(255, 215, 70) : sf::Color(255, 90, 115);
    float titleScale = 0.6f + 0.4f * appear;

    drawText(window, title, 58, centerX, panelY + 62, fade(titleColor, appear),
             fade(sf::Color(70, 10, 50), appear), 5.f, titleScale);
    drawText(window, subtitle, 20, centerX, panelY + 112, fade(sf::Color(255, 230, 245), appear));

    drawText(window, "FINAL SCORE", 15, centerX, panelY + 156, fade(sf::Color(255, 220, 245, 200), appear));
    drawText(window, to_string(score), 50, centerX, panelY + 198, fade(sf::Color::White, appear),
             fade(sf::Color(80, 20, 70), appear), 4.f);
    drawText(window, "Target: " + to_string(target), 18, centerX, panelY + 242,
             fade(sf::Color(255, 225, 90), appear));

    // blinking "Press Enter"
    float blink = 0.55f + 0.45f * sin(frameCount * 0.1f);
    drawText(window, "Press Enter", 24, centerX, panelY + 290, fade(sf::Color::White, appear * blink));

    // a candy on each side of the final score
    int sideCandy = playerWon ? 6 : 1;
    drawCandy(window, sideCandy, centerX - 120, panelY + 198, 0.7f, appear);
    drawCandy(window, sideCandy, centerX + 120, panelY + 198, 0.7f, appear);
}

// =====================================================================
//  GAME LOOP (Rayan adds switch (gameState) in these three)
// =====================================================================

// Step 1 of the loop: read what the player did
void handleInput(sf::RenderWindow& window)
{
    // 1. reset the saved input, so a click or key lasts only one frame
    clicked = false;
    pressedKey = NONE;

    // 2. go through every event SFML has collected since the last frame
    while (const std::optional event = window.pollEvent())
    {
        // the window's X button was pressed -> close the window
        if (event->is<sf::Event::Closed>())
        {
            window.close();
        }
        // a mouse button was pressed -> save the position if it was the left button
        else if (const auto* mouse = event->getIf<sf::Event::MouseButtonPressed>())
        {
            if (mouse->button == sf::Mouse::Button::Left)
            {
                clickX = mouse->position.x;
                clickY = mouse->position.y;
                clicked = true;
            }
        }
        // a key was pressed -> save it as one of our own key names
        else if (const auto* key = event->getIf<sf::Event::KeyPressed>())
        {
            if (key->code == sf::Keyboard::Key::Escape)
            {
                pressedKey = ESCAPE;
            }
            else if (key->code == sf::Keyboard::Key::Enter)
            {
                pressedKey = ENTER;
            }
            else if (key->code == sf::Keyboard::Key::Up)
            {
                pressedKey = UP;
            }
            else if (key->code == sf::Keyboard::Key::Down)
            {
                pressedKey = DOWN;
            }
        }
    }
}

// Step 2 of the loop: change the game
void updateGame(sf::RenderWindow& window)
{
    switch (gameState)
    {
        case MENU:
        {
            // Up / Down move the highlight, and wrap around at the ends
            if (pressedKey == UP)
            {
                menuSelection--;
                if (menuSelection < 0)
                {
                    menuSelection = MENU_BUTTONS - 1;   // from the top, jump to the last button
                }
            }
            else if (pressedKey == DOWN)
            {
                menuSelection++;
                if (menuSelection > MENU_BUTTONS - 1)
                {
                    menuSelection = 0;                  // from the bottom, jump to the first button
                }
            }
            // Enter chooses the highlighted button
            else if (pressedKey == ENTER)
            {
                if (menuSelection == 0)                 // New Game
                {
                    startNewGame();
                }
                else if (menuSelection == 1)            // Continue
                {
                    // loadSave() returns false if there is no saved game
                    if (loadSave())
                    {
                        levelMissing = false;
                        noSavedGame = false;
                        resetHint();                    // BONUS: no hint yet, 5 seconds start again
                        checkShuffle();                 // BONUS: a saved board must still have a move
                        gameState = PLAYING;
                    }
                    else
                    {
                        noSavedGame = true;             // the menu shows "No saved game"
                    }
                }
                else if (menuSelection == 2)            // Exit
                {
                    window.close();
                }
            }
            break;
        }

        case PLAYING:
        {
            // Esc saves the game and goes back to the menu
            if (pressedKey == ESCAPE)
            {
                // if level.txt was missing there is no real game to save
                if (!levelMissing)
                {
                    saveGame();
                }
                gameState = MENU;
                selRow = -1;                            // nothing stays selected
                selCol = -1;
                resetHint();
            }
            // a click on the board selects or swaps candies
            else if (clicked)
            {
                resetHint();                            // BONUS: a click removes the hint
                handleBoardClick();
            }
            // no click this frame: count towards the hint
            else if (!levelMissing)
            {
                updateHint();                           // BONUS: hint after 5 seconds
            }
            break;
        }

        case GAME_OVER:
        {
            // Enter leaves the game over screen and goes back to the menu
            if (pressedKey == ENTER)
            {
                clearSave();                            // make sure a finished game cannot be continued
                gameState = MENU;
                menuSelection = 0;                      // highlight New Game again
            }
            break;
        }
    }
}

// Step 3 of the loop: draw everything
void drawGame(sf::RenderWindow& window)
{
    // ---- looks-only bookkeeping: counters, animations, messages ----
    frameCount++;
    updateAnimations();
    updateParticles();

    // a game just started (New Game or Continue): the candies rain down
    if (lastDrawnState == MENU && gameState == PLAYING && !levelMissing)
    {
        dropInWholeBoard();
    }
    // Esc in a game: the game was saved, tell the player on the menu
    if (lastDrawnState == PLAYING && gameState == MENU && !levelMissing)
    {
        savedTimer = SAVED_FRAMES;
    }
    // the game just ended: wait until the last candies have landed, then fade in
    // the panel (and throw confetti if the player won)
    if (gameState == GAME_OVER)
    {
        if (lastDrawnState != GAME_OVER)
        {
            gameOverFrames = 0;
        }
        if (!isAnimating())
        {
            gameOverFrames++;
            if (gameOverFrames == 1 && playerWon)
            {
                spawnConfetti();
            }
        }
    }
    if (gameState == MENU)
    {
        popupTimer = 0;
    }
    lastDrawnState = gameState;

    window.clear(sf::Color(40, 20, 60));   // background colour
    drawBackground(window);

    // each state draws only its own screen
    switch (gameState)
    {
        case MENU:
            drawMenu(window);
            break;

        case PLAYING:
            if (levelMissing)
            {
                drawLevelError(window);
            }
            else
            {
                drawBoard(window);
                drawHUD(window);
                drawPopup(window);
            }
            break;

        case GAME_OVER:
            drawBoard(window);          // the final board stays visible behind the panel
            drawHUD(window);
            drawGameOver(window);
            break;
    }

    drawParticles(window);              // pop dots and confetti on top of everything
    window.display();
}

int main()
{
    srand(time(0));        // so refill() gives different candies every run

    // 1. the window; anti-aliasing makes the edges of the round shapes smooth
    sf::ContextSettings settings;
    settings.antiAliasingLevel = 8;
    sf::RenderWindow window(sf::VideoMode({WINDOW_W, WINDOW_H}), "Candy Crush",
                            sf::Style::Titlebar | sf::Style::Close, sf::State::Windowed, settings);
    window.setFramerateLimit(60);

    // 2. the font for all text; without it nothing can be drawn, so stop
    if (!loadFont())
    {
        return -1;
    }

    // 3. the game loop: read the input, change the game, draw it, until the window is closed
    while (window.isOpen())
    {
        handleInput(window);
        updateGame(window);
        drawGame(window);
    }
    return 0;
}