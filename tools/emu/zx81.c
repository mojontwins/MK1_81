/* minimal headless ZX81 (16K, SLOW mode) for timing. Screens are captured from what the display actually executes. */
#include "z80.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int z80_nmi (Z80 *z);
static uint8_t mem[65536], keys[8]; static Z80 z; static int nmi=0, vs=0, pal=1;
static uint64_t fprev=0,T=0, frames=0, vstart=0;
static uint8_t cap[400][64]; static int capn[400], line=0, lines_last=0; 
/* The counter of pixel lines in the ULA: +1 with each hsync, and 0 while there is vsync, up to the end of the
   OUT which ends it. In the ROM the hsync comes in the last T of that OUT, and does not count. */
static int lnctr=0, capl[400], lastl[400], vs_left=0; static uint64_t lnt=0, vsend=0, hs=207;
static void hsync(uint64_t t){ if(t-lnt<100) return; lnt=t; lnctr=vs||t<=vsend?0:(lnctr+1)&7; }

static uint8_t last[400][64]; static int lastn[400];
static uint8_t in_(uint16_t p){ if(p&1) return 0xff; uint8_t v=0x1f; for(int i=0;i<8;i++) if(!((p>>(8+i))&1)) v&=~keys[i]; if(!nmi&&!vs){vs=1;vstart=T;lnctr=0;} return v|0xa0|(pal?0x40:0); }
static void out_(uint16_t p,uint8_t v){ if(!(p&2)) nmi=0; if(!(p&1)) nmi=1; if(vs){ vs=0; vsend=T+11; if(T-vstart>1000){ frames++; vs_left=(int)(hs-T); memcpy(last,cap,sizeof cap); memcpy(lastl,capl,sizeof capl); memcpy(lastn,capn,sizeof capn); lines_last=line; line=0; memset(capn,0,sizeof capn);} } }
static const char*rows[8]={"\1ZXCV","ASDFG","QWERT","12345","09876","POIUY","!LKJH","_.MNB"};
static void setkeys(const char*s){ memset(keys,0,8); for(;*s;s++) for(int r=0;r<8;r++) for(int b=0;b<5;b++) if(rows[r][b]==*s) keys[r]|=1<<b; }
static void shot(const char*fn){ FILE*f=fopen(fn,"wb"); int h=0,idx[400]; for(int i=0;i<400;i++) if(lastn[i]>=32) idx[h++]=i; fprintf(f,"P5 256 192 255\n"); static uint8_t im[192][256]; memset(im,128,sizeof im);
  for(int y=0;y<h&&y<192;y++) for(int c=0;c<32;c++){ uint8_t ch=last[idx[y]][c], b=mem[0x1e00+(ch&63)*8+lastl[idx[y]]]; if(ch&128) b=~b; for(int x=0;x<8;x++) im[y][c*8+x]=(b>>(7-x))&1?0:255; } fwrite(im,1,sizeof im,f); fclose(f); printf("shot %s: %d picture lines, the first one is line %d of its characters, vsync ended %d T before a hsync\n",fn,h,h?lastl[idx[0]]:-1,vs_left); }
int main(int c,char**v){
  FILE*f=fopen(v[1],"rb"); fread(mem,1,8192,f); fclose(f); memcpy(mem+8192,mem,8192);
  f=fopen(v[2],"rb"); fread(mem+0x4009,1,16000,f); fclose(f);
  uint64_t maxf=atoi(v[3]); int nm=0,nk=0,ns=0,from=0,verb=0,np=0,lm=-1,w0=-1,w1=-1; uint16_t mk[64]; uint64_t cnt[64]={0},lt[64]={0};
  struct{int a,b;char k[16];}ks[64]; struct{int f;char n[128];}sh[64]; int poke[32][3]; int dmp=0,dl=0; int tr[16],ntr=0; uint16_t iywant=0; int badiy=0; uint64_t stopn=0; char*route=0; int routing=0;
  for(int i=4;i<c;i++){ if(!strcmp(v[i],"-m")) mk[nm++]=strtol(v[++i],0,16); else if(!strcmp(v[i],"-k")){sscanf(v[++i],"%d-%d:%15s",&ks[nk].a,&ks[nk].b,ks[nk].k);nk++;} else if(!strcmp(v[i],"-s")){sscanf(v[++i],"%d:%127s",&sh[ns].f,sh[ns].n);ns++;} else if(!strcmp(v[i],"-from"))from=atoi(v[++i]); else if(!strcmp(v[i],"-v"))verb=1; else if(!strcmp(v[i],"-ntsc"))pal=0; else if(!strcmp(v[i],"-n"))stopn=atoi(v[++i]); else if(!strcmp(v[i],"-r"))route=v[++i]; else if(!strcmp(v[i],"-t"))tr[ntr++]=strtol(v[++i],0,16); else if(!strcmp(v[i],"-d"))sscanf(v[++i],"%x:%d",&dmp,&dl); else if(!strcmp(v[i],"-poke")){sscanf(v[++i],"%d:%x=%d",&poke[np][0],&poke[np][1],&poke[np][2]);np++;} }
  static uint8_t b1[9]={0xFF,0x80,0xFC,0x7F,0,0x80,0,0xFE,0xFF}, b2[4]={0x76,0x06,0,0x3e}; memcpy(mem+0x4000,b1,9); memcpy(mem+0x7ffc,b2,4);
  z80_reset(&z); z.mem=mem; z.in=in_; z.out=out_; z.rom_protect=1;
  z.a=0x0b;z.c=0xff;z.d=0x43;z.e=0x99;z.h=0xc3;z.l=0x99;z.a_=0xe2;z.f_=0xa1;z.b_=0x81;z.c_=2;z.e_=0x2b;z.f=z.b=z.d_=z.h_=z.l_=0;z.i=0x1e;z.im=1;z.r=0xca;z.ix=0x281;z.iy=0x4000;z.sp=0x7ffc;z.pc=0x207;
  uint64_t of=-1,Tf=0,user=0,uf=0; int depth=0; uint64_t tinpic=0;
  while(!(stopn&&nm&&cnt[0]>=stopn) && frames<maxf && T<maxf*200000ull){
    if(frames!=of){ of=frames; if((int)frames==from){Tf=T;uf=user;memset(cnt,0,sizeof cnt);} static const char*k; k=""; for(int i=0;i<nk;i++) if((int)frames>=ks[i].a&&(int)frames<=ks[i].b)k=ks[i].k; if(!routing)setkeys(k); for(int i=0;i<ns;i++) if(sh[i].f==(int)frames)shot(sh[i].n); for(int i=0;i<np;i++) if(poke[i][0]==(int)frames)mem[poke[i][1]]=poke[i][2]; }
    if(!z.halted) for(int i=0;i<nm;i++) if(z.pc==mk[i]){ cnt[i]++; if(i==0&&route&&(int)frames>=from){ char kk[16]; int q=0; routing=*route!=0; while(*route&&*route!=','&&q<15)kk[q++]=*route++; kk[q]=0; if(*route)route++; setkeys(kk); } if(ntr&&i==0&&(int)frames>=from){ printf("f%llu",(unsigned long long)frames); for(int q=0;q<ntr;q++) printf(" %04x=%d",tr[q],mem[tr[q]]|mem[(uint16_t)(tr[q]+1)]<<8); printf("\n"); } if(verb&&(int)frames>=from) printf("%04x f%llu T%llu since-same %llu since-prev %llu user-since-prev %llu\n",mk[i],(unsigned long long)frames,(unsigned long long)T,(unsigned long long)(T-lt[i]),lm>=0?(unsigned long long)(T-lt[lm]):0ull,(unsigned long long)(user-uf)); lt[i]=T; lm=i; uf=(verb?user:uf); }
    if(z.iy!=0x4000){ if(!badiy++) printf("IY changed to %04x at pc %04x, frame %llu\n",z.iy,z.pc,(unsigned long long)frames); }
    int t; uint16_t pc=z.pc;
    if(pc>=0x8000&&!z.halted){ uint8_t b=mem[pc&0x7fff]; if(!(b&0x40)&&line<400&&capn[line]<64){ if(!capn[line]) capl[line]=lnctr; cap[line][capn[line]++]=b; } }
    if(nmi&&z.halted){ if(T<hs) T=hs; t=0; } else t=z80_step(&z);
    T+=t; if(nmi && pc>=0x4009 && pc<0x8000) user+=t;
    if(!nmi&&z.iff1&&!(z.r&0x40)){ int q=z80_interrupt(&z,0xff); if(q){ T+=q; hs=T+207-13; hsync(T); if(line<399) line++; } }
    if(T>=hs){ while(hs<=T){ hsync(hs); hs+=207; } if(nmi) T+=z80_nmi(&z); }
  }
  double s=(T-Tf)/3250000.0; printf("frames %llu  %.1f T/frame  %.2f Hz  pc %04x sp %04x\n",(unsigned long long)frames,(double)(T-Tf)/(frames-from),(frames-from)/s,z.pc,z.sp);
  if(!verb) printf("user T/frame %.0f\n",(double)(user-uf)/(frames-from));
  for(int i=0;i<nm;i++) printf("mark %04x: %llu hits, %.2f/s, %.2f frames each\n",mk[i],(unsigned long long)cnt[i],cnt[i]/s,cnt[i]?(double)(frames-from)/cnt[i]:0);
  for(int i=0;i<dl;i++) printf("%02x%s",mem[(dmp+i)&0xffff],i%32==31?"\n":" ");
  return 0; }
