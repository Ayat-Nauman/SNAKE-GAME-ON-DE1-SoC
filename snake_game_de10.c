// DE10-SoC Snake Game
// Updated Game - but the snake shape is somehow changed
// need to fix it

#include <termios.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <time.h>

// PIXEL BUFFER 
#define PIXEL_BUF_BASE 0xC8000000
#define PIXEL_BUF_SPAN 0x00040000

// CHARACTER BUFFER
#define CH_BUF_BASE 0xC9000000
#define CH_BUF_SPAN 0x00000200

#define RED     0xF800
#define GREEN   0x07E0
#define BLUE    0x001F
#define WHITE   0xFFFF
#define BLACK   0x0000

// SCORE
static int score = 0;

// TERMIOS 
char ch; // for keyboard input
struct termios oldt;

// SNAKE INITIAL POSITION COORDINATES
static int snake_x = 50;
static int snake_y = 50;
char current_direction = 'a'; 

// SNAKE CUSTOM LENGTH AND WIDTH
#define SNAKE_WIDTH 3
#define SNAKE_HEAD_LENGTH 3
static int snake_body_length = 4;

// SNAKE FOOD
int food_x = 0;
int food_y = 0;
#define FOOD_SIZE 3 // 3x3 pixel food square for reliable visibility & hit detection

volatile short *pixel_buffer = NULL;
volatile char *pixel_character = NULL; 

// PLOT ONE PIXEL                                          
void plot_pixel(int x, int y, short color)
{
    if (x >= 0 && x < 320 && y >= 0 && y < 240) { 
        volatile short *pixel;
        pixel = (volatile short *)((char *)pixel_buffer +
                                   (y << 10) +
                                   (x << 1));
        *pixel = color;
    }
}

// PLOT ONE CHARACTER
void plot_character(int x, int y, char ascii_char)
{
    if (x >= 0 && x < 80 && y >= 0 && y < 60) {
        volatile char *character;
        character = (volatile char *)((char *)pixel_character +
                                      (y << 7) +
                                      (x << 0));
        *character = ascii_char;
    }
}

// PLOT STRING 
void plot_string(int x, int y, const char *str) { 
    while (*str != '\0') { 
        plot_character(x, y, *str); 
        x++;   
        str++; 
    } 
} 

// CLEAR SCREEN                                             
void clear_screen(short color)
{
    int x, y;
    for (y = 0; y < 240; y++)
    {
        for (x = 0; x < 320; x++)
        {
            plot_pixel(x, y, color);
        }
    }
}

// ENABLE RAW MODE (TERMIOS)
void enableRawMode(){ 
    struct termios newt; 
    tcgetattr(STDIN_FILENO, &oldt); 
    newt = oldt; 
    newt.c_lflag &= ~(ICANON | ECHO); 
    tcsetattr(STDIN_FILENO, TCSANOW, &newt); 
} 

// DISABLE RAW MODE (TERMIOS)
void disableRawMode(){
    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
}

// HORIZONTAL LINE
void draw_horizontal_line(int x, int y, int length, short color)
{
    int i;
    for(i = 0; i < length; i++)
    {
        plot_pixel(x + i, y, color);
    }
}

// VERTICAL LINE
void draw_vertical_line(int x, int y, int length, short color)
{
    int i;
    for(i = 0; i < length; i++)
    {
        plot_pixel(x, y+i, color);
    }
}

// FILLED SQUARE
void filled_square(int x, int y, int length, int width, short color){
    int i, j;
    for(i = 0; i < length; i++)
    {
        for(j = 0; j < width; j++){
            plot_pixel(x+i, y+j, color); // i and j values were swapped, that's why its length was increasing along the y axis
        }
    }
}

// SNAKE
void snake(int snake_x, int snake_y, int snake_body_length, short color) {
    // snake head
    filled_square(snake_x, snake_y, SNAKE_HEAD_LENGTH, SNAKE_WIDTH, RED);
    // Snake Body
    // fix - I changed it to zero because when it was a non-zero number, the shape of snake was changed 
    filled_square(snake_x + 2, snake_y, snake_body_length, SNAKE_WIDTH, color); // changed back to 2
}

// DRAW FOOD
void draw_food(short color) {
    filled_square(food_x, food_y, FOOD_SIZE, FOOD_SIZE, color);
}

// FOOD GENERATION
void food_generation() {
    int x_min = 20, x_max = 280;
    int y_min = 20, y_max = 200;

    // Erase old food before generating new
    if (food_x != 0 && food_y != 0) {
        draw_food(BLACK);
    }

    food_x = (rand() % (x_max - x_min + 1)) + x_min;
    food_y = (rand() % (y_max - y_min + 1)) + y_min;

    draw_food(GREEN);
}

// SNAKE GROWTH & EATING
void snake_growth() {
    // Area bounding-box hit check (3x3 pixel threshold)
    if (abs(snake_x - food_x) < 4 && abs(snake_y - food_y) < 4) {
        score += 1;
        snake_body_length += 4;
        food_generation(); // Generate next food location
    }
}

// UPDATE GAME STATE
void update_game_state() { 
    // Erase the snake at its old position 
    snake(snake_x, snake_y, snake_body_length, BLACK); 

    enableRawMode(); 
    int flags = fcntl(STDIN_FILENO, F_GETFL, 0); 
    fcntl(STDIN_FILENO, F_SETFL, flags | O_NONBLOCK); 
    int bytesRead = read(STDIN_FILENO, &ch, 1); 
    fcntl(STDIN_FILENO, F_SETFL, flags); 
    disableRawMode();

    if (bytesRead > 0) { 
        if (ch == 'w' || ch == 's' || ch == 'a' || ch == 'd') { 
            current_direction = ch; 
        }
    }   

    switch(current_direction) { 
        case 'w': snake_y -= 1; break; // UP 
        case 's': snake_y += 1; break; // DOWN 
        case 'a': snake_x -= 1; break; // LEFT
        case 'd': snake_x += 1; break; // RIGHT 
    } 

    // Re-draw snake and ensure food stays visible
    snake(snake_x, snake_y, snake_body_length, WHITE); 
    draw_food(GREEN);
} 

// COLLISION DETECTION
void collision_detection(){
    if (snake_x <= 10 || snake_x >= 305 || snake_y <= 10 || snake_y >= 225) {
        clear_screen(BLACK);
        plot_string(35, 28, "GAME OVER"); 
        disableRawMode(); 
        exit(0); 
    }
}

// DISPLAY SCORE
void display_score(int x, int y){
    char score_text[20]; 
    sprintf(score_text, "SCORE: %d", score); 
    plot_string(x, y, score_text);
} 

int main()
{
    int fd;
    void *virtual_base;
    void *virtual_char_base;

    srand(time(0)); 

    fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    // Map Pixel Buffer
    virtual_base = mmap(NULL, PIXEL_BUF_SPAN, PROT_READ | PROT_WRITE, MAP_SHARED, fd, PIXEL_BUF_BASE);
    if (virtual_base == MAP_FAILED) {
        perror("mmap pixel buffer");
        close(fd);
        return 1;
    }

    // Map Character Buffer
    virtual_char_base = mmap(NULL, CH_BUF_SPAN, PROT_READ | PROT_WRITE, MAP_SHARED, fd, CH_BUF_BASE);
    if (virtual_char_base == MAP_FAILED) { 
        perror("mmap character buffer");
        munmap(virtual_base, PIXEL_BUF_SPAN);
        close(fd);
        return 1;
    }

    pixel_character = (volatile char *)virtual_char_base; 
    pixel_buffer = (volatile short *)virtual_base;

    clear_screen(BLACK);
    enableRawMode();
   
    // BOUNDARY WALL
    draw_horizontal_line(10, 10, 300, RED); 
    draw_vertical_line(10, 10, 220, RED); 
    draw_horizontal_line(10, 230, 300, RED); 
    draw_vertical_line(310, 10, 220, RED); 

    // Initial food generation
    food_generation(); 
    
    while(1){
        update_game_state(); 
        display_score(2, 2); 
        snake_growth();       // Checks for collision with food and spawns next food
        collision_detection();
        usleep(40000); 
    }
    
    disableRawMode(); 
    munmap(virtual_base, PIXEL_BUF_SPAN);
    munmap(virtual_char_base, CH_BUF_SPAN);
    close(fd);

    return 0;
}
