/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <SDL/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "q2_video.h"

static uint32_t pixels[GAME_W*GAME_H];
static bool opened=false;
#ifdef Q2_TARGET
extern "C" int q2_engine_title(void);
#endif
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
        unsigned lit=0;
        for(unsigned i=0;i<GAME_W*GAME_H;i++)if(pixels[i]&0xffffffu)++lit;
#ifdef Q2_TARGET
        if(q2_engine_title()&&lit>1000){
            if(++frames>=10){
                puts("Q2_SMOKE: visible title screen");
                exit(0);
            }
        }else frames=0;
#else
        (void)lit;(void)frames;
#endif
        return 0;
    }
    if (!opened) {
        opened=true;
        fprintf(stderr,"q2: first engine frame %dx%d\n",surface->w,surface->h);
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
