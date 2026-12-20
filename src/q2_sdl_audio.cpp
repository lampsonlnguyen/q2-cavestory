/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <SDL/SDL.h>
#include "q2_audio.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <dlfcn.h>
#include <errno.h>
#include "q2_video.h"
static unsigned volume=100;
static int mono,swap;
static void (*mix)(void *,Uint8 *,int);
static void *mix_data;
static bool synchronous=false;
static unsigned last_mix,credit;
static unsigned mix_rate,mix_samples;
static Uint8 silent_pcm[4096];
static const char *route="plughw:0,0";
static char usb_route[64];
static void *alsa_lib,*pcm;
static int dac=-1;
static unsigned retry_at,attempts;
static bool native_allowed;
static int (*pcm_open)(void**,const char*,int,int);
static int (*pcm_params)(void*,int,int,unsigned,unsigned,int,unsigned);
static long (*pcm_write)(void*,const void*,unsigned long);
static int (*pcm_recover)(void*,int,int);
static int (*pcm_close)(void*);
static int (*pcm_drop)(void*);
static long (*pcm_avail)(void*);
static void close_native(){
 if(pcm){pcm_drop(pcm);pcm_close(pcm);pcm=NULL;}
 if(dac>=0){int on=1;ioctl(dac,0xc0044d1fu,&on);close(dac);dac=-1;}
}
static bool load_native(){
 alsa_lib=dlopen("libasound.so.2",RTLD_NOW|RTLD_LOCAL);
 if(!alsa_lib){fprintf(stderr,"q2 audio: libasound: %s\n",dlerror());return false;}
#define LOAD(name,symbol) do { *(void **)(&name)=dlsym(alsa_lib,symbol); if(!name)return false; } while(0)
 LOAD(pcm_open,"snd_pcm_open");LOAD(pcm_params,"snd_pcm_set_params");
 LOAD(pcm_write,"snd_pcm_writei");LOAD(pcm_recover,"snd_pcm_recover");
 LOAD(pcm_close,"snd_pcm_close");LOAD(pcm_drop,"snd_pcm_drop");
 LOAD(pcm_avail,"snd_pcm_avail_update");
#undef LOAD
 return true;
}
static void try_native(unsigned now){
 if(!native_allowed||pcm||attempts>=50||(int)(now-retry_at)<0)return;
 retry_at=now+100;attempts++;
 int rc=pcm_open(&pcm,route,0,1); /* nonblocking playback */
 if(rc<0){pcm=NULL;if(attempts==1||attempts==50)fprintf(stderr,"q2 audio: open %s rc=%d\n",route,rc);return;}
 bool jack=!strcmp(route,"plughw:0,0");
 rc=pcm_params(pcm,2,3,2,mix_rate,1,jack?80000:200000);
 if(rc<0){fprintf(stderr,"q2 audio: params %s rc=%d\n",route,rc);close_native();return;}
 if(jack){dac=open("/dev/shanling_dac",O_RDWR|O_CLOEXEC);if(dac>=0){int off=0;
 int a=ioctl(dac,0xc0044d1bu,&off),b=ioctl(dac,0xc0044d1fu,&off);
 fprintf(stderr,"q2 audio: DAC PCM=%d unmute=%d\n",a,b);}}
 fprintf(stderr,"q2 audio: native ALSA %s %u Hz\n",route,mix_rate);
}
static int read_flag(const char *path){
 int value=0,fd=open(path,O_RDONLY|O_CLOEXEC);
 if(fd>=0){if(read(fd,&value,sizeof value)!=(ssize_t)sizeof value)value=0;close(fd);}
 return value!=0;
}
static void select_route(const char *arg){
 if(!arg)return;
 if(!strcmp(arg,"plughw:0,0")||!strcmp(arg,"plug:bluealsa")||!strcmp(arg,"-"))route=arg;
 else if(!strcmp(arg,"usb")){
  FILE *f=fopen("/proc/asound/cards","r");char line[256];int card=-1;
  if(f){while(fgets(line,sizeof line,f)){if(strstr(line,"USB-Audio")&&sscanf(line,"%d",&card)==1)break;card=-1;}fclose(f);}
  if(card>=0){snprintf(usb_route,sizeof usb_route,"plughw:%d,0",card);route=usb_route;}else route="-";
 }
}

static void mix_block(){
 memset(silent_pcm,0,mix_samples*4);
 if(mix)mix(mix_data,silent_pcm,mix_samples*4);
}
/* With a device, the DAC clock paces mixing: top the ALSA buffer up each
   tick, so the engine mixer can neither drift ahead nor fall behind. */
static void fill_native(){
 long avail=pcm_avail(pcm);
 if(avail<0){
  if(pcm_recover(pcm,(int)avail,1)<0){fprintf(stderr,"q2 audio: recover failed %ld\n",avail);close_native();return;}
  avail=pcm_avail(pcm);
  if(avail<0)return;
 }
 for(int blocks=0;avail>=(long)mix_samples&&blocks<8;blocks++,avail-=mix_samples){
  mix_block();
  q2_audio_transform((int16_t*)silent_pcm,mix_samples,volume,mono,swap);
  long n=pcm_write(pcm,silent_pcm,mix_samples);
  if(n==-EAGAIN)break;
  if(n<0&&pcm_recover(pcm,(int)n,1)<0){fprintf(stderr,"q2 audio: PCM write failed %ld\n",n);close_native();break;}
 }
}
extern "C" void q2_audio_tick(){
 if(!synchronous)return;
 unsigned now=SDL_GetTicks(),elapsed=now-last_mix;last_mix=now;
 try_native(now);
 if(pcm){credit=0;fill_native();return;}
 /* No device (yet): keep the engine's sound clock running in real time. */
 if(elapsed>100)elapsed=100;
 credit+=elapsed*mix_rate;
 while(credit>=mix_samples*1000){
  credit-=mix_samples*1000;
  mix_block();
 }
}
static int synchronous_audio(SDL_AudioSpec *desired,SDL_AudioSpec *obtained){
 if(!desired->samples||desired->samples>1024||desired->freq<=0||desired->freq>48000)return -1;
 *obtained=*desired;obtained->size=desired->samples*4;obtained->silence=0;
 mix_rate=desired->freq;mix_samples=desired->samples;credit=0;last_mix=SDL_GetTicks();synchronous=true;
 fprintf(stderr,"q2 audio: synchronous mixer (native PCM when available)\n");return 0;
}
/* SDL's own SDL_MixAudio takes its sample format from the opened device.
   The real SDL_OpenAudio is never called here, so it would see format 0 and
   mix nothing: the engine's sounds and music were silent. Mix S16 directly. */
extern "C" void __wrap_SDL_MixAudio(Uint8 *dst,const Uint8 *src,Uint32 len,int vol){
 if(vol<=0)return;
 if(vol>SDL_MIX_MAXVOLUME)vol=SDL_MIX_MAXVOLUME;
 int16_t *d=(int16_t*)dst;const int16_t *s=(const int16_t*)src;
 for(Uint32 i=0;i<len/2;i++){
  int v=d[i]+s[i]*vol/SDL_MIX_MAXVOLUME;
  d[i]=(int16_t)(v>32767?32767:v<-32768?-32768:v);
 }
}
extern "C" void __real_SDL_CloseAudio(void);
extern "C" void __wrap_SDL_CloseAudio(void){
 synchronous=false;close_native();__real_SDL_CloseAudio();mix=NULL;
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
 /* Use the engine mixer on the main thread, with native nonblocking ALSA.
    This avoids SDL audio-thread creation failures on stock firmware. */
 native_allowed=strcmp(route,"-")!=0&&load_native();
 attempts=0;retry_at=SDL_GetTicks();
 return synchronous_audio(desired,obtained);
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
 else if(getenv("Q2_APP_DIR")&&*getenv("Q2_APP_DIR")&&chdir(getenv("Q2_APP_DIR"))!=0){free(app);return 1;}  /* Q2 Pod 2.x: .cavestory or .q2/apps/cavestory */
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
 setenv("SDL_AUDIODRIVER","dummy",1);
 if(argc>1)select_route(argv[1]);
 if(argc>2)volume=q2_audio_volume(argv[2]);
 mono=read_flag("/tmp/q2mono");
 swap=read_flag("/tmp/q2swap");
 /* Q2 launcher arguments are not NXEngine command-line options. */
 int rc=__real_main(1,argv);
 fprintf(stderr,"q2: engine exited %d\n",rc);
 return rc;
}
