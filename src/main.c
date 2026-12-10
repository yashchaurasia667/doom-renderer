#include <math.h>
#include <stdbool.h>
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

#define DISABLE_FISHEYE false
#define PI 3.1415926535
#define PLAYER_RADIUS 10
#define POV 60

#define BLACK 0xFF000000
#define WHITE 0xFFFFFFFF
#define RED 0xFF0000FF
#define GREEN 0xFF00FF00
#define BLUE 0xFFFF0000
#define YELLOW 0xFF00FFFF
#define DARK_GRAY 0xFF333333

#define degrees(x) ((x) * 180.f / PI)
#define toRadian(x) ((x) * 0.01745)

#define distance(p, q)                                                         \
  (fabs((sqrt(((q.x) - (p.x)) * ((q.x) - (p.x)) +                              \
              ((q.y) - (p.y)) * ((q.y) - (p.y))))))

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
  v2 pos, offset, wall_coords;
  bool darken;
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
  // f32 time, old_time;

  struct {
    v2 pos, delta;
    f32 angle, fov;
  } player;
} state;

static u32 section_width, section_height;
static u32 colors[] = {BLACK, RED, GREEN, BLUE};

// clang-format off
static u8 map [MAP_WIDTH][MAP_HEIGHT] = {
  {1, 1, 1, 1, 1, 1, 1, 1},
  {1, 0, 2, 0, 2, 0, 0, 1},
  {1, 0, 3, 0, 2, 2, 0, 1},
  {1, 0, 0, 0, 0, 0, 0, 1},
  {1, 0, 3, 0, 0, 2, 0, 1},
  {1, 3, 0, 0, 0, 2, 0, 1},
  {1, 0, 0, 0, 0, 2, 0, 1},
  {1, 1, 1, 1, 1, 1, 1, 1},
};
// clang-format on

int init();
void cleanup();
void handleMovement(SDL_Event event);
ray castRay(f32 angle);

void drawLevelTopDown();
void drawLevel();
void drawRays2D();

static inline f32 fixAngle(f32 angle) {
  angle = fmodf(angle, 2.f * PI);
  if (angle < 0)
    angle += 2.f * PI;
  return angle;
}
static inline u32 shade(u32 color, f32 factor) {
  u8 a = (color >> 24) & 0xFF;
  u8 b = (color >> 16) & 0xFF;
  u8 g = (color >> 8) & 0xFF;
  u8 r = color & 0xFF;
  r = (u8)(r * factor);
  g = (u8)(g * factor);
  b = (u8)(b * factor);
  return (a << 24) | (b << 16) | (g << 8) | r;
}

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
        } else if (event.key.key == SDLK_Q) {
          state.done = true;
        }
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
    if (state.show_map) {
      drawRays2D();
    }
    SDL_RenderPresent(state.renderer);
  }

  cleanup();
  return 0;
}

void drawLevel() {
  SDL_memset4(state.pixels, BLACK, WINDOW_WIDTH * WINDOW_HEIGHT);
  f32 angle_step = state.player.fov / WINDOW_WIDTH;
  for (u32 col = 0; col < WINDOW_WIDTH; col++) {
    f32 ray_angle = fixAngle(state.player.angle - state.player.fov * 0.5f +
                             col * angle_step);
    ray r = castRay(ray_angle);
    f32 dist = distance(r.pos, state.player.pos);
    f32 perp_dist = dist * cosf(ray_angle - state.player.angle);

    f32 wall_height = WINDOW_HEIGHT / perp_dist;
    if (!DISABLE_FISHEYE) {
      wall_height = WINDOW_HEIGHT / dist;
    }

    i32 draw_start = (WINDOW_HEIGHT / 2) - (wall_height / 2);
    i32 draw_end = (WINDOW_HEIGHT / 2) + (wall_height / 2);

    if (draw_start < 0)
      draw_start = 0;
    if (draw_end >= WINDOW_HEIGHT)
      draw_end = WINDOW_HEIGHT - 1;

    // draw walls
    u32 wall_color = colors[map[(u32)r.wall_coords.y][(u32)r.wall_coords.x]];
    for (i32 row = draw_start; row <= draw_end; row++) {
      state.pixels[row * WINDOW_WIDTH + col] =
          r.darken ? shade(wall_color, 0.7f) : wall_color;
    }
  }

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

    state.pixels[i] = colors[map[my][mx]];
    if (x % section_width == 0 || y % section_height == 0) {
      state.pixels[i] = BLACK;
    }

    // draw player
    if ((x - screen_pos.x < PLAYER_RADIUS * 2 && x - screen_pos.x >= 0) &&
        (y - screen_pos.y < PLAYER_RADIUS * 2 && y - screen_pos.y >= 0)) {
      state.pixels[i] = WHITE;
    }
  }
  SDL_UpdateTexture(state.texture, NULL, state.pixels, WINDOW_WIDTH * 4);
}

void drawRays2D() {
  SDL_SetRenderDrawColor(state.renderer, 255, 255, 0, 255);

  f32 half_angle = state.player.fov / 2.f;
  for (f32 angle = -half_angle; angle <= half_angle; angle += 0.01745) {
    f32 angle_wrapped = state.player.angle - angle;
    if (angle_wrapped < 0)
      angle_wrapped += 2 * PI;
    else if (angle_wrapped >= 2 * PI)
      angle_wrapped -= 2 * PI;

    v2 wall_coords = castRay(angle_wrapped).pos;

    SDL_RenderLine(
        state.renderer, section_width * state.player.pos.x + PLAYER_RADIUS,
        section_height * state.player.pos.y + PLAYER_RADIUS,
        section_width * wall_coords.x, section_height * wall_coords.y);
  }
}

ray castRay(f32 angle) {
  ray rx =
      (ray){state.player.pos, (v2){0.f, 0.f}, (v2){0.f, 0.f}, false, angle};
  ray ry =
      (ray){state.player.pos, (v2){0.f, 0.f}, (v2){0.f, 0.f}, false, angle};
  u32 dof = MAP_WIDTH;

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
  }

  // horizontal
  u32 d = 0;
  while (d < dof) {
    ry.pos.x += ry.offset.x;
    ry.pos.y += ry.offset.y;

    // check out of bounds
    if (ry.pos.x < 0 || ry.pos.x >= MAP_WIDTH || ry.pos.y < 0 ||
        ry.pos.y >= MAP_HEIGHT)
      break;

    // check collisions
    if (ry.angle < PI && map[(u32)ry.pos.y][(u32)ry.pos.x] != 0) {
      ry.wall_coords = (v2){ry.pos.x, ry.pos.y};
      break;
    } else if (ry.angle > PI && map[(u32)ry.pos.y - 1][(u32)ry.pos.x]) {
      ry.wall_coords = (v2){ry.pos.x, ry.pos.y - 1};
      ry.darken = true;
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

  // vertical
  d = 0;
  while (d < dof) {
    rx.pos.x += rx.offset.x;
    rx.pos.y += rx.offset.y;

    if (rx.pos.x < 0 || rx.pos.x >= MAP_WIDTH || rx.pos.y < 0 ||
        rx.pos.y >= MAP_HEIGHT)
      break;

    // check collision here
    if (rx.angle > PI / 2.f && rx.angle <= 3 * PI / 2 &&
        map[(u32)rx.pos.y][(u32)rx.pos.x - 1] != 0) {
      rx.wall_coords = (v2){rx.pos.x - 1, rx.pos.y};
      rx.darken = true;
      break;
    } else if ((rx.angle <= PI / 2.F || rx.angle > 3 * PI / 2) &&
               map[(u32)rx.pos.y][(u32)rx.pos.x] != 0) {
      rx.wall_coords = (v2){rx.pos.x, rx.pos.y};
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

  f32 d1 = distance(rx.pos, state.player.pos);
  f32 d2 = distance(ry.pos, state.player.pos);

  return d1 < d2 ? rx : ry;
}

void handleMovement(SDL_Event event) {
  if (event.type != SDL_EVENT_KEY_DOWN)
    return;

  SDL_Keycode key = event.key.key;
  if (key == SDLK_W || key == SDLK_UP) {
    if (distance(castRay(state.player.angle).pos, state.player.pos) > 0.1) {
      state.player.pos.x += state.player.delta.x;
      state.player.pos.y += state.player.delta.y;
    }
  }
  if (key == SDLK_S || key == SDLK_DOWN) {
    f32 angle = fixAngle(state.player.angle + PI);
    if (distance(castRay(angle).pos, state.player.pos) > 0.1) {
      state.player.pos.x -= state.player.delta.x;
      state.player.pos.y -= state.player.delta.y;
    }
  }
  if (key == SDLK_A || key == SDLK_LEFT) {
    state.player.angle -= 0.1f;
    if (state.player.angle < 0) {
      state.player.angle += 2 * PI;
    }
    state.player.delta.x = cos(state.player.angle) * 0.05;
    state.player.delta.y = sin(state.player.angle) * 0.05;
  }
  if (key == SDLK_D || key == SDLK_RIGHT) {
    state.player.angle += 0.1f;
    if (state.player.angle > 2 * PI) {
      state.player.angle -= 2 * PI;
    }
    state.player.delta.x = cos(state.player.angle) * 0.05;
    state.player.delta.y = sin(state.player.angle) * 0.05;
  }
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
  state.player.fov = toRadian(POV);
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
