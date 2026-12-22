#include <stdio.h>
#include "Arduboy2.h"
#define setup ino_setup
#define loop ino_loop
#include "../AtomicRacer/AtomicRacer.ino"
void dump(const char* fn){ FILE* f=fopen(fn,"wb"); if(!f){ fprintf(stderr,"не можу записати %s (створіть папку out)\n",fn); return; } fprintf(f,"P5 128 64 255\n"); for(int y=0;y<64;y++) for(int x=0;x<128;x++) fputc((arduboy.buf[(y>>3)*128+x]>>(y&7))&1?255:0,f); fclose(f); }
int main(){ ino_setup(); best=123450;
 arduboy.cur=0; modeT=15; ino_loop(); dump("out/s_menu.pgm");
 mode=MODE_OVER; score=98760; newBest=true; modeT=47; ino_loop(); dump("out/s_over.pgm");
 mode=MODE_RACE; level=1; startLevel(); lives=3; for(int i=0;i<40;i++){ modeT=0; ino_loop(); } dump("out/s_level.pgm");
}
