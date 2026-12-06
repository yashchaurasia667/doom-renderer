#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_mouse.h>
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

struct {
  SDL_Window *window;
  SDL_Renderer *renderer;
  SDL_Texture *texture;
  SDL_FRect screen;
  u32 pixels[WINDOW_WIDTH * WINDOW_HEIGHT];

  bool done;
  bool show_map;

  f32 time, old_time;

  struct {
    v2 pos, delta, direction, plane;
    f32 angle;
  } player;
} state;

// clang-format off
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

  while (!state.done) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      handleMovement(event);
      if (event.type == SDL_EVENT_KEY_DOWN) {
        if (event.key.key == SDLK_M) {
          state.show_map = !state.show_map;
        }
      }
      if (event.type == SDL_EVENT_QUIT) {
        state.done = true;
      }
    }
    SDL_SetRenderDrawColorFloat(state.renderer, 0.5, 0.5, 0.5,
                                SDL_ALPHA_OPAQUE_FLOAT);
    SDL_RenderClear(state.renderer);

    printf("%f, %f\n", state.player.delta.x, state.player.delta.y);

    // draw stuff
    if (state.show_map) {
      drawLevelTopDown();
    } else {
      drawLevel();
    }

    // update screen
    SDL_RenderTexture(state.renderer, state.texture, NULL, &state.screen);
    SDL_RenderPresent(state.renderer);
  }

  cleanup();
  return 0;
}

void drawLevel() {
  SDL_memset4(state.pixels, BLACK, WINDOW_WIDTH * WINDOW_HEIGHT);
  for (int x = 0; x < WINDOW_WIDTH; x++) {
    f32 camX = 2 * x / (f32)WINDOW_WIDTH - 1;
    v2 rayDir = (v2){
        state.player.direction.x + state.player.plane.x * camX,
        state.player.direction.y + state.player.plane.y * camX,
    };

    v2i map = (v2i){(int)state.player.pos.x, (int)state.player.pos.y};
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

  SDL_UpdateTexture(state.texture, NULL, state.pixels, WINDOW_WIDTH * 4);
}

void drawLevelTopDown() {
  u32 section_width = WINDOW_WIDTH / MAP_WIDTH;
  u32 section_height = WINDOW_HEIGHT / MAP_HEIGHT;

  u8 player_size = 20;
  // v2 screen_pos = (v2){
  //     state.player.pos.x * section_width,
  //     state.player.pos.y * section_height,
  // };

  for (u32 i = 0; i < WINDOW_HEIGHT * WINDOW_WIDTH; i++) {
    u32 x = (i % WINDOW_WIDTH);
    u32 y = (i / WINDOW_WIDTH);

    u32 mx = x / section_width;
    u32 my = y / section_height;

    // draw player
    if ((y - state.player.pos.y >= 0 && y - state.player.pos.y < player_size) &&
        (x - state.player.pos.x >= 0 && x - state.player.pos.x < player_size)) {
      state.pixels[i] = WHITE;
      continue;
    }

    u32 color = map[my][mx];
    if (color == 0) {
      state.pixels[i] = BLACK;
    } else if (color == 1) {
      state.pixels[i] = RED;
    } else if (color == 2) {
      state.pixels[i] = GREEN;
    } else if (color == 3) {
      state.pixels[i] = BLUE;
    }
  }
  SDL_UpdateTexture(state.texture, NULL, state.pixels, WINDOW_WIDTH * 4);
}

void handleMovement(SDL_Event event) {
  if (event.type != SDL_EVENT_KEY_DOWN)
    return;

  SDL_Keycode key = event.key.key;
  if (key == SDLK_W || key == SDLK_UP) {
    // state.player.pos.y -= state.player.player_speed;
    state.player.pos.x += state.player.delta.x;
    state.player.pos.y += state.player.delta.y;
  }
  if (key == SDLK_S || key == SDLK_DOWN) {
    // state.player.pos.y += state.player.player_speed;
    state.player.pos.x -= state.player.delta.x;
    state.player.pos.y -= state.player.delta.y;
  }
  if (key == SDLK_A || key == SDLK_LEFT) {
    // state.pos.x -= state.player_speed;
    state.player.angle -= 0.1f;
    if (state.player.angle < 0) {
      state.player.angle += 2 * PI;
    }
    state.player.delta.x = cos(state.player.angle) * 5;
    state.player.delta.y = sin(state.player.angle) * 5;
  }
  if (key == SDLK_D || key == SDLK_RIGHT) {
    // state.pos.x += state.player_speed;
    state.player.angle += 0.1f;
    if (state.player.angle > 2 * PI) {
      state.player.angle -= 2 * PI;
    }
    state.player.delta.x = cos(state.player.angle) * 5;
    state.player.delta.y = sin(state.player.angle) * 5;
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
      state.pixels[i] = 0xFF72d713;
    } else {
      // light
      state.pixels[i] = 0xFF5BB065;
    }
  }
  SDL_UpdateTexture(state.texture, NULL, state.pixels, WINDOW_WIDTH * 4);
}

int init() {
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS)) {
    SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Failed to init SDL subsystem: %s",
                 SDL_GetError());
    return 1;
  }
  if (!SDL_CreateWindowAndRenderer("Doom", WINDOW_WIDTH, WINDOW_HEIGHT,
                                   SDL_WINDOW_BORDERLESS | SDL_WINDOW_RESIZABLE,
                                   &state.window, &state.renderer)) {
    SDL_LogError(SDL_LOG_CATEGORY_ERROR,
                 "Failed to create window/.renderer: %s", SDL_GetError());
    return 1;
  }
  SDL_SetRenderLogicalPresentation(state.renderer, WINDOW_WIDTH, WINDOW_HEIGHT,
                                   SDL_LOGICAL_PRESENTATION_LETTERBOX);

  SDL_memset4(state.pixels, DARK_GRAY, WINDOW_WIDTH * WINDOW_HEIGHT);
  state.texture = SDL_CreateTexture(state.renderer, SDL_PIXELFORMAT_RGBA32,
                                    SDL_TEXTUREACCESS_STREAMING, WINDOW_WIDTH,
                                    WINDOW_HEIGHT);
  SDL_UpdateTexture(state.texture, NULL, state.pixels, WINDOW_WIDTH * 4);

  state.player.pos = (v2){500.f, 500.f};
  state.player.delta.x = cos(state.player.angle);
  state.player.delta.y = sin(state.player.angle);

  state.screen.x = 0.0f;
  state.screen.y = 0.0f;
  state.screen.w = (float)WINDOW_WIDTH;
  state.screen.h = (float)WINDOW_HEIGHT;

  return 0;
}

void cleanup() {
  SDL_DestroyRenderer(state.renderer);
  SDL_DestroyWindow(state.window);
  SDL_Quit();
}
