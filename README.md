# light-tracking

Logs to syslog when a **BH1750** light sensor sees light, e.g. when the
enclosure of a router is opened. Written in C with no dependencies beyond
the C library; meant for OpenWrt, runs on any Linux that has `/dev/i2c-N`.

## Syslog messages

Ident `light-tracking`, facility `daemon` (both configurable).

| Message | Level | When |
|---|---|---|
| `light on` / `light off` | notice | state change; also the first state after start and after a sensor error |
| `sensor error: <reason>` | err | the sensor cannot be read (unplugged, bus error, missing `/dev/i2c-N`); reported once per outage with its first cause, retried every `-r` ms |
| `sensor ok` | notice | the sensor answers again after an error |
| `started (...)` / `stopped` | notice | program start and stop |

An unreadable sensor is reported as an error, never as "light off", so
unplugging the sensor does not silence the alarm.

## Detection

The sensor runs in continuous high resolution mode 2 (0.5 lx steps). The
state changes to *on* after `-n` consecutive readings above the threshold,
and to *off* after `-n` consecutive readings at or below it; shorter flashes
are ignored. With the defaults (2.1 lx, 4 readings every 250 ms) the state
changes after about one second. The sensor is told its mode again every
60 s, in case it lost power.

## Usage

```
light-tracking [options]
  -b BUS        I2C bus device (default /dev/i2c-0)
  -a ADDR       sensor address, 0x23 or 0x5c (default 0x23)
  -l LUX        light when level > LUX, up to 2 decimals (default 2.1)
  -n COUNT      consecutive readings needed for a change (default 4)
  -i MS         reading interval in ms (default 250)
  -r MS         retry interval after a sensor error in ms (default 5000)
  -I IDENT      syslog ident (default light-tracking)
  -f FACILITY   syslog facility: daemon, user, local0..local7 (default daemon)
  -d            run in the background (not needed under procd/systemd)
  -t            test mode: print every reading and log messages to the terminal
  -v            print the version and exit
```

Test mode, for checking the wiring and choosing the threshold:

```
# light-tracking -t
light-tracking[1234]: started (version 0.1.0, /dev/i2c-0 0x23, threshold 2.10 lx, 4 x 250 ms)
raw=0 lux=0.00 state=unknown
...
light-tracking[1234]: light off
raw=0 lux=0.00 state=off
```

## OpenWrt

The package installs `/usr/sbin/light-tracking`, a procd init script and
`/etc/config/light-tracking`. The service is disabled by default so that
routers without the sensor stay quiet. This is all it takes to enable it
with the default settings:

```
config light-tracking 'main'
	option enabled '1'
```

e.g. from a uci-defaults script:

```
uci set light-tracking.main.enabled='1'
uci commit light-tracking
```

Other options (`bus`, `address`, `threshold`, `samples`, `interval`,
`retry`, `ident`, `facility`) correspond to the command line options above.
Only the options that are set are passed to the program; the defaults live
in the program alone. The shipped config file lists them commented out.

The I2C bus driver (e.g. `kmod-i2c-gpio` for a bit-banged bus) must be in
the image as well.

## Building

On any Linux, or directly on a router with gcc:

```
make
make test        # unit tests of the detection logic
make install     # to /usr/sbin, honours DESTDIR and PREFIX
```

With the OpenWrt SDK (downloaded once to `~/sdk` and reused):

```
scripts/build-to-bin    # binary for quick tests (copy it to a router with scp)
scripts/build-to-apk    # package for the ImageBuilder
```

Both build for OpenWrt 25.12.6, ath79 by default; another release or target
is chosen with environment variables, e.g.
`RELEASE=25.12.7 TARGET=ramips SUBTARGET=mt7621 scripts/build-to-apk`
(see `scripts/sdk.sh`). Subtargets of one target usually share the package
architecture (all ath79 subtargets are `mips_24kc`), so one build serves
them all. Results:

```
out/bin/<release>-<arch>/light-tracking
out/apk/<release>-<arch>/light-tracking-<version>.apk
```

To put the package into an image, copy the `.apk` into the `packages/`
directory of the ImageBuilder before `make image` and add `light-tracking`
to `PACKAGES`. Build the package with the same release as the image.

`build-to-apk` adds the `openwrt/` directory of this repository to the SDK
as a local feed named `lighttracking`; the same works in the full OpenWrt
build system (see `openwrt/light-tracking/Makefile`).

## Layout

```
src/        main.c (options, syslog, main loop), bh1750.c (sensor),
            tracker.c (light/dark decision, lux arithmetic)
tests/      unit tests (make test)
openwrt/    OpenWrt package: Makefile, init script, UCI config
scripts/    build-to-bin, build-to-apk and their common part sdk.sh
```
