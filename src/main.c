#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_timer.h>

#define WINDOW_HEIGHT 1024
#define WINDOW_WIDTH 1280
#define MAP_WIDTH 24
#define MAP_HEIGHT 24
#define PI 3.1415926535

#define BLACK 0xFF000000
#define WHITE 0xFFFFFFFF
#define DARK_GRAY 0xFF333333
#define RED 0xFF0000FF
#define GREEN 0xFF00FF00
#define BLUE 0xFFFF0000

typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t u8;
typedef int32_t i32;
typedef int16_t i16;
typedef float f32;
typedef double d32;

typedef struct v2_s {
  f32 x, y;
} v2;
typedef struct v2i_s {
  i32 x, y;
} v2i;

static SDL_Window *window = NULL;
static SDL_Renderer *renderer = NULL;
static SDL_Texture *texture = NULL;
static SDL_FRect screen;
static bool done = false;

// player stuff
static f32 player_speed = 0.1f;
static v2 pos = (v2){22.f, 12.f};
static v2 dirn = (v2){-1.f, 0.f};
static v2 plane = (v2){0.f, 0.66f};

static f32 time = 0;
static f32 oldTime = 0;

// clang-format off
static u32 pixels[WINDOW_WIDTH * WINDOW_HEIGHT];
u8 map[MAP_WIDTH][MAP_HEIGHT]=
{
  {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
  {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,0,0,0,0,0,2,2,2,2,2,0,0,0,0,3,0,3,0,3,0,0,0,1},
  {1,0,0,0,0,0,2,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,0,0,0,0,0,2,0,0,0,2,0,0,0,0,3,0,0,0,3,0,0,0,1},
  {1,0,0,0,0,0,2,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,0,0,0,0,0,2,2,0,2,2,0,0,0,0,3,0,3,0,3,0,0,0,1},
  {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,4,4,4,4,4,4,4,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,4,0,4,0,0,0,0,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,4,0,0,0,0,5,0,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,4,0,4,0,0,0,0,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,4,0,4,4,4,4,4,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,4,4,4,4,4,4,4,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}
};
// clang-format on

bool show_map = false;

int init();
void cleanup();
void createTexture();
void drawLevelTopDown();
void drawLevel();
void handleMovement(SDL_Event event);

int main() {

  printf("STARTING DOOM STYLE RENDERER\n");
  if (init()) {
    printf("Failed to init sdl\nExiting now...\n");
    return 1;
  }

  screen.x = 0.0f;
  screen.y = 0.0f;
  screen.w = (float)WINDOW_WIDTH;
  screen.h = (float)WINDOW_HEIGHT;

  while (!done) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      handleMovement(event);
      if (event.type == SDL_EVENT_KEY_DOWN) {
        if (event.key.key == SDLK_M) {
          show_map = !show_map;
        }
      }
      if (event.type == SDL_EVENT_QUIT) {
        done = true;
      }
    }
    SDL_SetRenderDrawColorFloat(renderer, 0.5, 0.5, 0.5,
                                SDL_ALPHA_OPAQUE_FLOAT);
    SDL_RenderClear(renderer);

    // draw stuff
    if (show_map) {
      drawLevelTopDown();
    } else {
      drawLevel();
    }

    // update screen
    SDL_RenderTexture(renderer, texture, NULL, &screen);
    SDL_RenderPresent(renderer);
  }

  cleanup();
  return 0;
}

void drawLevel() {
  SDL_memset4(pixels, BLACK, WINDOW_WIDTH * WINDOW_HEIGHT);
  for (int x = 0; x < WINDOW_WIDTH; x++) {
    f32 camX = 2 * x / (f32)WINDOW_WIDTH - 1;
    v2 rayDir = (v2){
        dirn.x + plane.x * camX,
        dirn.y + plane.y * camX,
    };

    v2i map = (v2i){(int)pos.x, (int)pos.y};
    v2 sideDist;

    v2 deltaDist = (v2){
        (rayDir.x == 0) ? 1e30 : fabsf(1 / rayDir.x),
        (rayDir.y == 0) ? 1e30 : fabsf(1 / rayDir.x),
    };
    f32 perpWallDist;

    v2i step;
    int hit = 0;
    int side;

    // if(rayDir.x < 0)
  }

  SDL_UpdateTexture(texture, NULL, pixels, WINDOW_WIDTH * 4);
}

void drawLevelTopDown() {
  u32 section_width = WINDOW_WIDTH / MAP_WIDTH;
  u32 section_height = WINDOW_HEIGHT / MAP_HEIGHT;

  u8 player_size = 20;
  v2 screen_pos = (v2){
      pos.x * section_width,
      pos.y * section_height,
  };

  for (u32 i = 0; i < WINDOW_HEIGHT * WINDOW_WIDTH; i++) {
    u32 x = (i % WINDOW_WIDTH);
    u32 y = (i / WINDOW_WIDTH);

    u32 mx = x / section_width;
    u32 my = y / section_height;

    // draw player
    if ((y - screen_pos.y >= 0 && y - screen_pos.y < player_size) &&
        (x - screen_pos.x >= 0 && x - screen_pos.x < player_size)) {
      pixels[i] = WHITE;
      continue;
    }

    u32 color = map[my][mx];
    if (color == 0) {
      pixels[i] = BLACK;
    } else if (color == 1) {
      pixels[i] = RED;
    } else if (color == 2) {
      pixels[i] = GREEN;
    } else if (color == 3) {
      pixels[i] = BLUE;
    }
  }
  SDL_UpdateTexture(texture, NULL, pixels, WINDOW_WIDTH * 4);
}

void handleMovement(SDL_Event event) {
  if (event.type != SDL_EVENT_KEY_DOWN)
    return;

  SDL_Keycode key = event.key.key;
  if (key == SDLK_W || key == SDLK_UP) {
    pos.y -= player_speed;
  } else if (key == SDLK_S || key == SDLK_DOWN) {
    pos.y += player_speed;
  } else if (key == SDLK_A || key == SDLK_LEFT) {
    pos.x -= player_speed;
  } else if (key == SDLK_D || key == SDLK_RIGHT) {
    pos.x += player_speed;
  }
}

void createTexture() {
  const u32 cells_width = 80;
  for (u32 i = 0; i < WINDOW_WIDTH * WINDOW_HEIGHT; i++) {
    u32 x = i % WINDOW_WIDTH;
    u32 y = i / WINDOW_WIDTH;

    if (((x / cells_width) % 2 == 0 && (y / cells_width) % 2 == 0) ||
        ((x / cells_width) % 2 == 1 && (y / cells_width) % 2 == 1)) {
      // dark
      pixels[i] = 0xFF72d713;
    } else {
      // light
      pixels[i] = 0xFF5BB065;
    }
  }
  SDL_UpdateTexture(texture, NULL, pixels, WINDOW_WIDTH * 4);
}

int init() {
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS)) {
    SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Failed to init SDL subsystem: %s",
                 SDL_GetError());
    return 1;
  }
  if (!SDL_CreateWindowAndRenderer("Doom", WINDOW_WIDTH, WINDOW_HEIGHT,
                                   SDL_WINDOW_BORDERLESS | SDL_WINDOW_RESIZABLE,
                                   &window, &renderer)) {
    SDL_LogError(SDL_LOG_CATEGORY_ERROR,
                 "Failed to create window/.renderer: %s", SDL_GetError());
    return 1;
  }
  SDL_SetRenderLogicalPresentation(renderer, WINDOW_WIDTH, WINDOW_HEIGHT,
                                   SDL_LOGICAL_PRESENTATION_LETTERBOX);

  SDL_memset4(pixels, DARK_GRAY, WINDOW_WIDTH * WINDOW_HEIGHT);
  texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                              SDL_TEXTUREACCESS_STREAMING, WINDOW_WIDTH,
                              WINDOW_HEIGHT);
  SDL_UpdateTexture(texture, NULL, pixels, WINDOW_WIDTH * 4);
  return 0;
}

void cleanup() {
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
}
