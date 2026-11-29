/* sptbtn: read one Intel Sunrise Point (100/C230-series PCH, e.g. C236)
 * GPIO pad input level through /dev/mem. Static FreeBSD/amd64 binary,
 * no libc. Never writes hardware. Assumes SBREG_BAR at 0xFD000000.
 * Usage: sptbtn COMMUNITY_PID PAD
 *   EG 6000 reset switch: sptbtn 0xae 95   (GPP_G10)
 * Exit status: 0 = pad input low (button pressed, active-low)
 *              1 = pad input high (released)
 *              2 = error
 */
#define SYS_exit 1
#define SYS_open 5
#define SYS_mmap 477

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

static long num(const char *s, int base){ long v=0; if(base==16 && s[0]=='0'&&(s[1]=='x'||s[1]=='X')) s+=2; if(!*s) return -1;
	for(;*s;s++){ int d;
		if(*s>='0'&&*s<='9') d=*s-'0';
		else if(base==16&&*s>='a'&&*s<='f') d=*s-'a'+10;
		else if(base==16&&*s>='A'&&*s<='F') d=*s-'A'+10;
		else return -1;
		v=v*base+d; }
	return v; }

#define SBREG 0xFD000000UL

void cmain(long *ap) {
	int argc = (int)ap[0]; char **argv = (char **)(ap + 1);
	if (argc < 3) sc(SYS_exit,2,0,0);
	long pid = num(argv[1],16), pad = num(argv[2],10);
	if (pid < 0xa0 || pid > 0xaf || pad < 0 || pad > 200) sc(SYS_exit,2,0,0);
	long fd = sc(SYS_open,(long)"/dev/mem",0,0);
	if (fd < 0) sc(SYS_exit,2,0,0);
	long m = sc6(SYS_mmap, 0, 0x10000, 1 /*PROT_READ*/, 1 /*MAP_SHARED*/, fd, (long)(SBREG + ((unsigned long)pid << 16)));
	if (m < 0 && m > -4096) sc(SYS_exit,2,0,0);
	volatile unsigned *base = (volatile unsigned *)m;
	unsigned padbar = base[0x0c/4];
	if (padbar == 0xffffffff || padbar == 0 || padbar > 0x8000 || (padbar & 7)) sc(SYS_exit,2,0,0);
	unsigned off = padbar + (unsigned)pad * 8;
	if (off + 4 > 0x10000) sc(SYS_exit,2,0,0);
	unsigned dw0 = base[off / 4];
	sc(SYS_exit, (dw0 >> 1) & 1, 0, 0);
}

/* FreeBSD passes the argument block in %rdi; %rsp might be 8 bytes below it. */
__asm__(".globl _start\n_start:\n\txor %rbp,%rbp\n\tand $-16,%rsp\n\tcall cmain\n\tmov $2,%edi\n\tmov $1,%eax\n\tsyscall\n\thlt\n");
__asm__(".section .note.tag,\"a\",@note\n.p2align 2\n.long 8,4,1\n.asciz \"FreeBSD\"\n.p2align 2\n.long 1403000\n.text\n");
