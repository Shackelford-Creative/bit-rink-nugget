/* SPDX-License-Identifier: GPL-2.0-only */
/* Bit Rink speed test for Nugget Linux (Mac Plus: 68000, 512x342, 1 bit).
 * Same drawing method as Nugget's sdk/template/game.c: two pages, only
 * what moved is redrawn. Here the page flip and blank wait are stubbed so
 * the 68000's cycles can be counted. NSK skaters (incl. 2 goalies if >=4).
 * This is a record of the first measurements (README.md), and none of it is in
 * the game: what it has of hockey is only enough to keep the 68000 as busy. */
#ifndef NSK
#define NSK 2
#endif
#ifdef LISA
#define SW 720
#define SH 364
#define STRIDE 90
#define SPB 4          /* sprite bytes a row: 24 px + shift */
#else
#define SW 512
#define SH 342
#define STRIDE 64
#define SPB 3
#endif
#define PAGESZ (STRIDE*SH)
typedef unsigned char u8;
typedef unsigned short u16;
/* harness.c's two addresses: where the frame has got to, and the page that shows */
#define MARK (*(volatile unsigned long *)0xF00000)
#define PAGEREG (*(volatile unsigned long *)0xF00008)
static u8 *const page[2] = { (u8 *)0x40000, (u8 *)0x48000 };
static u8 *const bg = (u8 *)0x50000;	/* the empty rink */

void *memcpy(void *d, const void *s, unsigned long n){u8*a=d;const u8*b=s;while(n--)*a++=*b++;return d;}
void *memset(void *d, int c, unsigned long n){u8*a=d;while(n--)*a++=c;return d;}

/* ---- rink art, drawn once into bg (speed doesn't matter) ---- */
/* a pixel; lines across and down; a circle, or some quarters of one */
static void pset(int x,int y){ if((unsigned)x<SW&&(unsigned)y<SH) bg[y*STRIDE+(x>>3)]|=0x80>>(x&7); }
static void hline(int x0,int x1,int y){for(;x0<=x1;x0++)pset(x0,y);}
static void vline(int x,int y0,int y1,int dash){for(;y0<=y1;y0++)if(!dash||(y0&4))pset(x,y0);}
static void circle(int cx,int cy,int r,int quad){ /* midpoint; quad mask 1=TL 2=TR 4=BL 8=BR */
	int x=r,y=0,e=1-r;
	while(x>=y){
		if(quad&8){pset(cx+x,cy+y);pset(cx+y,cy+x);}
		if(quad&4){pset(cx-x,cy+y);pset(cx-y,cy+x);}
		if(quad&2){pset(cx+x,cy-y);pset(cx+y,cy-x);}
		if(quad&1){pset(cx-x,cy-y);pset(cx-y,cy-x);}
		y++; if(e<0)e+=2*y+1; else{x--;e+=2*(y-x)+1;}
	}
}
#ifdef LISA
#define RX0 16
#define RX1 703
#define RY0 56
#define RY1 347
#define CR 40
#define GLX0 72
#define GLX1 647
#define SPW 24
#else
#define RX0 16
#define RX1 495
#define RY0 40
#define RY1 325
#define CR 40
#define GLX0 56
#define GLX1 455
#define SPW 16
#endif
/* the middle, the goal's posts and the blue lines */
#define CX ((RX0+RX1)/2)
#define CY ((RY0+RY1)/2+1)
#define GY0 (CY-20)
#define GY1 (CY+20)
#define BL0 (CX-(RX1-RX0)/6)
#define BL1 (CX+(RX1-RX0)/6)
/* the whole rink, into bg */
static void draw_rink(void){
	int t,i;
	for(t=0;t<3;t++){ /* boards, 3 px thick */
		hline(RX0+CR,RX1-CR,RY0+t);hline(RX0+CR,RX1-CR,RY1-t);
		vline(RX0+t,RY0+CR,RY1-CR,0);vline(RX1-t,RY0+CR,RY1-CR,0);
		circle(RX0+CR,RY0+CR,CR-t,1);circle(RX1-CR,RY0+CR,CR-t,2);
		circle(RX0+CR,RY1-CR,CR-t,4);circle(RX1-CR,RY1-CR,CR-t,8);
	}
	vline(CX,RY0+3,RY1-3,0);vline(CX+1,RY0+3,RY1-3,0);          /* centre line */
	vline(BL0,RY0+3,RY1-3,1);vline(BL0+1,RY0+3,RY1-3,1);          /* blue lines (dashed) */
	vline(BL1,RY0+3,RY1-3,1);vline(BL1+1,RY0+3,RY1-3,1);
	vline(GLX0,RY0+14,RY1-14,0);vline(GLX1,RY0+14,RY1-14,0);    /* goal lines */
	circle(CX,CY,36,15);circle(CX+1,CY,36,15);
	for(i=0;i<4;i++){int cx=i&1?GLX1-60:GLX0+60,cy=i&2?CY+77:CY-77;circle(cx,cy,26,15);}
	for(i=0;i<2;i++){ /* nets */
		int x0=i?GLX1:GLX0-12,x1=x0+12,y;
		hline(x0,x1,GY0);hline(x0,x1,GY1);vline(i?x1:x0,GY0,GY1,0);
		for(y=GY0+3;y<GY1;y+=3)for(t=x0+1+(y&1);t<x1;t+=2)pset(t,y);
		circle(i?GLX1:GLX0,CY,22,i?5:10);                       /* crease */
	}
}

/* ---- sprites: 16 wide, drawn at any x through a mask ---- */
#define SPH 18
static const u16 sk_mask[SPH]={0x03C0,0x07E0,0x0FF0,0x0FF0,0x07E0,0x1FF8,0x3FFC,0x7FFE,0x7FFE,0x7FFE,0x3FFC,0x1FF8,0x0FF0,0x0FF0,0x1E78,0x1E7E,0x3E7F,0x3C3E};
static const u16 sk_solid[SPH]={0x0000,0x03C0,0x07E0,0x07E0,0x03C0,0x0FF0,0x1FF8,0x3FFC,0x3E7C,0x3FFC,0x1FF8,0x0FF0,0x07E0,0x0660,0x0C30,0x0C3C,0x1C3E,0x181C};
static const u16 sk_open[SPH]={0x0000,0x03C0,0x0420,0x0420,0x03C0,0x0C30,0x1008,0x2184,0x2244,0x2184,0x1008,0x0810,0x0660,0x0660,0x0C30,0x0C3C,0x1C3E,0x181C};
static const u8 digit[10][7]={{0x70,0x88,0x98,0xA8,0xC8,0x88,0x70},{0x20,0x60,0x20,0x20,0x20,0x20,0x70},{0x70,0x88,0x08,0x10,0x20,0x40,0xF8},{0xF8,0x10,0x20,0x10,0x08,0x88,0x70},{0x10,0x30,0x50,0x90,0xF8,0x10,0x10},{0xF8,0x80,0xF0,0x08,0x08,0x88,0x70},{0x30,0x40,0x80,0xF0,0x88,0x88,0x70},{0xF8,0x08,0x10,0x20,0x40,0x40,0x40},{0x70,0x88,0x88,0x70,0x88,0x88,0x70},{0x70,0x88,0x88,0x78,0x08,0x10,0x60}};

static u8 pre[3][8][SPH][2*SPB];	/* each picture at each of a byte's 8 pixels: masks, then black */
/* a row of a picture at the top of 32 bits, as wide as this screen wants it */
static unsigned long widen(u16 v){
#ifdef LISA
	unsigned long w=0;int b; /* (no division: the 68000 has none fast) 16 px -> 24 px for the Lisa's tall pixels */
	int src=0,acc=0; for(b=0;b<24;b++){ if(v&(0x8000>>src)) w|=0x800000UL>>b; acc+=2; if(acc>=3){acc-=3;src++;} }
	return w<<8;
#else
	return (unsigned long)v<<16;
#endif
}
/* fills in pre for one picture */
static void prep1(int id,const u16*img,const u16*msk,int h){int sh,r,k;
	for(sh=0;sh<8;sh++)for(r=0;r<h;r++){unsigned long m=~(widen(msk[r])>>sh),v=widen(img[r])>>sh;u8*e=pre[id][sh][r];
		for(k=0;k<SPB;k++){e[k]=m>>(24-8*k);e[SPB+k]=v>>(24-8*k);}}}
/* a picture over what's there */
static void blit(u8 *q,int stride,int sh,int id,int h){
	const u8 *e=pre[id][sh][0];
	for(;h;h--,q+=stride,e+=2*SPB){ q[0]=(q[0]&e[0])|e[SPB]; q[1]=(q[1]&e[1])|e[SPB+1]; q[2]=(q[2]&e[2])|e[SPB+2];
#if SPB==4
		q[3]=(q[3]&e[3])|e[SPB+3];
#endif
	}
}
#define BLIT(p,x,y,id,img,msk,h) blit((p)+(y)*STRIDE+((x)>>3),STRIDE,(x)&7,id,h)
static void restore(u8 *p,int x,int y,int h){ /* put the rink back under a sprite */
	u8 *q=p+y*STRIDE+(x>>3); const u8 *s=bg+y*STRIDE+(x>>3);
	for(;h;h--,q+=STRIDE,s+=STRIDE){q[0]=s[0];q[1]=s[1];q[2]=s[2];
#if SPB==4
		q[3]=s[3];
#endif
	}
}
static void draw_digit(u8 *p,int bx,int y,int d){ /* byte-aligned, double size */
	int r; for(r=0;r<7;r++){u8 g=digit[d][r];u16 w=0;int b;
		for(b=0;b<8;b++)if(g&(0x80>>b))w|=0xC000>>(2*b);
		u8 *q=p+(y+2*r)*STRIDE+bx; q[0]=w>>8;q[1]=w;q[STRIDE]=w>>8;q[STRIDE+1]=w;}
}

/* ---- the game: positions in 1/16 pixel, all 16-bit maths ---- */
struct sk { short x,y,vx,vy; }; 
static struct sk sk[NSK];
static short pkx,pky,pvx,pvy;		/* the puck */
static short carrier=-1,cooldown,score[2];	/* who has it; steps till anyone can take it */
static unsigned short rnd=12345;
/* where each page has everything, to be put back before the next time */
static struct was { short x[NSK],y[NSK],px,py,s0,s1; } was[2];
#define F(v) ((v)<<4)
#define ABS(a) ((a)<0?-(a):(a))
#define NGOALIE (NSK>=4?2:0)
#define NOUT (NSK-NGOALIE)
/* everyone in place, the puck in the middle */
static void faceoff(void){
	int i;
	for(i=0;i<NOUT;i++){ int t=i&1,row=i>>1;
		sk[i].x=F(t?CX+34+row*40:CX-42-row*40); sk[i].y=F(CY-8+(row?(row&1?-60:60):0)); sk[i].vx=sk[i].vy=0;}
	for(i=NOUT;i<NSK;i++){sk[i].x=F(i&1?GLX1-20:GLX0+6);sk[i].y=F(CY-8);sk[i].vx=sk[i].vy=0;}
	pkx=F(CX-3);pky=F(CY-2);pvx=pvy=0;carrier=-1;cooldown=0;
}
/* one 60th of a second: everyone skates, bumps, carries, shoots; the puck slides and goes in */
static void step(void){
	int i,j,chaser[2]={-1,-1}; short best[2]={32767,32767};
	rnd=rnd*5+1; /* 16-bit */
	for(i=0;i<NOUT;i++){ short d=ABS(sk[i].x-pkx)+ABS(sk[i].y-pky); if(d<best[i&1]){best[i&1]=d;chaser[i&1]=i;} }
	for(i=0;i<NSK;i++){
		struct sk *s=&sk[i]; int t=i&1; short tx,ty,ax,ay;
		if(i>=NOUT){ tx=s->x; ty=pky-F(8); if(ty<F(GY0-6))ty=F(GY0-6); if(ty>F(GY1-14))ty=F(GY1-14); }
		else if(carrier==i){ tx=F(t?GLX0+30:GLX1-46); ty=F(CY-8)+((short)(rnd>>8)-128)*4; }
		else if(chaser[t]==i||(carrier>=0&&(carrier&1)!=t&&(i>>1)==1)){ tx=pkx-F(8); ty=pky-F(14); }
		else { int row=i>>1; tx=pkx+F(t?60:-60)+F((row&1)?-40:40); ty=F(row&1?CY-73:CY+67); }
		ax=tx>s->x?6:tx<s->x?-6:0; ay=ty>s->y?6:ty<s->y?-6:0;
		s->vx+=ax-(s->vx>>4); s->vy+=ay-(s->vy>>4);
		s->x+=s->vx>>1; s->y+=s->vy>>1;
		if(s->x<F(RX0+4)){s->x=F(RX0+4);s->vx=0;} if(s->x>F(RX1-SPW-4)){s->x=F(RX1-SPW-4);s->vx=0;}
		if(s->y<F(RY0+2)){s->y=F(RY0+2);s->vy=0;} if(s->y>F(RY1-SPH-3)){s->y=F(RY1-SPH-3);s->vy=0;}
	}
	for(i=0;i<NSK;i++)for(j=i+1;j<NSK;j++){ /* bump apart */
		short dx=sk[j].x-sk[i].x,dy=sk[j].y-sk[i].y;
		if(ABS(dx)<F(12)&&ABS(dy)<F(14)){ short px=dx<0?-F(1):F(1),py=dy<0?-F(1):F(1);
			sk[i].x-=px;sk[j].x+=px;sk[i].y-=py;sk[j].y+=py;
			if(carrier==i||carrier==j){ if(!(rnd&0x300)){carrier=-1;pvx=(short)(rnd>>9)-64;pvy=(short)(rnd&127)-64;cooldown=10;} } }
	}
	if(cooldown)cooldown--;
	if(carrier>=0){ struct sk *s=&sk[carrier]; int t=carrier&1;
		pkx=s->x+F(t?-2:14); pky=s->y+F(14);
		if(carrier>=NOUT||(t?s->x<F(GLX0+110):s->x>F(GLX1-126))||!(rnd&0x7f00)){ /* shoot */
			pvx=t?-F(6):F(6); pvy=(F(CY)-pky+((short)(rnd>>10)-32)*12)>>4; if(carrier>=NOUT)pvx=-pvx/2*3;
			carrier=-1;cooldown=12; }
	} else {
		pkx+=pvx;pky+=pvy; pvx-=pvx>>6; pvy-=pvy>>6;
		if(pky<F(RY0+4)){pky=F(RY0+4);pvy=-pvy;} if(pky>F(RY1-8)){pky=F(RY1-8);pvy=-pvy;}
		if(pkx<F(GLX0)&&pky>F(GY0)&&pky<F(GY1-4)){score[1]++;faceoff();return;}
		if(pkx>F(GLX1-6)&&pky>F(GY0)&&pky<F(GY1-4)){score[0]++;faceoff();return;}
		if(pkx<F(RX0+4)){pkx=F(RX0+4);pvx=-pvx;} if(pkx>F(RX1-10)){pkx=F(RX1-10);pvx=-pvx;}
		if(!cooldown)for(i=0;i<NSK;i++){ short dx=pkx-sk[i].x-F(6),dy=pky-sk[i].y-F(12);
			if(ABS(dx)<F(9)&&ABS(dy)<F(8)){carrier=i;break;} }
	}
}
static const u16 puck_m[5]={0x7C00,0xFE00,0xFE00,0xFE00,0x7C00},puck_i[5]={0x0000,0x7C00,0x7C00,0x7C00,0x0000};
#ifndef ONEPAGE
static void draw(u8 *p,struct was *w){
	int i;
	restore(p,w->px,w->py,5);
	for(i=0;i<NSK;i++)restore(p,w->x[i],w->y[i],SPH);
	for(i=0;i<NSK;i++){ w->x[i]=sk[i].x>>4; w->y[i]=sk[i].y>>4;
		BLIT(p,w->x[i],w->y[i],i&1,i&1?sk_open:sk_solid,sk_mask,SPH); }
	w->px=pkx>>4; w->py=pky>>4; BLIT(p,w->px,w->py,2,puck_i,puck_m,5);
	if(w->s0!=score[0]||w->s1!=score[1]){ w->s0=score[0];w->s1=score[1];
		draw_digit(p,STRIDE/2-4,8,score[0]%10); draw_digit(p,STRIDE/2+2,8,score[1]%10); }
}
#else
static u8 tmp[8*48];
static void one(u8 *p,int ox,int oy,int nx,int ny,int id,int h){
	int b0=(ox<nx?ox:nx)>>3,b1=((ox>nx?ox:nx)>>3)+SPB,y0=oy<ny?oy:ny,y1=(oy>ny?oy:ny)+h,w=b1-b0,r,k;
	if(w>8||y1-y0>48){ restore(p,ox,oy,h); BLIT(p,nx,ny,id,0,0,h); return; } /* (a jump: a faceoff) */
	{ const u8 *s=bg+y0*STRIDE+b0; u8 *t=tmp; for(r=y0;r<y1;r++,s+=STRIDE,t+=8)for(k=0;k<w;k++)t[k]=s[k]; }
	blit(tmp+(ny-y0)*8+((nx>>3)-b0),8,nx&7,id,h);
	{ u8 *q=p+y0*STRIDE+b0; const u8 *t=tmp; for(r=y0;r<y1;r++,q+=STRIDE,t+=8)for(k=0;k<w;k++)q[k]=t[k]; }
}
static void draw(u8 *p,struct was *w){
	int i,nx,ny;
	for(i=0;i<NSK;i++){ nx=sk[i].x>>4; ny=sk[i].y>>4; one(p,w->x[i],w->y[i],nx,ny,i&1,SPH); w->x[i]=nx; w->y[i]=ny; }
	nx=pkx>>4; ny=pky>>4; one(p,w->px,w->py,nx,ny,2,5); w->px=nx; w->py=ny;
	if(w->s0!=score[0]||w->s1!=score[1]){ w->s0=score[0];w->s1=score[1];
		draw_digit(p,STRIDE/2-4,8,score[0]%10); draw_digit(p,STRIDE/2+2,8,score[1]%10); }
}
#endif
int main(void){
	int k,back=1,i;
	draw_rink();
	prep1(0,sk_solid,sk_mask,SPH);prep1(1,sk_open,sk_mask,SPH);prep1(2,puck_i,puck_m,5);
	for(k=0;k<2;k++){ memcpy(page[k],bg,PAGESZ); was[k].s0=-1;
		for(i=0;i<NSK;i++){was[k].x[i]=100;was[k].y[i]=100;} was[k].px=100;was[k].py=100; }
	faceoff();
	MARK=0;
	for(;;){
		step(); MARK=1;
#ifdef ONEPAGE
		draw(page[0],&was[0]); PAGEREG=(unsigned long)page[0]; MARK=2; (void)back;
#else
		draw(page[back],&was[back]); PAGEREG=(unsigned long)page[back]; MARK=2;
		back^=1;
#endif
	}
}
