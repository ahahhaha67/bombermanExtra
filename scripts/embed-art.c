#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>

static void emit(const char *name, SDL_Surface *source)
{
    SDL_Surface *image = source ? SDL_ConvertSurfaceFormat(source, SDL_PIXELFORMAT_ARGB8888, 0) : NULL;
    if (image == NULL) {
        fprintf(stderr, "%s: %s\n", name, SDL_GetError());
        exit(EXIT_FAILURE);
    }
    printf("static CONST UINT32 %sPixels[] = {\n", name);
    for (int y = 0; y < image->h; ++y) {
        const uint32_t *row = (const uint32_t *)((const uint8_t *)image->pixels + y * image->pitch);
        for (int x = 0; x < image->w; ++x) {
            printf("%s0x%08x,%s", x % 8 == 0 ? "  " : " ", (unsigned)row[x],
                x % 8 == 7 || x + 1 == image->w ? "\n" : "");
        }
    }
    printf("};\nCONST TEXTURE %s = { %d, %d, %sPixels };\n\n", name, image->w, image->h, name);
    SDL_FreeSurface(image);
    SDL_FreeSurface(source);
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s spritesheet.png bm.ttf\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (SDL_Init(0) < 0 || TTF_Init() < 0) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return EXIT_FAILURE;
    }
    TTF_Font *font = TTF_OpenFont(argv[2], 32);
    if (font == NULL) {
        fprintf(stderr, "%s\n", TTF_GetError());
        return EXIT_FAILURE;
    }
    const SDL_Color orange = { 255, 140, 0, 255 };
    puts("#include \"Game.h\"\n");
    emit("SpriteSheet", IMG_Load(argv[1]));
    emit("GameOver", TTF_RenderText_Blended(font, "game over", orange));
    emit("PressEscape", TTF_RenderText_Blended(font, "press escape", orange));
    emit("GamePaused", TTF_RenderText_Blended(font, "pause", orange));
    TTF_CloseFont(font);
    TTF_Quit();
    SDL_Quit();
    return EXIT_SUCCESS;
}
