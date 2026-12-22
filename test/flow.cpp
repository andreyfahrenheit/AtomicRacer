// Перевірка меню/рівнів/життів/рекорду: автопілот + натискання A.
#include <stdio.h>
#include <stdlib.h>
#include "Arduboy2.h"
#define setup ino_setup
#define loop ino_loop
#include "../AtomicRacer/AtomicRacer.ino"
void dump(const char* fn){ FILE* f=fopen(fn,"wb"); if(!f){ fprintf(stderr,"не можу записати %s (створіть папку out)\n",fn); return; } fprintf(f,"P5 128 64 255\n"); for(int y=0;y<64;y++) for(int x=0;x<128;x++) fputc((arduboy.buf[(y>>3)*128+x]>>(y&7))&1?255:0,f); fclose(f); }
int main(){ ino_setup(); uint8_t lastMode=99, lastState=99; int lastLevel=-1;
 for(int f=0;f<60000;f++){ uint8_t b=0;
  if(mode!=MODE_RACE || raceState>=2){ if((f%40)==0) b|=A_BUTTON; }
  else { if(f%30) b|=A_BUTTON; int32_t tgt=trackX(player.z)+12000; if(player.x<tgt-3000) b|=RIGHT_BUTTON; else if(player.x>tgt+3000) b|=LEFT_BUTTON; }
  arduboy.cur=b; ino_loop();
  if(mode!=lastMode||raceState!=lastState||level!=lastLevel){
    printf("f%-6d mode=%d level=%d state=%d lives=%d score=%d best=%u\n",f,mode,level+1,raceState,lives,score,best);
    lastMode=mode; lastState=raceState; lastLevel=level; }
  static int cap[8]={0}; int key=mode*3+(raceState==0?0:raceState==2?1:2);
  if(key<8 && !cap[key] && modeT>(mode==MODE_RACE?20:40) && (mode!=MODE_RACE||raceState!=1) && (mode!=MODE_RACE||stateT>1600||raceState==0)){ cap[key]=1; char n[32]; sprintf(n,"out/flow%d.pgm",key); dump(n); }
  if(mode==MODE_OVER && modeT>60){ printf("game over at %d, best=%u\n",f,best); break; }
 }}
