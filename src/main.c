#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_timer.h>

#define WINDOW_HEIGHT 1024
#define WINDOW_WIDTH 1280
#define MAP_WIDTH 8
#define MAP_HEIGHT 8
#define PI 3.1415926535

#define BLACK 0xFF000000
#define WHITE 0xFFFFFFFF
#define DARK_GRAY 0xFF333333
#define RED 0xFF0000FF
#define GREEN 0xFF00FF00
#define BLUE 0xFFFF0000
#define YELLOW 0xFF00FFFF

#define degrees(x) ((x) * 180.f / PI)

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
typedef struct ray_s {
  v2 pos;
  f32 angle;
} ray;

struct {
  SDL_Window *window;
  SDL_Renderer *renderer;
  SDL_Texture *texture;
  SDL_FRect screen;
  u32 pixels[WINDOW_WIDTH * WINDOW_HEIGHT];

  bool done;
  bool show_map;

  // show fps
  f32 time, old_time;

  struct {
    v2 pos, delta;
    f32 angle, fov;
  } player;
} state;

static u32 section_width, section_height;
static u8 player_size = 20;

// clang-format off
static u8 map [MAP_WIDTH][MAP_HEIGHT] = {
  {1, 1, 1, 1, 1, 1, 1, 1},
  {1, 0, 3, 0, 0, 0, 0, 1},
  {1, 0, 3, 0, 2, 2, 0, 1},
  {1, 0, 0, 0, 0, 2, 2, 1},
  {1, 0, 0, 0, 0, 0, 0, 1},
  {1, 0, 0, 0, 0, 0, 0, 1},
  {1, 0, 0, 0, 0, 0, 0, 1},
  {1, 1, 1, 1, 1, 1, 1, 1},
};
// clang-format on

int init();
void cleanup();
void createTexture();
void drawLevelTopDown();
void drawLevel();
void handleMovement(SDL_Event event);
void castRays();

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
        // if (event.key.key == SDLK_SPACE) {
        //   castRays();
        // }
      }
      if (event.type == SDL_EVENT_QUIT) {
        state.done = true;
      }
    }
    SDL_SetRenderDrawColorFloat(state.renderer, 0.5, 0.5, 0.5,
                                SDL_ALPHA_OPAQUE_FLOAT);
    SDL_RenderClear(state.renderer);

    // draw stuff
    if (state.show_map) {
      drawLevelTopDown();
    } else {
      drawLevel();
    }

    // update screen
    SDL_RenderTexture(state.renderer, state.texture, NULL, &state.screen);
    castRays();
    SDL_RenderPresent(state.renderer);
  }

  cleanup();
  return 0;
}

void drawLevel() {
  SDL_memset4(state.pixels, BLACK, WINDOW_WIDTH * WINDOW_HEIGHT);
  SDL_UpdateTexture(state.texture, NULL, state.pixels, WINDOW_WIDTH * 4);
}

void drawLevelTopDown() {
  v2 screen_pos = (v2){
      state.player.pos.x * section_width,
      state.player.pos.y * section_height,
  };

  for (u32 i = 0; i < WINDOW_HEIGHT * WINDOW_WIDTH; i++) {
    u32 x = (i % WINDOW_WIDTH);
    u32 y = (i / WINDOW_WIDTH);

    u32 mx = x / section_width;
    u32 my = y / section_height;

    u32 color = map[my][mx];
    if (color == 0 || x % section_width == 0 || y % section_height == 0) {
      state.pixels[i] = BLACK;
    } else if (color == 1) {
      state.pixels[i] = RED;
    } else if (color == 2) {
      state.pixels[i] = GREEN;
    } else if (color == 3) {
      state.pixels[i] = BLUE;
    }

    // draw player
    if ((x - screen_pos.x < player_size && x - screen_pos.x >= 0) &&
        (y - screen_pos.y < player_size && y - screen_pos.y >= 0)) {
      state.pixels[i] = WHITE;
    }
  }
  SDL_UpdateTexture(state.texture, NULL, state.pixels, WINDOW_WIDTH * 4);
}

void castRays() {
  ray r = (ray){state.player.pos, state.player.angle};
  v2 offset = (v2){0.f, 0.f};
  u32 dof = MAP_WIDTH;

  SDL_SetRenderDrawColor(state.renderer, 255, 255, 0, 255);
  for (u32 i = 0; i < 1; i++) {
    offset = (v2){0.f, 0.f};
    r.pos = state.player.pos;
    u32 d = 0;

    if (r.angle < PI)
      offset.y = floorf(r.pos.y) + 1 - r.pos.y;
    else if (r.angle > PI)
      offset.y = floorf(r.pos.y) - r.pos.y;
    offset.x = offset.y / tanf(r.angle);

    // r.pos.x += offset.x;
    // r.pos.y += offset.y;

    while (d < dof) {
      // debug
      // printf("x: %f\n", r.pos.x);
      // printf("y: %f\n", r.pos.y);

      r.pos.x += offset.x;
      r.pos.y += offset.y;

      // check out of bounds
      if (r.pos.x < 0 || r.pos.x >= MAP_WIDTH || r.pos.y < 0 ||
          r.pos.y >= MAP_HEIGHT)
        break;

      // check collision
      // printf("collision check\n");
      // printf("x: %f\n", r.pos.x);
      // printf("y: %f\n", r.pos.y);

      if ((r.angle < PI && map[(u32)r.pos.y][(u32)r.pos.x] != 0) ||
          (r.angle > PI && map[(u32)r.pos.y - 1][(u32)r.pos.x])) {
        break;
      }

      // ray march
      if (r.angle < PI)
        offset.y = 1;
      else if (r.angle > PI)
        offset.y = -1;
      offset.x = offset.y / tanf(r.angle);

      d++;
    }

    SDL_RenderLine(state.renderer, section_width * state.player.pos.x,
                   section_height * state.player.pos.y, section_width * r.pos.x,
                   section_height * r.pos.y);
  }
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
    state.player.delta.x = cos(state.player.angle) * 0.05;
    state.player.delta.y = sin(state.player.angle) * 0.05;
  }
  if (key == SDLK_D || key == SDLK_RIGHT) {
    // state.pos.x += state.player_speed;
    state.player.angle += 0.1f;
    if (state.player.angle > 2 * PI) {
      state.player.angle -= 2 * PI;
    }
    state.player.delta.x = cos(state.player.angle) * 0.05;
    state.player.delta.y = sin(state.player.angle) * 0.05;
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

  state.player.angle = 0.f;
  state.player.fov = 60.f;
  state.player.pos = (v2){1.f, 1.f};

  state.player.delta.x = cos(state.player.angle) * 0.1f;
  state.player.delta.y = sin(state.player.angle) * 0.1f;

  state.screen.x = 0.0f;
  state.screen.y = 0.0f;
  state.screen.w = (float)WINDOW_WIDTH;
  state.screen.h = (float)WINDOW_HEIGHT;

  section_width = WINDOW_WIDTH / MAP_WIDTH;
  section_height = WINDOW_HEIGHT / MAP_HEIGHT;

  return 0;
}

void cleanup() {
  SDL_DestroyRenderer(state.renderer);
  SDL_DestroyWindow(state.window);
  SDL_Quit();
}
