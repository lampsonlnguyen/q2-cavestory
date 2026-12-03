// SPDX-License-Identifier: GPL-3.0-or-later
// Host-only adapter for the pinned NXEngine extraction routines.
#include <SDL/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "graphics/safemode.h"
bool extract_pxt(FILE *);
bool extract_files(FILE *);
bool extract_stages(FILE *);
FILE *fileopen(const char *name,const char *mode){return fopen(name,mode);}
uint32_t fgetl(FILE *fp){
 unsigned char b[4];
 if(fread(b,1,4,fp)!=4){fprintf(stderr,"Truncated executable\n");exit(1);}
 return uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);
}
double fgetfloat(FILE *fp){
 (void)fgetl(fp);
 uint64_t lo=fgetl(fp),hi=fgetl(fp),bits=lo|(hi<<32);
 double d;memcpy(&d,&bits,sizeof d);return d;
}
namespace safemode {
void moveto(int){}
bool print(const char *fmt,...){va_list a;va_start(a,fmt);vfprintf(stderr,fmt,a);va_end(a);fputc('\n',stderr);return false;}
void status(const char *fmt,...){va_list a;va_start(a,fmt);vfprintf(stderr,fmt,a);va_end(a);fputc('\n',stderr);}
int run_until_key(bool){return SDLK_ESCAPE;}
}
int main(){
 FILE *fp=fopen("Doukutsu.exe","rb");if(!fp)return 1;
 bool failed=extract_pxt(fp)||extract_files(fp)||extract_stages(fp);
 fclose(fp);return failed?1:0;
}
