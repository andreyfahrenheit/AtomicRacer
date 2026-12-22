#include <stdio.h>
#include <stdlib.h>
#include "Arduboy2.h"
#define setup ino_setup
#define loop ino_loop
#include "../AtomicRacer/AtomicRacer.ino"
void dump(const char* fn){ FILE* f=fopen(fn,"wb"); if(!f){ fprintf(stderr,"не можу записати %s (створіть папку out)\n",fn); return; } fprintf(f,"P5 128 64 255\n"); for(int y=0;y<64;y++) for(int x=0;x<128;x++) fputc((arduboy.buf[(y>>3)*128+x]>>(y&7))&1?255:0,f); fclose(f); }
int main(int argc,char**argv){ ino_setup(); int lane=atoi(argv[1]); int lastLap=1;
  for(int f=0;f<6000;f++){ uint8_t b=0; int t=f*33;
    if(t>3000) b|=A_BUTTON;
    int32_t tgt = trackX(player.z) + lane;
    if(player.x < tgt-3000) b|=RIGHT_BUTTON; else if(player.x > tgt+3000) b|=LEFT_BUTTON;
    arduboy.cur=b; ino_loop();
    if(lapIdx!=lastLap){ printf("lap %d at %.1fs, time left %.1f score %d\n",lastLap,f*0.033,timeLeft/1000.0,score); lastLap=lapIdx; }
    for(int k=2;k<argc;k++) if(atoi(argv[k])==f){ char fn[64]; sprintf(fn,"out/r_%d.pgm",f); dump(fn);}
    if(raceState>=2){ printf("END state=%d at frame %d (%.1fs) score=%d timeLeft=%d\n",raceState,f,f*0.033,score,timeLeft); dump("out/end.pgm"); break; }
  } }
