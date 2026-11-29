/* pchgpio: read-only dump/watch of Intel Sunrise Point (100/C230-series PCH)
 * GPIO pad registers through /dev/mem. Static FreeBSD/amd64 binary, no libc.
 * Never writes hardware. Assumes the usual SBREG_BAR of 0xFD000000 and
 * stops if a community doesn't look valid.
 * Usage: pchgpio        dump pad DW0 values per community
 *        pchgpio -w     watch: print pads whose DW0 changes (Ctrl+C to stop)
 */
#ifdef LINUXTEST
#define SYS_exit 60
#define SYS_write 1
#define SYS_open 2
#define SYS_nanosleep 35
#define SYS_mmap 9
#else
#define SYS_exit 1
#define SYS_write 4
#define SYS_open 5
#define SYS_nanosleep 240
#define SYS_mmap 477
#endif

static long sc6(long n, long a, long b, long c, long d, long e, long f) {
	long r; char cf;
	register long rdx __asm__("rdx") = c;
	register long r10 __asm__("r10") = d;
	register long r8 __asm__("r8") = e;
	register long r9 __asm__("r9") = f;
	__asm__ volatile("syscall; setc %1" : "=a"(r), "=r"(cf), "+r"(rdx), "+r"(r10), "+r"(r8), "+r"(r9)
	    : "a"(n), "D"(a), "S"(b) : "rcx", "r11", "memory", "cc");
	return cf ? -r : r;
}
#define sc(n,a,b,c) sc6(n,a,b,c,0,0,0)

static void wr(const char *s){ long n=0; while(s[n]) n++; sc(SYS_write,1,(long)s,n); }
static char hx[]="0123456789abcdef";
static void hexn(unsigned long v, int digits){ char b[17]; for(int i=0;i<digits;i++) b[i]=hx[(v>>((digits-1-i)*4))&15]; b[digits]=0; wr(b); }
static void dec(unsigned v){ char b[12]; int i=11; b[i]=0; do { b[--i]='0'+v%10; v/=10; } while(v); wr(b+i); }
static void sleep_ms(long ms){ long ts[2]={ms/1000,(ms%1000)*1000000L}; sc(SYS_nanosleep,(long)ts,0,0); }

#define SBREG 0xFD000000UL
struct comm { unsigned char pid; const char *name; int npads; };
/* Sunrise Point-H: community 0 = GPP_A,B; 1 = GPP_C..H; 2 = GPD; 3 = GPP_I */
static const struct comm comms[] = {
	{0xaf, "comm0 GPP_A(0-23) GPP_B(24-47)", 48},
	{0xae, "comm1 GPP_C(0) D(24) E(48) F(61) G(85) H(109)", 133},
	{0xad, "comm2 GPD(0-11)", 12},
	{0xac, "comm3 GPP_I(0-10)", 11},
};
#define NC 4
#define MAXP 133
static volatile unsigned *base[NC];
static unsigned padbar[NC], snap[NC][MAXP];

static unsigned dw0(int c, int p){ return base[c][(padbar[c] + p*8) / 4]; }

void cmain(long *sp) {
	int argc = (int)sp[0]; char **argv = (char **)(sp + 1);
	int watch = (argc > 1 && argv[1][0]=='-' && argv[1][1]=='w');
	long fd = sc(SYS_open,(long)"/dev/mem",0,0);
	if (fd < 0) { wr("cannot open /dev/mem (run as root)\n"); sc(SYS_exit,1,0,0); }
	for (int c = 0; c < NC; c++) {
		long m = sc6(SYS_mmap, 0, 0x10000, 1 /*PROT_READ*/, 1 /*MAP_SHARED*/, fd,
		    (long)(SBREG + ((unsigned long)comms[c].pid << 16)));
		if (m < 0 && m > -4096) { wr("mmap failed for "); wr(comms[c].name); wr("\n"); sc(SYS_exit,1,0,0); }
		base[c] = (volatile unsigned *)m;
		padbar[c] = base[c][0x0c/4];
		wr(comms[c].name); wr("  PADBAR=0x"); hexn(padbar[c],8); wr("\n");
		if (padbar[c] == 0xffffffff || padbar[c] == 0 || padbar[c] > 0x8000 || (padbar[c] & 7)) {
			wr("community does not look valid (SBREG_BAR not at 0xFD000000?), stopping\n");
			sc(SYS_exit,2,0,0);
		}
	}
	for (int c = 0; c < NC; c++) {
		wr("\n"); wr(comms[c].name); wr("  (DW0 per pad; bit1=RX in, bit0=TX out)");
		for (int p = 0; p < comms[c].npads; p++) {
			snap[c][p] = dw0(c,p);
			if (p % 6 == 0) { wr("\n  "); if (p<100) wr(" "); if (p<10) wr(" "); dec(p); wr(":"); }
			wr(" "); hexn(snap[c][p],8);
		}
		wr("\n");
	}
	if (!watch) sc(SYS_exit,0,0,0);
	wr("\nwatching every 100 ms, press the button; Ctrl+C to stop\n");
	for (;;) {
		sleep_ms(100);
		for (int c = 0; c < NC; c++) for (int p = 0; p < comms[c].npads; p++) {
			unsigned v = dw0(c,p);
			if (v != snap[c][p]) {
				wr("comm"); dec(c); wr(" pad "); dec(p); wr(": ");
				hexn(snap[c][p],8); wr(" -> "); hexn(v,8); wr("\n");
				snap[c][p] = v;
			}
		}
	}
}

__asm__(".globl _start\n_start:\n\txor %rbp,%rbp\n\tand $-16,%rsp\n\tcall cmain\n\tmov $1,%edi\n\tmov $1,%eax\n\tsyscall\n\thlt\n");
__asm__(".section .note.tag,\"a\",@note\n.p2align 2\n.long 8,4,1\n.asciz \"FreeBSD\"\n.p2align 2\n.long 1403000\n.text\n");
