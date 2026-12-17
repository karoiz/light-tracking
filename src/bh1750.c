/*
 * BH1750 ambient light sensor on a Linux I2C bus (/dev/i2c-N).
 *
 * Uses the plain i2c-dev interface: select the address with I2C_SLAVE,
 * then write() commands and read() results.
 */
#include "bh1750.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define CMD_POWER_ON          0x01
#define CMD_CONT_H_RES_MODE2  0x11

int bh1750_open( const char *bus, int addr, char *err, size_t errlen )
{
  int fd = open( bus, O_RDWR | O_CLOEXEC );

  if ( 0 > fd )
  {
    snprintf( err, errlen, "cannot open %s: %s", bus, strerror( errno ) );
    return -1;
  }

  if ( 0 > ioctl( fd, I2C_SLAVE, addr ) )
  {
    snprintf( err, errlen, "cannot select address 0x%02x on %s: %s",
              addr, bus, strerror( errno ) );
    close( fd );
    return -1;
  }

  return fd;
}

static int send_cmd( int fd, uint8_t cmd, char *err, size_t errlen )
{
  ssize_t n = write( fd, &cmd, 1 );

  if ( 1 != n )
  {
    snprintf( err, errlen, "no response to command 0x%02x: %s",
              cmd, 0 > n ? strerror( errno ) : "short write" );
    return -1;
  }

  return 0;
}

int bh1750_start( int fd, char *err, size_t errlen )
{
  if ( 0 > send_cmd( fd, CMD_POWER_ON, err, errlen ) )
  {
    return -1;
  }

  return send_cmd( fd, CMD_CONT_H_RES_MODE2, err, errlen );
}

int bh1750_read( int fd, uint16_t *raw, char *err, size_t errlen )
{
  uint8_t buf[2];
  ssize_t n = read( fd, buf, sizeof( buf ) );

  if ( (ssize_t) sizeof( buf ) != n )
  {
    snprintf( err, errlen, "read failed: %s",
              0 > n ? strerror( errno ) : "short read" );
    return -1;
  }

  *raw = (uint16_t) ( ( buf[0] << 8 ) | buf[1] );
  return 0;
}
