/* nctdump: read-only dump/watch of Nuvoton NCT6776 GPIO config registers.
 * Static FreeBSD/amd64 binary, no libc. Never writes chip registers;
 * only the standard enter/exit config-mode and index-select sequence.
 * Usage: nctdump        one dump of GPIO banks (LDN 7, 8, 9, A)
 *        nctdump -w     watch those banks: print registers that change
 *        nctdump -a     watch everything: global regs 20-2F and CR30-FF of LDN 0-17
 *        nctdump -l NN  one dump of CR30-FF of logical device NN (hex, e.g. 0b)
 */
#define EFER 0x2e
#define EFDR 0x2f

#ifdef MOCK
static unsigned char mock[16][256]; static int cur_ldn, idx, ticks;
static void outb(unsigned short p, unsigned char v){ if(p==EFER) idx=v; else if(idx==7) cur_ldn=v&15; }
static unsigned char inb(unsigned short p){ if(idx==0x20) return 0xc3; if(idx==0x21) return 0x33;
  if(cur_ldn==9 && idx==0xf1) return (ticks>3&&ticks<6)?0xfd:0xff; return mock[cur_ldn][idx]^idx; }
#else
static inline void outb(unsigned short p, unsigned char v){ __asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p)); }
static inline unsigned char inb(unsigned short p){ unsigned char v; __asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p)); return v; }
#endif

static long sc(long n, long a, long b, long c) {
	long r; char cf;
	register long d __asm__("rdx") = c;
	__asm__ volatile("syscall; setc %1" : "=a"(r), "=r"(cf), "+r"(d)
	    : "a"(n), "D"(a), "S"(b) : "rcx", "r8", "r9", "r10", "r11", "memory", "cc");
	return cf ? -r : r;
}
#ifdef LINUXTEST
#define SYS_exit 60
#define SYS_write 1
#define SYS_open 2
#define SYS_nanosleep 35
#else
#define SYS_exit 1
#define SYS_write 4
#define SYS_open 5
#define SYS_nanosleep 240
#endif

static void wr(const char *s){ long n=0; while(s[n]) n++; sc(SYS_write,1,(long)s,n); }
static char hx[]="0123456789abcdef";
static void hex2(unsigned v){ char b[3]={hx[(v>>4)&15],hx[v&15],0}; wr(b); }
static void sleep_ms(long ms){ long ts[2]={ms/1000,(ms%1000)*1000000L}; sc(SYS_nanosleep,(long)ts,0,0); }
#ifdef MOCK
static void ticktock(void){ ticks++; }
#else
static void ticktock(void){}
#endif

static void enter(void){ outb(EFER,0x87); outb(EFER,0x87); }
static void leave(void){ outb(EFER,0xaa); }
/* 0xAA on the index port is the exit-config key, so never use it as an index. */
static unsigned char rd(unsigned char r){ if (r == 0xaa) return 0xff; outb(EFER,r); return inb(EFDR); }

/* LDN 7: GPIO6/7/8, LDN 8: GPIO0/1 + WDT1, LDN 9: GPIO2-5, LDN A: ACPI */
static const unsigned char ldns[] = {7, 8, 9, 10};
#define NL 4
static unsigned char snap[NL][64]; /* [0]=CR30, [32..63]=CR E0..FF */
#define NA 0x18
static unsigned char asnap[NA][256], anow[NA][256], gsnap[16], gnow[16];
static void takeall(unsigned char a[NA][256], unsigned char g[16]) {
	enter();
	for (int r = 0; r < 16; r++) g[r] = rd(0x20 + r);
	for (int l = 0; l < NA; l++) {
		outb(EFER,0x07); outb(EFDR,l);
		for (int r = 0x30; r < 0x100; r++) a[l][r] = rd(r);
	}
	leave();
}
static void watchall(void) {
	takeall(asnap, gsnap);
	wr("watching ALL logical devices every 100 ms; Ctrl+C to stop\n");
	for (;;) {
		sleep_ms(100); ticktock();
		takeall(anow, gnow);
		for (int r = 0; r < 16; r++) if (gnow[r] != gsnap[r]) {
			wr("GLOBAL CR "); hex2(0x20+r); wr(": "); hex2(gsnap[r]); wr(" -> "); hex2(gnow[r]); wr("\n");
			gsnap[r] = gnow[r];
		}
		for (int l = 0; l < NA; l++) for (int r = 0x30; r < 0x100; r++) if (anow[l][r] != asnap[l][r]) {
			wr("LDN "); hex2(l); wr(" CR "); hex2(r); wr(": "); hex2(asnap[l][r]); wr(" -> "); hex2(anow[l][r]); wr("\n");
			asnap[l][r] = anow[l][r];
		}
#ifdef MOCK
		if (ticks > 8) sc(SYS_exit,0,0,0);
#endif
	}
}

static int hexval(const char *s) {
	int v = 0, n = 0;
	for (; *s; s++, n++) {
		char c = *s; int d;
		if (c >= '0' && c <= '9') d = c - '0';
		else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
		else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
		else return -1;
		v = v * 16 + d;
	}
	return (n == 0 || v > 0x17) ? -1 : v;
}
static void dumpldn(int l) {
	static unsigned char a[256];
	enter();
	outb(EFER,0x07); outb(EFDR,l);
	for (int r = 0x30; r < 0x100; r++) a[r] = rd(r);
	leave();
	wr("LDN "); hex2(l);
	for (int r = 0x30; r < 0x100; r++) {
		if ((r & 15) == 0) { wr("\n  "); hex2(r); wr(":"); }
		wr(" "); hex2(a[r]);
	}
	wr("\n");
	sc(SYS_exit,0,0,0);
}

static void take(unsigned char s[NL][64]) {
	enter();
	for (int i = 0; i < NL; i++) {
		outb(EFER,0x07); outb(EFDR,ldns[i]);
		s[i][0] = rd(0x30);
		for (int r = 0; r < 32; r++) s[i][32+r] = rd(0xe0 + r);
	}
	leave();
}

void cmain(long *sp) {
	int argc = (int)sp[0]; char **argv = (char **)(sp + 1);
	int watch = (argc > 1 && argv[1][0]=='-' && argv[1][1]=='w');
#ifndef MOCK
	if (sc(SYS_open,(long)"/dev/io",2,0) < 0) { wr("cannot open /dev/io (run as root)\n"); sc(SYS_exit,1,0,0); }
#endif
	enter(); unsigned id = (rd(0x20)<<8) | rd(0x21); leave();
	wr("chip id 0x"); hex2(id>>8); hex2(id&0xff); wr("\n");
	if ((id & 0xfff0) != 0xc330) { wr("not an NCT6776 (expected 0xc33x), stopping\n"); sc(SYS_exit,2,0,0); }

	if (argc > 1 && argv[1][0]=='-' && argv[1][1]=='a') watchall();
	if (argc > 1 && argv[1][0]=='-' && argv[1][1]=='l') {
		int l = argc > 2 ? hexval(argv[2]) : -1;
		if (l < 0) { wr("usage: nctdump -l NN, NN = logical device 00-17 in hex\n"); sc(SYS_exit,1,0,0); }
		dumpldn(l);
	}
	take(snap);
	for (int i = 0; i < NL; i++) {
		wr("LDN "); hex2(ldns[i]); wr("  30:"); hex2(snap[i][0]);
		for (int r = 0; r < 32; r++) {
			if ((r & 15) == 0) { wr("\n  "); hex2(0xe0+r); wr(":"); }
			wr(" "); hex2(snap[i][32+r]);
		}
		wr("\n");
	}
	if (!watch) sc(SYS_exit,0,0,0);
	wr("watching every 100 ms, press the button; Ctrl+C to stop\n");
	static unsigned char now[NL][64];
	for (;;) {
		sleep_ms(100); ticktock();
		take(now);
		for (int i = 0; i < NL; i++) for (int r = 0; r < 64; r++) {
			if (r > 0 && r < 32) continue;
			if (now[i][r] != snap[i][r]) {
				wr("LDN "); hex2(ldns[i]); wr(" CR "); hex2(r ? 0xe0 + r - 32 : 0x30);
				wr(": "); hex2(snap[i][r]); wr(" -> "); hex2(now[i][r]); wr("\n");
				snap[i][r] = now[i][r];
			}
		}
#ifdef MOCK
		if (ticks > 8) sc(SYS_exit,0,0,0);
#endif
	}
}

__asm__(".globl _start\n_start:\n\txor %rbp,%rbp\n\tand $-16,%rsp\n\tcall cmain\n\tmov $1,%edi\n\tmov $1,%eax\n\tsyscall\n\thlt\n");
__asm__(".section .note.tag,\"a\",@note\n.p2align 2\n.long 8,4,1\n.asciz \"FreeBSD\"\n.p2align 2\n.long 1403000\n.text\n");
