#include <stdio.h>
#include <stdlib.h>
#include "Arduboy2.h"
#define setup ino_setup
#define loop ino_loop
#include "../AtomicRacer/AtomicRacer.ino"
void dump(const char* fn){ FILE* f=fopen(fn,"wb"); if(!f){ fprintf(stderr,"не можу записати %s (створіть папку out)\n",fn); return; } fprintf(f,"P5 128 64 255\n"); for(int y=0;y<64;y++) for(int x=0;x<128;x++) fputc((arduboy.buf[(y>>3)*128+x]>>(y&7))&1?255:0,f); fclose(f); }
static int walls=0;
int main(int argc,char**argv){ ino_setup(); level=atoi(argv[1]); startLevel(); int32_t startTime=timeLeft; if(argc>3) nTraffic=1; int shot=atoi(argv[2]);
 for(int f=0;f<9000;f++){ uint8_t b=0; if(f*33>3000) b|=A_BUTTON;
  { static int32_t pj=0; int32_t look=player.z+16384; int32_t tgt=trackX(look)-trackX(player.z)+player.J*0+12000; // ціль на відстані попереду
    int32_t err=(trackX(player.z)+((trackW(player.z)*191)>>9)/2*1)-player.x; int32_t vl=player.J-pj; pj=player.J;
    int32_t want=err/6 - vl*3 + (trackX(look)-trackX(player.z))/8; (void)tgt;
    if(want>600) b|=RIGHT_BUTTON; else if(want<-600) b|=LEFT_BUTTON; }
   if(player.x<=(trackX(player.z)-((trackW(player.z)*191)>>8))+5324+10 || player.x>=(trackX(player.z)+((trackW(player.z)*191)>>8))-5324-10) walls++;
  if(argc>3) traffic[0].bump=1000; arduboy.cur=b; gameStep(33,(Input){!!(b&LEFT_BUTTON),!!(b&RIGHT_BUTTON),!!(b&A_BUTTON),false}); render(); drawHUD();
  if(f==shot){ char n[32]; sprintf(n,"out/lv%d.pgm",level); dump(n);}
  if(raceState>=2){ printf("walls=%d ",walls); printf("level %d: state=%d at %.1fs, timeLeft %.1f, start time %.1f lap+ %.1f traffic %d\n",level+1,raceState,f*0.033,timeLeft/1000.0,startTime/1000.0,lapAdd/1000.0,nTraffic); break;} } }
