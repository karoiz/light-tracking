/*
 * Light / dark decision from a stream of BH1750 readings.
 *
 * The state changes only after `samples` consecutive readings on the other
 * side of the threshold, so a single flash or glitch does not count.
 * All arithmetic is integer; light levels are in centilux (1/100 lx).
 */
#ifndef TRACKER_H
#define TRACKER_H

#include <stdint.h>

enum light_state
{
  LIGHT_UNKNOWN = -1,
  LIGHT_OFF = 0,
  LIGHT_ON = 1
};

struct tracker
{
  uint32_t threshold_clux;  /* light when level > threshold */
  unsigned samples;         /* consecutive readings needed for a change */
  unsigned light_count;
  unsigned dark_count;
  enum light_state state;
};

void tracker_init( struct tracker *t, uint32_t threshold_clux, unsigned samples );

/* Forget the history, e.g. after a sensor error. State becomes unknown. */
void tracker_reset( struct tracker *t );

/*
 * Feeds one raw reading. Returns 1 when the state has just changed
 * (including the first decision after start or reset), otherwise 0.
 */
int tracker_sample( struct tracker *t, uint16_t raw );

/* Raw BH1750 value (high resolution mode 2) to centilux: raw / 2.4 lx. */
uint32_t raw_to_clux( uint16_t raw );

/*
 * Parses a non-negative lux value with up to two decimals ("2", "2.1",
 * "0.55") into centilux. Returns 0, or -1 on a malformed value.
 */
int parse_lux( const char *s, uint32_t *clux );

#endif
