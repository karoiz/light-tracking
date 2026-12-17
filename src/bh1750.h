/*
 * BH1750 ambient light sensor on a Linux I2C bus (/dev/i2c-N).
 */
#ifndef BH1750_H
#define BH1750_H

#include <stddef.h>
#include <stdint.h>

#define BH1750_ADDR_LOW   0x23  /* ADDR pin low (default) */
#define BH1750_ADDR_HIGH  0x5C  /* ADDR pin high */

/* Time the sensor needs for one measurement in the mode used here (max). */
#define BH1750_MEASURE_MS 180

/*
 * Opens the bus and selects the sensor address.
 * Returns a file descriptor, or -1 with a message in err.
 */
int bh1750_open( const char *bus, int addr, char *err, size_t errlen );

/*
 * Powers the sensor on and starts continuous high resolution mode 2
 * (0.5 lx resolution). Safe to repeat at any time.
 * Returns 0, or -1 with a message in err.
 */
int bh1750_start( int fd, char *err, size_t errlen );

/*
 * Reads the last measurement as a raw sensor value (not lux; see raw_to_clux()).
 * Returns 0, or -1 with a message in err.
 */
int bh1750_read( int fd, uint16_t *raw, char *err, size_t errlen );

#endif
