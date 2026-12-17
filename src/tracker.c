/*
 * Light / dark decision from a stream of BH1750 readings.
 */
#include "tracker.h"

#include <ctype.h>

void tracker_init( struct tracker *t, uint32_t threshold_clux, unsigned samples )
{
  t->threshold_clux = threshold_clux;
  t->samples = samples;
  tracker_reset( t );
}

void tracker_reset( struct tracker *t )
{
  t->light_count = 0;
  t->dark_count = 0;
  t->state = LIGHT_UNKNOWN;
}

/*
 * Light when raw / 2.4 > threshold, i.e. raw * 1000 > threshold_clux * 24.
 * Compared exactly in integers (no rounding of the converted value).
 */
static int is_light( const struct tracker *t, uint16_t raw )
{
  return (uint64_t) raw * 1000 > (uint64_t) t->threshold_clux * 24;
}

int tracker_sample( struct tracker *t, uint16_t raw )
{
  enum light_state seen;
  unsigned count;

  if ( is_light( t, raw ) )
  {
    t->dark_count = 0;
    if ( t->light_count < t->samples )
    {
      t->light_count++;
    }
    seen = LIGHT_ON;
    count = t->light_count;
  }
  else
  {
    t->light_count = 0;
    if ( t->dark_count < t->samples )
    {
      t->dark_count++;
    }
    seen = LIGHT_OFF;
    count = t->dark_count;
  }

  if ( count >= t->samples && seen != t->state )
  {
    t->state = seen;
    return 1;
  }

  return 0;
}

uint32_t raw_to_clux( uint16_t raw )
{
  return (uint32_t) raw * 1000 / 24;
}

int parse_lux( const char *s, uint32_t *clux )
{
  uint32_t whole = 0;
  uint32_t frac = 0;
  int digits = 0;
  int frac_digits = 0;

  while ( isdigit( (unsigned char) *s ) )
  {
    if ( whole > 1000000 )
    {
      return -1;
    }
    whole = whole * 10 + (uint32_t) ( *s - '0' );
    digits++;
    s++;
  }

  if ( '.' == *s )
  {
    s++;
    while ( isdigit( (unsigned char) *s ) )
    {
      if ( 2 == frac_digits )
      {
        return -1;
      }
      frac = frac * 10 + (uint32_t) ( *s - '0' );
      frac_digits++;
      s++;
    }
    if ( 0 == frac_digits )
    {
      return -1;
    }
  }

  if ( '\0' != *s || 0 == digits + frac_digits )
  {
    return -1;
  }

  if ( 1 == frac_digits )
  {
    frac *= 10;
  }

  *clux = whole * 100 + frac;
  return 0;
}
