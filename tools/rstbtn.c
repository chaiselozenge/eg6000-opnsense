/* rstbtn: read one Intel Lynx Point (8-series/C220 PCH, e.g. C226) GPIO
 * level through I/O ports. Static FreeBSD/amd64 binary, no libc.
 * Never writes hardware; one inl() on GPIOBASE.
 * Usage: rstbtn GPIOBASE GPIO
 *   GPIOBASE from: pciconf -r pci0:0:31:0 0x48   (e.g. 0x00001c01)
 * Exit status: 0 = pin low (button pressed, active-low)
 *              1 = pin high (released)
 *              2 = error
 */
#define SYS_exit 1
#define SYS_open 5

static long sc(long n, long a, long b, long c) {
	long r; char cf; register long rdx __asm__("rdx") = c;
	__asm__ volatile("syscall; setc %1" : "=a"(r), "=r"(cf), "+r"(rdx) : "a"(n), "D"(a), "S"(b)
	    : "rcx", "r11", "r8", "r9", "r10", "memory", "cc");
	return cf ? -r : r;
}
static inline unsigned inl(unsigned short p){ unsigned v; __asm__ volatile("inl %1,%0":"=a"(v):"Nd"(p)); return v; }
static long num(const char *s, int base){ long v=0; if(base==16 && s[0]=='0'&&(s[1]=='x'||s[1]=='X')) s+=2; if(!*s) return -1;
	for(;*s;s++){ int d; if(*s>='0'&&*s<='9') d=*s-'0'; else if(base==16&&*s>='a'&&*s<='f') d=*s-'a'+10;
	else if(base==16&&*s>='A'&&*s<='F') d=*s-'A'+10; else return -1; v=v*base+d; } return v; }

static const unsigned char lvl[3] = { 0x0c, 0x38, 0x48 };

void cmain(long *ap) {
	int argc = (int)ap[0]; char **argv = (char **)(ap + 1);
	if (argc < 3) sc(SYS_exit,2,0,0);
	long b = num(argv[1],16), g = num(argv[2],10);
	if (b < 0 || g < 0 || g > 95) sc(SYS_exit,2,0,0);
	unsigned base = (unsigned)b & 0xff80;
	if (base < 0x100) sc(SYS_exit,2,0,0);
	if (sc(SYS_open,(long)"/dev/io",2,0) < 0) sc(SYS_exit,2,0,0);
	unsigned v = inl(base + lvl[g/32]);
	sc(SYS_exit, (v >> (g%32)) & 1, 0, 0);
}

/* FreeBSD passes the argument block in %rdi; %rsp might be 8 bytes below it. */
__asm__(".globl _start\n_start:\n\txor %rbp,%rbp\n\tand $-16,%rsp\n\tcall cmain\n\tmov $2,%edi\n\tmov $1,%eax\n\tsyscall\n\thlt\n");
__asm__(".section .note.tag,\"a\",@note\n.p2align 2\n.long 8,4,1\n.asciz \"FreeBSD\"\n.p2align 2\n.long 1403000\n.text\n");
