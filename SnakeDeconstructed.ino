#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>

#define TFT_CS    10
#define TFT_RST   9
#define TFT_DC    8

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);

int switch_1 = 0;
int switch_2 = 0;
int switch_3 = 0;
int switch_4 = 0;


enum GameState { MENU, PLAYING, GAME_OVER };
enum Direction { UP, DOWN, LEFT, RIGHT };

// constants
const int SCREEN_WIDTH = 20;
const int SCREEN_HEIGHT = 14;   // technically 16, but decreased to 14 to allow room for score at the bottom
const int BLOCK_WIDTH = 8;
const int BLOCK_HEIGHT = 8;
const int BEGIN_LENGTH = 3;
const int GAME_OVER_SCREEN_LOCK = 1000;
const int START_INTERVAL = 300;
const int MIN_INTERVAL = 80;
const int SPEED_STEP = 10;
const int BLINK_INTERVAL = 500;

// declare variables
uint16_t snake_color;
uint16_t food_color;
uint16_t score_color;
int current_direction;
int previously_moved_direction;
unsigned long previous_move_time;
unsigned long screen_drawn_time;
int movement_interval;
GameState current_state;
bool is_menu_title_drawn;
bool is_game_over_drawn;
byte x_position_snake [SCREEN_WIDTH * SCREEN_HEIGHT] = {0};
byte y_position_snake [SCREEN_WIDTH * SCREEN_HEIGHT] = {0};
int x_position_food;
int y_position_food;
int current_snake_length;
unsigned long last_blink_time;
bool is_prompt_visible;


void setup() {
// code runs once
    tft.initR(INITR_BLACKTAB);
    tft.setRotation(1);
    tft.fillScreen(ST77XX_BLACK);

    // set up push button as input
    pinMode(2, INPUT);
    pinMode(3, INPUT);
    pinMode(4, INPUT);
    pinMode(5, INPUT);

    // set variables
    current_state = MENU;
    is_menu_title_drawn = false;
    is_game_over_drawn = false;

    // Seed random
    randomSeed(analogRead(0));
}

void loop() {
// loops through code infinitely

    if (current_state == MENU) {
        runMenu();
    } else if (current_state == PLAYING) {
        runGame();
    } else if (current_state == GAME_OVER) {
        runGameOver();
    }
}


void runMenu() {
    if (!is_menu_title_drawn) {
        tft.fillScreen(ST77XX_BLACK);

        // Title (size 3: each character is 18 px wide, so "SNAKE" is about 90 px)
        drawText("SNAKE", ST77XX_GREEN, 35, 25, 3);

        // Decorative snake heading toward a piece of food, on the same 8 px grid as the game
        for (int i = 0; i < 6; i++) {
            tft.fillRect(48 + i * BLOCK_WIDTH, 62, BLOCK_WIDTH, BLOCK_HEIGHT, ST77XX_GREEN);
        }
        tft.fillCircle(108, 66, 3, ST77XX_MAGENTA);

        is_prompt_visible = true;
        last_blink_time = millis();
        drawPrompt(true);
        is_menu_title_drawn = true;
    }

    // Blink the prompt without blocking
    if (millis() - last_blink_time >= BLINK_INTERVAL) {
        is_prompt_visible = !is_prompt_visible;
        drawPrompt(is_prompt_visible);
        last_blink_time = millis();
    }

    readButtons();
    if (switch_1 == HIGH || switch_2 == HIGH || switch_3 == HIGH || switch_4 == HIGH) {
        is_menu_title_drawn = false;
        while (switch_1 == HIGH || switch_2 == HIGH || switch_3 == HIGH || switch_4 == HIGH) {
            readButtons();
        }
        startGame();
        current_state = PLAYING;
    }
}


void runGameOver() {

    if (!is_game_over_drawn) {
        int final_score = current_snake_length - BEGIN_LENGTH;

        tft.fillRect(0, SCREEN_HEIGHT * BLOCK_HEIGHT + 1, SCREEN_WIDTH * BLOCK_WIDTH, 2 * BLOCK_HEIGHT, ST77XX_BLACK);
        tft.fillRect(15, 20, 130, 80, ST77XX_BLACK);
        tft.drawRect(15, 20, 130, 80, ST77XX_MAGENTA);

        drawText("GAME OVER", ST77XX_MAGENTA, 26, 28, 2);

        // Final score UI
        char score_text[16];
        snprintf(score_text, sizeof(score_text), "Score: %d", final_score);
        drawText(score_text, ST77XX_WHITE, (160 - strlen(score_text) * 6) / 2, 55, 1);

        drawText("Press UP button", ST77XX_GREEN, 32, 80, 1);
        drawText("for menu", ST77XX_GREEN, 50, 88, 1);

        is_game_over_drawn = true;
        screen_drawn_time = millis();
    }

    readButtons();
    if ((switch_1 == HIGH) && (millis() - screen_drawn_time >= GAME_OVER_SCREEN_LOCK)) {
        is_game_over_drawn = false;
        while (switch_1 == HIGH || switch_2 == HIGH || switch_3 == HIGH || switch_4 == HIGH) {
            readButtons();
        }
        current_state = MENU;
    }
}


void startGame() {

    // Set length of snake
    current_snake_length = BEGIN_LENGTH;

    // Clear screen and add line to divide playing area and score display
    tft.fillScreen(ST77XX_BLACK);
    tft.drawLine(0, SCREEN_HEIGHT * BLOCK_HEIGHT, SCREEN_WIDTH * BLOCK_WIDTH, SCREEN_HEIGHT * BLOCK_HEIGHT, ST77XX_GREEN);

    // Set up initial x and y positions of snake
    for (int i = 0; i < current_snake_length; i++) {
        x_position_snake[i] = 15 + i;
        y_position_snake[i] = 8;
    }

    // Set current direction
    current_direction = LEFT;
    previously_moved_direction = LEFT;

    // Stores the time since the last move
    previous_move_time = millis();
    movement_interval = START_INTERVAL;

    // Draw initial snake
    snake_color = ST77XX_GREEN;
    for (int i = 0; i < current_snake_length; i++) {
        tft.fillRect(x_position_snake[i] * BLOCK_WIDTH, y_position_snake[i] * BLOCK_HEIGHT, BLOCK_WIDTH, BLOCK_HEIGHT, snake_color);
    }

    // Draw initial placement of food
    food_color = ST77XX_MAGENTA;
    spawnFood();

    // Set score
    score_color = ST77XX_GREEN;
    drawScore();
}


void runGame() {
    // Read electric output of switches
    readButtons();

    // Change current_direction value if switch is pressed
    if (switch_1 == HIGH && previously_moved_direction != DOWN) {
        current_direction = UP;
    } else if (switch_2 == HIGH && previously_moved_direction != UP) {
        current_direction = DOWN;
    } else if (switch_3 == HIGH && previously_moved_direction != RIGHT) {
        current_direction = LEFT;
    } else if (switch_4 == HIGH && previously_moved_direction != LEFT) {
        current_direction = RIGHT;
    }

    // Move snake dependending on the current direction
    unsigned long current_move_time = millis();
    if (current_move_time - previous_move_time >= movement_interval) {
        moveSnake();
        previous_move_time = current_move_time;
    }
}


void moveSnake() {
    int x_change = 0;
    int y_change = 0;
    int new_x;
    int new_y;

    // Figure out change in x and y depending on the current direction
    if (current_direction == UP) {
        y_change = -1;
    } else if (current_direction == DOWN) {
        y_change = 1;
    } else if (current_direction == LEFT) {
        x_change = -1;
    } else if (current_direction == RIGHT) {
        x_change = 1;
    }

    // Calculate new x and y positions based on current direction
    new_x = x_position_snake[0] + x_change;
    new_y = y_position_snake[0] + y_change;

    // Check if snake has collided with itself
    for (int i = 0; i < current_snake_length - 1; i++) {
        if (new_x == x_position_snake[i] && new_y == y_position_snake[i]) {
            current_state = GAME_OVER;
            return;
        }
    }

    // Erase the previous position and display new position of snake head
    if ((new_x >= 0 && new_x <= SCREEN_WIDTH - 1) && (new_y >= 0 && new_y <= SCREEN_HEIGHT - 1)) {

        // Check if food is eaten
        bool is_food_eaten = (new_x == x_position_food && new_y == y_position_food);
        if (!is_food_eaten) {
            // Erase tail
            tft.fillRect(x_position_snake[current_snake_length - 1] * BLOCK_WIDTH, y_position_snake[current_snake_length - 1] * BLOCK_HEIGHT, BLOCK_WIDTH, BLOCK_HEIGHT, ST77XX_BLACK);
        } else {
            // Increase snake length
            current_snake_length++;
            movement_interval = max(MIN_INTERVAL, movement_interval - SPEED_STEP);
            drawScore();
        }

        // Shift x and y positions down so each block takes the previous block's place
        for (int i = current_snake_length - 1; i > 0; i--) {
            x_position_snake[i] = x_position_snake[i - 1];
            y_position_snake[i] = y_position_snake[i - 1];
        }

        // Draw new snake head position
        x_position_snake[0] = new_x;
        y_position_snake[0] = new_y;
        tft.fillRect(x_position_snake[0] * BLOCK_WIDTH, y_position_snake[0] * BLOCK_HEIGHT, BLOCK_WIDTH, BLOCK_HEIGHT, snake_color);

        // Draw new food if eaten previously
        if (is_food_eaten) {
            spawnFood();
        }

        // Set the previous direction to the just completed directional move
        previously_moved_direction = current_direction;
    } else {
        current_state = GAME_OVER;
    }
}


void spawnFood() {
    bool is_food_spot_available = false;

    while (!is_food_spot_available) {
        // Set food spot availability to be true and randomly select xy positions for food
        is_food_spot_available = true;
        x_position_food = random(0, SCREEN_WIDTH);
        y_position_food = random(0, SCREEN_HEIGHT);

        // Check if new food placement is in same spot as snake
        for (int i = 0; i < current_snake_length; i++) {
            if (x_position_snake[i] == x_position_food && y_position_snake[i] == y_position_food) {
                is_food_spot_available = false;
            }
        }
    }

    //tft.fillRect(x_position_food * BLOCK_WIDTH, y_position_food * BLOCK_HEIGHT, BLOCK_WIDTH, BLOCK_HEIGHT, food_color);
    tft.fillRoundRect(x_position_food * BLOCK_WIDTH, y_position_food * BLOCK_HEIGHT, BLOCK_WIDTH, BLOCK_HEIGHT, 3, food_color);
}


void drawScore() {
    tft.fillRect(0, SCREEN_HEIGHT * BLOCK_HEIGHT + 1, SCREEN_WIDTH * BLOCK_WIDTH, 2 * BLOCK_WIDTH, ST77XX_BLACK);
    drawText("Score: ", score_color, 1 * BLOCK_WIDTH, (SCREEN_HEIGHT + 1) * BLOCK_HEIGHT, 1);
    tft.print(current_snake_length - BEGIN_LENGTH);
}


void drawText(const char *text, uint16_t text_color, uint16_t x, uint16_t y, uint16_t size) {
    tft.setCursor(x, y);
    tft.setTextSize(size);
    tft.setTextColor(text_color);
    tft.setTextWrap(true);
    tft.print(text);
}


void readButtons() {
    switch_1 = digitalRead(5);
    switch_2 = digitalRead(4);
    switch_3 = digitalRead(3);
    switch_4 = digitalRead(2);
}


void drawPrompt(bool visible) {
    tft.fillRect(0, 98, 160, 12, ST77XX_BLACK);
    if (visible) {
        drawText("Press any button", ST77XX_WHITE, 32, 100, 1);
    }
}

