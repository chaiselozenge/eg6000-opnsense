/* lptgpio: read-only dump/watch of Intel Lynx Point (8-series/C220 PCH,
 * e.g. C226) GPIO level registers through I/O ports. Static FreeBSD/amd64
 * binary, no libc. Never writes hardware; only inl() on GPIOBASE.
 * GPIOBASE comes from the command line so the tool never touches PCI config:
 *   pciconf -r pci0:0:31:0 0x48       -> e.g. 00000501, base = 0x500
 * Usage: lptgpio 0x500        dump USE_SEL / IO_SEL / LVL for GPIO 0-95
 *        lptgpio 0x500 -w     watch LVL every 100 ms, print bits that change
 */
#define SYS_exit 1
#define SYS_write 4
#define SYS_open 5
#define SYS_nanosleep 240

static long sc(long n, long a, long b, long c) {
	long r; char cf; register long rdx __asm__("rdx") = c;
	__asm__ volatile("syscall; setc %1" : "=a"(r), "=r"(cf), "+r"(rdx) : "a"(n), "D"(a), "S"(b)
	    : "rcx", "r11", "r8", "r9", "r10", "memory", "cc");
	return cf ? -r : r;
}
static inline unsigned inl(unsigned short p){ unsigned v; __asm__ volatile("inl %1,%0":"=a"(v):"Nd"(p)); return v; }

static void wr(const char *s){ long n=0; while(s[n]) n++; sc(SYS_write,1,(long)s,n); }
static char hx[]="0123456789abcdef";
static void hexn(unsigned long v, int d){ char b[17]; for(int i=0;i<d;i++) b[i]=hx[(v>>((d-1-i)*4))&15]; b[d]=0; wr(b); }
static void dec(unsigned v){ char b[12]; int i=11; b[i]=0; do { b[--i]='0'+v%10; v/=10; } while(v); wr(b+i); }
static void sleep_ms(long ms){ long ts[2]={ms/1000,(ms%1000)*1000000L}; sc(SYS_nanosleep,(long)ts,0,0); }
static unsigned long parse(const char *s){ unsigned long v=0; if(s[0]=='0'&&(s[1]=='x'||s[1]=='X')) s+=2;
	for(;*s;s++){ int d; if(*s>='0'&&*s<='9') d=*s-'0'; else if(*s>='a'&&*s<='f') d=*s-'a'+10; else if(*s>='A'&&*s<='F') d=*s-'A'+10; else return 0; v=v*16+d; } return v; }

/* bank n: USE_SEL, IO_SEL, LVL offsets */
static const unsigned char off[3][3] = { {0x00,0x04,0x0c}, {0x30,0x34,0x38}, {0x40,0x44,0x48} };

void cmain(long *sp) {
	int argc = (int)sp[0]; char **argv = (char **)(sp + 1);
	if (argc < 2) { wr("usage: lptgpio GPIOBASE [-w]   (GPIOBASE from: pciconf -r pci0:0:31:0 0x48)\n"); sc(SYS_exit,1,0,0); }
	unsigned base = (unsigned)parse(argv[1]) & 0xff80;
	int watch = (argc > 2 && argv[2][0]=='-' && argv[2][1]=='w');
	if (base < 0x100) { wr("GPIOBASE looks wrong\n"); sc(SYS_exit,1,0,0); }
	if (sc(SYS_open,(long)"/dev/io",2,0) < 0) { wr("cannot open /dev/io (run as root)\n"); sc(SYS_exit,1,0,0); }
	wr("GPIOBASE=0x"); hexn(base,4); wr("\n");
	unsigned lvl[3];
	for (int b = 0; b < 3; b++) {
		unsigned u = inl(base+off[b][0]), io = inl(base+off[b][1]);
		lvl[b] = inl(base+off[b][2]);
		wr("GPIO "); dec(b*32); wr("-"); dec(b*32+31);
		wr(": USE_SEL=0x"); hexn(u,8); wr(" IO_SEL=0x"); hexn(io,8); wr(" LVL=0x"); hexn(lvl[b],8); wr("\n");
	}
	if (lvl[0] == 0xffffffff && lvl[1] == 0xffffffff) { wr("all ones: GPIOBASE is probably wrong\n"); sc(SYS_exit,2,0,0); }
	if (!watch) sc(SYS_exit,0,0,0);
	wr("watching every 100 ms, press the button; Ctrl+C to stop\n");
	for (;;) {
		sleep_ms(100);
		for (int b = 0; b < 3; b++) {
			unsigned v = inl(base+off[b][2]), x = v ^ lvl[b];
			for (int i = 0; i < 32; i++) if (x & (1u<<i)) {
				wr("GPIO "); dec(b*32+i); wr(": "); dec((lvl[b]>>i)&1); wr(" -> "); dec((v>>i)&1); wr("\n");
			}
			lvl[b] = v;
		}
	}
}

__asm__(".globl _start\n_start:\n\txor %rbp,%rbp\n\tand $-16,%rsp\n\tcall cmain\n\tmov $1,%edi\n\tmov $1,%eax\n\tsyscall\n\thlt\n");
__asm__(".section .note.tag,\"a\",@note\n.p2align 2\n.long 8,4,1\n.asciz \"FreeBSD\"\n.p2align 2\n.long 1403000\n.text\n");
