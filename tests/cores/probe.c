/* One process per core. Use the libretro.h from the pinned Gearboy source. */
#include <libretro.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static unsigned frames, changes, samples, previous, bpp = 2;
static bool stop;
static char dir[4096];
static void logger(enum retro_log_level level, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    if (level >= RETRO_LOG_WARN) vfprintf(stderr, fmt, ap);
    va_end(ap);
}
static bool env(unsigned cmd, void *data)
{
    static struct retro_variable options[512];
    switch (cmd) {
    case RETRO_ENVIRONMENT_SET_VARIABLES: {
        const struct retro_variable *var = data;
        for (unsigned i = 0; i < 511 && var[i].key; ++i) {
            const char *list = strstr(var[i].value, "; ");
            if (!list) continue;
            options[i].key = strdup(var[i].key);
            options[i].value = strndup(list+2, strcspn(list+2, "|"));
        }
        return true;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        struct retro_variable *var = data;
        if (!strcmp(var->key, "mame2003-plus_neogeo_bios")) {
            var->value = getenv("NEO_BIOS");
            return var->value != NULL;
        }
        for (unsigned i = 0; i < 511; ++i)
            if (options[i].key && !strcmp(var->key, options[i].key)) {
                var->value = options[i].value;
                return true;
            }
        var->value = NULL;
        return false;
    }
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        ((struct retro_log_callback *)data)->log = logger;
        return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *(const char **)data = dir;
        return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
        *(bool *)data = true;
        return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        bpp = *(enum retro_pixel_format *)data == RETRO_PIXEL_FORMAT_XRGB8888 ? 4 : 2;
        return true;
    case RETRO_ENVIRONMENT_SHUTDOWN:
        stop = true;
        return true;
    default:
        return false;
    }
}
static void video(const void *p, unsigned w, unsigned h, size_t pitch)
{
    if (!p) return;
    unsigned hash = 0;
    for (unsigned y = 0; y < h; y += 3)
        for (unsigned x = 0; x < w*bpp; x += 3)
            hash = hash*33 + ((const unsigned char *)p)[y*pitch+x];
    if (frames && hash != previous) changes++;
    previous = hash;
    frames++;
}
static void audio(int16_t l, int16_t r) { samples++; }
static size_t batch(const int16_t *p, size_t n) { samples += n; return n; }
static void poll(void) {}
static int16_t input(unsigned p, unsigned d, unsigned i, unsigned id) { return 0; }
int main(int argc, char **argv)
{
    if (argc != 2 || !getcwd(dir, sizeof dir)) return 2;
    setbuf(stdout, NULL);
    struct retro_system_info info = {0};
    retro_get_system_info(&info);
    printf("CORE %s %s\n", info.library_name, info.library_version);
    retro_set_environment(env);
    retro_set_video_refresh(video);
    retro_set_audio_sample(audio);
    retro_set_audio_sample_batch(batch);
    retro_set_input_poll(poll);
    retro_set_input_state(input);
    retro_init();
    if (!strcmp(argv[1], "--identify")) {
        printf("READY %s\n", info.valid_extensions ? info.valid_extensions : "");
        retro_deinit();
        return 0;
    }
    bool builtin = !strcmp(argv[1], "--builtin");
    struct retro_game_info game = {.path = argv[1]};
    if (!builtin && !info.need_fullpath) {
        FILE *f = fopen(game.path, "rb");
        if (!f || fseek(f, 0, SEEK_END)) return 2;
        game.size = ftell(f);
        rewind(f);
        void *bytes = malloc(game.size);
        if (!bytes || fread(bytes, 1, game.size, f) != game.size) return 2;
        fclose(f);
        game.data = bytes;
    }
    if (!retro_load_game(builtin ? NULL : &game)) { puts("REJECT"); return 3; }
    struct retro_system_av_info av = {0};
    retro_get_system_av_info(&av);
    for (unsigned n = 0; n < (strstr(argv[1], ".prg") ? 500 : 120) && !stop; n++) retro_run();
    printf("RESULT frames=%u changes=%u audio=%u stop=%d\n", frames, changes, samples, stop);
    if (strstr(argv[1], ".exe")) {
        unsigned char *ram = retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM);
        size_t size = retro_get_memory_size(RETRO_MEMORY_SYSTEM_RAM);
        printf("RESULT marker=%d\n", ram && size > 0x2001 && ram[0x2000] == 0x42 && ram[0x2001] == 0x42);
    }
    retro_unload_game();
    retro_deinit();
    return stop || !frames;
}
