/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <SDL/SDL.h>
#include "q2_controls.h"
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
static volatile sig_atomic_t terminate_requested;
static void request_exit(int){terminate_requested=1;}
extern "C" void q2_install_signals(){
 struct sigaction sa;memset(&sa,0,sizeof sa);sa.sa_handler=request_exit;sigemptyset(&sa.sa_mask);
 sigaction(SIGTERM,&sa,NULL);sigaction(SIGINT,&sa,NULL);sigaction(SIGHUP,&sa,NULL);
}
#include <linux/input.h>
#include "q2_video.h"
static q2_controls state;
#ifdef Q2_TARGET
extern "C" int q2_engine_menu(void);
#endif
static int input=-1,pad=-1,started,quit_sent;
static unsigned delivered;
static int touchfd=-1;
static bool lifted=false;
static unsigned lift_at;
static void open_touch(){
 const char *override_path=getenv("Q2_TOUCHDEV");
 if(override_path){touchfd=open(override_path,O_RDONLY|O_NONBLOCK|O_CLOEXEC);return;}
 FILE *fp=fopen("/proc/bus/input/devices","r");
 if(!fp)return;
 char line[512];bool found=false;
 while(fgets(line,sizeof line,fp)){
  if(!strncmp(line,"N: ",3))found=strstr(line,"hyn_ts")!=NULL;
  if(found&&!strncmp(line,"H: Handlers=",12)){
   char *p=strstr(line,"event");
   if(p){int num;if(sscanf(p,"event%d",&num)==1&&num>=0){
    char path[64];snprintf(path,sizeof path,"/dev/input/event%d",num);
    touchfd=open(path,O_RDONLY|O_NONBLOCK|O_CLOEXEC);
   }}
   break;
  }
 }
 fclose(fp);
}
static void recover_touch(unsigned now){
 if(touchfd<0)return;
 struct input_event ev;
 for(int i=0;i<128;i++){
  ssize_t n=read(touchfd,&ev,sizeof ev);
  if(n!=(ssize_t)sizeof ev)break;
  if(ev.type==EV_KEY&&ev.code==BTN_TOUCH){
   lifted=ev.value==0;
   if(lifted)lift_at=now;
  }
 }
 if(lifted&&now-lift_at>=300)q2_touch_cancel(&state);
}

static const char input_path[]="/tmp/q2-cavestory.input.sock";
static const char pad_path[]="/tmp/q2-devices.pad";
static int bind_input(const char *path){
 int fd=socket(AF_UNIX,SOCK_DGRAM|SOCK_CLOEXEC,0);
 if(fd<0)return -1;
 struct sockaddr_un addr;
 memset(&addr,0,sizeof addr);addr.sun_family=AF_UNIX;
 if(strlen(path)>=sizeof addr.sun_path){close(fd);return -1;}
 strcpy(addr.sun_path,path);
 if(bind(fd,(struct sockaddr*)&addr,sizeof addr)<0){
  if(errno!=EADDRINUSE){close(fd);return -1;}
  int probe=socket(AF_UNIX,SOCK_DGRAM|SOCK_CLOEXEC,0);
  if(probe<0){close(fd);return -1;}
  int rc=connect(probe,(struct sockaddr*)&addr,sizeof addr),err=errno;
  close(probe);
  if(rc==0||err!=ECONNREFUSED||unlink(path)<0||bind(fd,(struct sockaddr*)&addr,sizeof addr)<0){close(fd);return -1;}
 }
 return fd;
}
static void close_inputs(){
 if(touchfd>=0)close(touchfd);
 if(input>=0){close(input);unlink(input_path);}
 if(pad>=0){close(pad);unlink(pad_path);}
}
static void drain(int fd,bool controller,unsigned now){
 if(fd<0)return;
 for(int i=0;i<64;i++){
  char line[128];ssize_t n=recv(fd,line,sizeof(line)-1,MSG_DONTWAIT|MSG_TRUNC);
  if(n<=0)break;
  if(n>=(ssize_t)sizeof(line)||memchr(line,0,n))continue;
  line[n]=0;
  if(controller)q2_pad_event(&state,line);
  else q2_control_event(&state,line,now);
 }
}
extern "C" int __real_SDL_PollEvent(SDL_Event *);
extern "C" int __wrap_SDL_PollEvent(SDL_Event *event){
 if(!event)return __real_SDL_PollEvent(event);
 if(!started){
  started=1;input=bind_input(input_path);pad=bind_input(pad_path);
  if(input<0)fprintf(stderr,"q2 controls: input socket unavailable\n");
  if(pad<0)fprintf(stderr,"q2 controls: Bluetooth socket unavailable\n");
  open_touch();
  atexit(close_inputs);
 }
 /* Refresh once per drained SDL event batch, so quick taps persist for a frame. */
 static unsigned desired;
 static bool batch=false;
 if(!batch){
  unsigned now=SDL_GetTicks();
#ifdef Q2_TARGET
  q2_control_menu(&state,q2_engine_menu());
#endif
  drain(input,false,now);drain(pad,true,now);
  recover_touch(now);
  q2_video_overlay(!state.pad_mode);
  desired=q2_control_sample(&state,now);q2_video_held(desired);batch=true;
 }
 if((state.quit||terminate_requested)&&!quit_sent){memset(event,0,sizeof *event);event->type=SDL_QUIT;quit_sent=1;return 1;}
 static const SDLKey keys[]={SDLK_LEFT,SDLK_RIGHT,SDLK_UP,SDLK_DOWN,SDLK_z,SDLK_x,
  SDLK_a,SDLK_s,SDLK_q,SDLK_w,SDLK_ESCAPE};
 for(unsigned i=0;i<sizeof keys/sizeof *keys;i++){
  unsigned bit=1u<<i;
  if((desired^delivered)&bit){
   memset(event,0,sizeof *event);event->type=(desired&bit)?SDL_KEYDOWN:SDL_KEYUP;
   event->key.state=(desired&bit)?SDL_PRESSED:SDL_RELEASED;event->key.keysym.sym=keys[i];
   delivered^=bit;return 1;
  }
 }
 int result=__real_SDL_PollEvent(event);
 if(!result)batch=false;
 return result;
}
