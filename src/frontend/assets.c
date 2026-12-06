#include "assets.h"

#include "assets_data.h"

#include <math.h>
#include <stdlib.h>

typedef struct {
  const unsigned char *data;
  int size;
  int tile;
  int columns;
} SheetInfo;

// clang-format off
#define SHEET(name, tile, columns) {name, (int)sizeof(name), tile, columns}
// clang-format on

static const SheetInfo SHEETS[SHEET_COUNT] = {
    [SHEET_TILES] = SHEET(ASSET_TILES_PNG, 18, 20),
    [SHEET_CHARACTERS] = SHEET(ASSET_CHARACTERS_PNG, 24, 9),
    [SHEET_BACKGROUNDS] = SHEET(ASSET_BACKGROUNDS_PNG, 24, 8),
    [SHEET_FARM] = SHEET(ASSET_FARM_PNG, 18, 16),
    [SHEET_FOOD] = SHEET(ASSET_FOOD_PNG, 18, 16),
    [SHEET_INDUSTRIAL] = SHEET(ASSET_INDUSTRIAL_PNG, 18, 16),
    [SHEET_BLOCKS_STONE] = SHEET(ASSET_BLOCKS_STONE_PNG, 18, 9),
    [SHEET_BLOCKS_SAND] = SHEET(ASSET_BLOCKS_SAND_PNG, 18, 9),
    [SHEET_BLOCKS_ROCK] = SHEET(ASSET_BLOCKS_ROCK_PNG, 18, 9),
    [SHEET_BLOCKS_MARBLE] = SHEET(ASSET_BLOCKS_MARBLE_PNG, 18, 9),
    [SHEET_PROMPTS] = SHEET(ASSET_PROMPTS_PNG, 16, 34),
    [SHEET_PROMPTS_DARK] = SHEET(ASSET_PROMPTS_DARK_PNG, 16, 34),
    [SHEET_CHARACTERS_RED] = SHEET(ASSET_CHARACTERS_PNG, 24, 9),
    [SHEET_EMOTES] = SHEET(ASSET_EMOTES_PNG, 16, 10),
};

/* Makes the characters' clearly blue pixels red-orange for
   SHEET_CHARACTERS_RED, keeping greys and outlines; other sheets are left
   alone. */
static void recolour(Image *image, Sheet sheet) {
  if (sheet != SHEET_CHARACTERS_RED) {
    return;
  }
  ImageFormat(image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
  Color *pixels = image->data;
  for (int i = 0; i < image->width * image->height; i++) {
    Color c = pixels[i];
    if (c.a != 0 && c.b > c.r + 40) {
      pixels[i] = (Color){c.b, (unsigned char)(c.g * 55 / 100),
                          (unsigned char)(c.r * 80 / 100), c.a};
    }
  }
}

typedef struct {
  const unsigned char *data;
  int size;
} Embedded;

// clang-format off
#define EMBED(name) {name, (int)sizeof(name)}
// clang-format on

static const Embedded UI_FILES[UI_COUNT] = {
    [UI_PANEL] = EMBED(ASSET_PANEL_BROWN_PNG),
    [UI_PANEL_INSET] = EMBED(ASSET_PANELINSET_BEIGE_PNG),
    [UI_BUTTON] = EMBED(ASSET_BUTTONLONG_BEIGE_PNG),
    [UI_BUTTON_PRESSED] = EMBED(ASSET_BUTTONLONG_BEIGE_PRESSED_PNG),
    [UI_BUTTON_DARK] = EMBED(ASSET_BUTTONLONG_BROWN_PNG),
    [UI_BUTTON_DARK_PRESSED] = EMBED(ASSET_BUTTONLONG_BROWN_PRESSED_PNG),
    [UI_SQUARE] = EMBED(ASSET_BUTTONSQUARE_BEIGE_PNG),
    [UI_SQUARE_DARK] = EMBED(ASSET_BUTTONSQUARE_BROWN_PNG),
    [UI_ARROW_RIGHT] = EMBED(ASSET_ARROWBEIGE_RIGHT_PNG),
    [UI_ARROW_LEFT] = EMBED(ASSET_ARROWBEIGE_LEFT_PNG),
    [UI_CHECK] = EMBED(ASSET_ICONCHECK_BRONZE_PNG),
    [UI_CROSS] = EMBED(ASSET_ICONCROSS_BROWN_PNG),
    [UI_CURSOR] = EMBED(ASSET_CURSORHAND_BEIGE_PNG),
    [UI_BAR_BACK_LEFT] = EMBED(ASSET_BARBACK_HORIZONTALLEFT_PNG),
    [UI_BAR_BACK_MID] = EMBED(ASSET_BARBACK_HORIZONTALMID_PNG),
    [UI_BAR_BACK_RIGHT] = EMBED(ASSET_BARBACK_HORIZONTALRIGHT_PNG),
    [UI_BAR_LEFT] = EMBED(ASSET_BARYELLOW_HORIZONTALLEFT_PNG),
    [UI_BAR_MID] = EMBED(ASSET_BARYELLOW_HORIZONTALMID_PNG),
    [UI_BAR_RIGHT] = EMBED(ASSET_BARYELLOW_HORIZONTALRIGHT_PNG),
};

/* ---- Sound effects, made from simple waveforms so no audio files are
   needed. ---- */

enum { SAMPLE_RATE = 22050 };

/* SAMPLE_RATE as a float, since clang warns about float-enum arithmetic. */
static const float SAMPLE_RATE_F = (float)SAMPLE_RATE;

typedef enum { WAVE_SQUARE, WAVE_TRIANGLE, WAVE_NOISE } Waveform;

typedef struct {
  float start;
  float length;
  float from_hz;
  float to_hz;
  Waveform wave;
  float volume;
} Tone;

static float oscillate(Waveform wave, float phase) {
  switch (wave) {
  case WAVE_SQUARE:
    return phase < 0.5f ? 0.6f : -0.6f;
  case WAVE_TRIANGLE:
    return phase < 0.5f ? 4.0f * phase - 1.0f : 3.0f - 4.0f * phase;
  case WAVE_NOISE:
  default:
    return (float)rand() / (float)RAND_MAX * 2.0f - 1.0f;
  }
}

static Sound make_sound(const Tone *tones, int count) {
  float total = 0;
  for (int i = 0; i < count; i++) {
    float end = tones[i].start + tones[i].length;
    if (end > total) {
      total = end;
    }
  }

  unsigned frames = (unsigned)(total * SAMPLE_RATE_F) + 1;
  short *samples = calloc(frames, sizeof(short));
  if (samples == NULL) {
    return (Sound){0};
  }

  for (int i = 0; i < count; i++) {
    const Tone *t = &tones[i];
    int first = (int)(t->start * SAMPLE_RATE_F);
    int len = (int)(t->length * SAMPLE_RATE_F);
    float phase = 0;

    for (int s = 0; s < len && first + s < (int)frames; s++) {
      float k = (float)s / (float)len;
      float hz = t->from_hz + (t->to_hz - t->from_hz) * k;
      phase += hz / SAMPLE_RATE_F;
      phase -= floorf(phase);

      /* Short attack, then a straight fade out. */
      float attack = (float)s / (0.004f * SAMPLE_RATE_F);
      float envelope = (attack < 1.0f ? attack : 1.0f) * (1.0f - k);
      float value = oscillate(t->wave, phase) * envelope * t->volume;

      int mixed = samples[first + s] + (int)(value * 12000.0f);
      if (mixed > 32767) {
        mixed = 32767;
      } else if (mixed < -32768) {
        mixed = -32768;
      }
      samples[first + s] = (short)mixed;
    }
  }

  Wave wave = {
      .frameCount = frames,
      .sampleRate = SAMPLE_RATE,
      .sampleSize = 16,
      .channels = 1,
      .data = samples,
  };
  Sound sound = LoadSoundFromWave(wave);
  free(samples);
  return sound;
}

/* A sound effect from an embedded .ogg file. */
static Sound load_ogg(const unsigned char *data, int size) {
  Wave wave = LoadWaveFromMemory(".ogg", data, size);
  Sound sound = LoadSoundFromWave(wave);
  UnloadWave(wave);
  return sound;
}

#define OGG(name) load_ogg(name, (int)sizeof(name))

#define TONES(...)                                                             \
  make_sound((const Tone[]){__VA_ARGS__},                                      \
             (int)(sizeof((const Tone[]){__VA_ARGS__}) / sizeof(Tone)))

static void make_sounds(Assets *a) {
  for (int i = 0; i < SFX_COUNT; i++) {
    a->gain[i] = 1.0f;
  }

  /* Retro blips, made here: nothing in the sound packs fits these. */
  a->sounds[SFX_JUMP] = TONES({0, 0.14f, 280, 620, WAVE_SQUARE, 0.5f});
  a->sounds[SFX_COIN] = TONES({0, 0.05f, 988, 988, WAVE_SQUARE, 0.45f},
                              {0.05f, 0.16f, 1319, 1319, WAVE_SQUARE, 0.45f});
  a->sounds[SFX_DIE] = TONES({0, 0.12f, 660, 520, WAVE_SQUARE, 0.5f},
                             {0.12f, 0.12f, 520, 400, WAVE_SQUARE, 0.5f},
                             {0.24f, 0.45f, 400, 90, WAVE_SQUARE, 0.5f});
  a->sounds[SFX_SPLASH] = TONES({0, 0.25f, 0, 0, WAVE_NOISE, 0.4f},
                                {0, 0.15f, 300, 120, WAVE_TRIANGLE, 0.5f});
  a->sounds[SFX_TURRET_WARN] = TONES({0, 0.4f, 300, 900, WAVE_TRIANGLE, 0.35f});
  a->sounds[SFX_SHOOT] = TONES({0, 0.07f, 0, 0, WAVE_NOISE, 0.5f},
                               {0, 0.12f, 240, 90, WAVE_SQUARE, 0.45f});
  a->gain[SFX_JUMP] = 0.7f;
  a->gain[SFX_COIN] = 0.7f;
  a->sounds[SFX_CACKLE] = TONES({0, 0.08f, 420, 520, WAVE_SQUARE, 0.35f},
                                {0.1f, 0.08f, 380, 480, WAVE_SQUARE, 0.35f},
                                {0.2f, 0.14f, 340, 260, WAVE_SQUARE, 0.35f});
  a->sounds[SFX_FLAME] = TONES({0, 0.45f, 0, 0, WAVE_NOISE, 0.35f},
                               {0, 0.2f, 120, 60, WAVE_TRIANGLE, 0.4f});
  a->sounds[SFX_CRACK] = TONES({0, 0.05f, 0, 0, WAVE_NOISE, 0.4f},
                               {0.06f, 0.05f, 0, 0, WAVE_NOISE, 0.3f},
                               {0, 0.12f, 1400, 700, WAVE_TRIANGLE, 0.3f});
  a->gain[SFX_TURRET_WARN] = 0.6f;
  a->gain[SFX_FLAME] = 0.5f;
  a->gain[SFX_CACKLE] = 0.7f;
  a->gain[SFX_SHOOT] = 0.8f;

  /* From the Kenney sound packs in assets/sounds. */
  a->sounds[SFX_LAND] = OGG(ASSET_FOOTSTEP02_OGG);
  a->sounds[SFX_GEM] = OGG(ASSET_GLASS_001_OGG);
  a->sounds[SFX_HEART] = OGG(ASSET_MAXIMIZE_004_OGG);
  a->sounds[SFX_KEY] = OGG(ASSET_GLASS_003_OGG);
  a->sounds[SFX_UNLOCK] = OGG(ASSET_METALLATCH_OGG);
  a->sounds[SFX_BOX] = OGG(ASSET_CHOP_OGG);
  a->sounds[SFX_STOMP] = OGG(ASSET_SLIME_000_OGG);
  a->sounds[SFX_HURT] = OGG(ASSET_ERROR_007_OGG);
  a->sounds[SFX_SPRING] = OGG(ASSET_MAXIMIZE_006_OGG);
  a->sounds[SFX_CHECKPOINT] = OGG(ASSET_CONFIRMATION_003_OGG);
  a->sounds[SFX_WIN] = OGG(ASSET_CONFIRMATION_004_OGG);
  a->sounds[SFX_DOOR] = OGG(ASSET_DOOROPEN_1_OGG);
  a->sounds[SFX_STEP] = OGG(ASSET_FOOTSTEP00_OGG);
  a->sounds[SFX_STEP + 1] = OGG(ASSET_FOOTSTEP01_OGG);
  a->sounds[SFX_STEP + 2] = OGG(ASSET_FOOTSTEP02_OGG);
  a->sounds[SFX_STEP + 3] = OGG(ASSET_FOOTSTEP03_OGG);
  a->sounds[SFX_MOVE] = OGG(ASSET_ROLLOVER2_OGG);
  a->sounds[SFX_SELECT] = OGG(ASSET_SELECT_007_OGG);
  a->sounds[SFX_BACK] = OGG(ASSET_BACK_002_OGG);
  a->sounds[SFX_ERROR] = OGG(ASSET_ERROR_004_OGG);
  a->sounds[SFX_TOGGLE] = OGG(ASSET_TOGGLE_002_OGG);
  a->sounds[SFX_PAUSE] = OGG(ASSET_OPEN_001_OGG);
  a->sounds[SFX_RESUME] = OGG(ASSET_CLOSE_001_OGG);

  /* Rough levels from each file's measured loudness, with frequent sounds
     such as footsteps kept quiet. */
  a->gain[SFX_LAND] = 0.5f;
  a->gain[SFX_STOMP] = 1.0f;
  a->gain[SFX_DOOR] = 0.8f;
  for (int i = SFX_STEP; i <= SFX_STEP_LAST; i++) {
    a->gain[i] = 0.35f;
  }
  a->gain[SFX_MOVE] = 0.8f;
  a->gain[SFX_WIN] = 0.8f;
}

void assets_load(Assets *a) {
  for (int i = 0; i < SHEET_COUNT; i++) {
    Image image = LoadImageFromMemory(".png", SHEETS[i].data, SHEETS[i].size);
    recolour(&image, (Sheet)i);
    a->sheets[i] = LoadTextureFromImage(image);
    SetTextureFilter(a->sheets[i], TEXTURE_FILTER_POINT);
    UnloadImage(image);
  }

  for (int i = 0; i < UI_COUNT; i++) {
    Image image =
        LoadImageFromMemory(".png", UI_FILES[i].data, UI_FILES[i].size);
    a->ui[i] = LoadTextureFromImage(image);
    SetTextureFilter(a->ui[i], TEXTURE_FILTER_BILINEAR);
    UnloadImage(image);
  }

  InitAudioDevice();
  a->audio = IsAudioDeviceReady();
  if (a->audio) {
    make_sounds(a);
    /* raylib streams music through two buffers of 1/30 s by default, refilled
       once a frame: one slow frame and they run dry, which crackles like
       static. Music can afford much bigger buffers (8192 frames, about
       0.2 s each). */
    SetAudioStreamBufferSizeDefault(8192);
    a->music =
        LoadMusicStreamFromMemory(".mp3", ASSET_BACKGROUND_MUSIC_MP3,
                                  (int)sizeof(ASSET_BACKGROUND_MUSIC_MP3));
    SetAudioStreamBufferSizeDefault(0);
    a->has_music = IsMusicValid(a->music);
    if (a->has_music) {
      a->music.looping = true;
    }
  }
}

void assets_update_music(Assets *a, bool on) {
  if (!a->has_music) {
    return;
  }

  bool playing = IsMusicStreamPlaying(a->music);
  if (on && a->volume > 0 && !playing) {
    /* PlayMusicStream would replay the stale buffer after a pause. */
    if (a->music_paused) {
      ResumeMusicStream(a->music);
    } else {
      PlayMusicStream(a->music);
    }
    a->music_paused = false;
  } else if ((!on || a->volume <= 0) && playing) {
    PauseMusicStream(a->music);
    a->music_paused = true;
  }

  if (IsMusicStreamPlaying(a->music)) {
    /* Under the sound effects. */
    SetMusicVolume(a->music, a->volume * 0.45f);
    UpdateMusicStream(a->music);
  }
}

void assets_unload(Assets *a) {
  for (int i = 0; i < SHEET_COUNT; i++) {
    UnloadTexture(a->sheets[i]);
  }
  for (int i = 0; i < UI_COUNT; i++) {
    UnloadTexture(a->ui[i]);
  }

  if (a->audio) {
    for (int i = 0; i < SFX_COUNT; i++) {
      UnloadSound(a->sounds[i]);
    }
    if (a->has_music) {
      UnloadMusicStream(a->music);
    }
    CloseAudioDevice();
  }
}

void assets_play(const Assets *a, Sfx sfx) {
  if (!a->audio || a->volume <= 0) {
    return;
  }

  SetSoundVolume(a->sounds[sfx], a->volume * a->gain[sfx]);
  SetSoundPitch(a->sounds[sfx], 1.0f);
  PlaySound(a->sounds[sfx]);
}

void assets_play_pitched(const Assets *a, Sfx sfx, float pitch) {
  if (!a->audio || a->volume <= 0) {
    return;
  }

  SetSoundVolume(a->sounds[sfx], a->volume * a->gain[sfx]);
  SetSoundPitch(a->sounds[sfx], pitch);
  PlaySound(a->sounds[sfx]);
}

void assets_play_step(const Assets *a) {
  static int next = 0;
  assets_play(a, (Sfx)(SFX_STEP + next));
  next = (next + 1) % (SFX_STEP_LAST - SFX_STEP + 1);
}

int assets_tile_size(Sheet sheet) {
  return SHEETS[sheet].tile;
}

static Rectangle source_rect(Sheet sheet, int index, bool flip_x) {
  const SheetInfo *info = &SHEETS[sheet];
  float size = (float)info->tile;
  Rectangle src = {
      (float)(index % info->columns) * size,
      (float)(index / info->columns) * size,
      size,
      size,
  };

  if (flip_x) {
    src.width = -src.width;
  }

  return src;
}

void assets_draw(const Assets *a, Sheet sheet, int index, float x, float y,
                 bool flip_x, Color tint) {
  if (index < 0) {
    return;
  }

  DrawTextureRec(a->sheets[sheet], source_rect(sheet, index, flip_x),
                 (Vector2){floorf(x), floorf(y)}, tint);
}

void assets_draw_scaled(const Assets *a, Sheet sheet, int index, float x,
                        float y, bool flip_x, float sx, float sy, Color tint) {
  if (index < 0) {
    return;
  }

  float size = (float)SHEETS[sheet].tile;
  float w = size * sx;
  float h = size * sy;
  Rectangle dest = {
      floorf(x + (size - w) / 2),
      floorf(y + size - h),
      floorf(w),
      floorf(h),
  };
  DrawTexturePro(a->sheets[sheet], source_rect(sheet, index, flip_x), dest,
                 (Vector2){0, 0}, 0, tint);
}
