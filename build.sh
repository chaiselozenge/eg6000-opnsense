#!/bin/sh
# Build the static FreeBSD/amd64 helpers in tools/ into bin/.
# Works with gcc or clang on Linux or FreeBSD, x86-64 only.
# The programs use no libc, so no FreeBSD sysroot is needed.
set -e
CC=${CC:-cc}
cd "$(dirname "$0")"
mkdir -p bin
for t in rstbtn sptbtn lptgpio pchgpio nctdump nctled; do
	$CC -O2 -static -nostdlib -ffreestanding -fno-pie -no-pie \
	    -fno-stack-protector -fno-builtin -o "bin/$t" "tools/$t.c"
	# Mark the ELF header as FreeBSD, byte 7 = ELFOSABI_FREEBSD.
	printf '\011' | dd of="bin/$t" bs=1 seek=7 conv=notrunc 2>/dev/null
	echo "built bin/$t"
done
