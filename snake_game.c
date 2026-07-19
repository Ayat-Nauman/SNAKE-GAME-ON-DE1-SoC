// This is the code I ran on DE1-SoC last time, in which three functions were not working
#include <termios.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <time.h> 

#define PIXEL_BUF_BASE 0xC8000000
#define PIXEL_BUF_SPAN 0x00040000

#define RED     0xF800
#define GREEN   0x07E0
#define BLUE    0x001F
#define WHITE   0xFFFF
#define BLACK   0x0000

//TERMIOS 
char ch; //for keyboard input
struct termios oldt;

// SNAKE INITIAL POSITION CO-ORDINATES
static int snake_x  = 50;
static int  snake_y = 50;
char current_direction = 'a'; 

//SNAKE CUSTOM LENGTH AND WIDTH
#define SNAKE_WIDTH  3
#define SNAKE_HEAD_LENGTH  3
static int snake_body_length = 4;

//SNAKE FOOD
unsigned int food_x = 0;
unsigned int food_y = 0;
#define FOOD_SIZE_LENGTH 3
#define FOOD_SIZE_WIDTH 3


// DISTANCE OF FOOD AND SNAKE
#define SAFE_DISTANCE_X (snake_x + snake_body_length) // Minimum pixels away from the snake 
#define SAFE_DISTANCE_Y (snake_y + snake_body_length)
volatile short *pixel_buffer = NULL;

void enableRawMode(){ 
struct termios newt; 
tcgetattr(STDIN_FILENO, &oldt); // Save original settings 
newt = oldt; 
newt.c_lflag &= ~(ICANON | ECHO); // Disable buffering and echo 
tcsetattr(STDIN_FILENO, TCSANOW, &newt); // Apply 
} 

void disableRawMode(){
	
	tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
}

//Plot one pixel                                           
void plot_pixel(int x, int y, short color)
{
// FIX: Hardware safety guard to prevent Segmentation Faults at the edges 

if (x >= 0 && x < 320 && y >= 0 && y < 240) { 
    volatile short *pixel;
    pixel = (volatile short *)((char *)pixel_buffer +
                               (y << 10) +
                               (x << 1));

    *pixel = color;
}
}
// Clear Screen                                               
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


void draw_horizontal_line(int x, int y, int length, short color)
{
    int i;

    for(i = 0; i < length; i++)
    {
        plot_pixel(x + i, y, color);
    }
}

void draw_vertical_line(int x, int y, int length, short color)
{
    int i;

    for(i = 0; i < length; i++)
    {
        plot_pixel(x, y+i, color);
    }
}

void square(int x, int y, int length, short color){
        draw_horizontal_line(x , y, length, color);
        draw_vertical_line    (x , y, length, color);
        draw_horizontal_line(x , y+length, length, color);
        draw_vertical_line     (x+length, y, length, color);
}

void filled_square(int x, int y, int length, int width, short color){
	int i,j;

    for(i = 0; i < length; i++)
    {
        	for(j = 0; j < width; j++){
		plot_pixel(x+j, y+i, color);
	}
    }

}

//SNAKE
void snake(int snake_x, int snake_y, int snake_body_length, short color) {
	//snake head
	filled_square(snake_x, snake_y, SNAKE_HEAD_LENGTH, SNAKE_WIDTH, color);
	// Snake Body
	filled_square(snake_x+5, snake_y, snake_body_length, SNAKE_WIDTH, color);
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
// Keep moving in the last active direction if no new key is pressed 
if (bytesRead > 0) { 
if (ch == 'w' || ch == 's' || ch == 'a' || ch == 'd') { 
current_direction = ch; 
}
}   
switch(current_direction) { 
case 'w': snake_y -= 1; 
break; // UP 
case 's': 
snake_y += 1; 
break; // DOWN 
case 'a': snake_x -= 1; 
break; // LEFT
case 'd': snake_x += 1;
break; // RIGHT 
} // Draw the snake at its new position 
snake(snake_x, snake_y, snake_body_length, WHITE); 
} 
//COLLISION DETECTION
void collision_detection(){
	if (snake_x <= 10 || snake_x >= 310 || snake_y <= 10 || snake_y >= 230 ) {
		clear_screen(BLACK);
		// Clean up terminal settings before exiting 
disableRawMode(); 
exit(0); 
		// quit screen function can be made and called
	}
}

//FOOD GENERATION
void food_generation() {
	
unsigned int x_min_val = 15; 
unsigned int x_max_val = 290; 
unsigned int y_min_val = 15; 
unsigned int y_max_val = 210; 
int is_valid = 0; 
while(!is_valid) {
// Formula: rand() % (max - min + 1) + min 
unsigned rand_x = rand() % (x_max_val - x_min_val + 1) + x_min_val; 
unsigned rand_y = rand() % (y_max_val - y_min_val + 1) + y_min_val;
if(rand_x > SAFE_DISTANCE_X && rand_y > SAFE_DISTANCE_Y ) {
		food_x = rand_x ;
		food_y = rand_y;
		is_valid = 1;
}
}
filled_square(food_x,food_y, FOOD_SIZE_LENGTH, FOOD_SIZE_WIDTH, GREEN);
	}

//SNAKE GROWTH
void snake_growth() {
if (snake_x == food_x && snake_y == food_y){
		food_generation();
		snake_body_length += 5;
	}
}

int main()
{
    int fd;
    void *virtual_base;
    srand(time(0)); 

    fd = open("/dev/mem", O_RDWR | O_SYNC);

    if (fd < 0)
    {
        perror("open");
        return 1;
    }

    virtual_base = mmap(NULL,
                        PIXEL_BUF_SPAN,
                        PROT_READ | PROT_WRITE,
                        MAP_SHARED,
                        fd,
                        PIXEL_BUF_BASE);

    if (virtual_base == MAP_FAILED)
    {
        perror("mmap");
        close(fd);
        return 1;
    }

   pixel_buffer = (volatile short *)virtual_base;
   clear_screen(BLACK);
   enableRawMode();
   
    //BOUNDARY WALL
    draw_horizontal_line(10, 10, 300, RED); 
    draw_vertical_line (10, 10, 220, RED); 
    draw_horizontal_line(10, 230, 300, RED); 
    draw_vertical_line (310, 10, 220, RED); 

   // Initial food generation
    food_generation(); 
   while(1){
	update_game_state(); // Moves the coordinates continuously 
	collision_detection();
	snake_growth();
usleep(30000); 
    }
	
    disableRawMode(); 
    munmap(virtual_base, PIXEL_BUF_SPAN);
    close(fd);

    return 0;
}
