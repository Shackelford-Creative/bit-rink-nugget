/* SPDX-License-Identifier: GPL-2.0-only */
/* harness.c: runs rink.c on a simulated 68000 (Musashi) and counts its cycles.
 *
 *   [LISA=1] harness RINK.bin FRAMES [DIR EVERY]
 *
 * rink.c writes 0, 1 and 2 to one address as it starts a frame, has done the
 * rules, and has drawn it; the time between is what each took. With DIR, every
 * EVERYth frame is saved there. Kept as a record: README.md. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "m68k.h"
static unsigned char mem[1<<20]; static int W=512,H=342; static double HZ=7833600.0;
static unsigned long long done; static unsigned long long t_mark;
static unsigned long long logic_sum, draw_sum, logic_max, draw_max, frame_max; static int frames, maxframes, dumpevery; static unsigned long pagereg; static const char *dumpdir;
static unsigned long long now(void){ return done + m68k_cycles_run(); }
/* what the 68000 reads and writes: Musashi calls these */
unsigned int m68k_read_memory_8(unsigned int a){a&=0xFFFFFF;return a<sizeof mem?mem[a]:0;}
unsigned int m68k_read_memory_16(unsigned int a){return m68k_read_memory_8(a)<<8|m68k_read_memory_8(a+1);}
unsigned int m68k_read_memory_32(unsigned int a){return m68k_read_memory_16(a)<<16|m68k_read_memory_16(a+2);}
unsigned int m68k_read_disassembler_16(unsigned int a){return m68k_read_memory_16(a);}
unsigned int m68k_read_disassembler_32(unsigned int a){return m68k_read_memory_32(a);}
void m68k_write_memory_8(unsigned int a,unsigned int v){a&=0xFFFFFF;if(a<sizeof mem)mem[a]=v;}
void m68k_write_memory_16(unsigned int a,unsigned int v){m68k_write_memory_8(a,v>>8);m68k_write_memory_8(a+1,v);}
static unsigned long long l_this;
void m68k_write_memory_32(unsigned int a,unsigned int v){
	a&=0xFFFFFF;
	if(a==0xF00008){pagereg=v;return;}
	if(a==0xF00000){ unsigned long long t=now(),d=t-t_mark; t_mark=t;
		if(v==1){logic_sum+=d;if(d>logic_max)logic_max=d;l_this=d;}
		if(v==2){draw_sum+=d;if(d>draw_max)draw_max=d;if(d+l_this>frame_max)frame_max=d+l_this;
			if(dumpdir&&frames%dumpevery==0){char n[256];snprintf(n,sizeof n,"%s/f%05d.pbm",dumpdir,frames);FILE*f=fopen(n,"wb");fprintf(f,"P4\n%d %d\n",W,H);fwrite(mem+pagereg,1,(W/8)*H,f);fclose(f);}
			if(++frames>=maxframes)m68k_end_timeslice();}
		return;}
	m68k_write_memory_16(a,v>>16);m68k_write_memory_16(a+2,v);
}
/* runs it for so many frames, and prints the totals */
int main(int c,char**v){
	FILE*f=fopen(v[1],"rb"); fread(mem+0x1000,1,sizeof mem-0x1000,f); fclose(f);
	maxframes=atoi(v[2]); if(getenv("LISA")){W=720;H=364;HZ=5000000.0;} dumpdir=c>3?v[3]:0; dumpevery=c>4?atoi(v[4]):1;
	mem[1]=0x08;mem[6]=0x10; /* SP=0x80000 PC=0x1000 */
	m68k_init(); m68k_set_cpu_type(M68K_CPU_TYPE_68000); m68k_pulse_reset();
	while(frames<maxframes) done+=m68k_execute(20000);
	double raw=HZ/60.15;
	printf("frames %d\n logic avg %llu max %llu cycles\n draw  avg %llu max %llu cycles\n frame avg %llu max %llu cycles\n", frames,logic_sum/frames,logic_max,draw_sum/frames,draw_max,(logic_sum+draw_sum)/frames,frame_max);
	printf(" one 60 Hz blank = %.0f cycles raw; avg frame uses %.1f%%, worst %.1f%%\n",raw,100.0*(logic_sum+draw_sum)/frames/raw,100.0*frame_max/raw);
	return 0;
}
