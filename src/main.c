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
#define toRadian(x) ((x) * 0.01745)
#define distance(x1, y1, x2, y2)                                               \
  (sqrt(((x2) - (x1)) * ((x2) - (x1)) + ((y2) - (y1)) * ((y2) - (y1))))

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
  v2 pos, offset;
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
  {1, 0, 3, 0, 2, 0, 0, 1},
  {1, 0, 3, 0, 2, 2, 0, 1},
  {1, 0, 0, 0, 0, 0, 0, 1},
  {1, 0, 0, 0, 3, 0, 0, 1},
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
  ray rx, ry;
  u32 dof = MAP_WIDTH;

  SDL_SetRenderDrawColor(state.renderer, 255, 255, 0, 255);
  for (f32 angle = -state.player.fov / 2.f; angle < state.player.fov / 2.f;
       angle++) {
    f32 aw = state.player.angle - toRadian(angle);
    if (aw >= 2.f * PI)
      aw -= 2.f * PI;
    else if (aw < 0)
      aw += 2.f * PI;

    ry = (ray){state.player.pos, (v2){0.f, 0.f}, aw};
    rx = (ray){state.player.pos, (v2){0.f, 0.f}, aw};
    // horizontal
    {
      if (ry.angle < PI)
        ry.offset.y = floorf(ry.pos.y) + 1 - ry.pos.y;
      else if (ry.angle > PI)
        ry.offset.y = floorf(ry.pos.y) - ry.pos.y;
      ry.offset.x = ry.offset.y / tanf(ry.angle);
    }
    // vertical
    {
      if (rx.angle > PI / 2.f && rx.angle <= 3.f * PI / 2.f)
        rx.offset.x = floorf(rx.pos.x) - rx.pos.x;
      else
        rx.offset.x = floorf(rx.pos.x) + 1 - rx.pos.x;
      rx.offset.y = rx.offset.x * tanf(rx.angle);

      // rx.pos.x += rx.offset.x;
      // rx.pos.y += rx.offset.y;
    }

    // horizontal
    u32 d = 0;
    while (d < dof) {
      // debug
      // printf("x: %f\n", ry.pos.x);
      // printf("y: %f\n", ry.pos.y);

      ry.pos.x += ry.offset.x;
      ry.pos.y += ry.offset.y;

      // check out of bounds
      if (ry.pos.x < 0 || ry.pos.x >= MAP_WIDTH || ry.pos.y < 0 ||
          ry.pos.y >= MAP_HEIGHT)
        break;

      // check collision
      // printf("collision check\n");
      // printf("x: %f\n", ry.pos.x);
      // printf("y: %f\n", ry.pos.y);

      // horizontal line collisions
      if ((ry.angle < PI && map[(u32)ry.pos.y][(u32)ry.pos.x] != 0) ||
          (ry.angle > PI && map[(u32)ry.pos.y - 1][(u32)ry.pos.x])) {
        break;
      }

      // ray march
      if (ry.angle < PI)
        ry.offset.y = 1;
      else if (ry.angle > PI)
        ry.offset.y = -1;
      ry.offset.x = ry.offset.y / tanf(ry.angle);
      d++;
    }

    d = 0;
    while (d < dof) {
      // vertical
      rx.pos.x += rx.offset.x;
      rx.pos.y += rx.offset.y;

      if (rx.pos.x < 0 || rx.pos.x >= MAP_WIDTH || rx.pos.y < 0 ||
          rx.pos.y >= MAP_HEIGHT)
        break;

      // check collision here
      if (rx.angle > PI / 2.f && rx.angle <= 3 * PI / 2 &&
          map[(u32)rx.pos.y][(u32)rx.pos.x - 1] != 0) {
        break;
      } else if ((rx.angle <= PI / 2.F || rx.angle > 3 * PI / 2) &&
                 map[(u32)rx.pos.y][(u32)rx.pos.x] != 0) {
        break;
      }

      // ray march
      if (rx.angle > PI / 2.f && rx.angle <= 3.f * PI / 2.f)
        rx.offset.x = -1;
      else
        rx.offset.x = 1;
      rx.offset.y = rx.offset.x * tanf(rx.angle);

      d++;
    }

    f32 d1 = fabsf(
        distance(rx.pos.x, rx.pos.y, state.player.pos.x, state.player.pos.y));
    f32 d2 = fabsf(
        distance(ry.pos.x, ry.pos.y, state.player.pos.x, state.player.pos.y));

    if (d1 < d2) {
      SDL_RenderLine(state.renderer, section_width * state.player.pos.x,
                     section_height * state.player.pos.y,
                     section_width * rx.pos.x, section_height * rx.pos.y);
    } else {
      SDL_RenderLine(state.renderer, section_width * state.player.pos.x,
                     section_height * state.player.pos.y,
                     section_width * ry.pos.x, section_height * ry.pos.y);
    }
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
  state.player.pos = (v2){3.f, 4.f};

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
