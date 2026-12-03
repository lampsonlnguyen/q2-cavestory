/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <SDL/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "q2_video.h"

static uint32_t pixels[GAME_W*GAME_H];
static bool opened=false;
extern "C" int __wrap_SDL_Flip(SDL_Surface *surface)
{
    if (!surface || surface->w!=GAME_W || surface->h!=GAME_H) {
        fprintf(stderr,"q2 video: unexpected SDL surface dimensions\n");
        exit(1);
    }
    /* Explicit CI-only headless mode. Exercise real engine rendering
       and terminate only after multiple successful frame presentations. */
    const char *smoke = getenv("Q2_CAVESTORY_SMOKE");
    static unsigned frames = 0;
    if (smoke && !strcmp(smoke, "1")) {
        SDL_Surface *rgb = SDL_CreateRGBSurfaceFrom(pixels,GAME_W,GAME_H,32,
            GAME_W*4,0xff0000,0xff00,0xff,0);
        if (!rgb) exit(1);
        int rc = SDL_BlitSurface(surface,NULL,rgb,NULL);
        SDL_FreeSurface(rgb);
        if (rc < 0) exit(1);
        if (++frames == 100) {
            puts("Q2_SMOKE: 100 frames presented");
            exit(0);
        }
        return 0;
    }
    if (!opened) {
        if (q2_video_open()!=0) exit(1);
        opened=true;
        atexit(q2_video_close);
    }
    SDL_Surface *rgb=SDL_CreateRGBSurfaceFrom(pixels,GAME_W,GAME_H,32,
        GAME_W*4,0xff0000,0xff00,0xff,0);
    if (!rgb) exit(1);
    int rc=SDL_BlitSurface(surface,NULL,rgb,NULL);
    SDL_FreeSurface(rgb);
    if (rc<0 || q2_video_present(pixels,GAME_W)<0) {
        fprintf(stderr,"q2 video: frame conversion/presentation failed\n");
        exit(1);
    }
    return 0;
}
