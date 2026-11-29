# eg6000-opnsense

Small helpers for running OPNsense on Nomadix EG 6000 and AG 5900 gateways. These are Lanner boards: the EG 6000 is an NCB-4210 with a C236 chipset, and the AG 5900 is an MB-7584Z with a C226 chipset. The write-up that explains the hardware lives in [eg6000-opnsense-writeup](https://github.com/chaiselozenge/eg6000-opnsense-writeup).

> **Warning:** The tools read hardware registers directly, through `/dev/io` or `/dev/mem`. They only read, and never write, but they assume the register layouts of these two chipsets. Don't run them on other hardware unless you know the layout matches.

> **Warning:** Root's shell on OPNsense is csh. Run `sh` before you paste any of the shell commands below.

## Prerequisites

- An EG 6000 or AG 5900 running OPNsense, and a root shell.
- A Linux or FreeBSD machine on x86-64 with `gcc` or `clang`, to build the tools. The programs use no libc, so no FreeBSD sysroot is needed.
- A way to copy files to the box, such as `scp`, or base64 text pasted over the serial console.

## Contents

| Path | What it does |
|---|---|
| `tools/rstbtn.c` | Reads one Lynx Point GPIO level through an I/O port. AG 5900 reset switch: `rstbtn <GPIOBASE> 17`. Exits 0 when the pin is low, 1 when high, 2 on an error. |
| `tools/sptbtn.c` | Reads one Sunrise Point GPIO pad through `/dev/mem`. EG 6000 reset switch: `sptbtn 0xae 95`, which is pad GPP_G10. Same exit codes. |
| `tools/lptgpio.c` | Dumps or watches every Lynx Point GPIO level. `lptgpio <GPIOBASE>` dumps, and `-w` watches for changes every 100 ms. |
| `tools/pchgpio.c` | Dumps or watches every Sunrise Point GPIO pad. `pchgpio` dumps, and `-w` watches. |
| `tools/nctdump.c` | Dumps or watches the NCT6776 Super I/O GPIO registers. `-w` watches the GPIO banks, and `-a` watches every logical device. |
| `lcd/lcdbutton.sh` | Turns the front reset switch into a "light the LCD for 30 seconds" button. Works on both boxes. |
| `lcd/97-lcdbutton` | Boot hook that starts `lcdbutton.sh`. |
| `build.sh` | Builds everything in `tools/` into `bin/`. |

Get the GPIO base address on the AG 5900 with `pciconf -r pci0:0:31:0 0x48`. `pciconf` ends its output with a space, so strip it before using the value in a script.

## Build

```sh
./build.sh
```

To use a specific compiler, set `CC`, for example `CC=gcc ./build.sh`. The binaries land in `bin/`. Check them with `file bin/*`. Each one should be reported as a static FreeBSD x86-64 executable.

## Install the LCD backlight button

> **Warning:** Each press restarts LCDd, and the screen cycle starts over. Only what fits in the 30 seconds after a press is readable.

This needs the reset jumper on software reset: J6 on 2-3 on the EG 6000, and J3 on 2-3 on the AG 5900. It also needs the stock `sdeclcd` driver, without the always-on backlight patch. The write-up's LCD section covers the details and how to fit your screens into 30 seconds.

1. Copy `bin/rstbtn`, `bin/sptbtn` and `lcd/lcdbutton.sh` to `/root`, and `lcd/97-lcdbutton` to `/usr/local/etc/rc.syshook.d/start/`. The script picks the right helper for the chipset, so one disk works in both boxes.
2. Make them executable:
   ```sh
   chmod +x /root/rstbtn /root/sptbtn /root/lcdbutton.sh /usr/local/etc/rc.syshook.d/start/97-lcdbutton
   ```
3. Test in the foreground, press the switch once, and check that the panel lights and goes dark 30 seconds later. Press Ctrl+C to stop.
   ```sh
   sh /root/lcdbutton.sh
   ```
4. Start it in the background. It also starts at every boot.
   ```sh
   /usr/local/etc/rc.syshook.d/start/97-lcdbutton
   ```
   ```sh
   pgrep -f lcdbutton.sh
   ```
   This should print a process number.

## License

BSD 2-Clause. See [LICENSE](LICENSE).
