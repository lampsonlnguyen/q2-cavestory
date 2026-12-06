/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <SDL/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "q2_video.h"

static uint32_t pixels[GAME_W*GAME_H];
static bool opened=false;
static SDL_Surface *rgb=NULL;
static void free_rgb(){if(rgb)SDL_FreeSurface(rgb);rgb=NULL;}
static int convert(SDL_Surface *surface){
 if(surface->format->BytesPerPixel==4 && surface->format->Rmask==0xff0000 && surface->format->Gmask==0xff00 && surface->format->Bmask==0xff){
  if(SDL_MUSTLOCK(surface)&&SDL_LockSurface(surface)<0)return -1;
  for(int y=0;y<GAME_H;y++)memcpy(pixels+y*GAME_W,(const Uint8*)surface->pixels+y*surface->pitch,GAME_W*4);
  if(SDL_MUSTLOCK(surface))SDL_UnlockSurface(surface);
  return 0;
 }
 if(!rgb){rgb=SDL_CreateRGBSurfaceFrom(pixels,GAME_W,GAME_H,32,GAME_W*4,0xff0000,0xff00,0xff,0);if(!rgb)return -1;atexit(free_rgb);}
 return SDL_BlitSurface(surface,NULL,rgb,NULL);
}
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
        if(convert(surface)<0)exit(1);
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
    int rc;
    const SDL_PixelFormat *f=surface->format;
    if (f->BytesPerPixel==2 && f->Rmask==0xf800 && f->Gmask==0x07e0 && f->Bmask==0x001f) {
        /* NXEngine's 16bpp screen: rotate and expand in one pass. */
        if (SDL_MUSTLOCK(surface)&&SDL_LockSurface(surface)<0) rc=-1;
        else {
            rc=q2_video_present16((const uint16_t*)surface->pixels,surface->pitch/2);
            if (SDL_MUSTLOCK(surface)) SDL_UnlockSurface(surface);
        }
    } else if (f->BytesPerPixel==4 && f->Rmask==0xff0000 && f->Gmask==0xff00 && f->Bmask==0xff && !(surface->pitch&3)) {
        if (SDL_MUSTLOCK(surface)&&SDL_LockSurface(surface)<0) rc=-1;
        else {
            rc=q2_video_present((const uint32_t*)surface->pixels,surface->pitch/4);
            if (SDL_MUSTLOCK(surface)) SDL_UnlockSurface(surface);
        }
    } else {
        rc=convert(surface);
        if (rc>=0) rc=q2_video_present(pixels,GAME_W);
    }
    if (rc<0) {
        fprintf(stderr,"q2 video: frame conversion/presentation failed\n");
        exit(1);
    }
    return 0;
}
