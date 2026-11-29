/* nctled: set one NCT6776 front-panel LED register and print old and new values.
 * Static FreeBSD/amd64 binary, no libc. WRITES chip registers, but only these:
 *   LDN 07 CR EC  GPIO7 multi-function select (bit 2: GP72 -> GRN_LED, bit 3: GP73 -> YLW_LED)
 *   LDN 0A CR F7  GRN_LED control (bit 7 AUTO_EN, bits 3-0 blink rate)
 *   LDN 0A CR F8  YLW_LED control (bit 5 polarity, bits 3-0 blink rate)
 * Usage: nctled LDN REG          read one register (hex)
 *        nctled LDN REG VALUE    write VALUE, then read it back (hex)
 * F7 and F8 are battery-backed: write the old value back to undo.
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

static void enter(void){ outb(EFER,0x87); outb(EFER,0x87); }
static void leave(void){ outb(EFER,0xaa); }
static unsigned char rd(unsigned char r){ outb(EFER,r); return inb(EFDR); }
static void wrreg(unsigned char r, unsigned char v){ outb(EFER,r); outb(EFDR,v); }
static int hexval(const char *s, int max) {
	int v = 0, n = 0;
	for (; *s; s++, n++) {
		char c = *s; int d;
		if (c >= '0' && c <= '9') d = c - '0';
		else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
		else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
		else return -1;
		v = v * 16 + d;
		if (v > max) return -1;
	}
	return n ? v : -1;
}
static void usage(void){
	wr("usage: nctled LDN REG [VALUE], hex; allowed: 07 ec, 0a f7, 0a f8\n");
	sc(SYS_exit,1,0,0);
}
void cmain(long *sp) {
	int argc = (int)sp[0]; char **argv = (char **)(sp + 1);
	if (argc != 3 && argc != 4) usage();
	int l = hexval(argv[1], 0x17), r = hexval(argv[2], 0xff), v = argc == 4 ? hexval(argv[3], 0xff) : -2;
	if (l < 0 || r < 0 || v == -1) usage();
	if (!((l == 7 && r == 0xec) || (l == 0xa && (r == 0xf7 || r == 0xf8)))) usage();
#ifndef MOCK
	if (sc(SYS_open,(long)"/dev/io",2,0) < 0) { wr("cannot open /dev/io (run as root)\n"); sc(SYS_exit,1,0,0); }
#endif
	enter(); unsigned id = (rd(0x20)<<8) | rd(0x21);
	if ((id & 0xfff0) != 0xc330) { leave(); wr("not an NCT6776 (expected 0xc33x), stopping\n"); sc(SYS_exit,2,0,0); }
	outb(EFER,0x07); outb(EFDR,l);
	unsigned char old = rd(r), now = old;
	if (v >= 0) { wrreg(r, v); now = rd(r); }
	leave();
	wr("LDN "); hex2(l); wr(" CR "); hex2(r); wr(": "); hex2(old);
	if (v >= 0) { wr(" -> "); hex2(now); }
	wr("\n");
	sc(SYS_exit, (v >= 0 && now != v) ? 3 : 0, 0, 0);
}

__asm__(".globl _start\n_start:\n\txor %rbp,%rbp\n\tand $-16,%rsp\n\tcall cmain\n\tmov $1,%edi\n\tmov $1,%eax\n\tsyscall\n\thlt\n");
__asm__(".section .note.tag,\"a\",@note\n.p2align 2\n.long 8,4,1\n.asciz \"FreeBSD\"\n.p2align 2\n.long 1403000\n.text\n");
