/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <SDL/SDL.h>
#include "q2_audio.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include "q2_video.h"
static unsigned volume=100;
static int mono,swap;
static void (*mix)(void *,Uint8 *,int);
static void *mix_data;
static bool synchronous=false;
static unsigned last_mix,credit;
static unsigned mix_rate,mix_samples;
static Uint8 silent_pcm[4096];
extern "C" void q2_audio_tick(){
 if(!synchronous)return;
 unsigned now=SDL_GetTicks(),elapsed=now-last_mix;last_mix=now;
 if(elapsed>100)elapsed=100;
 credit+=elapsed*mix_rate;
 while(credit>=mix_samples*1000){
  credit-=mix_samples*1000;
  memset(silent_pcm,0,mix_samples*4);
  if(mix)mix(mix_data,silent_pcm,mix_samples*4);
 }
}
static int synchronous_audio(SDL_AudioSpec *desired,SDL_AudioSpec *obtained){
 if(!desired->samples||desired->samples>1024||desired->freq<=0||desired->freq>48000)return -1;
 *obtained=*desired;obtained->size=desired->samples*4;obtained->silence=0;
 mix_rate=desired->freq;mix_samples=desired->samples;credit=0;last_mix=SDL_GetTicks();synchronous=true;
 fprintf(stderr,"q2 audio: synchronous silent mixer (no audio thread)\n");return 0;
}
extern "C" void __real_SDL_CloseAudio(void);
extern "C" void __wrap_SDL_CloseAudio(void){
 synchronous=false;__real_SDL_CloseAudio();mix=NULL;
}
static void SDLCALL audio_callback(void *,Uint8 *stream,int len){
 memset(stream,0,(size_t)len);
 if(mix)mix(mix_data,stream,len);
 q2_audio_transform((int16_t*)stream,(size_t)len/4,volume,mono,swap);
}
extern "C" int __real_SDL_OpenAudio(SDL_AudioSpec *,SDL_AudioSpec *);
extern "C" int __wrap_SDL_OpenAudio(SDL_AudioSpec *desired,SDL_AudioSpec *obtained){
 if(!desired||!obtained||desired->format!=AUDIO_S16SYS||desired->channels!=2)return -1;
 SDL_AudioSpec spec=*desired;
 mix=spec.callback;mix_data=spec.userdata;
 spec.callback=audio_callback;spec.userdata=NULL;
 const char *smoke=getenv("Q2_CAVESTORY_SMOKE");
 if(smoke&&!strcmp(smoke,"1"))return synchronous_audio(desired,obtained);
 /* Preserve the engine's sample clock and lock/callback semantics via SDL. */
 for(int attempt=0;attempt<3;attempt++){
  if(__real_SDL_OpenAudio(&spec,obtained)==0){
   if(obtained->freq==desired->freq&&obtained->format==desired->format&&obtained->channels==2)return 0;
   __real_SDL_CloseAudio();break;
  }
  if(attempt<2)SDL_Delay(80);
 }
 fprintf(stderr,"q2 audio: ALSA unavailable, trying silent SDL driver\n");
 SDL_QuitSubSystem(SDL_INIT_AUDIO);
 setenv("SDL_AUDIODRIVER","dummy",1);
 if(SDL_InitSubSystem(SDL_INIT_AUDIO)<0)return synchronous_audio(desired,obtained);
 if(__real_SDL_OpenAudio(&spec,obtained)<0)return synchronous_audio(desired,obtained);
 if(obtained->freq!=desired->freq||obtained->format!=desired->format||obtained->channels!=2){
  __real_SDL_CloseAudio();return synchronous_audio(desired,obtained);
 }
 return 0;
}
/* The stock Q2 loader may skip executable constructors. A sentinel
 * prevents double initialization on loaders which run them normally. */
static bool constructors_ran;
struct InitSentinel { InitSentinel(){constructors_ran=true;} };
static InitSentinel init_sentinel;
extern "C" {
extern void (*__init_array_start[])(void);
extern void (*__init_array_end[])(void);
}
static void init_once(){
 if(constructors_ran)return;
 for(void (**p)(void)=__init_array_start;p!=__init_array_end;++p)
  if(*p)(*p)();
 constructors_ran=true;
}
extern "C" void q2_install_signals();
extern "C" int __real_main(int,char **);
extern "C" int __wrap_main(int argc,char **argv){
 init_once();
 q2_install_signals();
 char *app=strdup(argv[0]);
 if(!app)return 1;
 char *slash=strrchr(app,'/');
 if(slash){*slash=0;if(chdir(*app?app:"/")!=0){free(app);return 1;}}
 free(app);
 rename("launch.log","launch-previous.log");
 if(!freopen("launch.log","w",stderr))return 1;
 setvbuf(stderr,NULL,_IONBF,0);
 fprintf(stderr,"q2: entering engine startup\n");
 if(access("data/npc.tbl",R_OK)||access("stage.dat",R_OK)||access("wavetable.dat",R_OK)){fprintf(stderr,"q2: missing bundled assets\n");return 1;}
 mkdir("replay",0755);
 const char *smoke=getenv("Q2_CAVESTORY_SMOKE");
 if(!(smoke&&!strcmp(smoke,"1"))){
  if(q2_video_open())return 1;
  atexit(q2_video_close);
 }
 if(!getenv("SDL_VIDEODRIVER"))setenv("SDL_VIDEODRIVER","dummy",1);
 if(!getenv("SDL_AUDIODRIVER"))setenv("SDL_AUDIODRIVER","alsa",1);
 if(argc>1&&(!strcmp(argv[1],"plughw:0,0")||!strcmp(argv[1],"plug:bluealsa")))
  setenv("AUDIODEV",argv[1],1);
 if(argc>2)volume=q2_audio_volume(argv[2]);
 mono=access("/tmp/q2mono",F_OK)==0;
 swap=access("/tmp/q2swap",F_OK)==0;
 /* Q2 launcher arguments are not NXEngine command-line options. */
 int rc=__real_main(1,argv);
 fprintf(stderr,"q2: engine exited %d\n",rc);
 return rc;
}
