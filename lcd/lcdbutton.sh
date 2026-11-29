#!/bin/sh
# lcdbutton.sh: use the front reset switch to control the LCD backlight.
# Needs the reset jumper on software reset.
#
# MODE=wake   The default. Each press restarts LCDd and lcdproc through the
#             plugin's own start hook. The stock sdeclcd driver lights the
#             backlight for 30 seconds after LCDd starts, so a press lights
#             the panel for 30 seconds. No driver or config changes.
# MODE=toggle Each press flips Backlight=on/off in LCDd-sdeclcd.conf, then
#             restarts LCDd. Only useful with the always-on driver patch.
#             The setting survives reboots.
#
# AG 5900, Lynx Point PCH: switch is GPIO 17, active low, read by /root/rstbtn.
# EG 6000, Sunrise Point PCH: switch is GPP_G10, community 0xAE pad 95,
# active low, read by /root/sptbtn.

CONF=/usr/local/etc/LCDd-sdeclcd.conf
HOOK=/usr/local/etc/rc.syshook.d/start/50-lcdproc-sdeclcd
POLL=0.2
MODE=wake

ID=$(pciconf -r pci0:0:31:0 0x0 2>/dev/null)
case "$ID" in
*8c[0-5]?8086*)
	BASE=0x$(pciconf -r pci0:0:31:0 0x48 | tr -d " ")
	READER="/root/rstbtn $BASE 17"
	;;
*a1[45]?8086*)
	READER="/root/sptbtn 0xae 95"
	;;
*)
	logger -t lcdbutton "no known reset switch pin for PCH $ID, exiting"
	exit 0
	;;
esac

pressed() {
	$READER
}

$READER
if [ $? -eq 2 ]; then
	logger -t lcdbutton "cannot read the switch with: $READER, exiting"
	exit 1
fi
if [ ! -f "$CONF" ] || [ ! -x "$HOOK" ]; then
	logger -t lcdbutton "lcdproc-sdeclcd plugin files missing, exiting"
	exit 1
fi
logger -t lcdbutton "watching the switch with: $READER, mode $MODE"

# Stop LCDd and lcdproc, wait for LCDd to exit, then start both through the
# plugin hook. Without the wait, the new LCDd starts while the old one still
# holds its port and the parallel port, fails, and the panel freezes on the
# goodbye text.
restart_lcd() {
	killall lcdproc >/dev/null 2>&1
	killall LCDd >/dev/null 2>&1
	n=0
	while pgrep -x LCDd >/dev/null && [ "$n" -lt 50 ]; do
		sleep 0.1
		n=$((n + 1))
	done
	sleep 1
	"$HOOK"
}

wake() {
	logger -t lcdbutton "backlight wake"
	restart_lcd
}

toggle() {
	if grep -q '^Backlight=off' "$CONF"; then
		new=on
	else
		new=off
	fi
	sed -i '' -e "s/^Backlight=.*/Backlight=$new/" "$CONF"
	logger -t lcdbutton "backlight $new"
	restart_lcd
}

was=1
while :; do
	if pressed; then
		if [ "$was" -eq 1 ]; then
			if [ "$MODE" = toggle ]; then
				toggle
			else
				wake
			fi
		fi
		was=0
	else
		was=1
	fi
	sleep "$POLL"
done
