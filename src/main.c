/*
 * light-tracking: logs to syslog when a BH1750 light sensor sees light,
 * e.g. when a router enclosure is opened. Meant for OpenWrt, runs on any
 * Linux with /dev/i2c-N.
 *
 * Log messages (ident "light-tracking", facility daemon by default):
 *   light on / light off         state changes (also the first state after
 *                                start or after a sensor error)
 *   sensor error: <reason>       sensor not readable (LOG_ERR), retried
 *   sensor ok                    sensor readable again after an error
 *   started (...) / stopped
 */
#include "bh1750.h"
#include "tracker.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

#define VERSION "0.1.0"

/* The sensor gets its mode again this often, in case it lost power. */
#define REINIT_MS 60000

struct options
{
  const char *bus;
  int addr;
  uint32_t threshold_clux;
  unsigned samples;
  unsigned interval_ms;
  unsigned retry_ms;
  const char *ident;
  int facility;
  int daemonize;
  int verbose;
};

static volatile sig_atomic_t running = 1;

static void on_signal( int sig )
{
  (void) sig;
  running = 0;
}

static void usage( FILE *out, const char *prog )
{
  fprintf( out,
           "Usage: %s [options]\n"
           "Logs to syslog when a BH1750 light sensor sees light.\n"
           "\n"
           "  -b BUS        I2C bus device (default /dev/i2c-0)\n"
           "  -a ADDR       sensor address, 0x23 or 0x5c (default 0x23)\n"
           "  -l LUX        light when level > LUX, up to 2 decimals (default 2.1)\n"
           "  -n COUNT      consecutive readings needed for a change (default 4)\n"
           "  -i MS         reading interval in ms (default 250)\n"
           "  -r MS         retry interval after a sensor error in ms (default 5000)\n"
           "  -t IDENT      syslog ident (default light-tracking)\n"
           "  -f FACILITY   syslog facility: daemon, user, local0..local7 (default daemon)\n"
           "  -d            run in the background (not needed under procd/systemd)\n"
           "  -v            test mode: print every reading and log messages to the terminal\n"
           "  -V            print the version and exit\n"
           "  -h            show this help\n",
           prog );
}

static int parse_uint( const char *s, unsigned min, unsigned max, unsigned *out )
{
  char *end;
  unsigned long v;

  errno = 0;
  v = strtoul( s, &end, 0 );
  if ( 0 != errno || end == s || '\0' != *end || '-' == *s || v < min || v > max )
  {
    return -1;
  }

  *out = (unsigned) v;
  return 0;
}

static int parse_facility( const char *s, int *out )
{
  static const struct
  {
    const char *name;
    int value;
  } names[] =
  {
    { "daemon", LOG_DAEMON }, { "user", LOG_USER },
    { "local0", LOG_LOCAL0 }, { "local1", LOG_LOCAL1 },
    { "local2", LOG_LOCAL2 }, { "local3", LOG_LOCAL3 },
    { "local4", LOG_LOCAL4 }, { "local5", LOG_LOCAL5 },
    { "local6", LOG_LOCAL6 }, { "local7", LOG_LOCAL7 },
  };
  size_t i;

  for ( i = 0; i < sizeof( names ) / sizeof( names[0] ); i++ )
  {
    if ( 0 == strcasecmp( s, names[i].name ) )
    {
      *out = names[i].value;
      return 0;
    }
  }

  return -1;
}

static int parse_options( int argc, char **argv, struct options *o )
{
  unsigned v;
  int c;

  o->bus = "/dev/i2c-0";
  o->addr = BH1750_ADDR_LOW;
  o->threshold_clux = 210;  /* 2.1 lx: raw value 6 and above */
  o->samples = 4;
  o->interval_ms = 250;
  o->retry_ms = 5000;
  o->ident = "light-tracking";
  o->facility = LOG_DAEMON;
  o->daemonize = 0;
  o->verbose = 0;

  while ( -1 != ( c = getopt( argc, argv, "b:a:l:n:i:r:t:f:dvVh" ) ) )
  {
    switch ( c )
    {
      case 'b':
        o->bus = optarg;
        break;
      case 'a':
        if ( 0 > parse_uint( optarg, 0x03, 0x77, &v ) )
        {
          fprintf( stderr, "invalid address: %s\n", optarg );
          return -1;
        }
        o->addr = (int) v;
        break;
      case 'l':
        if ( 0 > parse_lux( optarg, &o->threshold_clux ) )
        {
          fprintf( stderr, "invalid lux value: %s\n", optarg );
          return -1;
        }
        break;
      case 'n':
        if ( 0 > parse_uint( optarg, 1, 1000, &o->samples ) )
        {
          fprintf( stderr, "invalid count: %s\n", optarg );
          return -1;
        }
        break;
      case 'i':
        if ( 0 > parse_uint( optarg, BH1750_MEASURE_MS, 3600000, &o->interval_ms ) )
        {
          fprintf( stderr, "invalid interval (%d..3600000 ms): %s\n",
                   BH1750_MEASURE_MS, optarg );
          return -1;
        }
        break;
      case 'r':
        if ( 0 > parse_uint( optarg, 100, 3600000, &o->retry_ms ) )
        {
          fprintf( stderr, "invalid retry interval (100..3600000 ms): %s\n", optarg );
          return -1;
        }
        break;
      case 't':
        o->ident = optarg;
        break;
      case 'f':
        if ( 0 > parse_facility( optarg, &o->facility ) )
        {
          fprintf( stderr, "invalid facility: %s\n", optarg );
          return -1;
        }
        break;
      case 'd':
        o->daemonize = 1;
        break;
      case 'v':
        o->verbose = 1;
        break;
      case 'V':
        printf( "light-tracking %s\n", VERSION );
        exit( 0 );
      case 'h':
        usage( stdout, argv[0] );
        exit( 0 );
      default:
        usage( stderr, argv[0] );
        return -1;
    }
  }

  if ( optind < argc )
  {
    fprintf( stderr, "unexpected argument: %s\n", argv[optind] );
    return -1;
  }

  return 0;
}

static uint64_t now_ms( void )
{
  struct timespec ts;

  clock_gettime( CLOCK_MONOTONIC, &ts );
  return (uint64_t) ts.tv_sec * 1000 + (uint64_t) ts.tv_nsec / 1000000;
}

/* Sleeps, but returns early when a stop signal arrives. */
static void sleep_ms( unsigned ms )
{
  struct timespec ts;

  ts.tv_sec = ms / 1000;
  ts.tv_nsec = (long) ( ms % 1000 ) * 1000000L;
  while ( running && 0 > nanosleep( &ts, &ts ) && EINTR == errno )
  {
  }
}

int main( int argc, char **argv )
{
  struct options opt;
  struct tracker tr;
  char err[160];
  char last_err[160] = "";
  int fd = -1;
  int sensor_failed = 0;
  uint64_t last_start = 0;
  struct sigaction sa;

  if ( 0 > parse_options( argc, argv, &opt ) )
  {
    return 2;
  }

  if ( opt.daemonize && 0 > daemon( 0, 0 ) )
  {
    perror( "daemon" );
    return 1;
  }

  memset( &sa, 0, sizeof( sa ) );
  sa.sa_handler = on_signal;
  sigaction( SIGTERM, &sa, NULL );
  sigaction( SIGINT, &sa, NULL );
  sigaction( SIGHUP, &sa, NULL );

  setlogmask( LOG_UPTO( LOG_NOTICE ) );
  openlog( opt.ident, LOG_NDELAY | LOG_PID | ( opt.verbose ? LOG_PERROR : 0 ),
           opt.facility );
  syslog( LOG_NOTICE, "started (version %s, %s 0x%02x, threshold %u.%02u lx, %u x %u ms)",
          VERSION, opt.bus, opt.addr, opt.threshold_clux / 100, opt.threshold_clux % 100,
          opt.samples, opt.interval_ms );

  tracker_init( &tr, opt.threshold_clux, opt.samples );

  while ( running )
  {
    uint16_t raw = 0;
    int ok = 1;

    if ( 0 > fd )
    {
      fd = bh1750_open( opt.bus, opt.addr, err, sizeof( err ) );
      ok = 0 <= fd;
      if ( ok )
      {
        last_start = 0;  /* force bh1750_start below */
      }
    }

    if ( ok && ( 0 == last_start || now_ms() - last_start >= REINIT_MS ) )
    {
      ok = 0 == bh1750_start( fd, err, sizeof( err ) );
      if ( ok && 0 == last_start )
      {
        sleep_ms( BH1750_MEASURE_MS );  /* first measurement */
      }
      last_start = now_ms();
    }

    if ( ok )
    {
      ok = 0 == bh1750_read( fd, &raw, err, sizeof( err ) );
    }

    if ( !ok )
    {
      /* Report once per distinct problem; an unreadable sensor is an alarm. */
      if ( !sensor_failed || 0 != strcmp( err, last_err ) )
      {
        syslog( LOG_ERR, "sensor error: %s", err );
        snprintf( last_err, sizeof( last_err ), "%s", err );
      }
      sensor_failed = 1;
      tracker_reset( &tr );
      if ( 0 <= fd )
      {
        close( fd );
        fd = -1;
      }
      sleep_ms( opt.retry_ms );
      continue;
    }

    if ( sensor_failed )
    {
      syslog( LOG_NOTICE, "sensor ok" );
      sensor_failed = 0;
      last_err[0] = '\0';
    }

    if ( tracker_sample( &tr, raw ) )
    {
      syslog( LOG_NOTICE, "%s", LIGHT_ON == tr.state ? "light on" : "light off" );
    }

    if ( opt.verbose )
    {
      uint32_t clux = raw_to_clux( raw );

      printf( "raw=%u lux=%u.%02u state=%s\n", raw, clux / 100, clux % 100,
              LIGHT_ON == tr.state ? "on" : LIGHT_OFF == tr.state ? "off" : "unknown" );
      fflush( stdout );
    }

    sleep_ms( opt.interval_ms );
  }

  if ( 0 <= fd )
  {
    close( fd );
  }
  syslog( LOG_NOTICE, "stopped" );
  closelog();

  return 0;
}
